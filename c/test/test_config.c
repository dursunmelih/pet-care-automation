/* Port of tests/test_config.py (+ a few C-only checks). */
#include <math.h>
#include <string.h>

#include "unity.h"
#include "test_suites.h"

#include "petcare/config.h"
#include "profile_example.h"

static char msg[PC_CONFIG_MSG_MAX];

static void test_example_profile_loads(void)
{
    const pc_config_t cfg = PC_PROFILE_EXAMPLE;
    TEST_ASSERT_EQUAL_INT(PC_CONFIG_OK, pc_config_validate(&cfg, msg, sizeof msg));
    TEST_ASSERT_EQUAL_DOUBLE(26.0, cfg.temperature.target_low);
    TEST_ASSERT_TRUE(cfg.temperature.has_hard_max);
    TEST_ASSERT_EQUAL_DOUBLE(33.0, cfg.temperature.hard_max);
    TEST_ASSERT_EQUAL_UINT(2, cfg.feeding.n_times);
    TEST_ASSERT_EQUAL_INT(9, cfg.feeding.times[0].hour);
    TEST_ASSERT_EQUAL_INT(0, cfg.feeding.times[0].minute);
    TEST_ASSERT_EQUAL_INT(18, cfg.feeding.times[1].hour);
    TEST_ASSERT_EQUAL_INT(0, cfg.feeding.times[1].minute);
    TEST_ASSERT_TRUE(cfg.filter.enabled);
}

static void test_range_rejects_inverted_targets(void)
{
    const pc_range_limits_t l = {.target_low = 30, .target_high = 26,
                                 .plausible_min = 0, .plausible_max = 60};
    TEST_ASSERT_EQUAL_INT(PC_CONFIG_ERR_RANGE, pc_range_limits_validate(&l, NULL, msg, sizeof msg));
}

static void test_range_rejects_hard_max_inside_target_band(void)
{
    const pc_range_limits_t l = {.target_low = 26, .target_high = 30,
                                 .plausible_min = 0, .plausible_max = 60,
                                 .has_hard_max = true, .hard_max = 29};
    TEST_ASSERT_EQUAL_INT(PC_CONFIG_ERR_RANGE, pc_range_limits_validate(&l, NULL, msg, sizeof msg));
}

/* Same content as _minimal() in test_config.py. */
static pc_config_t minimal(void)
{
    const pc_config_t c = {
        .profile_name = "t",
        .note = "",
        .temperature = {.target_low = 26, .target_high = 30, .plausible_min = 0, .plausible_max = 60},
        .humidity = {.target_low = 60, .target_high = 80, .plausible_min = 0, .plausible_max = 100},
        .feeding = {.times = {{9, 0}}, .n_times = 1, .portions = 1, .grace_minutes = 30},
        .filter = {.enabled = false, .min_flow_lph = 0.0, .no_flow_alert_after_s = 120.0},
        .sensor_max_age_s = 60,
    };
    return c;
}

static void test_minimal_profile_is_valid(void)
{
    const pc_config_t c = minimal();
    TEST_ASSERT_EQUAL_INT(PC_CONFIG_OK, pc_config_validate(&c, msg, sizeof msg));
    TEST_ASSERT_EQUAL_STRING("", msg);
}

static void test_missing_section_is_reported(void)
{
    pc_config_t c = minimal();
    memset(&c.humidity, 0, sizeof c.humidity); /* section left out of the initializer */
    TEST_ASSERT_EQUAL_INT(PC_CONFIG_ERR_MISSING, pc_config_validate(&c, msg, sizeof msg));
    TEST_ASSERT_NOT_NULL(strstr(msg, "humidity"));
}

static void test_bad_feeding_time_is_reported(void)
{
    pc_config_t c = minimal();
    c.feeding.times[0].hour = 25;
    c.feeding.times[0].minute = 99;
    TEST_ASSERT_EQUAL_INT(PC_CONFIG_ERR_FEEDING_TIME, pc_config_validate(&c, msg, sizeof msg));
    TEST_ASSERT_NOT_NULL(strstr(msg, "25:99"));
    TEST_ASSERT_NOT_NULL(strstr(msg, "HH:MM"));
}

static void test_zero_portions_rejected(void)
{
    pc_config_t c = minimal();
    c.feeding.portions = 0;
    TEST_ASSERT_EQUAL_INT(PC_CONFIG_ERR_PORTIONS, pc_config_validate(&c, msg, sizeof msg));
}

/* --- C-only checks ------------------------------------------------------ */

static void test_duplicate_feeding_times_rejected(void)
{
    pc_config_t c = minimal();
    c.feeding.times[1] = c.feeding.times[0];
    c.feeding.n_times = 2;
    TEST_ASSERT_EQUAL_INT(PC_CONFIG_ERR_DUPLICATE_TIME, pc_config_validate(&c, msg, sizeof msg));
}

static void test_too_many_feeding_times_rejected(void)
{
    pc_config_t c = minimal();
    c.feeding.n_times = PC_MAX_FEEDING_TIMES + 1;
    TEST_ASSERT_EQUAL_INT(PC_CONFIG_ERR_TOO_MANY_TIMES, pc_config_validate(&c, msg, sizeof msg));
}

static void test_max_age_must_be_positive_and_not_nan(void)
{
    pc_config_t c = minimal();
    c.sensor_max_age_s = 0.0;
    TEST_ASSERT_EQUAL_INT(PC_CONFIG_ERR_MAX_AGE, pc_config_validate(&c, msg, sizeof msg));
    c.sensor_max_age_s = NAN;
    TEST_ASSERT_EQUAL_INT(PC_CONFIG_ERR_MAX_AGE, pc_config_validate(&c, msg, sizeof msg));
}

static void test_nan_limit_is_rejected(void)
{
    pc_config_t c = minimal();
    c.temperature.target_high = NAN;
    TEST_ASSERT_EQUAL_INT(PC_CONFIG_ERR_RANGE, pc_config_validate(&c, msg, sizeof msg));
    TEST_ASSERT_NOT_NULL(strstr(msg, "temperature"));
}

static void test_missing_profile_name_rejected(void)
{
    pc_config_t c = minimal();
    c.profile_name = NULL;
    TEST_ASSERT_EQUAL_INT(PC_CONFIG_ERR_MISSING, pc_config_validate(&c, msg, sizeof msg));
}

void run_config_tests(void)
{
    UnitySetTestFile(__FILE__);
    RUN_TEST(test_example_profile_loads);
    RUN_TEST(test_range_rejects_inverted_targets);
    RUN_TEST(test_range_rejects_hard_max_inside_target_band);
    RUN_TEST(test_minimal_profile_is_valid);
    RUN_TEST(test_missing_section_is_reported);
    RUN_TEST(test_bad_feeding_time_is_reported);
    RUN_TEST(test_zero_portions_rejected);
    RUN_TEST(test_duplicate_feeding_times_rejected);
    RUN_TEST(test_too_many_feeding_times_rejected);
    RUN_TEST(test_max_age_must_be_positive_and_not_nan);
    RUN_TEST(test_nan_limit_is_rejected);
    RUN_TEST(test_missing_profile_name_rejected);
}
