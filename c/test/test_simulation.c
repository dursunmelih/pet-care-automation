/* Port of tests/test_simulation.py (+ C-only CLI checks). */
#include <stdio.h>
#include <string.h>

#include "unity.h"
#include "test_suites.h"

#include "cli.h"
#include "petcare/config.h"
#include "profile_example.h"
#include "sim.h"

#define HOUR 3600.0

static const pc_config_t CONFIG = PC_PROFILE_EXAMPLE;
static pc_sim_result_t r;

static void run(double hours, const pc_fault_t *faults, size_t n_faults)
{
    pc_sim_options_t o;
    pc_sim_options_default(&o, hours);
    o.faults = faults;
    o.n_faults = n_faults;
    TEST_ASSERT_EQUAL_INT(PC_SIM_OK, pc_sim_run(&CONFIG, &o, &r, NULL, 0));
}

static void test_normal_day_stays_in_range_and_feeds_twice(void)
{
    run(24, NULL, 0);
    TEST_ASSERT_TRUE(r.temp_in_target > 0.9);
    TEST_ASSERT_TRUE(r.humidity_in_target > 0.9);
    TEST_ASSERT_FALSE(pc_sim_any_critical(&r));
    TEST_ASSERT_EQUAL_UINT(2, r.n_feedings);           /* 09:00 and 18:00 (start 08:00) */
    TEST_ASSERT_TRUE(r.temp_max < CONFIG.temperature.hard_max);
    pc_sim_result_free(&r);
}

static void test_dead_temperature_sensor_turns_heater_off_and_alerts_once(void)
{
    const pc_fault_t f = {PC_FAULT_TEMP_SENSOR_DEAD, 6 * HOUR};
    run(12, &f, 1);
    TEST_ASSERT_EQUAL_UINT(1, pc_sim_count_critical(&r, PC_ALERT_TEMP_SENSOR_FAULT));
    TEST_ASSERT_FALSE(r.heater_commanded_after);
    pc_sim_result_free(&r);
}

static void test_stuck_heater_is_detected_as_overheat(void)
{
    /* Software commands the heater off but a welded relay keeps it on.
     * The controller can only alert; this is why a hardware thermostat is
     * required. */
    const pc_fault_t f = {PC_FAULT_HEATER_STUCK_ON, 1 * HOUR};
    run(6, &f, 1);
    TEST_ASSERT_TRUE(pc_sim_count_critical(&r, PC_ALERT_TEMP_TOO_HIGH) >= 1);
    TEST_ASSERT_FALSE(r.heater_commanded_after);
    TEST_ASSERT_TRUE(r.heater_actual_after);
    pc_sim_result_free(&r);
}

static void test_clogged_filter_alerts(void)
{
    const pc_fault_t f = {PC_FAULT_FILTER_CLOGGED, 1 * HOUR};
    run(2, &f, 1);
    TEST_ASSERT_TRUE(pc_sim_count_critical(&r, PC_ALERT_FILTER_NO_FLOW) >= 1);
    pc_sim_result_free(&r);
}

static void test_unknown_fault_rejected(void)
{
    pc_fault_kind_t kind;
    TEST_ASSERT_FALSE(pc_fault_kind_parse("cat_on_keyboard", &kind));
    TEST_ASSERT_TRUE(pc_fault_kind_parse("heater_stuck_on", &kind));
    TEST_ASSERT_EQUAL_INT(PC_FAULT_HEATER_STUCK_ON, kind);
}

/* Run the CLI with stdout/stderr going to files; returns the exit code and
 * leaves stdout's text in `captured`. */
static char captured[8192];

static int cli(int argc, const char *const *args)
{
    char out_path[512], err_path[512];
    char *argv[16];
    FILE *out, *err;
    size_t n;
    int i, code;

    snprintf(out_path, sizeof out_path, "%s/cli_out.txt", pc_test_tmp_dir);
    snprintf(err_path, sizeof err_path, "%s/cli_err.txt", pc_test_tmp_dir);
    out = fopen(out_path, "w+");
    err = fopen(err_path, "w+");
    TEST_ASSERT_NOT_NULL_MESSAGE(out, "cannot create a file in the test tmp folder");
    TEST_ASSERT_NOT_NULL(err);
    argv[0] = (char *)"petcare_sim";
    for (i = 0; i < argc && i < 15; i++) {
        argv[i + 1] = (char *)args[i];
    }
    code = pc_sim_cli_main(argc + 1, argv, out, err);
    rewind(out);
    n = fread(captured, 1, sizeof captured - 1, out);
    captured[n] = '\0';
    fclose(out);
    fclose(err);
    return code;
}

static void test_cli_exit_codes(void)
{
    static const char *const normal[] = {"simulate", "--hours", "6"};
    static const char *const fault[] = {"simulate", "--hours", "6", "--fault", "temp_sensor_dead@1"};
    TEST_ASSERT_EQUAL_INT(0, cli(3, normal));
    TEST_ASSERT_EQUAL_INT(1, cli(5, fault));
    TEST_ASSERT_NOT_NULL(strstr(captured, "TEMP_SENSOR_FAULT"));
}

/* --- C-only checks ------------------------------------------------------ */

static void test_cli_rejects_bad_arguments_with_exit_code_2(void)
{
    static const char *const bad_fault[] = {"simulate", "--fault", "cat_on_keyboard@1"};
    static const char *const no_at[] = {"simulate", "--fault", "heater_stuck_on"};
    static const char *const bad_hours[] = {"simulate", "--hours", "abc"};
    static const char *const toml[] = {"simulate", "--config", "config/example.toml"};
    static const char *const no_command[] = {"--hours", "1"};
    TEST_ASSERT_EQUAL_INT(2, cli(3, bad_fault));
    TEST_ASSERT_EQUAL_INT(2, cli(3, no_at));
    TEST_ASSERT_EQUAL_INT(2, cli(3, bad_hours));
    TEST_ASSERT_EQUAL_INT(2, cli(3, toml));
    TEST_ASSERT_EQUAL_INT(2, cli(2, no_command));
}

static void test_cli_prints_the_same_summary_as_python(void)
{
    static const char *const args[] = {"simulate", "--hours=2", "--fault", "filter_clogged@1"};
    TEST_ASSERT_EQUAL_INT(1, cli(4, args));
    TEST_ASSERT_EQUAL_STRING(
        "profile: example  (Placeholder values. Not care advice.)\n"
        "simulated 2.0 h from 2026-01-01 08:00\n"
        "temperature in target: 95%  (min 24.0 C, max 30.0 C)\n"
        "humidity in target:    97%\n"
        "feedings: 01 09:00\n"
        "events:\n"
        "  [01 09:02] critical FILTER_NO_FLOW: flow 0 L/h below 100 for 120s\n",
        captured);
}

void run_simulation_tests(void)
{
    UnitySetTestFile(__FILE__);
    RUN_TEST(test_normal_day_stays_in_range_and_feeds_twice);
    RUN_TEST(test_dead_temperature_sensor_turns_heater_off_and_alerts_once);
    RUN_TEST(test_stuck_heater_is_detected_as_overheat);
    RUN_TEST(test_clogged_filter_alerts);
    RUN_TEST(test_unknown_fault_rejected);
    RUN_TEST(test_cli_exit_codes);
    RUN_TEST(test_cli_rejects_bad_arguments_with_exit_code_2);
    RUN_TEST(test_cli_prints_the_same_summary_as_python);
}
