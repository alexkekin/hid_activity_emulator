#include <unity.h>

#include "joy_calib.h"

void setUp(void) {}
void tearDown(void) {}

// Feeds n identical samples, 50 ms apart, starting at *now.
static void feed(JoyCalibState& c, int16_t adc, uint8_t n, uint32_t* now) {
    for (uint8_t i = 0; i < n; i++) {
        joyCalibUpdate(c, adc, *now);
        *now += 50;
    }
}

static void test_begins_by_measuring_rest(void) {
    JoyCalibState c;
    joyCalibBegin(c, 0);
    TEST_ASSERT_EQUAL_UINT8(CAL_MEASURE_REST, c.phase);
    TEST_ASSERT_EQUAL_UINT8(0, c.step);
}

static void test_rest_needs_a_stable_run(void) {
    JoyCalibState c;
    uint32_t now = 0;
    joyCalibBegin(c, now);
    feed(c, 1020, CALIB_REST_SAMPLES - 1, &now);
    TEST_ASSERT_EQUAL_UINT8(CAL_MEASURE_REST, c.phase);
    feed(c, 1020, 1, &now);
    TEST_ASSERT_EQUAL_UINT8(CAL_CAPTURE, c.phase);
    TEST_ASSERT_EQUAL_INT16(1020, c.idle);
}

// A jittering signal must not be accepted as rest: a run broken by an
// out-of-tolerance sample restarts from that sample. A stub that never left
// its first phase would pass the assertion above too, so this also proves
// the machine was alive and able to establish rest once given a clean
// signal.
static void test_unstable_signal_never_establishes_rest(void) {
    JoyCalibState c;
    uint32_t now = 0;
    joyCalibBegin(c, now);
    for (uint8_t i = 0; i < 8; i++) {
        feed(c, 1020, 1, &now);
        feed(c, 900, 1, &now);
    }
    TEST_ASSERT_EQUAL_UINT8(CAL_MEASURE_REST, c.phase);

    feed(c, 1020, CALIB_REST_SAMPLES, &now);
    TEST_ASSERT_EQUAL_UINT8(CAL_CAPTURE, c.phase);
}

static void test_capture_records_the_centre_and_awaits_release(void) {
    JoyCalibState c;
    uint32_t now = 0;
    joyCalibBegin(c, now);
    feed(c, 1020, CALIB_REST_SAMPLES, &now);
    feed(c, 200, CALIB_CAPTURE_SAMPLES, &now);
    TEST_ASSERT_EQUAL_UINT8(CAL_AWAIT_RELEASE, c.phase);
    TEST_ASSERT_EQUAL_INT16(200, c.centre[0]);
    TEST_ASSERT_EQUAL_UINT8(0, c.step);
}

// A resistor ladder emits transit samples on the way between positions.
// One sample of a band it passed through must not be captured as that
// band's centre.
static void test_transit_samples_do_not_capture(void) {
    JoyCalibState c;
    uint32_t now = 0;
    joyCalibBegin(c, now);
    feed(c, 1020, CALIB_REST_SAMPLES, &now);
    feed(c, 600, 1, &now);
    feed(c, 400, 1, &now);
    feed(c, 200, 1, &now);
    TEST_ASSERT_EQUAL_UINT8(CAL_CAPTURE, c.phase);
    feed(c, 200, CALIB_CAPTURE_SAMPLES - 1, &now);
    TEST_ASSERT_EQUAL_UINT8(CAL_AWAIT_RELEASE, c.phase);
    TEST_ASSERT_EQUAL_INT16(200, c.centre[0]);
}

// One long hold must satisfy one prompt, not two.
static void test_release_is_required_before_the_next_step(void) {
    JoyCalibState c;
    uint32_t now = 0;
    joyCalibBegin(c, now);
    feed(c, 1020, CALIB_REST_SAMPLES, &now);
    feed(c, 200, 20, &now);
    TEST_ASSERT_EQUAL_UINT8(CAL_AWAIT_RELEASE, c.phase);
    TEST_ASSERT_EQUAL_UINT8(0, c.step);
    feed(c, 1020, CALIB_REST_SAMPLES, &now);
    TEST_ASSERT_EQUAL_UINT8(CAL_CAPTURE, c.phase);
    TEST_ASSERT_EQUAL_UINT8(1, c.step);
}

static void test_a_phase_that_never_settles_times_out(void) {
    JoyCalibState c;
    uint32_t now = 1000;
    joyCalibBegin(c, now);
    for (uint16_t i = 0; i < 400; i++) {
        joyCalibUpdate(c, (i & 1) ? 1020 : 500, now);
        now += 50;
    }
    TEST_ASSERT_EQUAL_UINT8(CAL_FAILED, c.phase);
    TEST_ASSERT_EQUAL_UINT8(CAL_FAIL_TIMEOUT, c.failReason);
}

static void test_timeout_survives_the_millis_rollover(void) {
    JoyCalibState c;
    uint32_t now = 0xFFFFF000UL;
    joyCalibBegin(c, now);
    feed(c, 1020, CALIB_REST_SAMPLES, &now);
    TEST_ASSERT_EQUAL_UINT8(CAL_CAPTURE, c.phase);
    now += CALIB_STEP_TIMEOUT_MS - 1000UL;   // wraps past zero
    joyCalibUpdate(c, 1020, now);
    TEST_ASSERT_EQUAL_UINT8(CAL_CAPTURE, c.phase);
    now += 2000UL;
    joyCalibUpdate(c, 1020, now);
    TEST_ASSERT_EQUAL_UINT8(CAL_FAILED, c.phase);
}

