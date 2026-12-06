"""Load and validate a habitat profile from a TOML file.

Species-specific numbers live in config files, not in code, so the same
logic works for any animal once its profile is filled in.
"""

from __future__ import annotations

import tomllib
from dataclasses import dataclass
from datetime import time
from pathlib import Path


class ConfigError(ValueError):
    """Raised when a profile is missing values or is internally inconsistent."""


@dataclass(frozen=True)
class RangeLimits:
    """Limits for one measured value (temperature or humidity).

    plausible_min/max: readings outside this band are treated as sensor faults.
    target_low/high:   the controller keeps the value inside this band.
    hard_min/max:      emergency thresholds; crossing them raises a critical alert
                       (hard_max also forces the actuator off).
    """

    target_low: float
    target_high: float
    plausible_min: float
    plausible_max: float
    hard_min: float | None = None
    hard_max: float | None = None

    def __post_init__(self) -> None:
        if not (self.plausible_min <= self.target_low < self.target_high <= self.plausible_max):
            raise ConfigError(
                "expected plausible_min <= target_low < target_high <= plausible_max"
            )
        if self.hard_max is not None and not (self.target_high < self.hard_max <= self.plausible_max):
            raise ConfigError("hard_max must be above target_high and within plausible range")
        if self.hard_min is not None and not (self.plausible_min <= self.hard_min < self.target_low):
            raise ConfigError("hard_min must be below target_low and within plausible range")


@dataclass(frozen=True)
class FeedingConfig:
    times: tuple[time, ...]
    portions: int
    grace_minutes: int


@dataclass(frozen=True)
class FilterConfig:
    enabled: bool
    min_flow_lph: float
    no_flow_alert_after_s: float


@dataclass(frozen=True)
class Config:
    profile_name: str
    note: str
    temperature: RangeLimits
    humidity: RangeLimits
    feeding: FeedingConfig
    filter: FilterConfig
    sensor_max_age_s: float


def _require(section: dict, key: str, where: str):
    if key not in section:
        raise ConfigError(f"missing '{key}' in [{where}]")
    return section[key]


def _section(data: dict, name: str) -> dict:
    section = data.get(name)
    if not isinstance(section, dict):
        raise ConfigError(f"missing section [{name}]")
    return section


def _parse_time(text: str) -> time:
    try:
        hour, minute = (int(part) for part in text.split(":"))
        return time(hour, minute)
    except (ValueError, TypeError) as exc:
        raise ConfigError(f"invalid feeding time '{text}', expected HH:MM") from exc


def parse_config(data: dict) -> Config:
    profile = _section(data, "profile")
    temp = _section(data, "temperature")
    hum = _section(data, "humidity")
    feed = _section(data, "feeding")
    filt = _section(data, "filter")
    sensors = _section(data, "sensors")

    temperature = RangeLimits(
        target_low=_require(temp, "target_low_c", "temperature"),
        target_high=_require(temp, "target_high_c", "temperature"),
        plausible_min=_require(temp, "plausible_min_c", "temperature"),
        plausible_max=_require(temp, "plausible_max_c", "temperature"),
        hard_min=temp.get("hard_min_c"),
        hard_max=temp.get("hard_max_c"),
    )
    humidity = RangeLimits(
        target_low=_require(hum, "target_low_pct", "humidity"),
        target_high=_require(hum, "target_high_pct", "humidity"),
        plausible_min=hum.get("plausible_min_pct", 0.0),
        plausible_max=hum.get("plausible_max_pct", 100.0),
    )

    times = tuple(sorted(_parse_time(t) for t in _require(feed, "times", "feeding")))
    if len(set(times)) != len(times):
        raise ConfigError("duplicate feeding times")
    portions = _require(feed, "portions", "feeding")
    if not isinstance(portions, int) or portions < 1:
        raise ConfigError("feeding.portions must be a positive integer")
    feeding = FeedingConfig(times=times, portions=portions, grace_minutes=feed.get("grace_minutes", 30))

    filter_cfg = FilterConfig(
        enabled=bool(_require(filt, "enabled", "filter")),
        min_flow_lph=filt.get("min_flow_lph", 0.0),
        no_flow_alert_after_s=filt.get("no_flow_alert_after_s", 120.0),
    )

    max_age = _require(sensors, "max_age_s", "sensors")
    if max_age <= 0:
        raise ConfigError("sensors.max_age_s must be positive")

    return Config(
        profile_name=_require(profile, "name", "profile"),
        note=profile.get("note", ""),
        temperature=temperature,
        humidity=humidity,
        feeding=feeding,
        filter=filter_cfg,
        sensor_max_age_s=max_age,
    )


def load_config(path: str | Path) -> Config:
    with open(path, "rb") as f:
        return parse_config(tomllib.load(f))
