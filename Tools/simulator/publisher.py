"""Thin MQTT publisher. Publishes raw (vendor-style) payloads; the bridge normalizes them."""
from __future__ import annotations

import json
import logging
import uuid
from typing import Any

import paho.mqtt.client as mqtt

log = logging.getLogger("simulator.mqtt")


class RawPublisher:
    def __init__(self, host: str, port: int, topic_prefix: str, client_id_prefix: str) -> None:
        self._prefix = topic_prefix.rstrip("/")
        self._client = mqtt.Client(
            mqtt.CallbackAPIVersion.VERSION2,
            client_id=f"{client_id_prefix}-sim-{uuid.uuid4().hex[:6]}",
        )
        self._client.on_connect = self._on_connect
        self._client.on_disconnect = self._on_disconnect
        self._client.reconnect_delay_set(min_delay=1, max_delay=5)
        self._host, self._port = host, port
        self.connected = False

    def start(self) -> None:
        self._client.connect_async(self._host, self._port, keepalive=30)
        self._client.loop_start()

    def stop(self) -> None:
        self._client.loop_stop()
        self._client.disconnect()

    def publish(self, device_type: str, device_id: str, payload: dict[str, Any], retain: bool = True) -> None:
        topic = f"{self._prefix}/{device_type}/{device_id}"
        # Messages published while offline are queued by paho and sent on reconnect.
        self._client.publish(topic, json.dumps(payload), qos=1, retain=retain)

    def _on_connect(self, client: mqtt.Client, userdata: Any, flags: Any, reason_code: Any, properties: Any) -> None:
        if reason_code == 0:
            self.connected = True
            log.info("Connected to MQTT broker %s:%s", self._host, self._port)
        else:
            log.error("MQTT connect failed: %s", reason_code)

    def _on_disconnect(self, client: mqtt.Client, userdata: Any, flags: Any, reason_code: Any, properties: Any) -> None:
        self.connected = False
        log.warning("Disconnected from MQTT broker (%s), retrying...", reason_code)
