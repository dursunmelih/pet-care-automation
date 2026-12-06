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
        self.status: dict = {}

    def tick(self, now_s: float, now_dt: datetime) -> list[Alert]:
        """Run one cycle. Returns alert events (raised, cleared, one-shot)."""
        active: list[Alert] = []

        temp_reading = self.hw.temp_sensor.read()
        temp = self.temperature.step(temp_reading, now_s)
        self.hw.heater.set(temp.on)
        active += temp.alerts

        hum_reading = self.hw.humidity_sensor.read()
        hum = self.humidity.step(hum_reading, now_s)
        self.hw.mister.set(hum.on)
        active += hum.alerts

        flow_reading = None
        if self.config.filter.enabled:
            self.hw.pump.set(True)
            flow_reading = self.hw.flow_sensor.read()
            active += self.filter.step(flow_reading, now_s, self.hw.pump.is_on)

        portions, feed_events = self.feeding.step(now_dt, now_s)
        if portions:
            self.hw.feeder.dispense(portions)

        events = self.tracker.update(active, now_s) + feed_events
        self.status = {
            "temp_c": temp_reading.value if temp_reading else None,
            "humidity_pct": hum_reading.value if hum_reading else None,
            "heater_on": self.hw.heater.is_on,
            "mister_on": self.hw.mister.is_on,
            "pump_on": self.hw.pump.is_on if self.hw.pump else None,
            "flow_lph": flow_reading.value if flow_reading else None,
            "active_alerts": sorted(self.tracker.active),
        }
        # TODO(alerts): events are only returned to the caller today; send
        # critical ones to a person (phone notification, buzzer).
        return events
