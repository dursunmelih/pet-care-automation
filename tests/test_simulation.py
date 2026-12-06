from pathlib import Path

import pytest

from petcare.__main__ import main
from petcare.config import load_config
from petcare.sim import Fault, run_simulation

CONFIG = load_config(Path(__file__).resolve().parent.parent / "config" / "example.toml")
HOUR = 3600


def test_normal_day_stays_in_range_and_feeds_twice():
    r = run_simulation(CONFIG, hours=24)
    assert r.temp_in_target > 0.9
    assert r.humidity_in_target > 0.9
    assert r.critical_codes == []
    assert len(r.feedings) == 2                    # 09:00 and 18:00 (start 08:00)
    assert r.temp_max < CONFIG.temperature.hard_max


def test_dead_temperature_sensor_turns_heater_off_and_alerts_once():
    r = run_simulation(CONFIG, hours=12, faults=[Fault("temp_sensor_dead", 6 * HOUR)])
    assert r.critical_codes.count("TEMP_SENSOR_FAULT") == 1
    assert r.heater_on_after["commanded"] is False


def test_stuck_heater_is_detected_as_overheat():
    # Software commands the heater off but a welded relay keeps it on.
    # The controller can only alert; this is why a hardware thermostat is required.
    r = run_simulation(CONFIG, hours=6, faults=[Fault("heater_stuck_on", 1 * HOUR)])
    assert "TEMP_TOO_HIGH" in r.critical_codes
    assert r.heater_on_after == {"commanded": False, "actual": True}


def test_clogged_filter_alerts():
    r = run_simulation(CONFIG, hours=2, faults=[Fault("filter_clogged", 1 * HOUR)])
    assert "FILTER_NO_FLOW" in r.critical_codes


def test_unknown_fault_rejected():
    with pytest.raises(ValueError):
        Fault("cat_on_keyboard", 0)


def test_cli_exit_codes(capsys):
    assert main(["simulate", "--hours", "6"]) == 0
    assert main(["simulate", "--hours", "6", "--fault", "temp_sensor_dead@1"]) == 1
    assert "TEMP_SENSOR_FAULT" in capsys.readouterr().out
