"""ParkLink bridge: MQTT in -> normalized JSON -> WebSocket + REST, with SQLite history.

WebSocket  ws://<host>:8765/ws
  1. on connect:  {"event": "snapshot", "devices": [...], "alarms": [...], "timestamp": ...}
  2. then live:   normalized message + "event": "update" | "alarm" | "alarm_cleared"
  Send the text "snapshot" at any time to get a fresh snapshot.

REST
  GET /devices                  all devices (optional ?type=parking_bay&floor=B1)
  GET /devices/{id}             one device
  GET /history?deviceId=&from=&to=&event=&limit=
  GET /alarms                   active alarms
  GET /summary                  free / occupied per floor
  GET /find?plate=LEA-1234      which bay a plate is parked in
  GET /health
"""
from __future__ import annotations

import asyncio
import contextlib
import copy
import logging
from contextlib import asynccontextmanager
from pathlib import Path
from typing import Any, AsyncIterator

from fastapi import FastAPI, HTTPException, Query, WebSocket, WebSocketDisconnect
from fastapi.middleware.cors import CORSMiddleware
from fastapi.responses import FileResponse

from bridge.adapters import normalize
from bridge.history import History
from bridge.mqtt_in import MqttIn, RawItem
from bridge.rules import AlarmRules
from common.config import Config
from common.timeutil import now_iso, parse_iso, to_iso

log = logging.getLogger("bridge")

Msg = dict[str, Any]
TEST_CLIENT = Path(__file__).resolve().parent / "test_client.html"


class WsHub:
    def __init__(self) -> None:
        self.clients: set[WebSocket] = set()

    async def send(self, ws: WebSocket, msg: Msg) -> bool:
        try:
            await asyncio.wait_for(ws.send_json(msg), timeout=2.0)
            return True
        except Exception:  # noqa: BLE001 - any send failure means the client is gone
            return False

    async def broadcast(self, msg: Msg) -> None:
        if not self.clients:
            return
        clients = list(self.clients)
        results = await asyncio.gather(*(self.send(ws, msg) for ws in clients))
        for ws, ok in zip(clients, results):
            if not ok:
                self.clients.discard(ws)


class Bridge:
    def __init__(self, cfg: Config) -> None:
        self.cfg = cfg
        self.rules_cfg: dict[str, Any] = cfg.get("rules", {})
        self.devices: dict[str, Msg] = {}
        self.hub = WsHub()
        self.history = History(cfg.resolve_path(cfg["bridge"].get("db_path", "bridge/parklink_history.db")))
        self.alarms = AlarmRules(self.rules_cfg, float(cfg.get("clock", {}).get("speed", 1.0)))
        self.queue: asyncio.Queue[RawItem] = asyncio.Queue()
        self.mqtt: MqttIn | None = None
        self._tasks: list[asyncio.Task[None]] = []

    # ---------------------------------------------------------------- lifecycle
    async def start(self) -> None:
        self.mqtt = MqttIn(self.cfg["mqtt"], asyncio.get_running_loop(), self.queue)
        self.mqtt.start()
        self._tasks = [asyncio.create_task(self._process_loop()), asyncio.create_task(self._overstay_loop())]

    async def stop(self) -> None:
        for task in self._tasks:
            task.cancel()
        for task in self._tasks:
            with contextlib.suppress(asyncio.CancelledError):
                await task
        if self.mqtt:
            self.mqtt.stop()
        self.history.close()

    # --------------------------------------------------------------- pipeline
    async def _process_loop(self) -> None:
        while True:
            item = await self.queue.get()
            try:
                await self.handle_raw(*item)
                # Commit in small batches: drain whatever else is already queued first.
                while not self.queue.empty():
                    await self.handle_raw(*self.queue.get_nowait())
                self.history.commit()
            except Exception:  # noqa: BLE001 - one bad message must never stop the bridge
                log.exception("Failed to process %s", item[:2])

    async def handle_raw(self, device_type: str, device_id: str, raw: Msg) -> None:
        msg = normalize(device_type, device_id, raw, self.rules_cfg)
        prev = self.devices.get(device_id)
        if prev and prev["status"] == msg["status"] and prev["value"] == msg["value"] and prev["zone"] == msg["zone"]:
            # Heartbeat with no change: refresh timestamp only, no broadcast/log.
            prev["timestamp"] = msg["timestamp"]
            return
        self.devices[device_id] = msg
        await self.emit({**msg, "event": "update"})
        for alarm in self.alarms.on_update(msg):
            await self.emit(alarm)

    async def emit(self, msg: Msg) -> None:
        self.history.log(msg)
        if msg["event"] != "update":
            log.warning("%s %s: %s", msg["event"].upper(), msg["reason"], msg.get("message"))
        await self.hub.broadcast(msg)

    async def _overstay_loop(self) -> None:
        interval = float(self.cfg["bridge"].get("overstay_check_seconds", 5))
        while True:
            await asyncio.sleep(interval)
            bays = [m for m in self.devices.values() if m["type"] == "parking_bay"]
            for alarm in self.alarms.check_overstay_all(bays):
                await self.emit(alarm)
            self.history.commit()

    # ------------------------------------------------------------------ views
    def snapshot(self) -> Msg:
        return {
            "event": "snapshot",
            "devices": copy.deepcopy(sorted(self.devices.values(), key=lambda m: m["deviceId"])),
            "alarms": copy.deepcopy(self.alarms.active_alarms()),
            "timestamp": now_iso(),
        }

    def summary(self) -> Msg:
        floors: dict[str, dict[str, int]] = {}
        for m in self.devices.values():
            if m["type"] != "parking_bay":
                continue
            f = floors.setdefault(m["floor"], {"total": 0, "free": 0, "occupied": 0})
            f["total"] += 1
            f["occupied" if m["status"] == "occupied" else "free"] += 1
        totals = {k: sum(f[k] for f in floors.values()) for k in ("total", "free", "occupied")}
        return {"floors": floors, "totals": totals, "activeAlarms": len(self.alarms.active), "timestamp": now_iso()}


