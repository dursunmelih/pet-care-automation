/* One control cycle across all subsystems (port of app.py, CareController).
 *
 * Typical use on the device (no dynamic memory; keep pc_care_t static or
 * global in the application, not on a small task stack):
 *
 *     static pc_care_t care;
 *     static pc_alert_list_t events;
 *     pc_care_init(&care, &config, &hardware, msg, sizeof msg);
 *     every few seconds:
 *         pc_care_tick(&care, now_s, day, second_of_day, &events);
 *
 * TODO(hardware): the device main loop (real clock, real hardware, one
 * cycle every few seconds, readings logged) does not exist yet; it plays
 * the role of a future "python -m petcare run" command.
 */
#ifndef PETCARE_CARE_H
#define PETCARE_CARE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "petcare/alerts.h"
#include "petcare/config.h"
#include "petcare/controller.h"
#include "petcare/feeding.h"
#include "petcare/filter_monitor.h"
#include "petcare/hal.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The devices. flow_sensor and pump are needed only when the filter is
 * enabled; leave their callbacks NULL otherwise. */
typedef struct {
    pc_sensor_t temp_sensor;
    pc_sensor_t humidity_sensor;
    pc_switch_t heater;
    pc_switch_t mister;
    pc_feeder_t feeder;
    pc_sensor_t flow_sensor;
    pc_switch_t pump;
} pc_hardware_t;

/* Snapshot after a cycle (the `status` dict in Python). A has_* flag that
 * is false means "no value" (None in Python, an empty cell in the CSV). */
typedef struct {
    bool has_temp_c;
    double temp_c;
    bool has_humidity_pct;
    double humidity_pct;
    bool has_heater_on;
    bool heater_on;
    bool has_mister_on;
    bool mister_on;
    bool has_pump_on;
    bool pump_on;
    bool has_flow_lph;
    double flow_lph;
    pc_alert_code_t active_alerts[PC_ALERT_CODE_COUNT]; /* sorted by name */
    size_t n_active_alerts;
} pc_status_t;

typedef struct {
    pc_config_t config;
    pc_hardware_t hw;
    pc_range_controller_t temperature;
    pc_range_controller_t humidity;
    pc_feeding_scheduler_t feeding;
    pc_filter_monitor_t filter;
    pc_alert_tracker_t tracker;
    pc_status_t status;
    pc_alert_list_t active; /* scratch space for one cycle */
} pc_care_t;

typedef enum {
    PC_CARE_OK = 0,
    PC_CARE_ERR_CONFIG,          /* profile failed pc_config_validate() */
    PC_CARE_ERR_HARDWARE,        /* a required callback is missing */
    PC_CARE_ERR_FILTER_HARDWARE  /* filter enabled but no pump/flow sensor */
} pc_care_error_t;

/* Copies config and hw into *care. Refuses an invalid profile or missing
 * hardware callbacks. msg (may be NULL) receives the reason. */
pc_care_error_t pc_care_init(pc_care_t *care, const pc_config_t *config,
                             const pc_hardware_t *hw, char *msg, size_t msg_size);

/* Run one cycle. now_s: controller clock in seconds (sensor timestamps use
 * the same clock). day / second_of_day: local calendar time for feeding
 * (see feeding.h). `events` is cleared, then receives the alert events of
 * this cycle (raised, cleared, one-shot). Returns false if an event did not
 * fit (should never happen with the documented maximums). */
bool pc_care_tick(pc_care_t *care, double now_s, int32_t day, int32_t second_of_day,
                  pc_alert_list_t *events);

#ifdef __cplusplus
}
#endif

#endif
