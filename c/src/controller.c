/* Range controller with fail-safes; port of src/petcare/controllers.py. */
#include "petcare/controller.h"

#include "fmt.h"

bool pc_hysteresis_init(pc_hysteresis_t *h, double low, double high)
{
    h->low = low;
    h->high = high;
    h->on = false;
    return low < high; /* "low must be below high" (also false for NaN) */
}

bool pc_hysteresis_update(pc_hysteresis_t *h, double value)
{
    if (value < h->low) {
        h->on = true;
    } else if (value > h->high) {
        h->on = false;
    }
    return h->on;
}

void pc_hysteresis_reset(pc_hysteresis_t *h)
{
    h->on = false;
}

bool pc_range_controller_init(pc_range_controller_t *c, pc_range_kind_t kind,
                              const pc_range_limits_t *limits, double max_age_s)
{
    c->kind = kind;
    c->limits = *limits;
    c->max_age_s = max_age_s;
    if (!pc_hysteresis_init(&c->hysteresis, limits->target_low, limits->target_high)) {
        return false;
    }
    return pc_range_limits_validate(limits, NULL, NULL, 0) == PC_CONFIG_OK && max_age_s > 0.0;
}

bool pc_reading_fault(const pc_reading_t *reading, double now, const pc_range_limits_t *limits,
                      double max_age_s, char *why, size_t why_size)
{
    pc_strbuf_t sb;
    char dummy[1];

    if (why == NULL || why_size == 0) {
        why = dummy;
        why_size = sizeof dummy;
    }
    pc_sb_init(&sb, why, why_size);

    if (reading == NULL) {
        pc_sb_str(&sb, "no reading");
        return true;
    }
    /* Python: now - timestamp > max_age. Written as !(... <= ...) so that a
     * NaN timestamp also counts as stale instead of slipping through. */
    if (!(now - reading->timestamp <= max_age_s)) {
        pc_sb_str(&sb, "stale reading (");
        pc_sb_fixed(&sb, now - reading->timestamp, 0);
        pc_sb_str(&sb, "s old)");
        return true;
    }
    /* NaN fails both comparisons and is reported as implausible. */
    if (!(limits->plausible_min <= reading->value && reading->value <= limits->plausible_max)) {
        pc_sb_str(&sb, "implausible value ");
        pc_sb_fixed(&sb, reading->value, 1);
        return true;
    }
    return false;
}

static pc_alert_code_t code_for(pc_range_kind_t kind, pc_alert_code_t temp_code)
{
    if (kind == PC_RANGE_TEMP) {
        return temp_code;
    }
    switch (temp_code) {
    case PC_ALERT_TEMP_SENSOR_FAULT: return PC_ALERT_HUMIDITY_SENSOR_FAULT;
    case PC_ALERT_TEMP_TOO_HIGH: return PC_ALERT_HUMIDITY_TOO_HIGH;
    default: return PC_ALERT_HUMIDITY_TOO_LOW;
    }
}

bool pc_range_controller_step(pc_range_controller_t *c, const pc_reading_t *reading,
                              double now, pc_alert_list_t *alerts)
{
    pc_alert_t alert;
    pc_strbuf_t sb;
    double value;

    /* 1. trustworthy reading? */
    if (pc_reading_fault(reading, now, &c->limits, c->max_age_s, alert.message,
                         sizeof alert.message)) {
        char why[PC_ALERT_MSG_MAX];
        pc_hysteresis_reset(&c->hysteresis);
        pc_sb_init(&sb, why, sizeof why);
        pc_sb_str(&sb, alert.message);
        pc_alert_set(&alert, PC_LEVEL_CRITICAL, code_for(c->kind, PC_ALERT_TEMP_SENSOR_FAULT),
                     why, now);
        pc_alert_list_push(alerts, &alert);
        return false;
    }

    /* 2. emergency maximum: actuator forced off */
    value = reading->value;
    if (c->limits.has_hard_max && value >= c->limits.hard_max) {
        pc_hysteresis_reset(&c->hysteresis);
        pc_alert_set(&alert, PC_LEVEL_CRITICAL, code_for(c->kind, PC_ALERT_TEMP_TOO_HIGH), NULL, now);
        pc_sb_init(&sb, alert.message, sizeof alert.message);
        pc_sb_fixed(&sb, value, 1);
        pc_sb_str(&sb, " >= ");
        pc_sb_repr(&sb, c->limits.hard_max);
        pc_alert_list_push(alerts, &alert);
        return false;
    }

    /* 3. emergency minimum only alerts; normal control keeps heating */
    if (c->limits.has_hard_min && value <= c->limits.hard_min) {
        pc_alert_set(&alert, PC_LEVEL_CRITICAL, code_for(c->kind, PC_ALERT_TEMP_TOO_LOW), NULL, now);
        pc_sb_init(&sb, alert.message, sizeof alert.message);
        pc_sb_fixed(&sb, value, 1);
        pc_sb_str(&sb, " <= ");
        pc_sb_repr(&sb, c->limits.hard_min);
        pc_alert_list_push(alerts, &alert);
    }
    return pc_hysteresis_update(&c->hysteresis, value);
}
