/* Aquarium filter monitoring via a flow sensor (port of filter_monitor.py).
 *
 * The pump is commanded on; this module checks that water actually moves.
 * A short dip (e.g. while cleaning) is tolerated; flow below the minimum for
 * longer than `no_flow_alert_after_s` raises a critical alert (clogged
 * filter, dead pump, unplugged cable).
 *
 * TODO(species): only used if the habitat is an aquarium.
 * TODO(hardware): min_flow_lph depends on the pump and flow sensor.
 */
#ifndef PETCARE_FILTER_MONITOR_H
#define PETCARE_FILTER_MONITOR_H

#include <stdbool.h>

#include "petcare/alerts.h"
#include "petcare/config.h"
#include "petcare/hal.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    pc_filter_config_t config;
    double max_age_s;
    bool low;          /* flow has been low since low_since */
    double low_since;
} pc_filter_monitor_t;

void pc_filter_monitor_init(pc_filter_monitor_t *m, const pc_filter_config_t *config,
                            double max_age_s);

/* One step. `reading` NULL = no reading. Appends active conditions
 * (FLOW_SENSOR_FAULT warning or FILTER_NO_FLOW critical) to `alerts`. */
void pc_filter_monitor_step(pc_filter_monitor_t *m, const pc_reading_t *reading, double now,
                            bool pump_on, pc_alert_list_t *alerts);

#ifdef __cplusplus
}
#endif

#endif
