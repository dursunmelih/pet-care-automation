/* Test suites of the C port. Each test_*.c file mirrors one Python test
 * file under tests/ and exposes one function that runs its cases. */
#ifndef PETCARE_TEST_SUITES_H
#define PETCARE_TEST_SUITES_H

/* Folder for files written by tests (CSV logs, CLI output). Set by main(). */
extern const char *pc_test_tmp_dir;

void run_fmt_tests(void);
void run_config_tests(void);
void run_controller_tests(void);
void run_feeding_tests(void);
void run_filter_monitor_tests(void);
void run_care_tests(void);
void run_simulation_tests(void);
void run_datalog_tests(void);

#endif
