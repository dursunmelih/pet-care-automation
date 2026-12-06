# pet-care-automation

Automation for an exotic pet's habitat: temperature, humidity, feeding and
(for aquariums) filter monitoring.

> **Safety:** This is an experiment. Until it has run reliably for a long time,
> the animal's care must not depend on it. Keep an independent hardware
> thermostat as a backup: software cannot switch off a heater whose relay has
> failed closed (see `heater_stuck_on` below).

## Status

Software-only. The animal and the hardware are not chosen yet, so the control
logic runs against a **simulator**. The values in `config/example.toml` are
placeholders, not care advice.

## Placeholders

Everything that will change once a decision is made is tagged in the code:

| Tag | Waits for |
|---|---|
| `TODO(species)` | the animal: care values, feeding, aquarium or terrarium |
| `TODO(hardware)` | the hardware: sensor timing, flow limits, device layer |
| `TODO(alerts)` | how alerts reach a person |

List them all with `git grep -n "TODO("`.

## Quick start

Requires Python 3.11+.

```bash
python -m pip install -e ".[dev]"
python -m pytest                       # run the tests
python -m petcare simulate --hours 24  # simulate one normal day
```

Inject failures to see the fail-safes:

```bash
python -m petcare simulate --hours 8 --fault temp_sensor_dead@2
python -m petcare simulate --hours 8 --fault heater_stuck_on@2 --fault filter_clogged@5
```

Save every simulated minute to a CSV file (opens in Excel):

```bash
python -m petcare simulate --hours 24 --log logs/sim.csv
```

Fault kinds: `temp_sensor_dead`, `humidity_sensor_dead`, `heater_stuck_on`,
`filter_clogged`. The command exits with code 1 if a critical alert was raised.

## Layout

| Path | Purpose |
|---|---|
| `config/example.toml` | Habitat profile: target ranges, emergency limits, feeding times |
| `src/petcare/hardware.py` | Interfaces (Sensor, Switch, Feeder) the logic talks to |
| `src/petcare/controllers.py` | Temperature/humidity control with fail-safes |
| `src/petcare/feeding.py` | Feeding schedule (never double-feeds) |
| `src/petcare/filter_monitor.py` | Filter flow monitoring |
| `src/petcare/app.py` | `CareController`: one control cycle across all parts |
| `src/petcare/datalog.py` | CSV log of readings and actuator states |
| `src/petcare/sim.py` | Simulated habitat, hardware and fault injection |
| `docs/decisions.md` | Decision log: what was decided, why, by whom; pending decisions |
| `docs/design.md` | Design decisions and open questions |

## Roadmap

1. Choose the animal; replace the example profile with sourced values.
2. Choose the hardware; add a hardware layer implementing `hardware.py`.
3. Run on the device for weeks with the hardware thermostat as backup.
4. Notifications (phone) for critical alerts.
