#include <unity.h>

#include "ui_model.h"

static UiModel m;
static Settings s;

void setUp(void) {
    uiInit(m);
    settingsApplyDefaults(s);
}

void tearDown(void) {}

static JoyEvent press(uint8_t dir) {
    JoyEvent ev = { JOY_EVENT_PRESS, dir };
    return ev;
}

static JoyEvent hold(uint8_t dir) {
    JoyEvent ev = { JOY_EVENT_LONG_PRESS, dir };
    return ev;
}

static void test_starts_stopped_on_the_status_screen(void) {
    TEST_ASSERT_EQUAL_UINT8(SCREEN_STATUS, m.screen);
    TEST_ASSERT_FALSE(m.running);
}

static void test_push_toggles_running(void) {
    uiHandleEvent(m, s, press(JOY_PUSH), 0);
    TEST_ASSERT_TRUE(m.running);
    TEST_ASSERT_TRUE(m.dirty);
    uiHandleEvent(m, s, press(JOY_PUSH), 100);
    TEST_ASSERT_FALSE(m.running);
}

static void test_status_up_down_cycles_mode_and_wraps(void) {
    TEST_ASSERT_EQUAL_UINT8(MODE_KBD_MOUSE, s.mode);
    uiHandleEvent(m, s, press(JOY_UP), 0);
    TEST_ASSERT_EQUAL_UINT8(MODE_MOUSE, s.mode);
    uiHandleEvent(m, s, press(JOY_UP), 0);
    TEST_ASSERT_EQUAL_UINT8(MODE_KBD, s.mode);
    uiHandleEvent(m, s, press(JOY_UP), 0);
    TEST_ASSERT_EQUAL_UINT8(MODE_KBD_MOUSE, s.mode);
    uiHandleEvent(m, s, press(JOY_DOWN), 0);
    TEST_ASSERT_EQUAL_UINT8(MODE_KBD, s.mode);
    TEST_ASSERT_TRUE(m.settingsChanged);
}

static void test_status_left_right_controls_backlight(void) {
    uiHandleEvent(m, s, press(JOY_LEFT), 0);
    TEST_ASSERT_EQUAL_UINT8(0, s.backlight);
    uiHandleEvent(m, s, press(JOY_RIGHT), 0);
    TEST_ASSERT_EQUAL_UINT8(1, s.backlight);
}

static void test_hold_push_enters_menu_and_push_leaves_it(void) {
    uiHandleEvent(m, s, hold(JOY_PUSH), 0);
    TEST_ASSERT_EQUAL_UINT8(SCREEN_MENU, m.screen);
    TEST_ASSERT_EQUAL_UINT8(ROW_MODE, m.menuRow);
    uiHandleEvent(m, s, press(JOY_PUSH), 100);
    TEST_ASSERT_EQUAL_UINT8(SCREEN_STATUS, m.screen);
}

static void test_entering_menu_does_not_toggle_running(void) {
    uiHandleEvent(m, s, hold(JOY_PUSH), 0);
    TEST_ASSERT_FALSE(m.running);
}

static void test_menu_selection_wraps(void) {
    uiHandleEvent(m, s, hold(JOY_PUSH), 0);
    uiHandleEvent(m, s, press(JOY_UP), 0);
    TEST_ASSERT_EQUAL_UINT8(ROW_RESET, m.menuRow);
    // ROW_RESET (6) is past the 4-row viewport that started at menuTop 0,
    // so scrollIntoView must have slid it down to 6 - MENU_VISIBLE_ROWS + 1.
    TEST_ASSERT_EQUAL_UINT8(3, m.menuTop);
    uiHandleEvent(m, s, press(JOY_DOWN), 0);
    TEST_ASSERT_EQUAL_UINT8(ROW_MODE, m.menuRow);
}