def _iso_param(value: str | None, name: str) -> str | None:
    if not value:
        return None
    try:
        return to_iso(parse_iso(value))
    except ValueError as exc:
        raise HTTPException(400, f"'{name}' must be an ISO-8601 date/time") from exc


def create_app(cfg: Config) -> FastAPI:
    bridge = Bridge(cfg)

    @asynccontextmanager
    async def lifespan(app: FastAPI) -> AsyncIterator[None]:
        await bridge.start()
        yield
        await bridge.stop()

    app = FastAPI(title="ParkLink Bridge", lifespan=lifespan)
    app.state.bridge = bridge
    app.add_middleware(CORSMiddleware, allow_origins=["*"], allow_methods=["*"], allow_headers=["*"])

    @app.get("/", include_in_schema=False)
    async def test_client() -> FileResponse:
        return FileResponse(TEST_CLIENT)

    @app.get("/health")
    async def health() -> Msg:
        return {
            "ok": True,
            "mqttConnected": bool(bridge.mqtt and bridge.mqtt.connected),
            "devices": len(bridge.devices),
            "wsClients": len(bridge.hub.clients),
            "timestamp": now_iso(),
        }

    @app.get("/devices")
    async def devices(type: str | None = None, floor: str | None = None) -> list[Msg]:  # noqa: A002
        items = sorted(bridge.devices.values(), key=lambda m: m["deviceId"])
        return [m for m in items if (not type or m["type"] == type) and (not floor or m["floor"] == floor)]

    @app.get("/devices/{device_id}")
    async def device(device_id: str) -> Msg:
        msg = bridge.devices.get(device_id)
        if msg is None:
            raise HTTPException(404, f"Unknown device '{device_id}'")
        return msg

    @app.get("/history")
    async def history(
        deviceId: str | None = None,  # noqa: N803 - matches the documented API
        from_: str | None = Query(None, alias="from"),
        to: str | None = None,
        event: str | None = None,
        limit: int = 1000,
    ) -> list[Msg]:
        return bridge.history.query(deviceId, _iso_param(from_, "from"), _iso_param(to, "to"), event, limit)

    @app.get("/alarms")
    async def alarms() -> list[Msg]:
        return bridge.alarms.active_alarms()

    @app.get("/summary")
    async def summary() -> Msg:
        return bridge.summary()

    @app.get("/find")
    async def find(plate: str) -> Msg:
        wanted = plate.strip().upper()
        for m in bridge.devices.values():
            if m["type"] == "parking_bay" and (m["value"].get("plate") or "").upper() == wanted:
                return m
        raise HTTPException(404, f"Plate '{plate}' is not parked")

    @app.websocket("/ws")
    async def ws_endpoint(ws: WebSocket) -> None:
        await ws.accept()
        # Snapshot first, THEN join the broadcast set, so no update arrives before the snapshot.
        if not await bridge.hub.send(ws, bridge.snapshot()):
            return
        bridge.hub.clients.add(ws)
        log.info("WebSocket client connected (%d total)", len(bridge.hub.clients))
        try:
            while True:
                text = await ws.receive_text()
                if text.strip().lower() == "snapshot":
                    await bridge.hub.send(ws, bridge.snapshot())
        except WebSocketDisconnect:
            pass
        finally:
            bridge.hub.clients.discard(ws)
            log.info("WebSocket client disconnected (%d total)", len(bridge.hub.clients))

    return app
