"""ParkLink device simulator.

Run from the Tools folder:   python -m simulator   [--config config.yaml]

Live demo keys:
  c  car arrives          l  a random car leaves     v  force an overstay
  o  CO spike             p  panic button            r  reset alarms
  s  status               h  help                    q  quit
"""
from __future__ import annotations

import asyncio
import logging
import random
import time

from common.config import config_from_cli
from simulator.keyboard import start_key_listener
from simulator.publisher import RawPublisher
from simulator.world import World

log = logging.getLogger("simulator")

HELP = (
    "Keys: [c] car arrives  [l] car leaves  [v] force overstay  [o] CO spike  "
    "[p] panic  [r] reset alarms  [s] status  [h] help  [q] quit"
)


class Simulator:
    def __init__(self, world: World) -> None:
        self.world = world
        self.rng = random.Random()
        self.keys: asyncio.Queue[str] = asyncio.Queue()
        self.running = True
        self._tasks: set[asyncio.Task[None]] = set()

    def spawn(self, coro) -> None:  # keep a reference so tasks are not garbage-collected
        task = asyncio.create_task(coro)
        self._tasks.add(task)
        task.add_done_callback(self._tasks.discard)

    async def run(self) -> None:
        loop = asyncio.get_running_loop()
        start_key_listener(lambda ch: loop.call_soon_threadsafe(self.keys.put_nowait, ch))
        print(HELP)
        await asyncio.gather(
            self.traffic_loop(), self.sensor_loop(), self.heartbeat_loop(), self.key_loop(), self.status_loop()
        )

    async def traffic_loop(self) -> None:
        w = self.world
        base_rate = float(w.sim.get("arrivals_per_minute", 6)) / 60.0  # per second
        target = float(w.sim.get("target_occupancy", 0.5))
        while self.running:
            # Steer towards the target occupancy so the car park never drains or fills up.
            steer = min(2.0, max(0.25, target / max(0.05, w.occupancy())))
            if self.rng.random() < base_rate * steer:
                self.spawn(w.car_arrives())
            now = time.time()
            for bay in list(w.bays.values()):
                if bay.occupied and bay.leave_at is not None and bay.leave_at <= now:
                    self.spawn(w.car_leaves(bay))
            await asyncio.sleep(1.0)

    async def sensor_loop(self) -> None:
        interval = float(self.world.sim.get("co_publish_seconds", 5))
        while self.running:
            await asyncio.sleep(interval)
            self.world.co_tick()
            self.world.panic_tick()

    async def heartbeat_loop(self) -> None:
        interval = float(self.world.sim.get("heartbeat_seconds", 30))
        while self.running:
            await asyncio.sleep(interval)
            self.world.publish_heartbeat()

    async def status_loop(self) -> None:
        while self.running:
            await asyncio.sleep(30)
            log.info("STATUS  %s", self.world.status_line())

    async def key_loop(self) -> None:
        w = self.world
        while self.running:
            key = await self.keys.get()
            if key == "c":
                self.spawn(w.car_arrives())
            elif key == "l":
                parked = [b for b in w.bays.values() if b.occupied]
                if parked:
                    self.spawn(w.car_leaves(self.rng.choice(parked)))
            elif key == "v":
                bay = w.force_overstay()
                if bay:
                    log.warning("OVERSTAY forced: %s in %s", bay.plate, bay.device_id)
            elif key == "o":
                if w.co:
                    w.start_co_spike(self.rng.choice(list(w.co.values())))
            elif key == "p":
                if w.panic:
                    w.press_panic(self.rng.choice(list(w.panic.values())))
            elif key == "r":
                w.reset_alarms()
            elif key == "s":
                log.info("STATUS  %s", w.status_line())
            elif key == "h":
                print(HELP)
            elif key == "q":
                log.info("Quitting...")
                self.running = False
                for task in asyncio.all_tasks():
                    if task is not asyncio.current_task():
                        task.cancel()
                return


def main() -> None:
    cfg, _ = config_from_cli("ParkLink device simulator")
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(message)s", datefmt="%H:%M:%S")
    mq = cfg["mqtt"]
    publisher = RawPublisher(mq["host"], int(mq["port"]), mq["topic_prefix"], mq.get("client_id_prefix", "parklink"))
    publisher.start()

    world = World(cfg, publisher)
    world.seed_initial_cars()
    world.publish_all()
    log.info("Simulating %d bays, %d CO sensors, %d cameras. Clock speed x%.0f",
             len(world.bays), len(world.co), len(world.cameras), world.speed)
    log.info("STATUS  %s", world.status_line())

    try:
        asyncio.run(Simulator(world).run())
    except (KeyboardInterrupt, asyncio.CancelledError):
        pass
    finally:
        time.sleep(0.3)  # let queued MQTT messages flush
        publisher.stop()


if __name__ == "__main__":
    main()