static void test_menu_viewport_follows_the_selection(void) {
    uiHandleEvent(m, s, hold(JOY_PUSH), 0);
    TEST_ASSERT_EQUAL_UINT8(0, m.menuTop);
    for (uint8_t i = 0; i < MENU_VISIBLE_ROWS; i++) {
        uiHandleEvent(m, s, press(JOY_DOWN), 0);
    }
    // selection is now on row MENU_VISIBLE_ROWS, one past the viewport
    TEST_ASSERT_EQUAL_UINT8(1, m.menuTop);
    TEST_ASSERT_TRUE(m.menuRow >= m.menuTop);
    TEST_ASSERT_TRUE(m.menuRow < m.menuTop + MENU_VISIBLE_ROWS);
}

static void test_menu_right_cycles_the_selected_value(void) {
    uiHandleEvent(m, s, hold(JOY_PUSH), 0);
    uiHandleEvent(m, s, press(JOY_DOWN), 0);  // ROW_TYPE_SPEED
    TEST_ASSERT_EQUAL_UINT8(ROW_TYPE_SPEED, m.menuRow);
    uiHandleEvent(m, s, press(JOY_RIGHT), 0);
    TEST_ASSERT_EQUAL_UINT8(SPEED_SLOW, s.typeSpeed);
    uiHandleEvent(m, s, press(JOY_RIGHT), 0);
    TEST_ASSERT_EQUAL_UINT8(SPEED_FAST, s.typeSpeed);
    uiHandleEvent(m, s, press(JOY_LEFT), 0);
    TEST_ASSERT_EQUAL_UINT8(SPEED_SLOW, s.typeSpeed);
}

static void test_menu_toggles_boolean_rows(void) {
    uiHandleEvent(m, s, hold(JOY_PUSH), 0);
    for (uint8_t i = 0; i < ROW_AUTO_CLEAR; i++) {
        uiHandleEvent(m, s, press(JOY_DOWN), 0);
    }
    TEST_ASSERT_EQUAL_UINT8(ROW_AUTO_CLEAR, m.menuRow);
    uiHandleEvent(m, s, press(JOY_RIGHT), 0);
    TEST_ASSERT_EQUAL_UINT8(0, s.autoClear);
    uiHandleEvent(m, s, press(JOY_RIGHT), 0);
    TEST_ASSERT_EQUAL_UINT8(1, s.autoClear);
}

static void test_reset_row_restores_defaults_and_raises_a_banner(void) {
    s.typeSpeed = SPEED_FAST;
    settingsSeal(s);
    uiHandleEvent(m, s, hold(JOY_PUSH), 0);
    for (uint8_t i = 0; i < ROW_RESET; i++) {
        uiHandleEvent(m, s, press(JOY_DOWN), 0);
    }
    TEST_ASSERT_EQUAL_UINT8(ROW_RESET, m.menuRow);
    uiHandleEvent(m, s, press(JOY_RIGHT), 5000);
    TEST_ASSERT_EQUAL_UINT8(SPEED_NORMAL, s.typeSpeed);
    TEST_ASSERT_TRUE(settingsValid(s));
    TEST_ASSERT_EQUAL_UINT32(6000, m.bannerUntilMs);
}

static void test_banner_expires_on_tick(void) {
    uiHandleEvent(m, s, hold(JOY_PUSH), 0);
    for (uint8_t i = 0; i < ROW_RESET; i++) {
        uiHandleEvent(m, s, press(JOY_DOWN), 0);
    }
    uiHandleEvent(m, s, press(JOY_RIGHT), 1000);
    m.dirty = false;
    uiTick(m, 1500);
    TEST_ASSERT_EQUAL_UINT32(2000, m.bannerUntilMs);
    uiTick(m, 2000);
    TEST_ASSERT_EQUAL_UINT32(0, m.bannerUntilMs);
    TEST_ASSERT_TRUE(m.dirty);
}

static void test_hold_push_in_menu_enters_diag_and_push_leaves(void) {
    uiHandleEvent(m, s, hold(JOY_PUSH), 0);
    uiHandleEvent(m, s, hold(JOY_PUSH), 1000);
    TEST_ASSERT_EQUAL_UINT8(SCREEN_DIAG, m.screen);
    uiHandleEvent(m, s, press(JOY_PUSH), 1100);
    TEST_ASSERT_EQUAL_UINT8(SCREEN_STATUS, m.screen);
}

