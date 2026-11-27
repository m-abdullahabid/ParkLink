"""SQLite history of every device change and alarm."""
from __future__ import annotations

import json
import sqlite3
from pathlib import Path
from typing import Any

SCHEMA = """
CREATE TABLE IF NOT EXISTS events (
    id         INTEGER PRIMARY KEY AUTOINCREMENT,
    ts         TEXT NOT NULL,          -- ISO-8601 UTC, sortable as text
    device_id  TEXT NOT NULL,
    type       TEXT NOT NULL,
    zone       TEXT,
    status     TEXT,
    event      TEXT NOT NULL,          -- update | alarm | alarm_cleared
    reason     TEXT,
    payload    TEXT NOT NULL           -- full JSON message
);
CREATE INDEX IF NOT EXISTS idx_events_device_ts ON events(device_id, ts);
CREATE INDEX IF NOT EXISTS idx_events_ts ON events(ts);
"""


class History:
    def __init__(self, db_path: Path) -> None:
        db_path.parent.mkdir(parents=True, exist_ok=True)
        self._db = sqlite3.connect(db_path, check_same_thread=False)
        self._db.execute("PRAGMA journal_mode=WAL")
        self._db.executescript(SCHEMA)
        self._pending = 0

    def log(self, msg: dict[str, Any]) -> None:
        self._db.execute(
            "INSERT INTO events (ts, device_id, type, zone, status, event, reason, payload) VALUES (?,?,?,?,?,?,?,?)",
            (
                msg.get("timestamp"),
                msg.get("deviceId"),
                msg.get("type"),
                msg.get("zone"),
                msg.get("status"),
                msg.get("event", "update"),
                msg.get("reason"),
                json.dumps(msg),
            ),
        )
        self._pending += 1

    def commit(self) -> None:
        if self._pending:
            self._db.commit()
            self._pending = 0

    def query(
        self,
        device_id: str | None = None,
        ts_from: str | None = None,
        ts_to: str | None = None,
        event: str | None = None,
        limit: int = 1000,
    ) -> list[dict[str, Any]]:
        self.commit()
        sql = "SELECT payload FROM events WHERE 1=1"
        params: list[Any] = []
        if device_id:
            sql += " AND device_id = ?"
            params.append(device_id)
        if ts_from:
            sql += " AND ts >= ?"
            params.append(ts_from)
        if ts_to:
            sql += " AND ts <= ?"
            params.append(ts_to)
        if event:
            sql += " AND event = ?"
            params.append(event)
        sql += " ORDER BY id ASC LIMIT ?"
        params.append(max(1, min(limit, 50000)))
        return [json.loads(row[0]) for row in self._db.execute(sql, params)]

    def close(self) -> None:
        self.commit()
        self._db.close()
