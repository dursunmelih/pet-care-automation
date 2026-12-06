import pytest

from petcare.alerts import AlertTracker, Alert, Level
from petcare.config import RangeLimits
from petcare.controllers import Hysteresis, RangeController
from petcare.hardware import Reading

LIMITS = RangeLimits(target_low=26, target_high=30, plausible_min=0, plausible_max=60, hard_min=20, hard_max=33)


def ctrl():
    return RangeController("TEMP", LIMITS, max_age_s=60)


def codes(decision):
    return [a.code for a in decision.alerts]


# --- hysteresis -----------------------------------------------------------

def test_hysteresis_turns_on_below_low_and_holds_inside_band():
    h = Hysteresis(26, 30)
    assert h.update(25) is True
    assert h.update(28) is True      # inside band: keep heating
    assert h.update(30.5) is False
    assert h.update(28) is False     # inside band: stay off


def test_hysteresis_rejects_inverted_band():
    with pytest.raises(ValueError):
        Hysteresis(30, 26)


# --- normal control -------------------------------------------------------

def test_heats_when_cold_without_alerts():
    d = ctrl().step(Reading(24.0, 100), now=100)
    assert d.on is True
    assert d.alerts == []


def test_too_low_is_critical_but_still_heats():
    d = ctrl().step(Reading(19.0, 100), now=100)
    assert d.on is True
    assert codes(d) == ["TEMP_TOO_LOW"]


# --- fail-safes -----------------------------------------------------------

def test_missing_reading_turns_heater_off():
    c = ctrl()
    c.step(Reading(24.0, 0), now=0)               # heating
    d = c.step(None, now=10)
    assert d.on is False
    assert codes(d) == ["TEMP_SENSOR_FAULT"]


def test_stale_reading_is_a_fault():
    d = ctrl().step(Reading(24.0, 0), now=61)
    assert d.on is False
    assert codes(d) == ["TEMP_SENSOR_FAULT"]


@pytest.mark.parametrize("value", [-5.0, 85.0])
def test_implausible_value_is_a_fault(value):
    d = ctrl().step(Reading(value, 0), now=0)
    assert d.on is False
    assert codes(d) == ["TEMP_SENSOR_FAULT"]


def test_overheat_forces_off_even_while_heating():
    c = ctrl()
    c.step(Reading(24.0, 0), now=0)
    d = c.step(Reading(33.0, 10), now=10)
    assert d.on is False
    assert codes(d) == ["TEMP_TOO_HIGH"]


def test_after_fault_clears_control_resumes_from_off():
    c = ctrl()
    c.step(None, now=0)
    assert c.step(Reading(28.0, 10), now=10).on is False   # in band, starts off
    assert c.step(Reading(25.0, 20), now=20).on is True


# --- alert tracker --------------------------------------------------------

def test_tracker_reports_raise_once_and_clear_once():
    t = AlertTracker()
    a = Alert(Level.CRITICAL, "TEMP_SENSOR_FAULT", "x", 0)
    assert [e.code for e in t.update([a], 0)] == ["TEMP_SENSOR_FAULT"]
    assert t.update([a], 10) == []
    assert [e.code for e in t.update([], 20)] == ["TEMP_SENSOR_FAULT_RESOLVED"]
    assert t.update([], 30) == []
