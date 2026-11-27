"""Run the bridge from the Tools folder:   python -m bridge   [--config config.yaml]"""
from __future__ import annotations

import logging

import uvicorn

from bridge.app import create_app
from common.config import config_from_cli


def main() -> None:
    cfg, _ = config_from_cli("ParkLink bridge (MQTT -> WebSocket/REST)")
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(name)s %(message)s", datefmt="%H:%M:%S")
    host = cfg["bridge"].get("host", "0.0.0.0")
    port = int(cfg["bridge"].get("port", 8765))
    logging.getLogger("bridge").info("Bridge on http://localhost:%d  (WebSocket ws://localhost:%d/ws)", port, port)
    uvicorn.run(create_app(cfg), host=host, port=port, log_level="warning")


if __name__ == "__main__":
    main()
