/* Port of tests/test_feeding.py (+ a few C-only checks).
 * Python uses datetime(2026, 1, day, hh, mm, ss); here the day index is the
 * day of the month and the time is seconds since midnight. */
#include "unity.h"
#include "test_suites.h"

#include "petcare/feeding.h"

static const pc_feeding_config_t CFG = {
    .times = {{9, 0}, {18, 0}}, .n_times = 2, .portions = 1, .grace_minutes = 30,
};

static pc_alert_list_t alerts;

static pc_feeding_scheduler_t scheduler(void)
{
    pc_feeding_scheduler_t s;
    TEST_ASSERT_TRUE(pc_feeding_init(&s, &CFG));
    return s;
}

/* s.step(at(day, hh, mm, ss), now_s); alerts land in `alerts` */
static int step(pc_feeding_scheduler_t *s, int day, int hh, int mm, int ss, double now_s)
{
    pc_alert_list_clear(&alerts);
    return pc_feeding_step(s, day, hh * 3600 + mm * 60 + ss, now_s, &alerts);
}

static void test_feeds_each_slot_once(void)
{
    pc_feeding_scheduler_t s = scheduler();
    TEST_ASSERT_EQUAL_INT(0, step(&s, 1, 8, 0, 0, 0));
    TEST_ASSERT_EQUAL_UINT(0, alerts.count);
    TEST_ASSERT_EQUAL_INT(1, step(&s, 1, 9, 0, 5, 1));
    TEST_ASSERT_EQUAL_UINT(0, alerts.count);
    TEST_ASSERT_EQUAL_INT(0, step(&s, 1, 9, 0, 15, 2));  /* same slot, no double feed */
    TEST_ASSERT_EQUAL_UINT(0, alerts.count);
    TEST_ASSERT_EQUAL_INT(1, step(&s, 1, 18, 10, 0, 3));
    TEST_ASSERT_EQUAL_UINT(0, alerts.count);
}

static void test_next_day_feeds_again(void)
{
    pc_feeding_scheduler_t s = scheduler();
    step(&s, 1, 8, 0, 0, 0);
    step(&s, 1, 9, 1, 0, 1);
    TEST_ASSERT_EQUAL_INT(1, step(&s, 2, 9, 1, 0, 2));
}

static void test_slot_missed_beyond_grace_is_skipped_with_warning(void)
{
    pc_feeding_scheduler_t s = scheduler();
    step(&s, 1, 8, 0, 0, 0);
    TEST_ASSERT_EQUAL_INT(0, step(&s, 1, 9, 45, 0, 1));  /* system was down 08:00-09:45 */
    TEST_ASSERT_EQUAL_UINT(1, alerts.count);
    TEST_ASSERT_EQUAL_STRING("MISSED_FEEDING", pc_alert_name(&alerts.items[0]));
    TEST_ASSERT_EQUAL_INT(PC_LEVEL_WARNING, alerts.items[0].level);
    TEST_ASSERT_EQUAL_STRING("09:00 slot missed by more than 30 min, not fed",
                             alerts.items[0].message);
}

static void test_restart_in_evening_does_not_report_morning_as_missed(void)
{
    pc_feeding_scheduler_t s = scheduler();
    TEST_ASSERT_EQUAL_INT(0, step(&s, 1, 20, 0, 0, 0));
    TEST_ASSERT_EQUAL_UINT(0, alerts.count);
    TEST_ASSERT_EQUAL_INT(1, step(&s, 2, 9, 0, 0, 1));
    TEST_ASSERT_EQUAL_UINT(0, alerts.count);
}

/* --- C-only checks ------------------------------------------------------ */

static void test_exactly_at_end_of_grace_still_feeds(void)
{
    pc_feeding_scheduler_t s = scheduler();
    step(&s, 1, 8, 0, 0, 0);
    TEST_ASSERT_EQUAL_INT(1, step(&s, 1, 9, 30, 0, 1));  /* now - slot == grace */
}

static void test_clock_jumping_back_a_day_does_not_feed_twice(void)
{
    pc_feeding_scheduler_t s = scheduler();
    step(&s, 1, 8, 0, 0, 0);
    TEST_ASSERT_EQUAL_INT(1, step(&s, 1, 9, 1, 0, 1));
    TEST_ASSERT_EQUAL_INT(1, step(&s, 2, 9, 1, 0, 2));
    TEST_ASSERT_EQUAL_INT(0, step(&s, 1, 9, 2, 0, 3));  /* clock corrected back */
}

static void test_unsorted_config_times_are_sorted(void)
{
    const pc_feeding_config_t cfg = {
        .times = {{18, 0}, {9, 0}}, .n_times = 2, .portions = 2, .grace_minutes = 30,
    };
    pc_feeding_scheduler_t s;
    TEST_ASSERT_TRUE(pc_feeding_init(&s, &cfg));
    TEST_ASSERT_EQUAL_INT(9, s.times[0].hour);
    TEST_ASSERT_EQUAL_INT(18, s.times[1].hour);
    step(&s, 1, 8, 0, 0, 0);
    TEST_ASSERT_EQUAL_INT(0, step(&s, 1, 19, 0, 0, 1));  /* both missed */
    TEST_ASSERT_EQUAL_UINT(2, alerts.count);
    TEST_ASSERT_EQUAL_STRING("09:00 slot missed by more than 30 min, not fed",
                             alerts.items[0].message);
    TEST_ASSERT_EQUAL_STRING("18:00 slot missed by more than 30 min, not fed",
                             alerts.items[1].message);
}

void run_feeding_tests(void)
{
    UnitySetTestFile(__FILE__);
    RUN_TEST(test_feeds_each_slot_once);
    RUN_TEST(test_next_day_feeds_again);
    RUN_TEST(test_slot_missed_beyond_grace_is_skipped_with_warning);
    RUN_TEST(test_restart_in_evening_does_not_report_morning_as_missed);
    RUN_TEST(test_exactly_at_end_of_grace_still_feeds);
    RUN_TEST(test_clock_jumping_back_a_day_does_not_feed_twice);
    RUN_TEST(test_unsorted_config_times_are_sorted);
}
