"""Feeding schedule.

Rules:
- Each slot (e.g. 09:00) is fed at most once per day.
- A slot is fed if the controller sees it within `grace_minutes` after its
  time. If the system was down longer than that, the slot is skipped and a
  warning is raised: feeding late can stack two meals close together, so a
  human decides instead.
- Slots that were already in the past when the scheduler started are ignored
  (restarting the program at 20:00 must not report 09:00 and 18:00 as missed).
"""

from __future__ import annotations

from datetime import date, datetime, time, timedelta

from .alerts import Alert, Level
from .config import FeedingConfig


class FeedingScheduler:
    def __init__(self, config: FeedingConfig) -> None:
        self.config = config
        self._handled: set[tuple[date, time]] = set()
        self._started_at: datetime | None = None

    def step(self, now: datetime, now_s: float) -> tuple[int, list[Alert]]:
        """Return (portions to dispense now, alerts)."""
        if self._started_at is None:
            self._started_at = now

        grace = timedelta(minutes=self.config.grace_minutes)
        portions = 0
        alerts: list[Alert] = []
        for slot in self.config.times:
            key = (now.date(), slot)
            slot_dt = datetime.combine(now.date(), slot)
            if key in self._handled or now < slot_dt:
                continue
            self._handled.add(key)
            if slot_dt < self._started_at:
                continue
            if now - slot_dt <= grace:
                portions += self.config.portions
            else:
                alerts.append(Alert(
                    Level.WARNING, "MISSED_FEEDING",
                    f"{slot:%H:%M} slot missed by more than {self.config.grace_minutes} min, not fed",
                    now_s,
                ))
        self._forget_old_days(now.date())
        return portions, alerts

    def _forget_old_days(self, today: date) -> None:
        self._handled = {k for k in self._handled if k[0] >= today - timedelta(days=1)}
