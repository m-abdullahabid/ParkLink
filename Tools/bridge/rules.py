"""Alarm rules. Produces alarm / alarm_cleared events from device state changes.

Alarm event = normalized device message + {"event": "alarm", "reason": ..., "message": ...}
Cleared     = normalized device message + {"event": "alarm_cleared", "reason": ...}
"""
from __future__ import annotations

import copy
from datetime import datetime
from typing import Any

from common.timeutil import now_iso, parse_iso, utc_now

Msg = dict[str, Any]


class AlarmRules:
    def __init__(self, rules: dict[str, Any], clock_speed: float) -> None:
        self.overstay_minutes = float(rules.get("overstay_minutes", 180))
        self.clock_speed = clock_speed or 1.0
        # Active alarms keyed by (deviceId, reason)
        self.active: dict[tuple[str, str], Msg] = {}

    # ----------------------------------------------------------------- helpers
    def _event(self, msg: Msg, event: str, reason: str, message: str) -> Msg:
        out = copy.deepcopy(msg)
        out.update(event=event, reason=reason, message=message, timestamp=now_iso())
        return out

    def _raise(self, msg: Msg, reason: str, message: str) -> list[Msg]:
        key = (msg["deviceId"], reason)
        if key in self.active:
            return []
        alarm = self._event(msg, "alarm", reason, message)
        self.active[key] = alarm
        return [alarm]

    def _clear(self, msg: Msg, reason: str) -> list[Msg]:
        if self.active.pop((msg["deviceId"], reason), None) is None:
            return []
        return [self._event(msg, "alarm_cleared", reason, f"{reason} cleared on {msg['deviceId']}")]

    def sim_minutes_since(self, iso: str, now: datetime | None = None) -> float:
        elapsed = ((now or utc_now()) - parse_iso(iso)).total_seconds()
        return elapsed * self.clock_speed / 60.0

    # ------------------------------------------------------------------- rules
    def on_update(self, msg: Msg) -> list[Msg]:
        """Called for every changed device message."""
        t, status = msg["type"], msg["status"]
        if t == "co_sensor":
            if status == "alarm":
                return self._raise(msg, "co_high", f"CO {msg['value'].get('ppm')} ppm at {msg['deviceId']} ({msg['zone']})")
            return self._clear(msg, "co_high")
        if t == "panic_button":
            if status == "alarm":
                return self._raise(msg, "panic", f"Panic button pressed at {msg['deviceId']} ({msg['zone']})")
            return self._clear(msg, "panic")
        if t == "parking_bay":
            key = (msg["deviceId"], "overstay")
            prev = self.active.get(key)
            # Clear when the car leaves, or when a different car / new parking session is in the bay.
            if prev and (status != "occupied" or prev["value"].get("since") != msg["value"].get("since")):
                cleared = self._clear(msg, "overstay")
                return cleared + self.check_overstay_one(msg)
            return self.check_overstay_one(msg)
        return []

    def check_overstay_one(self, msg: Msg, now: datetime | None = None) -> list[Msg]:
        since = msg["value"].get("since")
        if msg["status"] != "occupied" or not since:
            return []
        minutes = self.sim_minutes_since(since, now)
        if minutes <= self.overstay_minutes:
            return []
        hours = minutes / 60.0
        plate = msg["value"].get("plate")
        return self._raise(msg, "overstay", f"{plate} parked {hours:.1f} h at {msg['deviceId']} (limit {self.overstay_minutes / 60:.0f} h)")

    def check_overstay_all(self, bays: list[Msg]) -> list[Msg]:
        now = utc_now()
        events: list[Msg] = []
        for msg in bays:
            events += self.check_overstay_one(msg, now)
        return events

    def active_alarms(self) -> list[Msg]:
        return list(self.active.values())
