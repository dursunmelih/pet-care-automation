/* Simulation run; port of src/petcare/sim.py. Host only: uses malloc for
 * the event and feeding lists (the control core itself never does). */
#include "sim.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "datalog.h"
#include "habitat.h"
#include "petcare/care.h"

static const char *const FAULT_NAMES[PC_FAULT_KIND_COUNT] = {
    "temp_sensor_dead", "heater_stuck_on", "filter_clogged", "humidity_sensor_dead",
};

const char *pc_fault_kind_name(pc_fault_kind_t kind)
{
    if ((int)kind < 0 || kind >= PC_FAULT_KIND_COUNT) {
        return "unknown";
    }
    return FAULT_NAMES[kind];
}

bool pc_fault_kind_parse(const char *name, pc_fault_kind_t *kind)
{
    int i;
    for (i = 0; i < PC_FAULT_KIND_COUNT; i++) {
        if (strcmp(name, FAULT_NAMES[i]) == 0) {
            *kind = (pc_fault_kind_t)i;
            return true;
        }
    }
    return false;
}

void pc_sim_options_default(pc_sim_options_t *o, double hours)
{
    o->hours = hours;
    o->dt = 10.0;
    o->start.year = 2026;
    o->start.month = 1;
    o->start.day = 1;
    o->start.hour = 8;
    o->start.minute = 0;
    o->start.second = 0;
    o->faults = NULL;
    o->n_faults = 0;
    o->log_path = NULL;
    o->log_every_s = 60.0;
}

/* --- simulated hardware (SimSensor, SimSwitch, SimFeeder) --------------- */

typedef struct {
    bool on;
    bool stuck_on; /* models a welded relay: commands are ignored */
} sim_switch_t;

typedef struct {
    double now; /* Clock */
    pc_habitat_t habitat;
    bool temp_dead;
    bool hum_dead;
    bool clogged;
    sim_switch_t heater, mister, pump;
    pc_sim_feeding_t *feedings;
    size_t n_feedings, cap_feedings;
    bool out_of_memory;
} sim_world_t;

static bool sim_read_temp(void *ctx, pc_reading_t *out)
{
    sim_world_t *w = (sim_world_t *)ctx;
    if (w->temp_dead) {
        return false;
    }
    out->value = w->habitat.temp_c;
    out->timestamp = w->now;
    return true;
}

static bool sim_read_humidity(void *ctx, pc_reading_t *out)
{
    sim_world_t *w = (sim_world_t *)ctx;
    if (w->hum_dead) {
        return false;
    }
    out->value = w->habitat.humidity_pct;
    out->timestamp = w->now;
    return true;
}

static bool switch_is_on(const sim_switch_t *s)
{
    return s->on || s->stuck_on;
}

static bool sim_read_flow(void *ctx, pc_reading_t *out)
{
    sim_world_t *w = (sim_world_t *)ctx;
    out->value = (w->clogged || !switch_is_on(&w->pump)) ? 0.0 : 400.0;
    out->timestamp = w->now;
    return true;
}

static void sim_set(void *ctx, bool on)
{
    ((sim_switch_t *)ctx)->on = on;
}

static bool sim_is_on(void *ctx)
{
    return switch_is_on((sim_switch_t *)ctx);
}

static void sim_dispense(void *ctx, int portions)
{
    sim_world_t *w = (sim_world_t *)ctx;
    if (w->n_feedings == w->cap_feedings) {
        size_t cap = w->cap_feedings ? 2 * w->cap_feedings : 16;
        pc_sim_feeding_t *p = (pc_sim_feeding_t *)realloc(w->feedings, cap * sizeof *p);
        if (p == NULL) {
            w->out_of_memory = true;
            return;
        }
        w->feedings = p;
        w->cap_feedings = cap;
    }
    w->feedings[w->n_feedings].at = w->now;
    w->feedings[w->n_feedings].portions = portions;
    w->n_feedings++;
}

