/* Feeding scheduler; port of src/petcare/feeding.py. */
#include "petcare/feeding.h"

#include "fmt.h"

#define SECONDS_PER_DAY 86400

static int slot_seconds(const pc_time_of_day_t *t)
{
    return t->hour * 3600 + t->minute * 60;
}

bool pc_feeding_init(pc_feeding_scheduler_t *s, const pc_feeding_config_t *config)
{
    size_t i, j;

    s->n_times = 0;
    s->n_handled = 0;
    s->started = false;
    s->started_at = 0;
    s->portions = config->portions;
    s->grace_minutes = config->grace_minutes;
    if (config->n_times > PC_MAX_FEEDING_TIMES) {
        return false;
    }
    /* config.py sorts the times; insertion sort of a copy */
    for (i = 0; i < config->n_times; i++) {
        pc_time_of_day_t t = config->times[i];
        j = i;
        while (j > 0 && slot_seconds(&s->times[j - 1]) > slot_seconds(&t)) {
            s->times[j] = s->times[j - 1];
            j--;
        }
        s->times[j] = t;
    }
    s->n_times = config->n_times;
    return true;
}

static bool is_handled(const pc_feeding_scheduler_t *s, int32_t day, int32_t slot)
{
    size_t i;
    for (i = 0; i < s->n_handled; i++) {
        if (s->handled[i].day == day && s->handled[i].slot == slot) {
            return true;
        }
    }
    return false;
}

static void mark_handled(pc_feeding_scheduler_t *s, int32_t day, int32_t slot)
{
    size_t i, oldest = 0;
    if (s->n_handled < PC_FEEDING_HANDLED_MAX) {
        s->handled[s->n_handled].day = day;
        s->handled[s->n_handled].slot = slot;
        s->n_handled++;
        return;
    }
    /* Full (only after large clock jumps): replace the oldest day. */
    for (i = 1; i < s->n_handled; i++) {
        if (s->handled[i].day < s->handled[oldest].day) {
            oldest = i;
        }
    }
    s->handled[oldest].day = day;
    s->handled[oldest].slot = slot;
}

/* Keep only entries of yesterday or later (Python: _forget_old_days). */
static void forget_old_days(pc_feeding_scheduler_t *s, int32_t today)
{
    size_t i, kept = 0;
    for (i = 0; i < s->n_handled; i++) {
        if (s->handled[i].day >= today - 1) {
            s->handled[kept++] = s->handled[i];
        }
    }
    s->n_handled = kept;
}

int pc_feeding_step(pc_feeding_scheduler_t *s, int32_t day, int32_t second_of_day,
                    double now_s, pc_alert_list_t *alerts)
{
    int64_t now;
    int64_t grace;
    int portions = 0;
    size_t i;

    /* normalise so that 0 <= second_of_day < 86400 */
    now = (int64_t)day * SECONDS_PER_DAY + second_of_day;
    day = (int32_t)(now >= 0 ? now / SECONDS_PER_DAY : -((-now + SECONDS_PER_DAY - 1) / SECONDS_PER_DAY));

    if (!s->started) {
        s->started = true;
        s->started_at = now;
    }
    grace = (int64_t)s->grace_minutes * 60;

    for (i = 0; i < s->n_times; i++) {
        int64_t slot_at = (int64_t)day * SECONDS_PER_DAY + slot_seconds(&s->times[i]);
        if (is_handled(s, day, (int32_t)i) || now < slot_at) {
            continue;
        }
        mark_handled(s, day, (int32_t)i);
        if (slot_at < s->started_at) {
            continue;
        }
        if (now - slot_at <= grace) {
            portions += s->portions;
        } else {
            pc_alert_t alert;
            pc_strbuf_t sb;
            pc_alert_set(&alert, PC_LEVEL_WARNING, PC_ALERT_MISSED_FEEDING, NULL, now_s);
            pc_sb_init(&sb, alert.message, sizeof alert.message);
            pc_sb_2digits(&sb, s->times[i].hour);
            pc_sb_str(&sb, ":");
            pc_sb_2digits(&sb, s->times[i].minute);
            pc_sb_str(&sb, " slot missed by more than ");
            pc_sb_int(&sb, s->grace_minutes);
            pc_sb_str(&sb, " min, not fed");
            pc_alert_list_push(alerts, &alert);
        }
    }
    forget_old_days(s, day);
    return portions;
}
