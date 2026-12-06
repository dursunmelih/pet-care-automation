/* Port of tests/test_datalog.py. Files go to the test tmp folder. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "unity.h"
#include "test_suites.h"

#include "datalog.h"
#include "petcare/config.h"
#include "profile_example.h"
#include "sim.h"

static const pc_config_t CONFIG = PC_PROFILE_EXAMPLE;

/* --- tiny CSV reader (no quoting needed: no field contains a comma) ----- */

#define MAX_ROWS 200
#define MAX_LINE 256

typedef struct {
    char lines[MAX_ROWS + 1][MAX_LINE]; /* [0] = header */
    int n_rows;                        /* data rows, without the header */
} csv_t;

static csv_t csv;

static void read_csv(const char *path)
{
    FILE *f = fopen(path, "rb");
    int line = 0;
    size_t col = 0;
    int c;

    TEST_ASSERT_NOT_NULL_MESSAGE(f, path);
    memset(&csv, 0, sizeof csv);
    while ((c = fgetc(f)) != EOF) {
        if (c == '\r') {
            c = fgetc(f);
            TEST_ASSERT_EQUAL_INT_MESSAGE('\n', c, "rows must end with \\r\\n like Python's csv");
            line++;
            col = 0;
            TEST_ASSERT_TRUE_MESSAGE(line <= MAX_ROWS + 1, "too many rows for the test reader");
            continue;
        }
        TEST_ASSERT_TRUE(line <= MAX_ROWS && col < MAX_LINE - 1);
        csv.lines[line][col++] = (char)c;
    }
    fclose(f);
    csv.n_rows = line - 1;
}

/* Field `index` of a line, copied into a static buffer. */
static const char *field(const char *line, int index)
{
    static char buf[MAX_LINE];
    const char *start = line;
    const char *end;
    size_t n;
    while (index-- > 0) {
        start = strchr(start, ',');
        TEST_ASSERT_NOT_NULL(start);
        start++;
    }
    end = strchr(start, ',');
    n = end ? (size_t)(end - start) : strlen(start);
    memcpy(buf, start, n);
    buf[n] = '\0';
    return buf;
}

static int column(const char *name)
{
    int i;
    for (i = 0; i < PC_CSV_N_FIELDS; i++) {
        if (strcmp(PC_CSV_FIELDS[i], name) == 0) {
            return i;
        }
    }
    TEST_FAIL_MESSAGE(name);
    return -1;
}

static void tmp_path(char *out, size_t size, const char *name)
{
    snprintf(out, size, "%s/%s", pc_test_tmp_dir, name);
}

static void run_logged(double hours, const pc_fault_t *faults, size_t n_faults, const char *path)
{
    pc_sim_options_t o;
    pc_sim_result_t r;
    pc_sim_options_default(&o, hours);
    o.faults = faults;
    o.n_faults = n_faults;
    o.log_path = path;
    TEST_ASSERT_EQUAL_INT(PC_SIM_OK, pc_sim_run(&CONFIG, &o, &r, NULL, 0));
    pc_sim_result_free(&r);
}

static void test_simulation_logs_one_row_per_minute(void)
{
    char dir[512], path[600];
    double last_temp;
    int i;

    tmp_path(dir, sizeof dir, "datalog_logs");
    snprintf(path, sizeof path, "%s/logs/sim.csv", dir);
    remove(path);
    snprintf(dir + strlen(dir), sizeof dir - strlen(dir), "/logs");
    remove(dir); /* parent folder must be created by the logger (best effort) */

    run_logged(2, NULL, 0, path);
    read_csv(path);
    TEST_ASSERT_EQUAL_INT(120, csv.n_rows);
    for (i = 0; i < PC_CSV_N_FIELDS; i++) {
        TEST_ASSERT_EQUAL_STRING(PC_CSV_FIELDS[i], field(csv.lines[0], i));
    }
    TEST_ASSERT_EQUAL_STRING("2026-01-01T08:00:00", field(csv.lines[1], column("time")));
    last_temp = strtod(field(csv.lines[csv.n_rows], column("temp_c")), NULL);
    TEST_ASSERT_TRUE(0 < last_temp && last_temp < 60);
}

static void test_sensor_fault_shows_empty_value_and_active_alert(void)
{
    char path[512];
    const pc_fault_t f = {PC_FAULT_TEMP_SENSOR_DEAD, 3600};
    const char *last;

    tmp_path(path, sizeof path, "datalog_fault.csv");
    remove(path);
    run_logged(2, &f, 1, path);
    read_csv(path);
    last = csv.lines[csv.n_rows];
    TEST_ASSERT_EQUAL_STRING("", field(last, column("temp_c")));
    TEST_ASSERT_EQUAL_STRING("0", field(last, column("heater_on")));
    TEST_ASSERT_NOT_NULL(strstr(field(last, column("active_alerts")), "TEMP_SENSOR_FAULT"));
}

static void test_appending_keeps_a_single_header(void)
{
    char path[512];
    pc_csv_logger_t logger;
    pc_status_t status;
    const pc_sim_datetime_t when = {2026, 1, 1, 0, 0, 0};
    int i;

    tmp_path(path, sizeof path, "datalog_x.csv");
    remove(path);
    memset(&status, 0, sizeof status);  /* only temp_c given, like {"temp_c": 25.0} */
    status.has_temp_c = true;
    status.temp_c = 25.0;
    for (i = 0; i < 2; i++) {
        TEST_ASSERT_TRUE(pc_csv_logger_open(&logger, path));
        pc_csv_logger_write(&logger, &when, &status);
        pc_csv_logger_close(&logger);
    }
    read_csv(path);
    TEST_ASSERT_EQUAL_INT(2, csv.n_rows);
    TEST_ASSERT_EQUAL_STRING("2026-01-01T00:00:00,25.00,,,,,,", csv.lines[2]);
}

void run_datalog_tests(void)
{
    UnitySetTestFile(__FILE__);
    RUN_TEST(test_simulation_logs_one_row_per_minute);
    RUN_TEST(test_sensor_fault_shows_empty_value_and_active_alert);
    RUN_TEST(test_appending_keeps_a_single_header);
}