/* --- run ---------------------------------------------------------------- */

static bool append_events(pc_sim_result_t *r, size_t *cap, const pc_alert_list_t *events)
{
    size_t i;
    for (i = 0; i < events->count; i++) {
        if (r->n_events == *cap) {
            size_t new_cap = *cap ? 2 * *cap : 16;
            pc_alert_t *p = (pc_alert_t *)realloc(r->events, new_cap * sizeof *p);
            if (p == NULL) {
                return false;
            }
            r->events = p;
            *cap = new_cap;
        }
        r->events[r->n_events++] = events->items[i];
    }
    return true;
}

static void apply_fault(sim_world_t *w, pc_fault_kind_t kind)
{
    switch (kind) {
    case PC_FAULT_TEMP_SENSOR_DEAD: w->temp_dead = true; break;
    case PC_FAULT_HUMIDITY_SENSOR_DEAD: w->hum_dead = true; break;
    case PC_FAULT_HEATER_STUCK_ON: w->heater.stuck_on = true; break;
    case PC_FAULT_FILTER_CLOGGED: w->clogged = true; break;
    case PC_FAULT_KIND_COUNT: break;
    }
}

static void set_msg(char *msg, size_t size, const char *text)
{
    if (msg != NULL && size > 0) {
        snprintf(msg, size, "%s", text);
    }
}

