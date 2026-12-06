/* Alerts and edge-triggered alert tracking (port of alerts.py).
 *
 * Alert codes are an enum; pc_alert_code_name() gives the same strings the
 * Python code uses (TEMP_SENSOR_FAULT, ..., *_RESOLVED), so logs and the
 * simulator print identical codes.
 *
 * No dynamic memory: alert lists are fixed-size arrays (see the maximums).
 */
#ifndef PETCARE_ALERTS_H
#define PETCARE_ALERTS_H

#include <stdbool.h>
#include <stddef.h>

#include "petcare/config.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PC_LEVEL_INFO,
    PC_LEVEL_WARNING,
    PC_LEVEL_CRITICAL
} pc_level_t;

typedef enum {
    PC_ALERT_TEMP_SENSOR_FAULT,
    PC_ALERT_TEMP_TOO_HIGH,
    PC_ALERT_TEMP_TOO_LOW,
    PC_ALERT_HUMIDITY_SENSOR_FAULT,
    PC_ALERT_HUMIDITY_TOO_HIGH,
    PC_ALERT_HUMIDITY_TOO_LOW,
    PC_ALERT_FILTER_NO_FLOW,
    PC_ALERT_FLOW_SENSOR_FAULT,
    PC_ALERT_MISSED_FEEDING,
    PC_ALERT_CODE_COUNT
} pc_alert_code_t;

/* Longest message incl. '\0'; longer messages are cut off. */
#define PC_ALERT_MSG_MAX 80

/* Capacity of one alert list. One cycle produces at most one raise and one
 * clear per code plus one MISSED_FEEDING per feeding slot. */
#define PC_ALERT_LIST_MAX (2 * PC_ALERT_CODE_COUNT + PC_MAX_FEEDING_TIMES)

typedef struct {
    pc_level_t level;
    pc_alert_code_t code;
    bool resolved;   /* true: the "<CODE>_RESOLVED" event (level INFO) */
    char message[PC_ALERT_MSG_MAX];
    double at;       /* seconds, controller clock */
} pc_alert_t;

typedef struct {
    pc_alert_t items[PC_ALERT_LIST_MAX];
    size_t count;
    size_t dropped;  /* alerts that did not fit (should stay 0) */
} pc_alert_list_t;

/* "info", "warning", "critical" (as Level.value in Python). */
const char *pc_level_name(pc_level_t level);

/* "TEMP_SENSOR_FAULT", ...; with resolved=true "TEMP_SENSOR_FAULT_RESOLVED". */
const char *pc_alert_code_name(pc_alert_code_t code, bool resolved);

/* Code string of an alert, including the _RESOLVED suffix if it applies. */
const char *pc_alert_name(const pc_alert_t *alert);

void pc_alert_list_clear(pc_alert_list_t *list);

/* Append a copy. Returns false (and counts it in `dropped`) when full. */
bool pc_alert_list_push(pc_alert_list_t *list, const pc_alert_t *alert);

/* Append `src` to `dst`; returns false if something was dropped. */
bool pc_alert_list_extend(pc_alert_list_t *dst, const pc_alert_list_t *src);

/* Fill an alert. `message` may be NULL. */
void pc_alert_set(pc_alert_t *alert, pc_level_t level, pc_alert_code_t code,
                  const char *message, double at);

/* Turns "currently active" conditions into raise/clear events.
 *
 * Controllers report every condition on every tick. Without this, a sensor
 * fault would produce one alert every 10 seconds. The tracker reports a
 * condition once when it starts and once when it clears.
 */
typedef struct {
    pc_alert_t active[PC_ALERT_CODE_COUNT]; /* in the order they were reported */
    size_t count;
} pc_alert_tracker_t;

void pc_alert_tracker_init(pc_alert_tracker_t *tracker);

/* `current`: the conditions active now. Appends events to `events`
 * (new conditions first, in the order given, then *_RESOLVED ones).
 * If a code appears twice in `current`, the later alert wins (like the
 * Python dict). Returns false if `events` overflowed. */
bool pc_alert_tracker_update(pc_alert_tracker_t *tracker, const pc_alert_list_t *current,
                             double now, pc_alert_list_t *events);

bool pc_alert_tracker_is_active(const pc_alert_tracker_t *tracker, pc_alert_code_t code);

/* Active codes sorted by name (as sorted(tracker.active) in Python).
 * `out` must have room for PC_ALERT_CODE_COUNT entries; returns the count. */
size_t pc_alert_tracker_sorted_codes(const pc_alert_tracker_t *tracker, pc_alert_code_t *out);

#ifdef __cplusplus
}
#endif

#endif
