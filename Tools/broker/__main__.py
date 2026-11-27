"""Fallback MQTT broker in pure Python (amqtt), for machines without Mosquitto.

Run from the Tools folder:   python -m broker   [--config config.yaml]
Mosquitto is preferred for the real demo; this is a zero-install backup.
"""
from __future__ import annotations

import asyncio
import logging

from amqtt.broker import Broker

from common.config import config_from_cli

log = logging.getLogger("broker")


async def run(port: int) -> None:
    broker = Broker({
        "listeners": {"default": {"type": "tcp", "bind": f"0.0.0.0:{port}"}},
        "plugins": {"amqtt.plugins.authentication.AnonymousAuthPlugin": {"allow_anonymous": True}},
    })
    await broker.start()
    log.info("Dev MQTT broker listening on port %d (Ctrl+C to stop)", port)
    try:
        await asyncio.Event().wait()
    finally:
        await broker.shutdown()


def main() -> None:
    cfg, _ = config_from_cli("ParkLink fallback MQTT broker (amqtt)")
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(name)s %(message)s", datefmt="%H:%M:%S")
    for noisy in ("amqtt", "transitions"):
        logging.getLogger(noisy).setLevel(logging.WARNING)
    try:
        asyncio.run(run(int(cfg["mqtt"]["port"])))
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
