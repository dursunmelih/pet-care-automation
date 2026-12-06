# Deployment plan

How the software goes from simulation to controlling a real habitat. Each
stage must run without problems before the next one starts. The animal moves
in only after stage 3 is stable.

| Stage | What runs | Who controls the heater | Exit criterion |
|---|---|---|---|
| 0. Simulation | `python -m petcare simulate` | nobody (simulated) | all tests pass (done) |
| 1. Bench test | device + sensors on a desk, no heater | nobody | readings stable for 3 days, faults detected when a sensor is unplugged |
| 2. Monitor only | device beside the enclosure | a commercial thermostat | readings match a reference thermometer for 2 weeks, alerts reach a phone |
| 3. Control with backup | device switches the heater | device, with a hardware thermostat/cut-off as upper limit | 4 weeks without unexplained alerts |
| 4. Feeding and filter | feeder and flow sensor added | same as 3 | feeder fires on time for 2 weeks |

## Hardware (proposed, not decided)

TODO(hardware): confirm each item when the enclosure type is known.

- **Controller board:** a Raspberry Pi. It runs the existing Python code
  directly, has Wi-Fi for alerts and Git for updates.
- **Temperature/humidity sensor:** a digital sensor (I2C) for air; a
  waterproof probe for water if it is an aquarium.
- **Switching the heater/mister:** mains voltage is dangerous. Prefer
  certified smart plugs or enclosed relay units over wiring mains by hand.
- **Hardware safety limit:** a commercial thermostat or thermal cut-off in
  series with the heater. Software cannot switch off a relay that failed
  closed (see `heater_stuck_on` in the simulator).
- **Feeder:** depends on the species' food. TODO(species)
- **Flow sensor:** only for an aquarium. TODO(species)

## Software steps

1. TODO(hardware): `hw_<board>.py` implementing `Sensor`, `Switch`, `Feeder`.
2. TODO(hardware): `python -m petcare run` command: real clock, real hardware,
   one cycle every few seconds, readings logged to `logs/`.
3. TODO(alerts): send critical alerts to a phone (a push-notification service
   or a chat bot).
4. Run as a system service so it starts on boot and restarts after a crash.
5. Updates: on the device, `git pull` then restart the service. Only commits
   whose tests pass on GitHub are deployed.

## What a person must still do

- Check the enclosure daily with a separate thermometer.
- Respond to critical alerts.
- Keep the hardware thermostat in place at all times.
