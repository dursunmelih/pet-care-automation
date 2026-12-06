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

## Quick start (Python reference implementation)

The Python code in `src/petcare/` is the reference implementation. The C
port (see [C core](#c-core-port-in-progress)) must behave the same way.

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

## C core (port in progress)

`c/` holds a C99 port of the control core, written to run later on a
microcontroller (ESP32, called from Arduino C++ or ESP-IDF). It has no
dynamic memory, no stdio and no global state; hardware is reached only
through callbacks in `c/include/petcare/hal.h`. The Python code stays as
the reference until the C version is verified.

Requires gcc and GNU make (Linux), or MinGW gcc in Git Bash on Windows
(use `mingw32-make` if `make` is missing).

```bash
make -C c test                          # build and run the C tests (Unity)
make -C c sim                           # build the C simulator
./c/build/petcare_sim simulate --hours 24
./c/build/petcare_sim simulate --hours 8 --fault heater_stuck_on@2 --log logs/sim-c.csv
bash c/tools/parity.sh                  # Python and C simulators must agree
```

The C simulator takes the same options and prints the same summary with the
same exit codes as `python -m petcare simulate`. Instead of `--config` it
uses the compiled-in profile `c/profiles/profile_example.h` (same
placeholder values as `config/example.toml`, not care advice).

| Path | Purpose |
|---|---|
| `c/include/petcare/` | Public headers: `hal.h` (Sensor/Switch/Feeder callbacks), `config.h`, `controller.h`, `alerts.h`, `feeding.h`, `filter_monitor.h`, `care.h` |
| `c/src/` | The core (portable C99, runs on the device) |
| `c/profiles/profile_example.h` | Example habitat profile as a C initializer |
| `c/sim/` | Host-only simulator, fault injection, CSV log, CLI |
| `c/test/` | Unity tests, a port of `tests/` plus C-only checks; Unity is vendored (MIT) |
| `c/tools/parity.sh` | Runs both simulators and compares output and CSV logs |

## Layout

Python reference implementation:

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
| `docs/hardware.md` | Parts list: what, why, which stage; dated price snapshot |
| `docs/decisions.md` | Decision log: what was decided, why, by whom; pending decisions |
| `docs/design.md` | Design decisions and open questions |

## Roadmap

1. Choose the animal; replace the example profile with sourced values.
2. Choose the hardware; add a hardware layer implementing `hardware.py`.
3. Run on the device for weeks with the hardware thermostat as backup.
4. Notifications (phone) for critical alerts.
