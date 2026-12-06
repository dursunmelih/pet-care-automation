/* Temperature / humidity control with fail-safe behaviour
 * (port of controllers.py).
 *
 * Order of checks in pc_range_controller_step, from most to least severe:
 *   1. Is the reading trustworthy? (missing, stale, physically implausible)
 *      -> no: actuator OFF, critical alert.
 *   2. Is the value past the emergency maximum?
 *      -> yes: actuator OFF, critical alert (overrides normal control).
 *   3. Normal hysteresis control inside the target band.
 *
 * Why "off" is the fail-safe: with a broken sensor the controller is blind.
 * Leaving a heater on blind can overheat the habitat; switching it off lets
 * it drift toward room temperature while a human is alerted. Whether that is
 * the right default for a specific species must be checked when the animal
 * is chosen (see docs/design.md).
 *
 * Software cannot stop a relay that failed closed: a hardware thermostat or
 * thermal cut-off stays in series with any heater.
 *
 * TODO(species): confirm "heater off on sensor fault" is the safe default
 * for the chosen animal and the room it lives in.
 */
#ifndef PETCARE_CONTROLLER_H
#define PETCARE_CONTROLLER_H

#include <stdbool.h>
#include <stddef.h>

#include "petcare/alerts.h"
#include "petcare/config.h"
#include "petcare/hal.h"

#ifdef __cplusplus
extern "C" {
#endif

/* On below `low`, off above `high`, unchanged in between.
 *
 * A single threshold would make the relay click on/off every tick near the
 * set point. The gap between low and high prevents that.
 */
typedef struct {
    double low;
    double high;
    bool on;
} pc_hysteresis_t;

/* Returns false (and leaves *h unusable) if !(low < high). */
bool pc_hysteresis_init(pc_hysteresis_t *h, double low, double high);
bool pc_hysteresis_update(pc_hysteresis_t *h, double value);
void pc_hysteresis_reset(pc_hysteresis_t *h);

/* Which value a range controller handles; selects its alert codes
 * (TEMP_* or HUMIDITY_*). */
typedef enum {
    PC_RANGE_TEMP,
    PC_RANGE_HUMIDITY
} pc_range_kind_t;

/* Keeps one value in its target band by switching one actuator.
 * The actuator is assumed to RAISE the value (heater, mister). */
typedef struct {
    pc_range_kind_t kind;
    pc_range_limits_t limits;
    double max_age_s;
    pc_hysteresis_t hysteresis;
} pc_range_controller_t;

/* Returns false if the limits are invalid (see pc_range_limits_validate)
 * or max_age_s is not positive. */
bool pc_range_controller_init(pc_range_controller_t *c, pc_range_kind_t kind,
                              const pc_range_limits_t *limits, double max_age_s);

/* Is the reading trustworthy? Returns false if it is fine; otherwise true
 * and writes the reason ("no reading", "stale reading (61s old)",
 * "implausible value 85.0") to `why` (may be NULL). reading NULL = none. */
bool pc_reading_fault(const pc_reading_t *reading, double now, const pc_range_limits_t *limits,
                      double max_age_s, char *why, size_t why_size);

/* One control step. `reading` is NULL when the sensor gave no reading.
 * Returns whether the actuator should be on and appends the active alert
 * conditions (at most one) to `alerts`. */
bool pc_range_controller_step(pc_range_controller_t *c, const pc_reading_t *reading,
                              double now, pc_alert_list_t *alerts);

#ifdef __cplusplus
}
#endif

#endif