static void test_settings_changed_is_not_raised_by_navigation(void) {
    uiHandleEvent(m, s, hold(JOY_PUSH), 0);
    uiHandleEvent(m, s, press(JOY_DOWN), 0);
    TEST_ASSERT_FALSE(m.settingsChanged);
}

// Reassembling the frame restarts the tile walk from tile 0, so an event
// the current screen does nothing with must leave the frame clean.
static void test_an_event_the_screen_ignores_leaves_the_frame_clean(void) {
    // DIAG reacts to PUSH only; a direction there is a no-op.
    uiHandleEvent(m, s, hold(JOY_PUSH), 0);
    uiHandleEvent(m, s, hold(JOY_PUSH), 1000);
    TEST_ASSERT_EQUAL_UINT8(SCREEN_DIAG, m.screen);
    m.dirty = false;
    uiHandleEvent(m, s, press(JOY_UP), 1100);
    TEST_ASSERT_FALSE(m.dirty);
    uiHandleEvent(m, s, press(JOY_LEFT), 1200);
    TEST_ASSERT_FALSE(m.dirty);
    // A hold on DIAG goes nowhere either.
    uiHandleEvent(m, s, hold(JOY_PUSH), 2000);
    TEST_ASSERT_EQUAL_UINT8(SCREEN_DIAG, m.screen);
    TEST_ASSERT_FALSE(m.dirty);
}

static void test_backlight_left_when_already_off_changes_nothing(void) {
    uiHandleEvent(m, s, press(JOY_LEFT), 0);
    TEST_ASSERT_EQUAL_UINT8(0, s.backlight);
    m.dirty = false;
    m.settingsChanged = false;
    uiHandleEvent(m, s, press(JOY_LEFT), 100);
    TEST_ASSERT_EQUAL_UINT8(0, s.backlight);
    TEST_ASSERT_FALSE(m.dirty);
    TEST_ASSERT_FALSE(m.settingsChanged);
}

static void test_left_on_the_reset_row_changes_nothing(void) {
    uiHandleEvent(m, s, hold(JOY_PUSH), 0);
    for (uint8_t i = 0; i < ROW_RESET; i++) {
        uiHandleEvent(m, s, press(JOY_DOWN), 0);
    }
    TEST_ASSERT_EQUAL_UINT8(ROW_RESET, m.menuRow);
    m.dirty = false;
    uiHandleEvent(m, s, press(JOY_LEFT), 1000);
    TEST_ASSERT_EQUAL_UINT32(0, m.bannerUntilMs);
    TEST_ASSERT_FALSE(m.dirty);
}

static void test_navigation_still_marks_the_frame_dirty(void) {
    uiHandleEvent(m, s, hold(JOY_PUSH), 0);
    m.dirty = false;
    uiHandleEvent(m, s, press(JOY_DOWN), 100);
    TEST_ASSERT_TRUE(m.dirty);
}

static void test_menu_does_not_open_while_running(void) {
    UiModel m;
    Settings s;
    uiInit(m);
    settingsApplyDefaults(s);
    m.running = true;
    uiHandleEvent(m, s, hold(JOY_PUSH), 1000);
    TEST_ASSERT_EQUAL_UINT8(SCREEN_STATUS, m.screen);
}

static void test_refused_menu_shows_a_banner(void) {
    UiModel m;
    Settings s;
    uiInit(m);
    settingsApplyDefaults(s);
    m.running = true;
    uiHandleEvent(m, s, hold(JOY_PUSH), 1000);
    TEST_ASSERT_TRUE(m.bannerUntilMs != 0);
    TEST_ASSERT_TRUE(m.dirty);
}

static void test_menu_opens_while_stopped(void) {
    UiModel m;
    Settings s;
    uiInit(m);
    settingsApplyDefaults(s);
    m.running = false;
    uiHandleEvent(m, s, hold(JOY_PUSH), 1000);
    TEST_ASSERT_EQUAL_UINT8(SCREEN_MENU, m.screen);
}

