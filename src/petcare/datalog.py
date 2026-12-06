"""CSV log of readings and actuator states.

One row per logged cycle. The file is plain CSV so it opens in Excel or
can be plotted later; it answers questions like "was the temperature stable
for three days?" during the bench test (docs/deployment.md, stage 1).
"""

from __future__ import annotations

import csv
from datetime import datetime
from pathlib import Path

FIELDS = ["time", "temp_c", "humidity_pct", "heater_on", "mister_on", "pump_on", "flow_lph", "active_alerts"]


class CsvLogger:
    def __init__(self, path: str | Path) -> None:
        self.path = Path(path)
        self.path.parent.mkdir(parents=True, exist_ok=True)
        new_file = not self.path.exists() or self.path.stat().st_size == 0
        self._file = open(self.path, "a", newline="", encoding="utf-8")
        self._writer = csv.DictWriter(self._file, fieldnames=FIELDS)
        if new_file:
            self._writer.writeheader()

    def write(self, when: datetime, status: dict) -> None:
        row = {"time": when.isoformat(timespec="seconds")}
        for key in FIELDS[1:]:
            value = status.get(key)
            if isinstance(value, float):
                value = f"{value:.2f}"
            elif isinstance(value, bool):
                value = int(value)
            elif isinstance(value, (list, tuple)):
                value = " ".join(value)
            row[key] = "" if value is None else value
        self._writer.writerow(row)

    def close(self) -> None:
        self._file.close()

    def __enter__(self) -> "CsvLogger":
        return self

    def __exit__(self, *exc) -> None:
        self.close()
