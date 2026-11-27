"""Non-blocking single-key input for live demo control (Windows: msvcrt, else: line input)."""
from __future__ import annotations

import sys
import threading
from typing import Callable


def start_key_listener(on_key: Callable[[str], None]) -> threading.Thread:
    def run_windows() -> None:
        import msvcrt

        while True:
            ch = msvcrt.getwch()
            if ch in ("\x00", "\xe0"):  # arrow/function key prefix: swallow next char
                msvcrt.getwch()
                continue
            on_key(ch.lower())
            if ch.lower() == "q":
                return

    def run_lines() -> None:
        for line in sys.stdin:
            for ch in line.strip().lower():
                on_key(ch)
                if ch == "q":
                    return
        # stdin closed (e.g. started in the background): keep simulating, stop with Ctrl+C.

    target = run_windows if sys.platform == "win32" and sys.stdin.isatty() else run_lines
    thread = threading.Thread(target=target, name="keys", daemon=True)
    thread.start()
    return thread
