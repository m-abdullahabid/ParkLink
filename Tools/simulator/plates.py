"""Fake Pakistani-style number plates, e.g. LEA-1234, ISB-507."""
from __future__ import annotations

import random


class PlateFactory:
    def __init__(self, cities: list[str], rng: random.Random) -> None:
        self._cities = cities or ["LEA"]
        self._rng = rng
        self._in_use: set[str] = set()

    def new_plate(self) -> str:
        while True:
            city = self._rng.choice(self._cities)
            digits = self._rng.choice([3, 4, 4, 4])  # mostly 4 digits
            number = self._rng.randint(10 ** (digits - 1), 10**digits - 1)
            plate = f"{city}-{number}"
            if plate not in self._in_use:
                self._in_use.add(plate)
                return plate

    def release(self, plate: str | None) -> None:
        if plate:
            self._in_use.discard(plate)
