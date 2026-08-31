#include <unity.h>

#include "emu_rand.h"

void setUp(void) {}
void tearDown(void) {}

static void test_same_seed_gives_the_same_sequence(void) {
    emuRandomSeed(12345);
    int32_t a[8];
    for (uint8_t i = 0; i < 8; i++) {
        a[i] = emuRandom(0, 1000);
    }
    emuRandomSeed(12345);
    for (uint8_t i = 0; i < 8; i++) {
        TEST_ASSERT_EQUAL_INT16(a[i], emuRandom(0, 1000));
    }
}

static void test_range_is_inclusive_on_both_ends(void) {
    emuRandomSeed(7);
    bool sawMin = false;
    bool sawMax = false;
    for (uint16_t i = 0; i < 4000; i++) {
        int32_t v = emuRandom(10, 12);
        TEST_ASSERT_TRUE(v >= 10 && v <= 12);
        if (v == 10) sawMin = true;
        if (v == 12) sawMax = true;
    }
    TEST_ASSERT_TRUE(sawMin);
    TEST_ASSERT_TRUE(sawMax);
}

static void test_degenerate_range_returns_the_bound(void) {
    emuRandomSeed(1);
    TEST_ASSERT_EQUAL_INT16(5, emuRandom(5, 5));
    TEST_ASSERT_EQUAL_INT16(5, emuRandom(5, 5));
}

static void test_negative_range_works(void) {
    emuRandomSeed(3);
    for (uint16_t i = 0; i < 500; i++) {
        int32_t v = emuRandom(-5, 5);
        TEST_ASSERT_TRUE(v >= -5 && v <= 5);
    }
}

// xorshift32 has a fixed point at zero: a zero state emits zeros forever,
// and micros() can legitimately return 0.
static void test_zero_seed_does_not_kill_the_generator(void) {
    emuRandomSeed(0);
    bool sawNonZero = false;
    for (uint16_t i = 0; i < 50; i++) {
        if (emuRandom(0, 1000) != 0) {
            sawNonZero = true;
        }
    }
    TEST_ASSERT_TRUE(sawNonZero);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_same_seed_gives_the_same_sequence);
    RUN_TEST(test_range_is_inclusive_on_both_ends);
    RUN_TEST(test_degenerate_range_returns_the_bound);
    RUN_TEST(test_negative_range_works);
    RUN_TEST(test_zero_seed_does_not_kill_the_generator);
    return UNITY_END();
}
