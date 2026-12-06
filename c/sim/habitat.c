/* Simulated habitat physics; port of HabitatModel in src/petcare/sim.py.
 * The expressions keep Python's order of operations so the results are
 * bit-for-bit the same (see the parity check in docs/design.md). */
#include "habitat.h"

pc_habitat_t pc_habitat_default(void)
{
    /* TODO(hardware): constants below are invented; once a real enclosure
     * exists, measure how fast it heats and cools and calibrate them. */
    pc_habitat_t h;
    h.temp_c = 24.0;
    h.humidity_pct = 55.0;
    h.room_temp_c = 22.0;
    h.room_humidity_pct = 45.0;
    h.heat_loss_per_s = 1.0 / 1800.0;     /* time constant 30 min */
    h.heater_c_per_s = 0.008;
    h.humidity_loss_per_s = 1.0 / 1200.0; /* time constant 20 min */
    h.mister_pct_per_s = 0.05;
    return h;
}

void pc_habitat_step(pc_habitat_t *h, double dt, bool heater_on, bool mister_on)
{
    double hum;
    h->temp_c += dt * ((h->room_temp_c - h->temp_c) * h->heat_loss_per_s
                       + (heater_on ? h->heater_c_per_s : 0.0));
    h->humidity_pct += dt * ((h->room_humidity_pct - h->humidity_pct) * h->humidity_loss_per_s
                             + (mister_on ? h->mister_pct_per_s : 0.0));
    /* min(100.0, max(0.0, humidity)) with Python's min/max semantics */
    hum = h->humidity_pct > 0.0 ? h->humidity_pct : 0.0;
    h->humidity_pct = hum < 100.0 ? hum : 100.0;
}
