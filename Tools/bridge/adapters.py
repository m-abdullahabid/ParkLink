"""Adapters: raw device payload -> normalized ParkLink message.

This is the ONLY place that knows about vendor formats. To support new hardware,
add a function here (or a new module) and register it in ADAPTERS. Unreal never changes.

Normalized message:
{
  "deviceId": "B1-BAY-045", "type": "parking_bay", "zone": "B1-ZoneC", "floor": "B1",
  "status": "occupied", "value": {...}, "timestamp": "2026-11-28T10:12:03Z"
}
"""
from __future__ import annotations

from typing import Any, Callable

from common.timeutil import from_epoch, now_iso, to_iso

Raw = dict[str, Any]
Adapter = Callable[[str, Raw, dict[str, Any]], tuple[str, dict[str, Any]]]  # -> (status, value)


def _iso(epoch: Any) -> str | None:
    return to_iso(from_epoch(float(epoch))) if isinstance(epoch, (int, float)) else None


def _online(raw: Raw) -> str:
    return "online" if raw.get("online", True) else "offline"


def parking_bay(device_id: str, raw: Raw, rules: dict[str, Any]) -> tuple[str, dict[str, Any]]:
    occupied = bool(raw.get("occupied"))
    value = {"plate": raw.get("plate"), "since": _iso(raw.get("since"))} if occupied else {"plate": None, "since": None}
    return ("occupied" if occupied else "free"), value


def co_sensor(device_id: str, raw: Raw, rules: dict[str, Any]) -> tuple[str, dict[str, Any]]:
    ppm = float(raw.get("ppm", 0.0))
    if ppm >= float(rules.get("co_alarm_ppm", 70)):
        status = "alarm"
    elif ppm >= float(rules.get("co_warning_ppm", 35)):
        status = "warning"
    else:
        status = "ok"
    return status, {"ppm": round(ppm, 1), "unit": "ppm"}


def panic_button(device_id: str, raw: Raw, rules: dict[str, Any]) -> tuple[str, dict[str, Any]]:
    pressed = bool(raw.get("pressed"))
    return ("alarm" if pressed else "ok"), {"pressed": pressed}


def cctv(device_id: str, raw: Raw, rules: dict[str, Any]) -> tuple[str, dict[str, Any]]:
    stream = raw.get("stream") or {}
    return _online(raw), {"rtspUrl": stream.get("rtsp"), "hlsUrl": stream.get("hls"), "webrtcUrl": stream.get("webrtc")}


def barrier_gate(device_id: str, raw: Raw, rules: dict[str, Any]) -> tuple[str, dict[str, Any]]:
    return _online(raw), {"state": "open" if raw.get("open") else "closed", "lastPlate": raw.get("lastPlate")}


def lpr_camera(device_id: str, raw: Raw, rules: dict[str, Any]) -> tuple[str, dict[str, Any]]:
    read = raw.get("lastRead") or {}
    return _online(raw), {
        "plate": read.get("plate"),
        "direction": read.get("direction"),
        "confidence": read.get("confidence"),
        "readAt": _iso(read.get("ts")),
        "gateId": raw.get("gate"),
    }


def generic(device_id: str, raw: Raw, rules: dict[str, Any]) -> tuple[str, dict[str, Any]]:
    """Fallback for unknown device types: pass the payload through."""
    value = {k: v for k, v in raw.items() if k not in ("status", "zone", "ts")}
    return str(raw.get("status", "online")), value


ADAPTERS: dict[str, Adapter] = {
    "parking_bay": parking_bay,
    "co_sensor": co_sensor,
    "panic_button": panic_button,
    "cctv": cctv,
    "barrier_gate": barrier_gate,
    "lpr_camera": lpr_camera,
}


def normalize(device_type: str, device_id: str, raw: Raw, rules: dict[str, Any]) -> dict[str, Any]:
    adapter = ADAPTERS.get(device_type, generic)
    status, value = adapter(device_id, raw, rules)
    floor = device_id.split("-", 1)[0]
    return {
        "deviceId": device_id,
        "type": device_type,
        "zone": raw.get("zone") or floor,
        "floor": floor,
        "status": status,
        "value": value,
        "timestamp": _iso(raw.get("ts")) or now_iso(),
    }
