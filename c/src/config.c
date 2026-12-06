/* Profile validation; port of the checks in src/petcare/config.py. */
#include "petcare/config.h"

#include "fmt.h"

static pc_config_error_t fail(pc_config_error_t err, const char *section,
                              const char *text, char *msg, size_t msg_size)
{
    pc_strbuf_t sb;
    if (msg != NULL && msg_size > 0) {
        pc_sb_init(&sb, msg, msg_size);
        if (section != NULL) {
            pc_sb_str(&sb, section);
            pc_sb_str(&sb, ": ");
        }
        pc_sb_str(&sb, text);
    }
    return err;
}

static pc_config_error_t ok(char *msg, size_t msg_size)
{
    if (msg != NULL && msg_size > 0) {
        msg[0] = '\0';
    }
    return PC_CONFIG_OK;
}

/* The conditions are written as !(a <= b ...) on purpose: a NaN in the
 * profile makes the comparison false and is therefore rejected. */
pc_config_error_t pc_range_limits_validate(const pc_range_limits_t *l,
                                           const char *section,
                                           char *msg, size_t msg_size)
{
    if (!(l->plausible_min <= l->target_low && l->target_low < l->target_high &&
          l->target_high <= l->plausible_max)) {
        return fail(PC_CONFIG_ERR_RANGE, section,
                    "expected plausible_min <= target_low < target_high <= plausible_max",
                    msg, msg_size);
    }
    if (l->has_hard_max && !(l->target_high < l->hard_max && l->hard_max <= l->plausible_max)) {
        return fail(PC_CONFIG_ERR_RANGE, section,
                    "hard_max must be above target_high and within plausible range",
                    msg, msg_size);
    }
    if (l->has_hard_min && !(l->plausible_min <= l->hard_min && l->hard_min < l->target_low)) {
        return fail(PC_CONFIG_ERR_RANGE, section,
                    "hard_min must be below target_low and within plausible range",
                    msg, msg_size);
    }
    return ok(msg, msg_size);
}

/* A section left out of a designated initializer is all zeros. config.py
 * reports a missing TOML section; this is the C equivalent. */
static bool range_is_missing(const pc_range_limits_t *l)
{
    return l->target_low == 0.0 && l->target_high == 0.0 &&
           l->plausible_min == 0.0 && l->plausible_max == 0.0;
}

static pc_config_error_t check_range(const pc_range_limits_t *l, const char *section,
                                     char *msg, size_t msg_size)
{
    if (range_is_missing(l)) {
        pc_strbuf_t sb;
        if (msg != NULL && msg_size > 0) {
            pc_sb_init(&sb, msg, msg_size);
            pc_sb_str(&sb, "missing section [");
            pc_sb_str(&sb, section);
            pc_sb_str(&sb, "]");
        }
        return PC_CONFIG_ERR_MISSING;
    }
    return pc_range_limits_validate(l, section, msg, msg_size);
}

static pc_config_error_t check_feeding(const pc_feeding_config_t *f, char *msg, size_t msg_size)
{
    size_t i, j;
    pc_strbuf_t sb;

    if (f->n_times > PC_MAX_FEEDING_TIMES) {
        return fail(PC_CONFIG_ERR_TOO_MANY_TIMES, NULL,
                    "too many feeding times (raise PC_MAX_FEEDING_TIMES)", msg, msg_size);
    }
    for (i = 0; i < f->n_times; i++) {
        const pc_time_of_day_t *t = &f->times[i];
        if (t->hour < 0 || t->hour > 23 || t->minute < 0 || t->minute > 59) {
            if (msg != NULL && msg_size > 0) {
                pc_sb_init(&sb, msg, msg_size);
                pc_sb_str(&sb, "invalid feeding time '");
                pc_sb_2digits(&sb, t->hour);
                pc_sb_str(&sb, ":");
                pc_sb_2digits(&sb, t->minute);
                pc_sb_str(&sb, "', expected HH:MM");
            }
            return PC_CONFIG_ERR_FEEDING_TIME;
        }
    }
    for (i = 0; i < f->n_times; i++) {
        for (j = i + 1; j < f->n_times; j++) {
            if (f->times[i].hour == f->times[j].hour && f->times[i].minute == f->times[j].minute) {
                return fail(PC_CONFIG_ERR_DUPLICATE_TIME, NULL, "duplicate feeding times",
                            msg, msg_size);
            }
        }
    }
    if (f->portions < 1) {
        return fail(PC_CONFIG_ERR_PORTIONS, NULL, "feeding.portions must be a positive integer",
                    msg, msg_size);
    }
    return PC_CONFIG_OK;
}

pc_config_error_t pc_config_validate(const pc_config_t *c, char *msg, size_t msg_size)
{
    pc_config_error_t err;

    if (c == NULL) {
        return fail(PC_CONFIG_ERR_MISSING, NULL, "no profile given", msg, msg_size);
    }
    err = check_range(&c->temperature, "temperature", msg, msg_size);
    if (err != PC_CONFIG_OK) {
        return err;
    }
    err = check_range(&c->humidity, "humidity", msg, msg_size);
    if (err != PC_CONFIG_OK) {
        return err;
    }
    err = check_feeding(&c->feeding, msg, msg_size);
    if (err != PC_CONFIG_OK) {
        return err;
    }
    /* Python: max_age <= 0 is rejected. Written as !(x > 0) so NaN is
     * rejected too: a NaN age limit would never report a stale reading. */
    if (!(c->sensor_max_age_s > 0.0)) {
        return fail(PC_CONFIG_ERR_MAX_AGE, NULL, "sensors.max_age_s must be positive",
                    msg, msg_size);
    }
    if (c->profile_name == NULL) {
        return fail(PC_CONFIG_ERR_MISSING, NULL, "missing 'name' in [profile]", msg, msg_size);
    }
    return ok(msg, msg_size);
}

const char *pc_config_error_name(pc_config_error_t err)
{
    switch (err) {
    case PC_CONFIG_OK: return "PC_CONFIG_OK";
    case PC_CONFIG_ERR_MISSING: return "PC_CONFIG_ERR_MISSING";
    case PC_CONFIG_ERR_RANGE: return "PC_CONFIG_ERR_RANGE";
    case PC_CONFIG_ERR_FEEDING_TIME: return "PC_CONFIG_ERR_FEEDING_TIME";
    case PC_CONFIG_ERR_DUPLICATE_TIME: return "PC_CONFIG_ERR_DUPLICATE_TIME";
    case PC_CONFIG_ERR_TOO_MANY_TIMES: return "PC_CONFIG_ERR_TOO_MANY_TIMES";
    case PC_CONFIG_ERR_PORTIONS: return "PC_CONFIG_ERR_PORTIONS";
    case PC_CONFIG_ERR_MAX_AGE: return "PC_CONFIG_ERR_MAX_AGE";
    }
    return "PC_CONFIG_ERR_UNKNOWN";
}
