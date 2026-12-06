/* Feeding schedule (port of feeding.py).
 *
 * Rules:
 * - Each slot (e.g. 09:00) is fed at most once per day.
 * - A slot is fed if the controller sees it within `grace_minutes` after its
 *   time. If the system was down longer than that, the slot is skipped and a
 *   MISSED_FEEDING warning is raised: feeding late can stack two meals close
 *   together, so a human decides instead.
 * - Slots that were already in the past when the scheduler started are
 *   ignored (restarting the program at 20:00 must not report 09:00 and 18:00
 *   as missed).
 *
 * There is no datetime on the device. The caller passes the local date as a
 * day index (any day count that grows by exactly 1 per calendar day, e.g.
 * days since 1970-01-01) and the local time as seconds since midnight. Where
 * they come from (RTC, NTP, time zone) is up to the hardware layer.
 * TODO(hardware): decide the clock source on the device.
 */
#ifndef PETCARE_FEEDING_H
#define PETCARE_FEEDING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "petcare/alerts.h"
#include "petcare/config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Remembered (day, slot) pairs. Python keeps a set of today's and
 * yesterday's handled slots; 4 per slot leaves room for a clock that jumps
 * back and forth. When full, the oldest day is forgotten first. */
#define PC_FEEDING_HANDLED_MAX (4 * PC_MAX_FEEDING_TIMES)

typedef struct {
    int32_t day;
    int32_t slot; /* index into times[] */
} pc_feeding_handled_t;

typedef struct {
    pc_time_of_day_t times[PC_MAX_FEEDING_TIMES]; /* sorted copy of the config */
    size_t n_times;
    int portions;
    int grace_minutes;
    pc_feeding_handled_t handled[PC_FEEDING_HANDLED_MAX];
    size_t n_handled;
    bool started;
    int64_t started_at; /* day * 86400 + second of day */
} pc_feeding_scheduler_t;

/* Returns false if the config has more than PC_MAX_FEEDING_TIMES slots. */
bool pc_feeding_init(pc_feeding_scheduler_t *s, const pc_feeding_config_t *config);

/* One step. day: day index; second_of_day: 0..86399 (other values are
 * carried into the day); now_s: controller clock, used as the alert time.
 * Returns the number of portions to dispense now and appends
 * MISSED_FEEDING warnings to `alerts`. */
int pc_feeding_step(pc_feeding_scheduler_t *s, int32_t day, int32_t second_of_day,
                    double now_s, pc_alert_list_t *alerts);

#ifdef __cplusplus
}
#endif

#endif