static void test_calibrate_row_requests_calibration_on_right(void) {
    UiModel m;
    Settings s;
    uiInit(m);
    settingsApplyDefaults(s);
    uiHandleEvent(m, s, hold(JOY_PUSH), 1000);
    m.menuRow = ROW_CALIBRATE;
    uiHandleEvent(m, s, press(JOY_RIGHT), 2000);
    TEST_ASSERT_EQUAL_UINT8(SCREEN_CALIB, m.screen);
    TEST_ASSERT_TRUE(m.calibRequested);
    TEST_ASSERT_FALSE(m.running);
}

// LEFT on an action row does nothing, exactly as on ROW_RESET.
static void test_calibrate_row_ignores_left(void) {
    UiModel m;
    Settings s;
    uiInit(m);
    settingsApplyDefaults(s);
    uiHandleEvent(m, s, hold(JOY_PUSH), 1000);
    m.menuRow = ROW_CALIBRATE;
    uiHandleEvent(m, s, press(JOY_LEFT), 2000);
    TEST_ASSERT_EQUAL_UINT8(SCREEN_MENU, m.screen);
    TEST_ASSERT_FALSE(m.calibRequested);
}

// The calibration screen consumes raw ADC, not gestures. Every event must
// be ignored here; the adapter that owns the state machine decides when
// the screen is finished.
static void test_calibration_screen_ignores_events(void) {
    UiModel m;
    Settings s;
    uiInit(m);
    settingsApplyDefaults(s);
    m.screen = SCREEN_CALIB;
    uiHandleEvent(m, s, press(JOY_PUSH), 1000);
    TEST_ASSERT_EQUAL_UINT8(SCREEN_CALIB, m.screen);
    uiHandleEvent(m, s, hold(JOY_PUSH), 2000);
    TEST_ASSERT_EQUAL_UINT8(SCREEN_CALIB, m.screen);
}

static void test_calib_finished_returns_to_status(void) {
    UiModel m;
    uiInit(m);
    m.screen = SCREEN_CALIB;
    m.dirty = false;
    uiCalibFinished(m);
    TEST_ASSERT_EQUAL_UINT8(SCREEN_STATUS, m.screen);
    TEST_ASSERT_TRUE(m.dirty);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_starts_stopped_on_the_status_screen);
    RUN_TEST(test_push_toggles_running);
    RUN_TEST(test_status_up_down_cycles_mode_and_wraps);
    RUN_TEST(test_status_left_right_controls_backlight);
    RUN_TEST(test_hold_push_enters_menu_and_push_leaves_it);
    RUN_TEST(test_entering_menu_does_not_toggle_running);
    RUN_TEST(test_menu_selection_wraps);
    RUN_TEST(test_menu_viewport_follows_the_selection);
    RUN_TEST(test_menu_right_cycles_the_selected_value);
    RUN_TEST(test_menu_toggles_boolean_rows);
    RUN_TEST(test_reset_row_restores_defaults_and_raises_a_banner);
    RUN_TEST(test_banner_expires_on_tick);
    RUN_TEST(test_hold_push_in_menu_enters_diag_and_push_leaves);
    RUN_TEST(test_settings_changed_is_not_raised_by_navigation);
    RUN_TEST(test_an_event_the_screen_ignores_leaves_the_frame_clean);
    RUN_TEST(test_backlight_left_when_already_off_changes_nothing);
    RUN_TEST(test_left_on_the_reset_row_changes_nothing);
    RUN_TEST(test_navigation_still_marks_the_frame_dirty);
    RUN_TEST(test_menu_does_not_open_while_running);
    RUN_TEST(test_refused_menu_shows_a_banner);
    RUN_TEST(test_menu_opens_while_stopped);
    RUN_TEST(test_calibrate_row_requests_calibration_on_right);
    RUN_TEST(test_calibrate_row_ignores_left);
    RUN_TEST(test_calibration_screen_ignores_events);
    RUN_TEST(test_calib_finished_returns_to_status);
    return UNITY_END();
}
