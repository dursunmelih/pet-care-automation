"""Temperature / humidity control with fail-safe behaviour.

Order of checks in RangeController.step, from most to least severe:
  1. Is the reading trustworthy? (missing, stale, physically implausible)
     -> no: actuator OFF, critical alert.
  2. Is the value past the emergency maximum?
     -> yes: actuator OFF, critical alert (overrides normal control).
  3. Normal hysteresis control inside the target band.

Why "off" is the fail-safe: with a broken sensor the controller is blind.
Leaving a heater on blind can overheat the habitat; switching it off lets
it drift toward room temperature while a human is alerted. Whether that is
the right default for a specific species must be checked when the animal
is chosen (see docs/design.md).

TODO(species): confirm "heater off on sensor fault" is the safe default
for the chosen animal and the room it lives in.
"""

from __future__ import annotations

from dataclasses import dataclass, field

from .alerts import Alert, Level
from .config import RangeLimits
from .hardware import Reading


class Hysteresis:
    """On below `low`, off above `high`, unchanged in between.

    A single threshold would make the relay click on/off every tick near the
    set point. The gap between low and high prevents that.
    """

    def __init__(self, low: float, high: float) -> None:
        if low >= high:
            raise ValueError("low must be below high")
        self.low, self.high = low, high
        self.on = False

    def update(self, value: float) -> bool:
        if value < self.low:
            self.on = True
        elif value > self.high:
            self.on = False
        return self.on

    def reset(self) -> None:
        self.on = False


def reading_fault(reading: Reading | None, now: float, limits: RangeLimits, max_age_s: float) -> str | None:
    """Return why a reading can't be trusted, or None if it is fine."""
    if reading is None:
        return "no reading"
    if now - reading.timestamp > max_age_s:
        return f"stale reading ({now - reading.timestamp:.0f}s old)"
    if not (limits.plausible_min <= reading.value <= limits.plausible_max):
        return f"implausible value {reading.value:.1f}"
    return None


@dataclass
class Decision:
    on: bool
    alerts: list[Alert] = field(default_factory=list)


class RangeController:
    """Keeps one value in its target band by switching one actuator.

    The actuator is assumed to RAISE the value (heater, mister).
    """

    def __init__(self, name: str, limits: RangeLimits, max_age_s: float) -> None:
        self.name = name
        self.limits = limits
        self.max_age_s = max_age_s
        self._hysteresis = Hysteresis(limits.target_low, limits.target_high)

    def step(self, reading: Reading | None, now: float) -> Decision:
        fault = reading_fault(reading, now, self.limits, self.max_age_s)
        if fault:
            self._hysteresis.reset()
            return Decision(False, [Alert(Level.CRITICAL, f"{self.name}_SENSOR_FAULT", fault, now)])

        value = reading.value
        if self.limits.hard_max is not None and value >= self.limits.hard_max:
            self._hysteresis.reset()
            return Decision(False, [Alert(Level.CRITICAL, f"{self.name}_TOO_HIGH", f"{value:.1f} >= {self.limits.hard_max}", now)])

        alerts: list[Alert] = []
        if self.limits.hard_min is not None and value <= self.limits.hard_min:
            alerts.append(Alert(Level.CRITICAL, f"{self.name}_TOO_LOW", f"{value:.1f} <= {self.limits.hard_min}", now))
        return Decision(self._hysteresis.update(value), alerts)
