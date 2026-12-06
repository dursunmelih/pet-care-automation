from petcare.config import FilterConfig
from petcare.filter_monitor import FilterMonitor
from petcare.hardware import Reading

CFG = FilterConfig(enabled=True, min_flow_lph=100, no_flow_alert_after_s=120)


def test_no_alert_while_flow_is_fine():
    m = FilterMonitor(CFG, max_age_s=60)
    assert m.step(Reading(300, 0), 0, pump_on=True) == []


def test_alert_only_after_low_flow_lasts():
    m = FilterMonitor(CFG, max_age_s=60)
    assert m.step(Reading(0, 0), 0, pump_on=True) == []
    assert m.step(Reading(0, 119), 119, pump_on=True) == []
    assert [a.code for a in m.step(Reading(0, 120), 120, pump_on=True)] == ["FILTER_NO_FLOW"]


def test_flow_recovery_resets_the_timer():
    m = FilterMonitor(CFG, max_age_s=60)
    m.step(Reading(0, 0), 0, pump_on=True)
    m.step(Reading(300, 100), 100, pump_on=True)
    assert m.step(Reading(0, 150), 150, pump_on=True) == []   # timer restarted at 150


def test_dead_flow_sensor_is_reported():
    m = FilterMonitor(CFG, max_age_s=60)
    assert [a.code for a in m.step(None, 0, pump_on=True)] == ["FLOW_SENSOR_FAULT"]


def test_disabled_for_terrarium():
    m = FilterMonitor(FilterConfig(False, 100, 120), max_age_s=60)
    assert m.step(None, 0, pump_on=False) == []
