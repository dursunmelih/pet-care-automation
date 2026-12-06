/* Calendar helpers; algorithms from Howard Hinnant, "chrono-Compatible
 * Low-Level Date Algorithms" (public domain). */
#include "simtime.h"

static int64_t floor_div(int64_t a, int64_t b)
{
    int64_t q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) {
        q--;
    }
    return q;
}

static int64_t days_from_civil(int64_t y, int m, int d)
{
    int64_t era, yoe, doy, doe;
    y -= m <= 2;
    era = floor_div(y, 400);
    yoe = y - era * 400;
    doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

int64_t pc_sim_to_epoch(const pc_sim_datetime_t *dt)
{
    return days_from_civil(dt->year, dt->month, dt->day) * 86400 +
           (int64_t)dt->hour * 3600 + (int64_t)dt->minute * 60 + dt->second;
}

pc_sim_datetime_t pc_sim_from_epoch(int64_t seconds)
{
    pc_sim_datetime_t dt;
    int64_t days = floor_div(seconds, 86400);
    int64_t rest = seconds - days * 86400;
    int64_t z = days + 719468;
    int64_t era = floor_div(z, 146097);
    int64_t doe = z - era * 146097;
    int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int64_t mp = (5 * doy + 2) / 153;
    int64_t d = doy - (153 * mp + 2) / 5 + 1;
    int64_t m = mp < 10 ? mp + 3 : mp - 9;
    int64_t y = yoe + era * 400 + (m <= 2);

    dt.year = (int)y;
    dt.month = (int)m;
    dt.day = (int)d;
    dt.hour = (int)(rest / 3600);
    dt.minute = (int)(rest % 3600 / 60);
    dt.second = (int)(rest % 60);
    return dt;
}

void pc_sim_split_day(int64_t seconds, int32_t *day, int32_t *second_of_day)
{
    int64_t days = floor_div(seconds, 86400);
    *day = (int32_t)days;
    *second_of_day = (int32_t)(seconds - days * 86400);
}
