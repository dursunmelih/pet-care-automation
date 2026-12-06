# Design notes

## Separation of logic and hardware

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

## Open questions

- Species, enclosure type (terrarium or aquarium) and its care values.
- Hardware platform (Raspberry Pi with Python is the default assumption,
  since the core is Python).
- How alerts reach a person (phone notification, buzzer, both).
- Day/night temperature profiles and lighting schedule.
