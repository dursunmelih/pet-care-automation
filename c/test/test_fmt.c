/* C-only: the message formatter must print numbers the way Python's
 * f-strings do, so the C simulator prints the same alert messages. */
#include <math.h>

#include "unity.h"
#include "test_suites.h"

#include "fmt.h"

static const char *fixed(double v, int decimals)
{
    static char buf[48];
    pc_strbuf_t sb;
    pc_sb_init(&sb, buf, sizeof buf);
    pc_sb_fixed(&sb, v, decimals);
    return buf;
}

static const char *repr(double v)
{
    static char buf[48];
    pc_strbuf_t sb;
    pc_sb_init(&sb, buf, sizeof buf);
    pc_sb_repr(&sb, v);
    return buf;
}

static void test_fixed_matches_python_format(void)
{
    TEST_ASSERT_EQUAL_STRING("33.0", fixed(33.0, 1));
    TEST_ASSERT_EQUAL_STRING("24.0", fixed(23.96, 1));
    TEST_ASSERT_EQUAL_STRING("-5.0", fixed(-5.0, 1));
    TEST_ASSERT_EQUAL_STRING("-0.0", fixed(-0.04, 1));   /* f"{-0.04:.1f}" */
    TEST_ASSERT_EQUAL_STRING("0.1", fixed(0.15, 1));     /* 0.15 is just below .15 */
    TEST_ASSERT_EQUAL_STRING("0.2", fixed(0.25, 1));     /* exact tie: to even */
    TEST_ASSERT_EQUAL_STRING("0", fixed(0.5, 0));
    TEST_ASSERT_EQUAL_STRING("2", fixed(1.5, 0));
    TEST_ASSERT_EQUAL_STRING("120", fixed(120.0, 0));
    TEST_ASSERT_EQUAL_STRING("100", fixed(100.0, 0));
    TEST_ASSERT_EQUAL_STRING("nan", fixed(NAN, 1));
    TEST_ASSERT_EQUAL_STRING("inf", fixed(INFINITY, 1));
}

static void test_repr_matches_python_repr(void)
{
    TEST_ASSERT_EQUAL_STRING("33.0", repr(33.0));
    TEST_ASSERT_EQUAL_STRING("20.0", repr(20.0));
    TEST_ASSERT_EQUAL_STRING("32.5", repr(32.5));
    TEST_ASSERT_EQUAL_STRING("0.1", repr(0.1));
    TEST_ASSERT_EQUAL_STRING("-1.25", repr(-1.25));
}

static void test_text_is_cut_off_not_overflowed(void)
{
    char buf[6];
    pc_strbuf_t sb;
    pc_sb_init(&sb, buf, sizeof buf);
    pc_sb_str(&sb, "TEMP_SENSOR_FAULT");
    TEST_ASSERT_EQUAL_STRING("TEMP_", buf);
}

void run_fmt_tests(void)
{
    UnitySetTestFile(__FILE__);
    RUN_TEST(test_fixed_matches_python_format);
    RUN_TEST(test_repr_matches_python_repr);
    RUN_TEST(test_text_is_cut_off_not_overflowed);
}
