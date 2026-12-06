"""Alerts and edge-triggered alert tracking."""

from __future__ import annotations

from dataclasses import dataclass
from enum import Enum


class Level(Enum):
    INFO = "info"
    WARNING = "warning"
    CRITICAL = "critical"


@dataclass(frozen=True)
class Alert:
    level: Level
    code: str
    message: str
    at: float


class AlertTracker:
    """Turns "currently active" conditions into raise/clear events.

    Controllers report every condition on every tick. Without this, a sensor
    fault would produce one alert every 10 seconds. The tracker reports a
    condition once when it starts and once when it clears.
    """

    def __init__(self) -> None:
        self._active: dict[str, Alert] = {}

    @property
    def active(self) -> dict[str, Alert]:
        return dict(self._active)

    def update(self, current: list[Alert], now: float) -> list[Alert]:
        events: list[Alert] = []
        current_by_code = {a.code: a for a in current}
        for code, alert in current_by_code.items():
            if code not in self._active:
                events.append(alert)
        for code in self._active:
            if code not in current_by_code:
                events.append(Alert(Level.INFO, f"{code}_RESOLVED", f"{code} cleared", now))
        self._active = current_by_code
        return events