// Drives a whole procedure. levels[] are the readings for the five
// prompts, in CALIB_ORDER order.
static void runFullProcedure(JoyCalibState& c, int16_t idle,
                             const int16_t* levels) {
    uint32_t now = 0;
    joyCalibBegin(c, now);
    feed(c, idle, CALIB_REST_SAMPLES, &now);
    for (uint8_t i = 0; i < JOY_BAND_COUNT; i++) {
        feed(c, levels[i], CALIB_CAPTURE_SAMPLES, &now);
        feed(c, idle, CALIB_REST_SAMPLES, &now);
    }
}

static void test_full_procedure_reaches_done_and_decodes_itself(void) {
    // In CALIB_ORDER order: UP, DOWN, LEFT, RIGHT, CENTER.
    const int16_t levels[JOY_BAND_COUNT] = { 150, 350, 550, 60, 750 };
    JoyCalibState c;
    runFullProcedure(c, 1020, levels);
    TEST_ASSERT_EQUAL_UINT8(CAL_DONE, c.phase);
    TEST_ASSERT_EQUAL_UINT8(CAL_FAIL_NONE, c.failReason);

    JoyBands b;
    TEST_ASSERT_TRUE(joyCalibBands(c, b));
    for (uint8_t i = 0; i < JOY_BAND_COUNT; i++) {
        TEST_ASSERT_EQUAL_UINT8(CALIB_ORDER[i], joyDecodeBand(b, levels[i]));
    }
    TEST_ASSERT_EQUAL_UINT8(JOY_NONE, joyDecodeBand(b, 1020));
}

// The mapping is measured, not assumed: prompting in a different physical
// order must still bind each direction to the level it was taught.
static void test_direction_mapping_follows_the_prompts(void) {
    const int16_t levels[JOY_BAND_COUNT] = { 700, 500, 300, 900, 100 };
    JoyCalibState c;
    runFullProcedure(c, 1020, levels);
    TEST_ASSERT_EQUAL_UINT8(CAL_DONE, c.phase);
    JoyBands b;
    TEST_ASSERT_TRUE(joyCalibBands(c, b));
    TEST_ASSERT_EQUAL_UINT8(JOY_UP, joyDecodeBand(b, 700));
    TEST_ASSERT_EQUAL_UINT8(JOY_DOWN, joyDecodeBand(b, 500));
    TEST_ASSERT_EQUAL_UINT8(JOY_LEFT, joyDecodeBand(b, 300));
    TEST_ASSERT_EQUAL_UINT8(JOY_RIGHT, joyDecodeBand(b, 900));
    TEST_ASSERT_EQUAL_UINT8(JOY_PUSH, joyDecodeBand(b, 100));
}

static void test_two_directions_on_the_same_level_fail_validation(void) {
    const int16_t levels[JOY_BAND_COUNT] = { 150, 160, 550, 60, 750 };
    JoyCalibState c;
    runFullProcedure(c, 1020, levels);
    TEST_ASSERT_EQUAL_UINT8(CAL_FAILED, c.phase);
    TEST_ASSERT_EQUAL_UINT8(CAL_FAIL_BANDS_OVERLAP, c.failReason);
}

static void test_a_failed_run_yields_no_table(void) {
    const int16_t levels[JOY_BAND_COUNT] = { 150, 160, 550, 60, 750 };
    JoyCalibState c;
    runFullProcedure(c, 1020, levels);
    JoyBands b = joyBandsDefault();
    TEST_ASSERT_FALSE(joyCalibBands(c, b));
    // Untouched: still the factory table.
    TEST_ASSERT_EQUAL_INT16(JOY_BANDS[0].maxAdc, b.entry[0].maxAdc);
}

static void test_retry_after_failure_starts_clean(void) {
    const int16_t bad[JOY_BAND_COUNT] = { 150, 160, 550, 60, 750 };
    const int16_t good[JOY_BAND_COUNT] = { 150, 350, 550, 60, 750 };
    JoyCalibState c;
    runFullProcedure(c, 1020, bad);
    TEST_ASSERT_EQUAL_UINT8(CAL_FAILED, c.phase);
    runFullProcedure(c, 1020, good);
    TEST_ASSERT_EQUAL_UINT8(CAL_DONE, c.phase);
    TEST_ASSERT_EQUAL_UINT8(CAL_FAIL_NONE, c.failReason);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_begins_by_measuring_rest);
    RUN_TEST(test_rest_needs_a_stable_run);
    RUN_TEST(test_unstable_signal_never_establishes_rest);
    RUN_TEST(test_capture_records_the_centre_and_awaits_release);
    RUN_TEST(test_transit_samples_do_not_capture);
    RUN_TEST(test_release_is_required_before_the_next_step);
    RUN_TEST(test_a_phase_that_never_settles_times_out);
    RUN_TEST(test_timeout_survives_the_millis_rollover);
    RUN_TEST(test_full_procedure_reaches_done_and_decodes_itself);
    RUN_TEST(test_direction_mapping_follows_the_prompts);
    RUN_TEST(test_two_directions_on_the_same_level_fail_validation);
    RUN_TEST(test_a_failed_run_yields_no_table);
    RUN_TEST(test_retry_after_failure_starts_clean);
    return UNITY_END();
}
