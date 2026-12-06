"""Command line: python -m petcare simulate --hours 24 [--fault KIND@HOURS ...]"""

from __future__ import annotations

import argparse
import sys
from datetime import timedelta
from pathlib import Path

from .config import ConfigError, load_config
from .sim import FAULTS, Fault, run_simulation

DEFAULT_CONFIG = Path(__file__).resolve().parents[2] / "config" / "example.toml"


def _parse_fault(text: str) -> Fault:
    try:
        kind, hours = text.split("@")
        return Fault(kind, float(hours) * 3600)
    except ValueError as exc:
        raise argparse.ArgumentTypeError(f"expected KIND@HOURS, e.g. heater_stuck_on@6 ({exc})") from exc


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="petcare")
    sub = parser.add_subparsers(dest="command", required=True)
    # TODO(hardware): add a "run" command that drives the real hardware.
    sim = sub.add_parser("simulate", help="run the controller against a simulated habitat")
    sim.add_argument("--config", type=Path, default=DEFAULT_CONFIG)
    sim.add_argument("--hours", type=float, default=24.0)
    sim.add_argument("--fault", type=_parse_fault, action="append", default=[],
                     help=f"inject a fault, KIND@HOURS. Kinds: {', '.join(FAULTS)}")
    sim.add_argument("--log", metavar="CSV", help="write one row per simulated minute to this CSV file")
    args = parser.parse_args(argv)

    try:
        config = load_config(args.config)
    except (OSError, ConfigError) as exc:
        print(f"config error: {exc}", file=sys.stderr)
        return 2

    result = run_simulation(config, args.hours, faults=args.fault, log_path=args.log)

    def clock(seconds: float) -> str:
        return (result.start + timedelta(seconds=seconds)).strftime("%d %H:%M")

    print(f"profile: {config.profile_name}  ({config.note})")
    print(f"simulated {result.duration_s / 3600:.1f} h from {result.start:%Y-%m-%d %H:%M}")
    print(f"temperature in target: {result.temp_in_target:.0%}  "
          f"(min {result.temp_min:.1f} C, max {result.temp_max:.1f} C)")
    print(f"humidity in target:    {result.humidity_in_target:.0%}")
    print(f"feedings: {', '.join(clock(t) for t, _ in result.feedings) or 'none'}")
    print("events:" if result.events else "events: none")
    for e in result.events:
        print(f"  [{clock(e.at)}] {e.level.value:<8} {e.code}: {e.message}")
    return 1 if result.critical_codes else 0


if __name__ == "__main__":
    raise SystemExit(main())
