"""Interfaces the control logic talks to.

The controllers never import a hardware library. Real sensors (Raspberry Pi,
ESP32, ...) and the simulator both implement these protocols, so the same
logic runs in tests, in simulation and on the device.
"""

from __future__ import annotations

# TODO(hardware): add a module (e.g. hw_raspberrypi.py) that implements these
# protocols for the real sensors, relays and feeder once they are chosen.

from dataclasses import dataclass
from typing import Protocol


@dataclass(frozen=True)
class Reading:
    value: float
    timestamp: float  # seconds, same clock as the controller's `now`


class Sensor(Protocol):
    def read(self) -> Reading | None:
        """Return the latest reading, or None if the sensor could not be read."""


class Switch(Protocol):
    """An on/off actuator: heater, mister, filter pump (usually a relay)."""

    @property
    def is_on(self) -> bool: ...

    def set(self, on: bool) -> None: ...


class Feeder(Protocol):
    def dispense(self, portions: int) -> None: ...
