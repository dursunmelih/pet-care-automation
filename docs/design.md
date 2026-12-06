# Design notes

## Separation of logic and hardware

(Python names below; the C core in `c/` follows the same split, see
[C core](#c-core).)

The control logic depends only on three small protocols in `hardware.py`
(`Sensor`, `Switch`, `Feeder`). The simulator implements them today; a
hardware layer will implement them later. Nothing in `controllers.py`,
`feeding.py` or `filter_monitor.py` changes when hardware is added.

## Fail-safe rules

| Situation | Action | Alert |
|---|---|---|
| Sensor returns nothing | actuator off | critical `*_SENSOR_FAULT` |
| Reading older than `sensors.max_age_s` | actuator off | critical `*_SENSOR_FAULT` |
| Reading outside the plausible range | actuator off | critical `*_SENSOR_FAULT` |
| Temperature at/above `hard_max_c` | heater forced off | critical `TEMP_TOO_HIGH` |
| Temperature at/below `hard_min_c` | heater keeps heating | critical `TEMP_TOO_LOW` |
| Filter flow low for too long | pump stays commanded on | critical `FILTER_NO_FLOW` |
| Feeding slot missed by more than the grace period | skipped, not fed late | warning `MISSED_FEEDING` |

**Why "off" on a sensor fault:** a blind controller cannot know whether the
heater is needed. Off lets the habitat drift toward room temperature slowly
while a human is alerted; on can overheat it. This default must be reviewed
for the chosen species and the room's temperature.

**What software cannot do:** if a relay fails closed (`heater_stuck_on`),
commanding it off has no effect. The controller detects the overheat and
alerts, but only an independent hardware thermostat or thermal cut-off can
stop the heater. This is a hard requirement before the system controls a
real heater.

## Alerts

Controllers report the conditions that are active on every cycle.
`AlertTracker` converts these into events: one when a condition starts, one
(`*_RESOLVED`) when it clears.

## C core

`c/` is a C99 port of the control core for a microcontroller. The Python
code is the reference implementation: every Python test is ported to C
(`make -C c test`), and `c/tools/parity.sh` checks that both simulators print
the same summary and write byte-identical CSV logs (it also runs in CI).

| Python | C |
|---|---|
| `hardware.py` protocols | `hal.h`: callbacks plus a `ctx` pointer; `read()` returns `false` for "no reading" |
| `config.py` + TOML file | `pc_config_t` filled in `c/profiles/profile_example.h`; `pc_config_validate()` applies the same rules and returns an error code and message |
| `RangeController`, `Hysteresis` | `pc_range_controller_t`, `pc_hysteresis_t` (same fail-safe order) |
| `Alert`, `AlertTracker` | `pc_alert_t` (code enum, same code strings), `pc_alert_tracker_t` |
| `FeedingScheduler` | `pc_feeding_scheduler_t`; the caller passes a day index and seconds since midnight instead of a `datetime` |
| `FilterMonitor` | `pc_filter_monitor_t` |
| `CareController` | `pc_care_t`, `pc_care_init()`, `pc_care_tick()` |
| `sim.py`, `datalog.py`, `__main__.py` | `c/sim/` (host only) |

Rules for the core (`c/src/`, `c/include/`):

- No `malloc`, no global mutable state: every module works on a struct the
  caller owns. Alert lists have fixed sizes (`PC_ALERT_LIST_MAX`,
  `PC_MAX_FEEDING_TIMES`, `PC_ALERT_MSG_MAX`); the limits are documented in
  the headers and cannot be exceeded by one control cycle.
- No Arduino, ESP-IDF, `stdio.h` or `time.h`. Messages are built with a
  small internal formatter that prints numbers like Python f-strings.
- Headers have `extern "C"` guards and compile as C++ (`make -C c cxx-check`).

Deliberate differences from Python (all on the safe side or C-specific):

- A NaN where a number is expected counts as a fault: a NaN
  `sensor_max_age_s` is rejected, a NaN sensor timestamp counts as stale,
  a NaN flow reading is a `FLOW_SENSOR_FAULT`. Python would accept these.
- A C profile has no hidden defaults; a section left out of the initializer
  is all zeros and is reported as a missing section.
- `pc_care_init()` also refuses missing hardware callbacks.
- The feeding scheduler remembers handled slots in a fixed table
  (`PC_FEEDING_HANDLED_MAX`); only repeated large clock jumps could fill it.
- The C simulator refuses `--config` (no TOML parser on the device) and
  absurd `--hours` values; option abbreviations (`--hou`) are not accepted.

## Open questions

- Species, enclosure type (terrarium or aquarium) and its care values.
- Hardware platform. The C core in `c/` is written for a microcontroller
  such as an ESP32; the Python core could run on a Raspberry Pi.
- How alerts reach a person (phone notification, buzzer, both).
- Day/night temperature profiles and lighting schedule.
