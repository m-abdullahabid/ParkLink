"""The simulated car park: devices, cars, and the raw MQTT payloads they publish.

Raw payloads deliberately look like 'vendor' formats (epoch times, booleans, ppm numbers).
The bridge converts them to the normalized ParkLink JSON - just like it will for real hardware.
"""
from __future__ import annotations

import asyncio
import logging
import random
import time
from dataclasses import dataclass, field
from typing import Any

from common.config import Config
from simulator.plates import PlateFactory
from simulator.publisher import RawPublisher

log = logging.getLogger("simulator")


@dataclass
class Bay:
    device_id: str
    floor: str
    zone: str
    plate: str | None = None
    since: float | None = None      # epoch seconds (real time)
    leave_at: float | None = None   # epoch seconds (real time)
    reserved: bool = False          # a car is driving to it

    @property
    def occupied(self) -> bool:
        return self.plate is not None


@dataclass
class CoSensor:
    device_id: str
    floor: str
    zone: str
    baseline: float
    ppm: float
    spike_until: float = 0.0        # hold spike until this epoch time


@dataclass
class SimpleDevice:
    device_id: str
    floor: str
    zone: str
    extra: dict[str, Any] = field(default_factory=dict)


class World:
    def __init__(self, cfg: Config, publisher: RawPublisher) -> None:
        self.cfg = cfg
        self.sim: dict[str, Any] = cfg["simulator"]
        self.speed: float = float(cfg.get("clock", {}).get("speed", 1.0)) or 1.0
        self.rules: dict[str, Any] = cfg.get("rules", {})
        self.pub = publisher
        self.rng = random.Random(self.sim.get("seed"))
        self.plates = PlateFactory(self.sim.get("plate_cities", []), self.rng)

        self.bays: dict[str, Bay] = {}
        self.co: dict[str, CoSensor] = {}
        self.cameras: dict[str, SimpleDevice] = {}
        self.panic: dict[str, SimpleDevice] = {}
        self.panic_until: dict[str, float] = {}
        self.cars_in_transit = 0
        self._gate_locks: dict[str, asyncio.Lock] = {}  # cars queue at a barrier one at a time
        self._build()

    # ------------------------------------------------------------------ setup
    def _build(self) -> None:
        lo, hi = self.sim.get("co_baseline_ppm", [6, 14])
        for floor in self.sim["floors"]:
            fid: str = floor["id"]
            zones: list[str] = floor.get("zones") or ["ZoneA"]
            bay_count = int(floor.get("bays", 0))
            per_zone = max(1, -(-bay_count // len(zones)))  # ceil
            for i in range(1, bay_count + 1):
                zone = zones[min((i - 1) // per_zone, len(zones) - 1)]
                did = f"{fid}-BAY-{i:03d}"
                self.bays[did] = Bay(did, fid, f"{fid}-{zone}")
            for i in range(1, int(floor.get("co_sensors", 0)) + 1):
                did = f"{fid}-CO-{i:03d}"
                base = self.rng.uniform(lo, hi)
                self.co[did] = CoSensor(did, fid, f"{fid}-{zones[(i - 1) % len(zones)]}", base, base)
            for i in range(1, int(floor.get("cameras", 0)) + 1):
                did = f"{fid}-CAM-{i:03d}"
                self.cameras[did] = SimpleDevice(did, fid, f"{fid}-{zones[(i - 1) % len(zones)]}")
            for i in range(1, int(floor.get("panic_buttons", 0)) + 1):
                did = f"{fid}-PANIC-{i:03d}"
                self.panic[did] = SimpleDevice(did, fid, f"{fid}-{zones[(i - 1) % len(zones)]}", {"pressed": False})

        gf = self.sim.get("gate_floor", "GF")
        self.gate_in = SimpleDevice(f"{gf}-GATE-IN", gf, f"{gf}-Entrance", {"open": False, "lastPlate": None})
        self.gate_out = SimpleDevice(f"{gf}-GATE-OUT", gf, f"{gf}-Exit", {"open": False, "lastPlate": None})
        self.lpr_in = SimpleDevice(f"{gf}-LPR-IN", gf, f"{gf}-Entrance", {"lastRead": None, "gate": self.gate_in.device_id})
        self.lpr_out = SimpleDevice(f"{gf}-LPR-OUT", gf, f"{gf}-Exit", {"lastRead": None, "gate": self.gate_out.device_id})

    def sim_minutes_to_real_seconds(self, minutes: float) -> float:
        return minutes * 60.0 / self.speed

    def _random_dwell_minutes(self) -> float:
        if self.rng.random() < float(self.sim.get("overstay_chance", 0.0)):
            return self.rng.uniform(200, 300)
        lo, hi = self.sim.get("dwell_minutes", [20, 150])
        return self.rng.uniform(lo, hi)

    def seed_initial_cars(self) -> None:
        """Fill the car park to the target occupancy with cars that arrived 'earlier'."""
        now = time.time()
        target = float(self.sim.get("target_occupancy", 0.5))
        bays = list(self.bays.values())
        self.rng.shuffle(bays)
        count = int(len(bays) * target)
        overstay_min = float(self.rules.get("overstay_minutes", 180))
        for idx, bay in enumerate(bays[:count]):
            dwell = self._random_dwell_minutes()
            # Start clean: no seeded car is already past the overstay limit.
            elapsed = min(self.rng.uniform(0, dwell * 0.9), overstay_min * 0.8)
            if idx < 2:
                # Two cars close to the overstay limit: they trip the overstay rule
                # roughly 1-3 real minutes into the demo.
                dwell = overstay_min + 60
                real_seconds_left = self.rng.uniform(60, 180)
                elapsed = overstay_min - real_seconds_left * self.speed / 60
            bay.plate = self.plates.new_plate()
            bay.since = now - self.sim_minutes_to_real_seconds(elapsed)
            bay.leave_at = bay.since + self.sim_minutes_to_real_seconds(dwell)
        log.info("Seeded %d/%d bays as occupied", count, len(bays))

    # ------------------------------------------------------------- publishing
    def publish_bay(self, bay: Bay) -> None:
        self.pub.publish("parking_bay", bay.device_id, {
            "occupied": bay.occupied,
            "plate": bay.plate,
            "since": bay.since,
            "zone": bay.zone,
            "ts": time.time(),
        })

    def publish_co(self, s: CoSensor) -> None:
        self.pub.publish("co_sensor", s.device_id, {"ppm": round(s.ppm, 1), "zone": s.zone, "ts": time.time()})

    def publish_camera(self, cam: SimpleDevice) -> None:
        cctv = self.sim.get("cctv", {})
        path = (cctv.get("paths") or {}).get(cam.device_id, cctv.get("default_path", "parking"))
        self.pub.publish("cctv", cam.device_id, {
            "online": True,
            "zone": cam.zone,
            "stream": {
                "rtsp": f"{cctv.get('rtsp_base', 'rtsp://localhost:8554')}/{path}",
                "hls": f"{cctv.get('hls_base', 'http://localhost:8888')}/{path}/index.m3u8",
                "webrtc": f"{cctv.get('webrtc_base', 'http://localhost:8889')}/{path}",
            },
            "ts": time.time(),
        })

    def publish_panic(self, dev: SimpleDevice) -> None:
        self.pub.publish("panic_button", dev.device_id, {"pressed": dev.extra["pressed"], "zone": dev.zone, "ts": time.time()})

    def publish_gate(self, gate: SimpleDevice) -> None:
        self.pub.publish("barrier_gate", gate.device_id, {
            "online": True, "open": gate.extra["open"], "lastPlate": gate.extra["lastPlate"],
            "zone": gate.zone, "ts": time.time(),
        })

    def publish_lpr(self, cam: SimpleDevice) -> None:
        self.pub.publish("lpr_camera", cam.device_id, {
            "online": True, "lastRead": cam.extra["lastRead"], "gate": cam.extra["gate"],
            "zone": cam.zone, "ts": time.time(),
        })

    def publish_all(self) -> None:
        for bay in self.bays.values():
            self.publish_bay(bay)
        for s in self.co.values():
            self.publish_co(s)
        self.publish_heartbeat()

    def publish_heartbeat(self) -> None:
        for cam in self.cameras.values():
            self.publish_camera(cam)
        for dev in self.panic.values():
            self.publish_panic(dev)
        for gate in (self.gate_in, self.gate_out):
            self.publish_gate(gate)
        for lpr in (self.lpr_in, self.lpr_out):
            self.publish_lpr(lpr)

    # ------------------------------------------------------------------- cars
    def free_bays(self) -> list[Bay]:
        return [b for b in self.bays.values() if not b.occupied and not b.reserved]

    def occupancy(self) -> float:
        return sum(1 for b in self.bays.values() if b.occupied or b.reserved) / max(1, len(self.bays))

    async def _pass_gate(self, lpr: SimpleDevice, gate: SimpleDevice, plate: str, direction: str) -> None:
        async with self._gate_locks.setdefault(gate.device_id, asyncio.Lock()):
            await self._pass_gate_unlocked(lpr, gate, plate, direction)

    async def _pass_gate_unlocked(self, lpr: SimpleDevice, gate: SimpleDevice, plate: str, direction: str) -> None:
        lpr.extra["lastRead"] = {
            "plate": plate,
            "direction": direction,
            "confidence": round(self.rng.uniform(0.91, 0.995), 3),
            "ts": time.time(),
        }
        self.publish_lpr(lpr)
        await asyncio.sleep(0.4)
        gate.extra.update(open=True, lastPlate=plate)
        self.publish_gate(gate)
        await asyncio.sleep(float(self.sim.get("gate_open_seconds", 3)))
        gate.extra["open"] = False
        self.publish_gate(gate)

    async def car_arrives(self) -> None:
        free = self.free_bays()
        if not free:
            log.warning("Car park full - car turned away")
            return
        bay = self.rng.choice(free)
        bay.reserved = True
        plate = self.plates.new_plate()
        self.cars_in_transit += 1
        try:
            log.info("ARRIVE  %s -> heading to %s", plate, bay.device_id)
            await self._pass_gate(self.lpr_in, self.gate_in, plate, "in")
            lo, hi = self.sim.get("drive_to_bay_seconds", [3, 8])
            await asyncio.sleep(self.rng.uniform(lo, hi))
            now = time.time()
            bay.plate, bay.since = plate, now
            bay.leave_at = now + self.sim_minutes_to_real_seconds(self._random_dwell_minutes())
            self.publish_bay(bay)
            log.info("PARKED  %s in %s", plate, bay.device_id)
        finally:
            bay.reserved = False
            self.cars_in_transit -= 1

    async def car_leaves(self, bay: Bay) -> None:
        plate = bay.plate
        if plate is None:
            return
        bay.plate, bay.since, bay.leave_at = None, None, None
        self.publish_bay(bay)
        log.info("LEAVE   %s from %s", plate, bay.device_id)
        lo, hi = self.sim.get("drive_to_bay_seconds", [3, 8])
        await asyncio.sleep(self.rng.uniform(lo, hi))
        await self._pass_gate(self.lpr_out, self.gate_out, plate, "out")
        self.plates.release(plate)

    def force_overstay(self) -> Bay | None:
        """Backdate a random parked car so it is just past the overstay limit."""
        parked = [b for b in self.bays.values() if b.occupied]
        if not parked:
            return None
        bay = self.rng.choice(parked)
        minutes = float(self.rules.get("overstay_minutes", 180)) + 1
        bay.since = time.time() - self.sim_minutes_to_real_seconds(minutes)
        bay.leave_at = time.time() + self.sim_minutes_to_real_seconds(120)
        self.publish_bay(bay)
        return bay

    # -------------------------------------------------------------- sensors
    def co_tick(self) -> None:
        now = time.time()
        chance = float(self.sim.get("co_random_spike_chance", 0.0))
        for s in self.co.values():
            if chance and s.spike_until < now and self.rng.random() < chance:
                self.start_co_spike(s)
                continue
            if s.spike_until > now:
                s.ppm += self.rng.uniform(-3, 3)  # jitter while holding the spike
            elif s.ppm > s.baseline + 2:
                s.ppm = s.baseline + (s.ppm - s.baseline) * 0.75  # decay back
            else:
                s.ppm = max(0.0, s.ppm + self.rng.uniform(-0.8, 0.8))  # normal drift
                s.ppm += (s.baseline - s.ppm) * 0.1
            self.publish_co(s)

    def start_co_spike(self, s: CoSensor) -> None:
        lo, hi = self.sim.get("co_spike_ppm", [95, 140])
        s.ppm = self.rng.uniform(lo, hi)
        s.spike_until = time.time() + float(self.sim.get("co_spike_hold_seconds", 45))
        self.publish_co(s)
        log.warning("CO SPIKE %s -> %.0f ppm", s.device_id, s.ppm)

    def press_panic(self, dev: SimpleDevice) -> None:
        dev.extra["pressed"] = True
        self.panic_until[dev.device_id] = time.time() + float(self.sim.get("panic_hold_seconds", 60))
        self.publish_panic(dev)
        log.warning("PANIC   %s pressed", dev.device_id)

    def panic_tick(self) -> None:
        now = time.time()
        for did, until in list(self.panic_until.items()):
            if now >= until:
                self.release_panic(self.panic[did])

    def release_panic(self, dev: SimpleDevice) -> None:
        dev.extra["pressed"] = False
        self.panic_until.pop(dev.device_id, None)
        self.publish_panic(dev)

    def reset_alarms(self) -> None:
        for s in self.co.values():
            s.spike_until = 0.0
            s.ppm = s.baseline
            self.publish_co(s)
        for dev in self.panic.values():
            self.release_panic(dev)
        log.info("RESET   all CO sensors to baseline, panic buttons released")

    def status_line(self) -> str:
        parts = []
        for floor in self.sim["floors"]:
            fid = floor["id"]
            bays = [b for b in self.bays.values() if b.floor == fid]
            occ = sum(1 for b in bays if b.occupied)
            parts.append(f"{fid}: {len(bays) - occ} free / {len(bays)}")
        return " | ".join(parts) + f" | in transit: {self.cars_in_transit}"
