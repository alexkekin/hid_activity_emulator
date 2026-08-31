#include <unity.h>

#include "mouse_walk.h"

void setUp(void) {}
void tearDown(void) {}

static void test_step_from_origin_is_the_random_offset(void) {
    MouseWalkState st = { 0, 0 };
    MouseStep step = mouseWalkStep(st, 400, 3, -2);
    TEST_ASSERT_EQUAL_INT8(3, step.dx);
    TEST_ASSERT_EQUAL_INT8(-2, step.dy);
    TEST_ASSERT_EQUAL_INT16(3, st.posX);
    TEST_ASSERT_EQUAL_INT16(-2, st.posY);
}

static void test_centre_pull_opposes_displacement(void) {
    MouseWalkState st = { 200, 0 };
    MouseStep step = mouseWalkStep(st, 400, 0, 0);
    // pull is 200 * 15 / 100 = 30, applied inward
    TEST_ASSERT_EQUAL_INT8(-30, step.dx);
    TEST_ASSERT_EQUAL_INT16(170, st.posX);
}

static void test_position_is_clamped_to_the_radius(void) {
    MouseWalkState st = { 99, 0 };
    mouseWalkStep(st, 100, 5, 0);
    TEST_ASSERT_TRUE(st.posX <= 100);
    TEST_ASSERT_TRUE(st.posX >= -100);
}

static void test_reported_step_matches_the_actual_move_after_clamping(void) {
    MouseWalkState st = { 100, 0 };
    int16_t before = st.posX;
    MouseStep step = mouseWalkStep(st, 100, 5, 0);
    TEST_ASSERT_EQUAL_INT16(before + step.dx, st.posX);
}

static void test_clamp_positive_exceeds_boundary(void) {
    MouseWalkState st = { 150, 0 };
    MouseStep step = mouseWalkStep(st, 100, 5, 0);
    // pull is 150 * 15 / 100 = 22, dx = 5 - 22 = -17
    // nextX before clamp: 150 - 17 = 133, clamps to 100
    TEST_ASSERT_EQUAL_INT8(-50, step.dx);
    TEST_ASSERT_EQUAL_INT16(100, st.posX);
}

static void test_clamp_negative_exceeds_boundary(void) {
    MouseWalkState st = { -150, 0 };
    MouseStep step = mouseWalkStep(st, 100, -5, 0);
    // pull is -150 * 15 / 100 = -22, dx = -5 - (-22) = 17
    // nextX before clamp: -150 + 17 = -133, clamps to -100
    TEST_ASSERT_EQUAL_INT8(50, step.dx);
    TEST_ASSERT_EQUAL_INT16(-100, st.posX);
}

// The overshoot here is 600 px, far past what int8_t can carry. The
// truncating cast this replaced reported -88 for a -600 move.
static void test_a_delta_too_large_for_int8_is_clamped_not_wrapped(void) {
    MouseWalkState st = { 700, -700 };
    MouseStep step = mouseWalkStep(st, 100, 0, 0);
    TEST_ASSERT_EQUAL_INT8(-127, step.dx);
    TEST_ASSERT_EQUAL_INT8(127, step.dy);
    TEST_ASSERT_EQUAL_INT16(573, st.posX);
    TEST_ASSERT_EQUAL_INT16(-573, st.posY);
}

// ...and the remaining overshoot retires over the following ticks until
// the position is back inside the radius.
static void test_a_large_overshoot_retires_over_several_ticks(void) {
    MouseWalkState st = { 700, 0 };
    for (uint8_t i = 0; i < 10; i++) {
        int16_t before = st.posX;
        MouseStep step = mouseWalkStep(st, 100, 0, 0);
        TEST_ASSERT_EQUAL_INT16(before + step.dx, st.posX);
    }
    TEST_ASSERT_TRUE(st.posX <= 100);
    TEST_ASSERT_TRUE(st.posX >= -100);
}

static void test_step_fits_int8_at_the_maximum_radius(void) {
    // The 800 px ceiling exists because the centre pull reaches 120
    // there. Sweep the extremes and prove no step overflows int8_t.
    for (int16_t pos = -800; pos <= 800; pos += 16) {
        for (int8_t rnd = -5; rnd <= 5; rnd++) {
            MouseWalkState st = { pos, pos };
            MouseStep step = mouseWalkStep(st, 800, rnd, rnd);
            TEST_ASSERT_EQUAL_INT16(pos + step.dx, st.posX);
            TEST_ASSERT_EQUAL_INT16(pos + step.dy, st.posY);
        }
    }
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_step_from_origin_is_the_random_offset);
    RUN_TEST(test_centre_pull_opposes_displacement);
    RUN_TEST(test_position_is_clamped_to_the_radius);
    RUN_TEST(test_reported_step_matches_the_actual_move_after_clamping);
    RUN_TEST(test_clamp_positive_exceeds_boundary);
    RUN_TEST(test_clamp_negative_exceeds_boundary);
    RUN_TEST(test_a_delta_too_large_for_int8_is_clamped_not_wrapped);
    RUN_TEST(test_a_large_overshoot_retires_over_several_ticks);
    RUN_TEST(test_step_fits_int8_at_the_maximum_radius);
    return UNITY_END();
}
