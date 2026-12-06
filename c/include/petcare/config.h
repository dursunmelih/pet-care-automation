/* Habitat profile and its validation (port of src/petcare/config.py).
 *
 * The device has no TOML parser, so a profile is a C struct filled in at
 * compile time (see profiles/profile_example.h). pc_config_validate() applies
 * every rule that config.py applies while loading config/example.toml.
 *
 * There are no hidden defaults: every field must be set in the profile.
 * (config.py has defaults for a few optional keys; the example profile sets
 * them explicitly to the same values.)
 */
#ifndef PETCARE_CONFIG_H
#define PETCARE_CONFIG_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Maximum number of feeding slots per day. */
#define PC_MAX_FEEDING_TIMES 8

/* Recommended size for the message buffer of the validate functions. */
#define PC_CONFIG_MSG_MAX 96

/* Limits for one measured value (temperature or humidity).
 *
 * plausible_min/max: readings outside this band are treated as sensor faults.
 * target_low/high:   the controller keeps the value inside this band.
 * hard_min/max:      emergency thresholds; crossing them raises a critical
 *                    alert (hard_max also forces the actuator off).
 *                    Only used when has_hard_min / has_hard_max is true.
 */
typedef struct {
    double target_low;
    double target_high;
    double plausible_min;
    double plausible_max;
    bool has_hard_min;
    double hard_min;
    bool has_hard_max;
    double hard_max;
} pc_range_limits_t;

typedef struct {
    int hour;   /* 0..23 */
    int minute; /* 0..59 */
} pc_time_of_day_t;

typedef struct {
    pc_time_of_day_t times[PC_MAX_FEEDING_TIMES];
    size_t n_times;    /* how many entries of times[] are used */
    int portions;      /* per slot, >= 1 */
    int grace_minutes; /* a slot missed by more than this is skipped, not fed late */
} pc_feeding_config_t;

typedef struct {
    bool enabled;
    double min_flow_lph;
    double no_flow_alert_after_s;
} pc_filter_config_t;

typedef struct {
    const char *profile_name;
    const char *note;
    pc_range_limits_t temperature;
    pc_range_limits_t humidity;
    pc_feeding_config_t feeding;
    pc_filter_config_t filter;
    double sensor_max_age_s; /* a reading older than this counts as a fault */
} pc_config_t;

typedef enum {
    PC_CONFIG_OK = 0,
    PC_CONFIG_ERR_MISSING,        /* missing value or section */
    PC_CONFIG_ERR_RANGE,          /* range limits inconsistent */
    PC_CONFIG_ERR_FEEDING_TIME,   /* time is not a valid HH:MM */
    PC_CONFIG_ERR_DUPLICATE_TIME, /* the same feeding time twice */
    PC_CONFIG_ERR_TOO_MANY_TIMES, /* n_times > PC_MAX_FEEDING_TIMES */
    PC_CONFIG_ERR_PORTIONS,       /* portions < 1 */
    PC_CONFIG_ERR_MAX_AGE         /* sensor_max_age_s not positive */
} pc_config_error_t;

/* Checks one range (the rules of RangeLimits.__post_init__):
 *   plausible_min <= target_low < target_high <= plausible_max
 *   target_high < hard_max <= plausible_max      (if has_hard_max)
 *   plausible_min <= hard_min < target_low       (if has_hard_min)
 * `section` ("temperature", "humidity" or NULL) prefixes the message.
 * msg may be NULL; otherwise it receives a '\0'-terminated explanation
 * (empty when OK). */
pc_config_error_t pc_range_limits_validate(const pc_range_limits_t *limits,
                                           const char *section,
                                           char *msg, size_t msg_size);

/* Checks a whole profile. Returns PC_CONFIG_OK or the first error found,
 * in the same order as config.py checks them. */
pc_config_error_t pc_config_validate(const pc_config_t *config,
                                     char *msg, size_t msg_size);

/* Short name of an error code, e.g. "PC_CONFIG_ERR_RANGE". */
const char *pc_config_error_name(pc_config_error_t err);

#ifdef __cplusplus
}
#endif

#endif
