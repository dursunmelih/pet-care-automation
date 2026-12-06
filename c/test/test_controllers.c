/* Port of tests/test_controllers.py (+ a few C-only checks). */
#include <math.h>
#include <string.h>

#include "unity.h"
#include "test_suites.h"

#include "petcare/alerts.h"
#include "petcare/controller.h"

static const pc_range_limits_t LIMITS = {
    .target_low = 26, .target_high = 30, .plausible_min = 0, .plausible_max = 60,
    .has_hard_min = true, .hard_min = 20, .has_hard_max = true, .hard_max = 33,
};

static pc_range_controller_t ctrl(void)
{
    pc_range_controller_t c;
    TEST_ASSERT_TRUE(pc_range_controller_init(&c, PC_RANGE_TEMP, &LIMITS, 60));
    return c;
}

static pc_reading_t reading(double value, double timestamp)
{
    pc_reading_t r;
    r.value = value;
    r.timestamp = timestamp;
    return r;
}

/* One step; returns `on` and leaves the alerts in `out`. */
static bool step(pc_range_controller_t *c, const pc_reading_t *r, double now, pc_alert_list_t *out)
{
    pc_alert_list_clear(out);
    return pc_range_controller_step(c, r, now, out);
}

static void assert_codes(const pc_alert_list_t *list, size_t n, const char *const *expected)
{
    size_t i;
    TEST_ASSERT_EQUAL_UINT(n, list->count);
    for (i = 0; i < n; i++) {
        TEST_ASSERT_EQUAL_STRING(expected[i], pc_alert_name(&list->items[i]));
    }
}

static void assert_one_code(const pc_alert_list_t *list, const char *code)
{
    assert_codes(list, 1, &code);
}

/* --- hysteresis --------------------------------------------------------- */

static void test_hysteresis_turns_on_below_low_and_holds_inside_band(void)
{
    pc_hysteresis_t h;
    TEST_ASSERT_TRUE(pc_hysteresis_init(&h, 26, 30));
    TEST_ASSERT_TRUE(pc_hysteresis_update(&h, 25));
    TEST_ASSERT_TRUE(pc_hysteresis_update(&h, 28));    /* inside band: keep heating */
    TEST_ASSERT_FALSE(pc_hysteresis_update(&h, 30.5));
    TEST_ASSERT_FALSE(pc_hysteresis_update(&h, 28));   /* inside band: stay off */
}

static void test_hysteresis_rejects_inverted_band(void)
{
    pc_hysteresis_t h;
    TEST_ASSERT_FALSE(pc_hysteresis_init(&h, 30, 26));
}

/* --- normal control ----------------------------------------------------- */

static void test_heats_when_cold_without_alerts(void)
{
    pc_range_controller_t c = ctrl();
    pc_alert_list_t a;
    pc_reading_t r = reading(24.0, 100);
    TEST_ASSERT_TRUE(step(&c, &r, 100, &a));
    TEST_ASSERT_EQUAL_UINT(0, a.count);
}

static void test_too_low_is_critical_but_still_heats(void)
{
    pc_range_controller_t c = ctrl();
    pc_alert_list_t a;
    pc_reading_t r = reading(19.0, 100);
    TEST_ASSERT_TRUE(step(&c, &r, 100, &a));
    assert_one_code(&a, "TEMP_TOO_LOW");
    TEST_ASSERT_EQUAL_INT(PC_LEVEL_CRITICAL, a.items[0].level);
    TEST_ASSERT_EQUAL_STRING("19.0 <= 20.0", a.items[0].message);
}

/* --- fail-safes --------------------------------------------------------- */

static void test_missing_reading_turns_heater_off(void)
{
    pc_range_controller_t c = ctrl();
    pc_alert_list_t a;
    pc_reading_t r = reading(24.0, 0);
    step(&c, &r, 0, &a);                         /* heating */
    TEST_ASSERT_FALSE(step(&c, NULL, 10, &a));
    assert_one_code(&a, "TEMP_SENSOR_FAULT");
    TEST_ASSERT_EQUAL_STRING("no reading", a.items[0].message);
}

static void test_stale_reading_is_a_fault(void)
{
    pc_range_controller_t c = ctrl();
    pc_alert_list_t a;
    pc_reading_t r = reading(24.0, 0);
    TEST_ASSERT_FALSE(step(&c, &r, 61, &a));
    assert_one_code(&a, "TEMP_SENSOR_FAULT");
    TEST_ASSERT_EQUAL_STRING("stale reading (61s old)", a.items[0].message);
}

static void check_implausible(double value)
{
    pc_range_controller_t c = ctrl();
    pc_alert_list_t a;
    pc_reading_t r = reading(value, 0);
    TEST_ASSERT_FALSE(step(&c, &r, 0, &a));
    assert_one_code(&a, "TEMP_SENSOR_FAULT");
}

/* parametrized in Python: value in [-5.0, 85.0] */
static void test_implausible_value_is_a_fault_low(void)
{
    check_implausible(-5.0);
}

static void test_implausible_value_is_a_fault_high(void)
{
    check_implausible(85.0);
}

static void test_overheat_forces_off_even_while_heating(void)
{
    pc_range_controller_t c = ctrl();
    pc_alert_list_t a;
    pc_reading_t r1 = reading(24.0, 0), r2 = reading(33.0, 10);
    step(&c, &r1, 0, &a);
    TEST_ASSERT_FALSE(step(&c, &r2, 10, &a));
    assert_one_code(&a, "TEMP_TOO_HIGH");
    TEST_ASSERT_EQUAL_STRING("33.0 >= 33.0", a.items[0].message);
}

