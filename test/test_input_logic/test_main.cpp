#include <unity.h>

#include "input_logic.h"

static JoyBands gBands;

void setUp(void) { gBands = joyBandsDefault(); }
void tearDown(void) {}

#define DECODE(adc) joyDecodeBand(gBands, (adc))

static void test_band_decoding(void) {
    TEST_ASSERT_EQUAL_UINT8(JOY_RIGHT, DECODE(0));
    TEST_ASSERT_EQUAL_UINT8(JOY_RIGHT, DECODE(99));
    TEST_ASSERT_EQUAL_UINT8(JOY_UP, DECODE(100));
    TEST_ASSERT_EQUAL_UINT8(JOY_UP, DECODE(299));
    TEST_ASSERT_EQUAL_UINT8(JOY_DOWN, DECODE(300));
    TEST_ASSERT_EQUAL_UINT8(JOY_LEFT, DECODE(650));
    TEST_ASSERT_EQUAL_UINT8(JOY_PUSH, DECODE(800));
}

static void test_band_boundaries_are_exact(void) {
    TEST_ASSERT_EQUAL_UINT8(JOY_UP, DECODE(299));
    TEST_ASSERT_EQUAL_UINT8(JOY_DOWN, DECODE(300));
    TEST_ASSERT_EQUAL_UINT8(JOY_DOWN, DECODE(499));
    TEST_ASSERT_EQUAL_UINT8(JOY_LEFT, DECODE(500));
    TEST_ASSERT_EQUAL_UINT8(JOY_LEFT, DECODE(699));
    TEST_ASSERT_EQUAL_UINT8(JOY_PUSH, DECODE(700));
}

static void test_idle_guard_band_decodes_as_none(void) {
    TEST_ASSERT_EQUAL_UINT8(JOY_PUSH, DECODE(849));
    TEST_ASSERT_EQUAL_UINT8(JOY_NONE, DECODE(850));
    TEST_ASSERT_EQUAL_UINT8(JOY_NONE, DECODE(1023));
}

// Centres are given in prompt order, not sorted; derivation sorts them.
// Sorted: 100 RIGHT, 200 UP, 400 DOWN, 600 LEFT, 800 PUSH, idle 1020.
static void test_derive_puts_boundaries_at_midpoints(void) {
    const int16_t centres[JOY_BAND_COUNT] = { 200, 400, 600, 100, 800 };
    const uint8_t dirs[JOY_BAND_COUNT] = { JOY_UP, JOY_DOWN, JOY_LEFT,
                                           JOY_RIGHT, JOY_PUSH };
    JoyBands out;
    TEST_ASSERT_TRUE(joyBandsDerive(1020, centres, dirs, out));
    TEST_ASSERT_EQUAL_INT16(150, out.entry[0].maxAdc);
    TEST_ASSERT_EQUAL_UINT8(JOY_RIGHT, out.entry[0].dir);
    TEST_ASSERT_EQUAL_INT16(300, out.entry[1].maxAdc);
    TEST_ASSERT_EQUAL_UINT8(JOY_UP, out.entry[1].dir);
    TEST_ASSERT_EQUAL_INT16(500, out.entry[2].maxAdc);
    TEST_ASSERT_EQUAL_UINT8(JOY_DOWN, out.entry[2].dir);
    TEST_ASSERT_EQUAL_INT16(700, out.entry[3].maxAdc);
    TEST_ASSERT_EQUAL_UINT8(JOY_LEFT, out.entry[3].dir);
    TEST_ASSERT_EQUAL_INT16(910, out.entry[4].maxAdc);
    TEST_ASSERT_EQUAL_UINT8(JOY_PUSH, out.entry[4].dir);
}

static void test_derived_table_decodes_its_own_centres(void) {
    const int16_t centres[JOY_BAND_COUNT] = { 200, 400, 600, 100, 800 };
    const uint8_t dirs[JOY_BAND_COUNT] = { JOY_UP, JOY_DOWN, JOY_LEFT,
                                           JOY_RIGHT, JOY_PUSH };
    JoyBands out;
    TEST_ASSERT_TRUE(joyBandsDerive(1020, centres, dirs, out));
    for (uint8_t i = 0; i < JOY_BAND_COUNT; i++) {
        TEST_ASSERT_EQUAL_UINT8(dirs[i], joyDecodeBand(out, centres[i]));
    }
    TEST_ASSERT_EQUAL_UINT8(JOY_NONE, joyDecodeBand(out, 1020));
}