pc_sim_error_t pc_sim_run(const pc_config_t *config, const pc_sim_options_t *opt,
                          pc_sim_result_t *r, char *msg, size_t msg_size)
{
    /* large structs: static would be shared between runs, so use the heap */
    sim_world_t *w = NULL;
    pc_care_t *care = NULL;
    pc_alert_list_t *events = NULL;
    pc_fault_t *pending = NULL;
    pc_hardware_t hw;
    pc_csv_logger_t logger = {NULL};
    bool logging = opt->log_path != NULL;
    size_t cap_events = 0, next_fault = 0, i, j;
    long long steps, step;
    long long temp_ok = 0, hum_ok = 0;
    double next_log = 0.0;
    int64_t start_epoch = pc_sim_to_epoch(&opt->start);
    pc_sim_error_t err = PC_SIM_OK;

    memset(r, 0, sizeof *r);
    r->start = opt->start;
    set_msg(msg, msg_size, "");

    w = (sim_world_t *)calloc(1, sizeof *w);
    care = (pc_care_t *)calloc(1, sizeof *care);
    events = (pc_alert_list_t *)calloc(1, sizeof *events);
    pending = (pc_fault_t *)calloc(opt->n_faults + 1, sizeof *pending);
    if (w == NULL || care == NULL || events == NULL || pending == NULL) {
        err = PC_SIM_ERR_NOMEM;
        goto done;
    }
    w->habitat = pc_habitat_default();

    memset(&hw, 0, sizeof hw);
    hw.temp_sensor.read = sim_read_temp;
    hw.temp_sensor.ctx = w;
    hw.humidity_sensor.read = sim_read_humidity;
    hw.humidity_sensor.ctx = w;
    hw.heater.set = sim_set;
    hw.heater.is_on = sim_is_on;
    hw.heater.ctx = &w->heater;
    hw.mister.set = sim_set;
    hw.mister.is_on = sim_is_on;
    hw.mister.ctx = &w->mister;
    hw.feeder.dispense = sim_dispense;
    hw.feeder.ctx = w;
    if (config->filter.enabled) {
        hw.flow_sensor.read = sim_read_flow;
        hw.flow_sensor.ctx = w;
        hw.pump.set = sim_set;
        hw.pump.is_on = sim_is_on;
        hw.pump.ctx = &w->pump;
    }
    if (pc_care_init(care, config, &hw, msg, msg_size) != PC_CARE_OK) {
        err = PC_SIM_ERR_CONFIG;
        goto done;
    }

    /* sorted(faults, key=at_s): stable insertion sort */
    for (i = 0; i < opt->n_faults; i++) {
        pc_fault_t f = opt->faults[i];
        j = i;
        while (j > 0 && pending[j - 1].at_s > f.at_s) {
            pending[j] = pending[j - 1];
            j--;
        }
        pending[j] = f;
    }

    if (logging && !pc_csv_logger_open(&logger, opt->log_path)) {
        set_msg(msg, msg_size, "cannot open the log file");
        err = PC_SIM_ERR_LOG;
        goto done;
    }

    steps = (long long)(opt->hours * 3600 / opt->dt); /* int() truncates like the cast */
    r->temp_min = r->temp_max = w->habitat.temp_c;

    for (step = 0; step < steps; step++) {
        int64_t now_epoch;
        int32_t day, second_of_day;
        double t;

        while (next_fault < opt->n_faults && pending[next_fault].at_s <= w->now) {
            apply_fault(w, pending[next_fault++].kind);
        }

        now_epoch = start_epoch + (int64_t)floor(w->now);
        pc_sim_split_day(now_epoch, &day, &second_of_day);
        pc_care_tick(care, w->now, day, second_of_day, events);
        if (!append_events(r, &cap_events, events) || w->out_of_memory) {
            err = PC_SIM_ERR_NOMEM;
            goto done;
        }
        if (logging && w->now >= next_log) {
            pc_sim_datetime_t when = pc_sim_from_epoch(now_epoch);
            pc_csv_logger_write(&logger, &when, &care->status);
            next_log += opt->log_every_s;
        }
        pc_habitat_step(&w->habitat, opt->dt, switch_is_on(&w->heater), switch_is_on(&w->mister));
        w->now += opt->dt;

        t = w->habitat.temp_c;
        if (t < r->temp_min) {
            r->temp_min = t;
        }
        if (t > r->temp_max) {
            r->temp_max = t;
        }
        temp_ok += config->temperature.target_low <= t && t <= config->temperature.target_high;
        hum_ok += config->humidity.target_low <= w->habitat.humidity_pct &&
                  w->habitat.humidity_pct <= config->humidity.target_high;
    }

    r->duration_s = (double)steps * opt->dt;
    r->temp_in_target = steps ? (double)temp_ok / (double)steps : 0.0;
    r->humidity_in_target = steps ? (double)hum_ok / (double)steps : 0.0;
    r->feedings = w->feedings;
    r->n_feedings = w->n_feedings;
    w->feedings = NULL;
    r->heater_commanded_after = w->heater.on;
    r->heater_actual_after = switch_is_on(&w->heater);

done:
    if (logging) {
        pc_csv_logger_close(&logger);
    }
    if (err != PC_SIM_OK) {
        if (err == PC_SIM_ERR_NOMEM) {
            set_msg(msg, msg_size, "out of memory");
        }
        pc_sim_result_free(r);
    }
    if (w != NULL) {
        free(w->feedings);
    }
    free(w);
    free(care);
    free(events);
    free(pending);
    return err;
}

void pc_sim_result_free(pc_sim_result_t *r)
{
    free(r->feedings);
    free(r->events);
    r->feedings = NULL;
    r->events = NULL;
    r->n_feedings = 0;
    r->n_events = 0;
}

size_t pc_sim_count_critical(const pc_sim_result_t *r, pc_alert_code_t code)
{
    size_t i, n = 0;
    for (i = 0; i < r->n_events; i++) {
        if (r->events[i].level == PC_LEVEL_CRITICAL && !r->events[i].resolved &&
            r->events[i].code == code) {
            n++;
        }
    }
    return n;
}

bool pc_sim_any_critical(const pc_sim_result_t *r)
{
    size_t i;
    for (i = 0; i < r->n_events; i++) {
        if (r->events[i].level == PC_LEVEL_CRITICAL) {
            return true;
        }
    }
    return false;
}
