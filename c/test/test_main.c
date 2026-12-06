/* Test runner: runs every suite and prints Unity's pass/fail summary.
 * Usage: petcare_tests [TMP_DIR]   (TMP_DIR: where tests may write files) */
#include <stdio.h>

#include "unity.h"
#include "test_suites.h"

const char *pc_test_tmp_dir = "build/test-tmp";

void setUp(void) {}
void tearDown(void) {}

int main(int argc, char **argv)
{
    int failures;

    if (argc > 1) {
        pc_test_tmp_dir = argv[1];
    }

    UNITY_BEGIN();
    run_fmt_tests();
    run_config_tests();
    run_controller_tests();
    run_feeding_tests();
    run_filter_monitor_tests();
    run_care_tests();
    run_simulation_tests();
    run_datalog_tests();
    failures = UNITY_END();

    if (failures == 0) {
        printf("C TESTS PASSED\n");
        return 0;
    }
    printf("C TESTS FAILED (%d)\n", failures);
    return 1;
}
