/* Simulated hardware, fault injection and simulation run (host only;
 * port of src/petcare/sim.py). Uses the real control core (pc_care_*)
 * against the habitat model in habitat.h. */
#ifndef PETCARE_SIM_SIM_H
#define PETCARE_SIM_SIM_H

#include <stdbool.h>
#include <stddef.h>

#include "petcare/alerts.h"
#include "petcare/config.h"
#include "simtime.h"

typedef enum {
    PC_FAULT_TEMP_SENSOR_DEAD,
    PC_FAULT_HEATER_STUCK_ON,     /* welded relay: commands are ignored */
    PC_FAULT_FILTER_CLOGGED,
    PC_FAULT_HUMIDITY_SENSOR_DEAD,
    PC_FAULT_KIND_COUNT
} pc_fault_kind_t;

typedef struct {
    pc_fault_kind_t kind;
    double at_s; /* seconds after the start of the simulation */
} pc_fault_t;

/* "temp_sensor_dead", "heater_stuck_on", "filter_clogged", "humidity_sensor_dead" */
const char *pc_fault_kind_name(pc_fault_kind_t kind);
/* Returns false for an unknown name. */
bool pc_fault_kind_parse(const char *name, pc_fault_kind_t *kind);

typedef struct {
    double hours;
    double dt;                 /* seconds per control cycle */
    pc_sim_datetime_t start;
    const pc_fault_t *faults;
    size_t n_faults;
    const char *log_path;      /* NULL: no CSV log */
    double log_every_s;
} pc_sim_options_t;

/* Python defaults: dt 10 s, start 2026-01-01 08:00, log every 60 s. */
void pc_sim_options_default(pc_sim_options_t *options, double hours);

typedef struct {
    double at;
    int portions;
} pc_sim_feeding_t;

typedef struct {
    pc_sim_datetime_t start;
    double duration_s;
    double temp_in_target;
    double humidity_in_target;
    double temp_min;
    double temp_max;
    pc_sim_feeding_t *feedings;  /* heap: free with pc_sim_result_free */
    size_t n_feedings;
    pc_alert_t *events;          /* heap: free with pc_sim_result_free */
    size_t n_events;
    bool heater_commanded_after; /* what software asked for at the end */
    bool heater_actual_after;    /* what the (simulated) relay did */
} pc_sim_result_t;

typedef enum {
    PC_SIM_OK = 0,
    PC_SIM_ERR_CONFIG,  /* profile invalid / care init failed */
    PC_SIM_ERR_LOG,     /* CSV file could not be opened */
    PC_SIM_ERR_NOMEM
} pc_sim_error_t;

/* Run a simulation. On success *result must be freed with
 * pc_sim_result_free(). msg (may be NULL) receives an error reason. */
pc_sim_error_t pc_sim_run(const pc_config_t *config, const pc_sim_options_t *options,
                          pc_sim_result_t *result, char *msg, size_t msg_size);

void pc_sim_result_free(pc_sim_result_t *result);

/* How many critical events with this code (result.critical_codes.count). */
size_t pc_sim_count_critical(const pc_sim_result_t *result, pc_alert_code_t code);
bool pc_sim_any_critical(const pc_sim_result_t *result);

#endif
