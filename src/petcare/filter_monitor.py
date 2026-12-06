"""Aquarium filter monitoring via a flow sensor.

The pump is commanded on; this module checks that water actually moves.
A short dip (e.g. while cleaning) is tolerated; flow below the minimum for
longer than `no_flow_alert_after_s` raises a critical alert (clogged filter,
dead pump, unplugged cable).
"""

from __future__ import annotations

from .alerts import Alert, Level
from .config import FilterConfig
from .hardware import Reading


class FilterMonitor:
    def __init__(self, config: FilterConfig, max_age_s: float) -> None:
        self.config = config
        self.max_age_s = max_age_s
        self._low_since: float | None = None

    def step(self, reading: Reading | None, now: float, pump_on: bool) -> list[Alert]:
        if not self.config.enabled:
            return []
        if reading is None or now - reading.timestamp > self.max_age_s:
            self._low_since = None
            return [Alert(Level.WARNING, "FLOW_SENSOR_FAULT", "flow sensor not responding", now)]

        if pump_on and reading.value < self.config.min_flow_lph:
            if self._low_since is None:
                self._low_since = now
            if now - self._low_since >= self.config.no_flow_alert_after_s:
                return [Alert(
                    Level.CRITICAL, "FILTER_NO_FLOW",
                    f"flow {reading.value:.0f} L/h below {self.config.min_flow_lph:.0f} "
                    f"for {now - self._low_since:.0f}s",
                    now,
                )]
        else:
            self._low_since = None
        return []
