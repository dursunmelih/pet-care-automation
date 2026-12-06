/* Alerts and AlertTracker; port of src/petcare/alerts.py. */
#include "petcare/alerts.h"

#include <string.h>

#include "fmt.h"

static const char *const CODE_NAMES[PC_ALERT_CODE_COUNT] = {
    "TEMP_SENSOR_FAULT",
    "TEMP_TOO_HIGH",
    "TEMP_TOO_LOW",
    "HUMIDITY_SENSOR_FAULT",
    "HUMIDITY_TOO_HIGH",
    "HUMIDITY_TOO_LOW",
    "FILTER_NO_FLOW",
    "FLOW_SENSOR_FAULT",
    "MISSED_FEEDING",
};

static const char *const RESOLVED_NAMES[PC_ALERT_CODE_COUNT] = {
    "TEMP_SENSOR_FAULT_RESOLVED",
    "TEMP_TOO_HIGH_RESOLVED",
    "TEMP_TOO_LOW_RESOLVED",
    "HUMIDITY_SENSOR_FAULT_RESOLVED",
    "HUMIDITY_TOO_HIGH_RESOLVED",
    "HUMIDITY_TOO_LOW_RESOLVED",
    "FILTER_NO_FLOW_RESOLVED",
    "FLOW_SENSOR_FAULT_RESOLVED",
    "MISSED_FEEDING_RESOLVED",
};

const char *pc_level_name(pc_level_t level)
{
    switch (level) {
    case PC_LEVEL_INFO: return "info";
    case PC_LEVEL_WARNING: return "warning";
    case PC_LEVEL_CRITICAL: return "critical";
    }
    return "unknown";
}

const char *pc_alert_code_name(pc_alert_code_t code, bool resolved)
{
    if ((int)code < 0 || code >= PC_ALERT_CODE_COUNT) {
        return "UNKNOWN";
    }
    return resolved ? RESOLVED_NAMES[code] : CODE_NAMES[code];
}

const char *pc_alert_name(const pc_alert_t *alert)
{
    return pc_alert_code_name(alert->code, alert->resolved);
}

void pc_alert_list_clear(pc_alert_list_t *list)
{
    list->count = 0;
    list->dropped = 0;
}

bool pc_alert_list_push(pc_alert_list_t *list, const pc_alert_t *alert)
{
    if (list->count >= PC_ALERT_LIST_MAX) {
        list->dropped++;
        return false;
    }
    list->items[list->count++] = *alert;
    return true;
}

bool pc_alert_list_extend(pc_alert_list_t *dst, const pc_alert_list_t *src)
{
    size_t i;
    bool all = true;
    for (i = 0; i < src->count; i++) {
        all = pc_alert_list_push(dst, &src->items[i]) && all;
    }
    return all;
}

void pc_alert_set(pc_alert_t *alert, pc_level_t level, pc_alert_code_t code,
                  const char *message, double at)
{
    pc_strbuf_t sb;
    alert->level = level;
    alert->code = code;
    alert->resolved = false;
    alert->at = at;
    pc_sb_init(&sb, alert->message, sizeof alert->message);
    pc_sb_str(&sb, message);
}

void pc_alert_tracker_init(pc_alert_tracker_t *tracker)
{
    tracker->count = 0;
}

static int find_code(const pc_alert_t *alerts, size_t count, pc_alert_code_t code)
{
    size_t i;
    for (i = 0; i < count; i++) {
        if (alerts[i].code == code) {
            return (int)i;
        }
    }
    return -1;
}

bool pc_alert_tracker_update(pc_alert_tracker_t *tracker, const pc_alert_list_t *current,
                             double now, pc_alert_list_t *events)
{
    /* current_by_code: first position of each code, last alert for it. */
    pc_alert_t by_code[PC_ALERT_CODE_COUNT];
    size_t n = 0;
    size_t i;
    bool all = true;

    for (i = 0; i < current->count; i++) {
        const pc_alert_t *a = &current->items[i];
        int at;
        if ((int)a->code < 0 || a->code >= PC_ALERT_CODE_COUNT) {
            continue;
        }
        at = find_code(by_code, n, a->code);
        if (at >= 0) {
            by_code[at] = *a;
        } else {
            by_code[n++] = *a;
        }
    }

    for (i = 0; i < n; i++) {
        if (find_code(tracker->active, tracker->count, by_code[i].code) < 0) {
            all = pc_alert_list_push(events, &by_code[i]) && all;
        }
    }
    for (i = 0; i < tracker->count; i++) {
        pc_alert_code_t code = tracker->active[i].code;
        if (find_code(by_code, n, code) < 0) {
            pc_alert_t cleared;
            pc_strbuf_t sb;
            pc_alert_set(&cleared, PC_LEVEL_INFO, code, NULL, now);
            cleared.resolved = true;
            pc_sb_init(&sb, cleared.message, sizeof cleared.message);
            pc_sb_str(&sb, pc_alert_code_name(code, false));
            pc_sb_str(&sb, " cleared");
            all = pc_alert_list_push(events, &cleared) && all;
        }
    }

    memcpy(tracker->active, by_code, n * sizeof by_code[0]);
    tracker->count = n;
    return all;
}

bool pc_alert_tracker_is_active(const pc_alert_tracker_t *tracker, pc_alert_code_t code)
{
    return find_code(tracker->active, tracker->count, code) >= 0;
}

size_t pc_alert_tracker_sorted_codes(const pc_alert_tracker_t *tracker, pc_alert_code_t *out)
{
    size_t i, j;
    for (i = 0; i < tracker->count; i++) {
        out[i] = tracker->active[i].code;
    }
    /* insertion sort by name; at most PC_ALERT_CODE_COUNT entries */
    for (i = 1; i < tracker->count; i++) {
        pc_alert_code_t key = out[i];
        j = i;
        while (j > 0 && strcmp(CODE_NAMES[out[j - 1]], CODE_NAMES[key]) > 0) {
            out[j] = out[j - 1];
            j--;
        }
        out[j] = key;
    }
    return tracker->count;
}
