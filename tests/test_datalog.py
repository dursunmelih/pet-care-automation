import csv
from datetime import datetime
from pathlib import Path

from petcare.config import load_config
from petcare.datalog import FIELDS, CsvLogger
from petcare.sim import Fault, run_simulation

CONFIG = load_config(Path(__file__).resolve().parent.parent / "config" / "example.toml")


def rows(path):
    with open(path, newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def test_simulation_logs_one_row_per_minute(tmp_path):
    log = tmp_path / "logs" / "sim.csv"
    run_simulation(CONFIG, hours=2, log_path=str(log))
    data = rows(log)
    assert len(data) == 120
    assert list(data[0]) == FIELDS
    assert data[0]["time"] == "2026-01-01T08:00:00"
    assert 0 < float(data[-1]["temp_c"]) < 60


def test_sensor_fault_shows_empty_value_and_active_alert(tmp_path):
    log = tmp_path / "sim.csv"
    run_simulation(CONFIG, hours=2, faults=[Fault("temp_sensor_dead", 3600)], log_path=str(log))
    last = rows(log)[-1]
    assert last["temp_c"] == ""
    assert last["heater_on"] == "0"
    assert "TEMP_SENSOR_FAULT" in last["active_alerts"]


def test_appending_keeps_a_single_header(tmp_path):
    log = tmp_path / "x.csv"
    for _ in range(2):
        with CsvLogger(log) as logger:
            logger.write(datetime(2026, 1, 1), {"temp_c": 25.0})
    assert len(rows(log)) == 2
