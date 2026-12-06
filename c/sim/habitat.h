/* Simulated habitat physics (host only; port of HabitatModel in sim.py).
 *
 * The physics is deliberately simple (first-order drift toward room
 * conditions plus a constant push from each actuator). It is good enough to
 * exercise the control logic and the failure paths; it is not a model of a
 * real enclosure.
 */
#ifndef PETCARE_SIM_HABITAT_H
#define PETCARE_SIM_HABITAT_H

#include <stdbool.h>

typedef struct {
    double temp_c;
    double humidity_pct;
    double room_temp_c;
    double room_humidity_pct;
    double heat_loss_per_s;
    double heater_c_per_s;
    double humidity_loss_per_s;
    double mister_pct_per_s;
} pc_habitat_t;

/* Same starting values and constants as the Python HabitatModel. */
pc_habitat_t pc_habitat_default(void);

void pc_habitat_step(pc_habitat_t *h, double dt, bool heater_on, bool mister_on);

#endif
