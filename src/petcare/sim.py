"""Simulated habitat and hardware for running the controller without devices.

The physics is deliberately simple (first-order drift toward room conditions
plus a constant push from each actuator). It is good enough to exercise the
control logic and the failure paths; it is not a model of a real enclosure.
"""

from __future__ import annotations

from dataclasses import dataclass, field
from datetime import datetime, timedelta

from .alerts import Alert, Level
from .app import CareController, Hardware
from .config import Config
from .datalog import CsvLogger
from .hardware import Reading


@dataclass
class Clock:
    now: float = 0.0


# TODO(hardware): constants below are invented; once a real enclosure exists,
# measure how fast it heats and cools and calibrate them.
@dataclass
class HabitatModel:
    temp_c: float = 24.0
    humidity_pct: float = 55.0
    room_temp_c: float = 22.0
    room_humidity_pct: float = 45.0
    heat_loss_per_s: float = 1 / 1800      # time constant 30 min
    heater_c_per_s: float = 0.008
    humidity_loss_per_s: float = 1 / 1200  # time constant 20 min
    mister_pct_per_s: float = 0.05

    def step(self, dt: float, heater_on: bool, mister_on: bool) -> None:
        self.temp_c += dt * ((self.room_temp_c - self.temp_c) * self.heat_loss_per_s
                             + (self.heater_c_per_s if heater_on else 0.0))
        self.humidity_pct += dt * ((self.room_humidity_pct - self.humidity_pct) * self.humidity_loss_per_s
                                   + (self.mister_pct_per_s if mister_on else 0.0))
        self.humidity_pct = min(100.0, max(0.0, self.humidity_pct))


class SimSensor:
    def __init__(self, source, clock: Clock) -> None:
        self._source = source
        self._clock = clock
        self.dead = False

    def read(self) -> Reading | None:
        if self.dead:
            return None
        return Reading(self._source(), self._clock.now)


class SimSwitch:
    def __init__(self) -> None:
        self._on = False
        self.stuck_on = False   # models a welded relay: commands are ignored

    @property
    def is_on(self) -> bool:
        return self._on or self.stuck_on

    def set(self, on: bool) -> None:
        self._on = on


class SimFeeder:
    def __init__(self, clock: Clock) -> None:
        self._clock = clock
        self.log: list[tuple[float, int]] = []

    def dispense(self, portions: int) -> None:
        self.log.append((self._clock.now, portions))


FAULTS = ("temp_sensor_dead", "heater_stuck_on", "filter_clogged", "humidity_sensor_dead")


@dataclass
class Fault:
    kind: str
    at_s: float

    def __post_init__(self) -> None:
        if self.kind not in FAULTS:
            raise ValueError(f"unknown fault '{self.kind}', choose from {', '.join(FAULTS)}")


@dataclass
class SimResult:
    start: datetime
    duration_s: float
    temp_in_target: float
    humidity_in_target: float
    temp_min: float
    temp_max: float
    feedings: list[tuple[float, int]]
    events: list[Alert]
    heater_on_after: dict[str, bool] = field(default_factory=dict)

    @property
    def critical_codes(self) -> list[str]:
        return [e.code for e in self.events if e.level is Level.CRITICAL]


def run_simulation(config: Config, hours: float, dt: float = 10.0,
                   start: datetime = datetime(2026, 1, 1, 8, 0),
                   faults: list[Fault] | tuple[Fault, ...] = (),
                   log_path: str | None = None, log_every_s: float = 60.0) -> SimResult:
    clock = Clock()
    habitat = HabitatModel()
    clogged = {"value": False}

    heater, mister, pump = SimSwitch(), SimSwitch(), SimSwitch()
    temp_sensor = SimSensor(lambda: habitat.temp_c, clock)
    hum_sensor = SimSensor(lambda: habitat.humidity_pct, clock)
    flow_sensor = SimSensor(lambda: 0.0 if (clogged["value"] or not pump.is_on) else 400.0, clock)
    feeder = SimFeeder(clock)

    hw = Hardware(temp_sensor, hum_sensor, heater, mister, feeder,
                  flow_sensor if config.filter.enabled else None,
                  pump if config.filter.enabled else None)
    controller = CareController(config, hw)

    pending = sorted(faults, key=lambda f: f.at_s)
    events: list[Alert] = []
    steps = int(hours * 3600 / dt)
    temp_ok = hum_ok = 0
    t_min = t_max = habitat.temp_c
    logger = CsvLogger(log_path) if log_path else None
    next_log = 0.0

    for _ in range(steps):
        while pending and pending[0].at_s <= clock.now:
            kind = pending.pop(0).kind
            if kind == "temp_sensor_dead":
                temp_sensor.dead = True
            elif kind == "humidity_sensor_dead":
                hum_sensor.dead = True
            elif kind == "heater_stuck_on":
                heater.stuck_on = True
            elif kind == "filter_clogged":
                clogged["value"] = True

        now_dt = start + timedelta(seconds=clock.now)
        events += controller.tick(clock.now, now_dt)
        if logger and clock.now >= next_log:
            logger.write(now_dt, controller.status)
            next_log += log_every_s
        habitat.step(dt, heater.is_on, mister.is_on)
        clock.now += dt

        t = habitat.temp_c
        t_min, t_max = min(t_min, t), max(t_max, t)
        temp_ok += config.temperature.target_low <= t <= config.temperature.target_high
        hum_ok += config.humidity.target_low <= habitat.humidity_pct <= config.humidity.target_high

    if logger:
        logger.close()

    return SimResult(
        start=start,
        duration_s=steps * dt,
        temp_in_target=temp_ok / steps if steps else 0.0,
        humidity_in_target=hum_ok / steps if steps else 0.0,
        temp_min=t_min,
        temp_max=t_max,
        feedings=feeder.log,
        events=events,
        heater_on_after={"commanded": heater._on, "actual": heater.is_on},
    )
