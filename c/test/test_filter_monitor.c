/* Port of tests/test_filter_monitor.py (+ one C-only check). */
#include <math.h>

#include "unity.h"
#include "test_suites.h"

#include "petcare/filter_monitor.h"

static const pc_filter_config_t CFG = {
    .enabled = true, .min_flow_lph = 100, .no_flow_alert_after_s = 120,
};

static pc_alert_list_t alerts;

static pc_filter_monitor_t monitor(const pc_filter_config_t *cfg)
{
    pc_filter_monitor_t m;
    pc_filter_monitor_init(&m, cfg, 60);
    return m;
}

/* m.step(Reading(value, ts), now, pump_on); returns the number of alerts */
static size_t step(pc_filter_monitor_t *m, double value, double ts, double now, bool pump_on)
{
    pc_reading_t r;
    r.value = value;
    r.timestamp = ts;
    pc_alert_list_clear(&alerts);
    pc_filter_monitor_step(m, &r, now, pump_on, &alerts);
    return alerts.count;
}

static size_t step_none(pc_filter_monitor_t *m, double now, bool pump_on)
{
    pc_alert_list_clear(&alerts);
    pc_filter_monitor_step(m, NULL, now, pump_on, &alerts);
    return alerts.count;
}

static void test_no_alert_while_flow_is_fine(void)
{
    pc_filter_monitor_t m = monitor(&CFG);
    TEST_ASSERT_EQUAL_UINT(0, step(&m, 300, 0, 0, true));
}

static void test_alert_only_after_low_flow_lasts(void)
{
    pc_filter_monitor_t m = monitor(&CFG);
    TEST_ASSERT_EQUAL_UINT(0, step(&m, 0, 0, 0, true));
    TEST_ASSERT_EQUAL_UINT(0, step(&m, 0, 119, 119, true));
    TEST_ASSERT_EQUAL_UINT(1, step(&m, 0, 120, 120, true));
    TEST_ASSERT_EQUAL_STRING("FILTER_NO_FLOW", pc_alert_name(&alerts.items[0]));
    TEST_ASSERT_EQUAL_INT(PC_LEVEL_CRITICAL, alerts.items[0].level);
    TEST_ASSERT_EQUAL_STRING("flow 0 L/h below 100 for 120s", alerts.items[0].message);
}

static void test_flow_recovery_resets_the_timer(void)
{
    pc_filter_monitor_t m = monitor(&CFG);
    step(&m, 0, 0, 0, true);
    step(&m, 300, 100, 100, true);
    TEST_ASSERT_EQUAL_UINT(0, step(&m, 0, 150, 150, true));  /* timer restarted at 150 */
}

static void test_dead_flow_sensor_is_reported(void)
{
    pc_filter_monitor_t m = monitor(&CFG);
    TEST_ASSERT_EQUAL_UINT(1, step_none(&m, 0, true));
    TEST_ASSERT_EQUAL_STRING("FLOW_SENSOR_FAULT", pc_alert_name(&alerts.items[0]));
    TEST_ASSERT_EQUAL_INT(PC_LEVEL_WARNING, alerts.items[0].level);
}

static void test_disabled_for_terrarium(void)
{
    const pc_filter_config_t off = {.enabled = false, .min_flow_lph = 100,
                                    .no_flow_alert_after_s = 120};
    pc_filter_monitor_t m = monitor(&off);
    TEST_ASSERT_EQUAL_UINT(0, step_none(&m, 0, false));
}

/* --- C-only checks ------------------------------------------------------ */

static void test_stale_or_nan_flow_reading_is_a_sensor_fault(void)
{
    pc_filter_monitor_t m = monitor(&CFG);
    TEST_ASSERT_EQUAL_UINT(1, step(&m, 300, 0, 61, true));
    TEST_ASSERT_EQUAL_STRING("FLOW_SENSOR_FAULT", pc_alert_name(&alerts.items[0]));
    TEST_ASSERT_EQUAL_UINT(1, step(&m, NAN, 61, 61, true));
    TEST_ASSERT_EQUAL_STRING("FLOW_SENSOR_FAULT", pc_alert_name(&alerts.items[0]));
}

void run_filter_monitor_tests(void)
{
    UnitySetTestFile(__FILE__);
    RUN_TEST(test_no_alert_while_flow_is_fine);
    RUN_TEST(test_alert_only_after_low_flow_lasts);
    RUN_TEST(test_flow_recovery_resets_the_timer);
    RUN_TEST(test_dead_flow_sensor_is_reported);
    RUN_TEST(test_disabled_for_terrarium);
    RUN_TEST(test_stale_or_nan_flow_reading_is_a_sensor_fault);
}