static void test_after_fault_clears_control_resumes_from_off(void)
{
    pc_range_controller_t c = ctrl();
    pc_alert_list_t a;
    pc_reading_t r1 = reading(28.0, 10), r2 = reading(25.0, 20);
    step(&c, NULL, 0, &a);
    TEST_ASSERT_FALSE(step(&c, &r1, 10, &a));   /* in band, starts off */
    TEST_ASSERT_TRUE(step(&c, &r2, 20, &a));
}

/* --- alert tracker ------------------------------------------------------ */

static void test_tracker_reports_raise_once_and_clear_once(void)
{
    pc_alert_tracker_t t;
    pc_alert_list_t current, events;
    pc_alert_t a;

    pc_alert_tracker_init(&t);
    pc_alert_set(&a, PC_LEVEL_CRITICAL, PC_ALERT_TEMP_SENSOR_FAULT, "x", 0);
    pc_alert_list_clear(&current);
    pc_alert_list_push(&current, &a);

    pc_alert_list_clear(&events);
    pc_alert_tracker_update(&t, &current, 0, &events);
    assert_one_code(&events, "TEMP_SENSOR_FAULT");

    pc_alert_list_clear(&events);
    pc_alert_tracker_update(&t, &current, 10, &events);
    TEST_ASSERT_EQUAL_UINT(0, events.count);

    pc_alert_list_clear(&current);
    pc_alert_list_clear(&events);
    pc_alert_tracker_update(&t, &current, 20, &events);
    assert_one_code(&events, "TEMP_SENSOR_FAULT_RESOLVED");
    TEST_ASSERT_EQUAL_INT(PC_LEVEL_INFO, events.items[0].level);
    TEST_ASSERT_EQUAL_STRING("TEMP_SENSOR_FAULT cleared", events.items[0].message);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 20.0, events.items[0].at);

    pc_alert_list_clear(&events);
    pc_alert_tracker_update(&t, &current, 30, &events);
    TEST_ASSERT_EQUAL_UINT(0, events.count);
}

/* --- C-only checks ------------------------------------------------------ */

static void test_humidity_controller_uses_humidity_codes(void)
{
    const pc_range_limits_t hum = {.target_low = 60, .target_high = 80,
                                   .plausible_min = 0, .plausible_max = 100};
    pc_range_controller_t c;
    pc_alert_list_t a;
    TEST_ASSERT_TRUE(pc_range_controller_init(&c, PC_RANGE_HUMIDITY, &hum, 60));
    TEST_ASSERT_FALSE(step(&c, NULL, 0, &a));
    assert_one_code(&a, "HUMIDITY_SENSOR_FAULT");
}

static void test_nan_reading_is_a_fault(void)
{
    pc_range_controller_t c = ctrl();
    pc_alert_list_t a;
    pc_reading_t r = reading(NAN, 0);
    TEST_ASSERT_FALSE(step(&c, &r, 0, &a));
    assert_one_code(&a, "TEMP_SENSOR_FAULT");
}

static void test_tracker_lists_active_codes_sorted(void)
{
    pc_alert_tracker_t t;
    pc_alert_list_t current, events;
    pc_alert_t a;
    pc_alert_code_t codes[PC_ALERT_CODE_COUNT];
    static const char *const raised[] = {"TEMP_TOO_HIGH", "FILTER_NO_FLOW"};

    pc_alert_tracker_init(&t);
    pc_alert_list_clear(&current);
    pc_alert_set(&a, PC_LEVEL_CRITICAL, PC_ALERT_TEMP_TOO_HIGH, "", 0);
    pc_alert_list_push(&current, &a);
    pc_alert_set(&a, PC_LEVEL_CRITICAL, PC_ALERT_FILTER_NO_FLOW, "", 0);
    pc_alert_list_push(&current, &a);
    pc_alert_list_clear(&events);
    pc_alert_tracker_update(&t, &current, 0, &events);
    assert_codes(&events, 2, raised);               /* reported order */

    TEST_ASSERT_EQUAL_UINT(2, pc_alert_tracker_sorted_codes(&t, codes));
    TEST_ASSERT_EQUAL_INT(PC_ALERT_FILTER_NO_FLOW, codes[0]);  /* sorted by name */
    TEST_ASSERT_EQUAL_INT(PC_ALERT_TEMP_TOO_HIGH, codes[1]);
}

void run_controller_tests(void)
{
    UnitySetTestFile(__FILE__);
    RUN_TEST(test_hysteresis_turns_on_below_low_and_holds_inside_band);
    RUN_TEST(test_hysteresis_rejects_inverted_band);
    RUN_TEST(test_heats_when_cold_without_alerts);
    RUN_TEST(test_too_low_is_critical_but_still_heats);
    RUN_TEST(test_missing_reading_turns_heater_off);
    RUN_TEST(test_stale_reading_is_a_fault);
    RUN_TEST(test_implausible_value_is_a_fault_low);
    RUN_TEST(test_implausible_value_is_a_fault_high);
    RUN_TEST(test_overheat_forces_off_even_while_heating);
    RUN_TEST(test_after_fault_clears_control_resumes_from_off);
    RUN_TEST(test_tracker_reports_raise_once_and_clear_once);
    RUN_TEST(test_humidity_controller_uses_humidity_codes);
    RUN_TEST(test_nan_reading_is_a_fault);
    RUN_TEST(test_tracker_lists_active_codes_sorted);
}
