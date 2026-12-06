from datetime import time
from pathlib import Path

import pytest

from petcare.config import ConfigError, RangeLimits, load_config, parse_config

EXAMPLE = Path(__file__).resolve().parent.parent / "config" / "example.toml"


def test_example_profile_loads():
    cfg = load_config(EXAMPLE)
    assert cfg.temperature.target_low == 26.0
    assert cfg.temperature.hard_max == 33.0
    assert cfg.feeding.times == (time(9, 0), time(18, 0))
    assert cfg.filter.enabled is True


def test_range_rejects_inverted_targets():
    with pytest.raises(ConfigError):
        RangeLimits(target_low=30, target_high=26, plausible_min=0, plausible_max=60)


def test_range_rejects_hard_max_inside_target_band():
    with pytest.raises(ConfigError):
        RangeLimits(target_low=26, target_high=30, plausible_min=0, plausible_max=60, hard_max=29)


def _minimal(**overrides):
    data = {
        "profile": {"name": "t"},
        "temperature": {"target_low_c": 26, "target_high_c": 30, "plausible_min_c": 0, "plausible_max_c": 60},
        "humidity": {"target_low_pct": 60, "target_high_pct": 80},
        "feeding": {"times": ["09:00"], "portions": 1},
        "filter": {"enabled": False},
        "sensors": {"max_age_s": 60},
    }
    data.update(overrides)
    return data


def test_missing_section_is_reported():
    data = _minimal()
    del data["humidity"]
    with pytest.raises(ConfigError, match="humidity"):
        parse_config(data)


def test_bad_feeding_time_is_reported():
    with pytest.raises(ConfigError, match="25:99|HH:MM"):
        parse_config(_minimal(feeding={"times": ["25:99"], "portions": 1}))


def test_zero_portions_rejected():
    with pytest.raises(ConfigError):
        parse_config(_minimal(feeding={"times": ["09:00"], "portions": 0}))
