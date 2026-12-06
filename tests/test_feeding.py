from datetime import datetime, time

from petcare.config import FeedingConfig
from petcare.feeding import FeedingScheduler

CFG = FeedingConfig(times=(time(9, 0), time(18, 0)), portions=1, grace_minutes=30)


def at(day, hh, mm, ss=0):
    return datetime(2026, 1, day, hh, mm, ss)


def test_feeds_each_slot_once():
    s = FeedingScheduler(CFG)
    assert s.step(at(1, 8, 0), 0) == (0, [])
    assert s.step(at(1, 9, 0, 5), 1) == (1, [])
    assert s.step(at(1, 9, 0, 15), 2) == (0, [])     # same slot, no double feed
    assert s.step(at(1, 18, 10), 3) == (1, [])


def test_next_day_feeds_again():
    s = FeedingScheduler(CFG)
    s.step(at(1, 8, 0), 0)
    s.step(at(1, 9, 1), 1)
    assert s.step(at(2, 9, 1), 2)[0] == 1


def test_slot_missed_beyond_grace_is_skipped_with_warning():
    s = FeedingScheduler(CFG)
    s.step(at(1, 8, 0), 0)
    portions, alerts = s.step(at(1, 9, 45), 1)        # system was down 08:00-09:45
    assert portions == 0
    assert [a.code for a in alerts] == ["MISSED_FEEDING"]


def test_restart_in_evening_does_not_report_morning_as_missed():
    s = FeedingScheduler(CFG)
    assert s.step(at(1, 20, 0), 0) == (0, [])
    assert s.step(at(2, 9, 0), 1) == (1, [])