static void test_derive_rejects_centres_that_are_too_close(void) {
    const int16_t centres[JOY_BAND_COUNT] = { 200, 240, 600, 100, 800 };
    const uint8_t dirs[JOY_BAND_COUNT] = { JOY_UP, JOY_DOWN, JOY_LEFT,
                                           JOY_RIGHT, JOY_PUSH };
    JoyBands out;
    TEST_ASSERT_FALSE(joyBandsDerive(1020, centres, dirs, out));
}

// The whole decode model assumes rest is the top rail. A board whose
// highest press band crowds the idle level cannot be represented.
static void test_derive_rejects_a_centre_crowding_idle(void) {
    const int16_t centres[JOY_BAND_COUNT] = { 200, 400, 600, 100, 990 };
    const uint8_t dirs[JOY_BAND_COUNT] = { JOY_UP, JOY_DOWN, JOY_LEFT,
                                           JOY_RIGHT, JOY_PUSH };
    JoyBands out;
    TEST_ASSERT_FALSE(joyBandsDerive(1020, centres, dirs, out));
}

static void test_idle_emits_nothing(void) {
    JoyDetector d;
    JoyEvent ev = d.update(JOY_NONE, 0);
    TEST_ASSERT_EQUAL_UINT8(JOY_EVENT_NONE, ev.type);
}

static void test_press_edge_emits_nothing_yet(void) {
    JoyDetector d;
    d.update(JOY_NONE, 0);
    JoyEvent ev = d.update(JOY_PUSH, 100);
    TEST_ASSERT_EQUAL_UINT8(JOY_EVENT_NONE, ev.type);
}

static void test_short_click_emits_press_on_release(void) {
    JoyDetector d;
    d.update(JOY_NONE, 0);
    d.update(JOY_PUSH, 100);
    d.update(JOY_PUSH, 200);
    JoyEvent ev = d.update(JOY_NONE, 300);
    TEST_ASSERT_EQUAL_UINT8(JOY_EVENT_PRESS, ev.type);
    TEST_ASSERT_EQUAL_UINT8(JOY_PUSH, ev.dir);
}

static void test_long_press_fires_while_held(void) {
    JoyDetector d;
    d.update(JOY_NONE, 0);
    d.update(JOY_PUSH, 100);
    JoyEvent early = d.update(JOY_PUSH, 899);
    TEST_ASSERT_EQUAL_UINT8(JOY_EVENT_NONE, early.type);
    JoyEvent late = d.update(JOY_PUSH, 900);
    TEST_ASSERT_EQUAL_UINT8(JOY_EVENT_LONG_PRESS, late.type);
    TEST_ASSERT_EQUAL_UINT8(JOY_PUSH, late.dir);
}

static void test_long_press_fires_only_once(void) {
    JoyDetector d;
    d.update(JOY_NONE, 0);
    d.update(JOY_PUSH, 0);
    d.update(JOY_PUSH, 800);
    JoyEvent again = d.update(JOY_PUSH, 1600);
    TEST_ASSERT_EQUAL_UINT8(JOY_EVENT_NONE, again.type);
}

static void test_release_after_long_press_emits_nothing(void) {
    JoyDetector d;
    d.update(JOY_NONE, 0);
    d.update(JOY_PUSH, 0);
    d.update(JOY_PUSH, 800);
    JoyEvent ev = d.update(JOY_NONE, 1000);
    TEST_ASSERT_EQUAL_UINT8(JOY_EVENT_NONE, ev.type);
}

// On a switch ladder a direction -> direction step is a transit sample on
// the way to the idle rail, not a gesture: the first direction still
// reports the click the user meant, and the second is swallowed until the
// stick is seen at rest.
static void test_transit_between_directions_reports_only_the_first(void) {
    JoyDetector d;
    d.update(JOY_NONE, 0);
    d.update(JOY_UP, 100);
    JoyEvent ev = d.update(JOY_DOWN, 200);
    TEST_ASSERT_EQUAL_UINT8(JOY_EVENT_PRESS, ev.type);
    TEST_ASSERT_EQUAL_UINT8(JOY_UP, ev.dir);
    JoyEvent next = d.update(JOY_NONE, 300);
    TEST_ASSERT_EQUAL_UINT8(JOY_EVENT_NONE, next.type);
}

