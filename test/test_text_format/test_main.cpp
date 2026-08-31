#include <unity.h>

#include "text_format.h"

void setUp(void) {}
void tearDown(void) {}

static void test_formats_minutes_and_seconds(void) {
    char buf[8];
    formatCountdown(42000UL, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("0:42", buf);
    formatCountdown(90000UL, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("1:30", buf);
    formatCountdown(180000UL, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("3:00", buf);
}

static void test_rounds_up_so_the_last_second_is_visible(void) {
    char buf[8];
    formatCountdown(1UL, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("0:01", buf);
    formatCountdown(0UL, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("0:00", buf);
}

static void test_formats_two_digit_minutes(void) {
    char buf[8];
    formatCountdown(600000UL, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("10:00", buf);
}

static void test_caps_at_ninety_nine_fifty_nine(void) {
    char buf[8];
    formatCountdown(4294967295UL, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("99:59", buf);
}

static void test_refuses_a_buffer_that_is_too_small(void) {
    char buf[4] = { 'x', 'x', 'x', 'x' };
    formatCountdown(42000UL, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_CHAR('\0', buf[0]);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_formats_minutes_and_seconds);
    RUN_TEST(test_rounds_up_so_the_last_second_is_visible);
    RUN_TEST(test_formats_two_digit_minutes);
    RUN_TEST(test_caps_at_ninety_nine_fifty_nine);
    RUN_TEST(test_refuses_a_buffer_that_is_too_small);
    return UNITY_END();
}
