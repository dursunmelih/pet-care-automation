"""CareController: one control cycle across all subsystems."""

from __future__ import annotations

from dataclasses import dataclass
from datetime import datetime

from .alerts import Alert, AlertTracker
from .config import Config
from .controllers import RangeController
from .feeding import FeedingScheduler
from .filter_monitor import FilterMonitor
from .hardware import Feeder, Sensor, Switch


@dataclass
class Hardware:
    temp_sensor: Sensor
    humidity_sensor: Sensor
    heater: Switch
    mister: Switch
    feeder: Feeder
    flow_sensor: Sensor | None = None
    pump: Switch | None = None


class CareController:
    def __init__(self, config: Config, hw: Hardware) -> None:
        if config.filter.enabled and (hw.flow_sensor is None or hw.pump is None):
            raise ValueError("filter is enabled in config but no pump/flow sensor was given")
        self.config = config
        self.hw = hw
        self.temperature = RangeController("TEMP", config.temperature, config.sensor_max_age_s)
        self.humidity = RangeController("HUMIDITY", config.humidity, config.sensor_max_age_s)
        self.feeding = FeedingScheduler(config.feeding)
        self.filter = FilterMonitor(config.filter, config.sensor_max_age_s)
        self.tracker = AlertTracker()

    def tick(self, now_s: float, now_dt: datetime) -> list[Alert]:
        """Run one cycle. Returns alert events (raised, cleared, one-shot)."""
        active: list[Alert] = []

        temp = self.temperature.step(self.hw.temp_sensor.read(), now_s)
        self.hw.heater.set(temp.on)
        active += temp.alerts

        hum = self.humidity.step(self.hw.humidity_sensor.read(), now_s)
        self.hw.mister.set(hum.on)
        active += hum.alerts

        if self.config.filter.enabled:
            self.hw.pump.set(True)
            active += self.filter.step(self.hw.flow_sensor.read(), now_s, self.hw.pump.is_on)

        portions, feed_events = self.feeding.step(now_dt, now_s)
        if portions:
            self.hw.feeder.dispense(portions)

        # TODO(alerts): events are only returned to the caller today; send
        # critical ones to a person (phone notification, buzzer).
        return self.tracker.update(active, now_s) + feed_events