// A resting reading that decodes as a direction is a miscalibrated
// divider, not a press. Until the detector has seen one honest idle
// sample it reports nothing, so such a board sits still instead of being
// dragged screen to screen by phantom long presses.
static void test_direction_held_from_boot_is_ignored_until_idle(void) {
    JoyDetector d;
    for (uint32_t t = 0; t <= 2000; t += 50) {
        TEST_ASSERT_EQUAL_UINT8(JOY_EVENT_NONE, d.update(JOY_PUSH, t).type);
    }
}

static void test_detector_arms_on_the_first_idle_sample(void) {
    JoyDetector d;
    d.update(JOY_PUSH, 0);    // held from boot: ignored
    d.update(JOY_NONE, 100);  // the first honest idle arms the detector
    d.update(JOY_PUSH, 150);
    JoyEvent ev = d.update(JOY_NONE, 250);
    TEST_ASSERT_EQUAL_UINT8(JOY_EVENT_PRESS, ev.type);
    TEST_ASSERT_EQUAL_UINT8(JOY_PUSH, ev.dir);
}

// Re-arming happens only through idle, so an intermittently stuck band
// cannot keep re-firing its long press every time some other direction
// is pressed and released around it.
static void test_stuck_direction_fires_at_most_one_long_press(void) {
    JoyDetector d;
    d.update(JOY_NONE, 0);
    d.update(JOY_PUSH, 0);
    JoyEvent first = d.update(JOY_PUSH, 800);
    TEST_ASSERT_EQUAL_UINT8(JOY_EVENT_LONG_PRESS, first.type);
    d.update(JOY_UP, 850);    // a real press, and its release back into
    d.update(JOY_PUSH, 900);  // the stuck band — idle is never reached
    for (uint32_t t = 950; t <= 5000; t += 50) {
        TEST_ASSERT_EQUAL_UINT8(JOY_EVENT_NONE, d.update(JOY_PUSH, t).type);
    }
}

// Releasing a held direction sweeps the ladder up to the idle rail, and a
// sample can land in a higher press band on the way. After the long press
// has fired that sample must not become a click of its own.
static void test_transit_after_long_press_emits_no_phantom_click(void) {
    JoyDetector d;
    d.update(JOY_NONE, 0);
    d.update(JOY_LEFT, 0);
    JoyEvent lp = d.update(JOY_LEFT, 800);
    TEST_ASSERT_EQUAL_UINT8(JOY_EVENT_LONG_PRESS, lp.type);
    TEST_ASSERT_EQUAL_UINT8(JOY_EVENT_NONE, d.update(JOY_PUSH, 850).type);
    TEST_ASSERT_EQUAL_UINT8(JOY_EVENT_NONE, d.update(JOY_NONE, 900).type);
}

static void test_long_press_survives_millis_rollover(void) {
    JoyDetector d;
    d.update(JOY_NONE, 0xFFFFFF00UL);
    d.update(JOY_PUSH, 0xFFFFFF00UL);
    JoyEvent ev = d.update(JOY_PUSH, 0x00000064UL);  // 356 ms later... not yet
    TEST_ASSERT_EQUAL_UINT8(JOY_EVENT_NONE, ev.type);
    JoyEvent late = d.update(JOY_PUSH, 0x00000300UL);
    TEST_ASSERT_EQUAL_UINT8(JOY_EVENT_LONG_PRESS, late.type);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_band_decoding);
    RUN_TEST(test_band_boundaries_are_exact);
    RUN_TEST(test_idle_guard_band_decodes_as_none);
    RUN_TEST(test_derive_puts_boundaries_at_midpoints);
    RUN_TEST(test_derived_table_decodes_its_own_centres);
    RUN_TEST(test_derive_rejects_centres_that_are_too_close);
    RUN_TEST(test_derive_rejects_a_centre_crowding_idle);
    RUN_TEST(test_idle_emits_nothing);
    RUN_TEST(test_press_edge_emits_nothing_yet);
    RUN_TEST(test_short_click_emits_press_on_release);
    RUN_TEST(test_long_press_fires_while_held);
    RUN_TEST(test_long_press_fires_only_once);
    RUN_TEST(test_release_after_long_press_emits_nothing);
    RUN_TEST(test_transit_between_directions_reports_only_the_first);
    RUN_TEST(test_direction_held_from_boot_is_ignored_until_idle);
    RUN_TEST(test_detector_arms_on_the_first_idle_sample);
    RUN_TEST(test_stuck_direction_fires_at_most_one_long_press);
    RUN_TEST(test_transit_after_long_press_emits_no_phantom_click);
    RUN_TEST(test_long_press_survives_millis_rollover);
    return UNITY_END();
}
