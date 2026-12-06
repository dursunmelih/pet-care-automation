/* Calendar helpers for the host simulator (no time.h needed, so the same
 * code works with MinGW, where timegm() is missing). Proleptic Gregorian
 * calendar, no time zones: like the naive datetime used by sim.py. */
#ifndef PETCARE_SIM_SIMTIME_H
#define PETCARE_SIM_SIMTIME_H

#include <stdint.h>

typedef struct {
    int year;
    int month;  /* 1..12 */
    int day;    /* 1..31 */
    int hour;
    int minute;
    int second;
} pc_sim_datetime_t;

/* Seconds since 1970-01-01 00:00:00. */
int64_t pc_sim_to_epoch(const pc_sim_datetime_t *dt);
pc_sim_datetime_t pc_sim_from_epoch(int64_t seconds);

/* epoch seconds -> day index (days since 1970-01-01) and second of day,
 * the clock format the feeding scheduler expects. */
void pc_sim_split_day(int64_t seconds, int32_t *day, int32_t *second_of_day);

#endif
