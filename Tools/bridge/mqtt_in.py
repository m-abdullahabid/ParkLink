"""MQTT subscriber that hands raw messages to the asyncio loop."""
from __future__ import annotations

import asyncio
import json
import logging
import uuid
from typing import Any

import paho.mqtt.client as mqtt

log = logging.getLogger("bridge.mqtt")

# (device_type, device_id, raw_payload)
RawItem = tuple[str, str, dict[str, Any]]


class MqttIn:
    def __init__(self, cfg: dict[str, Any], loop: asyncio.AbstractEventLoop, queue: asyncio.Queue[RawItem]) -> None:
        self._host = cfg["host"]
        self._port = int(cfg["port"])
        self._prefix = cfg["topic_prefix"].rstrip("/")
        self._loop, self._queue = loop, queue
        self.connected = False
        self._client = mqtt.Client(
            mqtt.CallbackAPIVersion.VERSION2,
            client_id=f"{cfg.get('client_id_prefix', 'parklink')}-bridge-{uuid.uuid4().hex[:6]}",
        )
        self._client.on_connect = self._on_connect
        self._client.on_disconnect = self._on_disconnect
        self._client.on_message = self._on_message
        self._client.reconnect_delay_set(min_delay=1, max_delay=5)

    def start(self) -> None:
        self._client.connect_async(self._host, self._port, keepalive=30)
        self._client.loop_start()

    def stop(self) -> None:
        self._client.loop_stop()
        self._client.disconnect()

    def _on_connect(self, client: mqtt.Client, userdata: Any, flags: Any, reason_code: Any, properties: Any) -> None:
        if reason_code == 0:
            self.connected = True
            client.subscribe(f"{self._prefix}/#", qos=1)  # (re)subscribe on every connect
            log.info("MQTT connected to %s:%s, subscribed to %s/#", self._host, self._port, self._prefix)
        else:
            log.error("MQTT connect failed: %s", reason_code)

    def _on_disconnect(self, client: mqtt.Client, userdata: Any, flags: Any, reason_code: Any, properties: Any) -> None:
        self.connected = False
        log.warning("MQTT disconnected (%s), retrying...", reason_code)

    def _on_message(self, client: mqtt.Client, userdata: Any, msg: mqtt.MQTTMessage) -> None:
        # Topic: <prefix>/<type>/<deviceId>
        rest = msg.topic[len(self._prefix) + 1:] if msg.topic.startswith(self._prefix + "/") else ""
        parts = rest.split("/")
        if len(parts) != 2 or not all(parts):
            log.debug("Ignoring topic %s", msg.topic)
            return
        try:
            payload = json.loads(msg.payload.decode("utf-8")) if msg.payload else None
        except (UnicodeDecodeError, json.JSONDecodeError):
            log.warning("Bad JSON on %s", msg.topic)
            return
        if not isinstance(payload, dict):
            return
        self._loop.call_soon_threadsafe(self._queue.put_nowait, (parts[0], parts[1], payload))
