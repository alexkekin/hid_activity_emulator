#include <unity.h>

#include "settings.h"
#include "joy_calib.h"

void setUp(void) {}
void tearDown(void) {}

static void test_defaults_are_valid(void) {
    Settings s;
    settingsApplyDefaults(s);
    TEST_ASSERT_TRUE(settingsValid(s));
}

static void test_defaults_reproduce_original_firmware(void) {
    Settings s;
    settingsApplyDefaults(s);
    TEST_ASSERT_EQUAL_UINT8(MODE_KBD_MOUSE, s.mode);
    TEST_ASSERT_EQUAL_UINT8(SPEED_NORMAL, s.typeSpeed);
    TEST_ASSERT_EQUAL_UINT8(PAUSE_LONG, s.cyclePause);
    TEST_ASSERT_EQUAL_UINT8(1, s.autoClear);
    TEST_ASSERT_EQUAL_UINT8(1, s.backlight);
}

static void test_blank_eeprom_block_is_invalid(void) {
    Settings s;
    uint8_t* raw = (uint8_t*)&s;
    for (uint8_t i = 0; i < sizeof(Settings); i++) {
        raw[i] = 0xFF;
    }
    TEST_ASSERT_FALSE(settingsValid(s));
}

static void test_a_field_changed_without_resealing_is_invalid(void) {
    Settings s;
    settingsApplyDefaults(s);
    s.cyclePause = PAUSE_SHORT;
    TEST_ASSERT_FALSE(settingsValid(s));
}

static void test_seal_makes_a_modified_block_valid_again(void) {
    Settings s;
    settingsApplyDefaults(s);
    s.cyclePause = PAUSE_SHORT;
    settingsSeal(s);
    TEST_ASSERT_TRUE(settingsValid(s));
    TEST_ASSERT_EQUAL_UINT8(PAUSE_SHORT, s.cyclePause);
}

static void test_out_of_range_enum_is_rejected_even_with_good_crc(void) {
    Settings s;
    settingsApplyDefaults(s);
    s.typeSpeed = SPEED_COUNT;
    settingsSeal(s);
    TEST_ASSERT_FALSE(settingsValid(s));
}

static void test_preset_lookups(void) {
    Settings s;
    settingsApplyDefaults(s);

    RangeMs speed = settingsTypeSpeed(s);
    TEST_ASSERT_EQUAL_UINT16(20, speed.minMs);
    TEST_ASSERT_EQUAL_UINT16(100, speed.maxMs);

    TEST_ASSERT_EQUAL_UINT32(30000UL, settingsCyclePauseMinMs(s));
    TEST_ASSERT_EQUAL_UINT32(180000UL, settingsCyclePauseMaxMs(s));

    s.cyclePause = PAUSE_SHORT;
    TEST_ASSERT_EQUAL_UINT32(5000UL, settingsCyclePauseMinMs(s));
    TEST_ASSERT_EQUAL_UINT32(15000UL, settingsCyclePauseMaxMs(s));
}

static void test_flush_waits_for_the_quiet_period(void) {
    TEST_ASSERT_FALSE(settingsShouldFlush(false, 1000, 90000));
    TEST_ASSERT_FALSE(settingsShouldFlush(true, 1000, 1000));
    TEST_ASSERT_FALSE(settingsShouldFlush(true, 1000, 2999));
    TEST_ASSERT_TRUE(settingsShouldFlush(true, 1000, 3000));
}

static void test_flush_survives_millis_rollover(void) {
    // dirty at 40 ms before rollover, now 1960 ms after it
    TEST_ASSERT_TRUE(settingsShouldFlush(true, 0xFFFFFFD8UL, 1960UL));
}

// The block is written to EEPROM verbatim and the CRC covers everything
// before the last byte, so any padding the compiler inserts would sit
// under the CRC as indeterminate bytes. The field order avoids padding
// entirely; this test is what keeps it that way.
static void test_block_has_no_padding(void) {
    TEST_ASSERT_EQUAL_UINT8(20, sizeof(Settings));
}

static void test_defaults_are_uncalibrated(void) {
    Settings s;
    settingsApplyDefaults(s);
    TEST_ASSERT_EQUAL_UINT8(0, s.calibrated);
    TEST_ASSERT_TRUE(settingsValid(s));
}

static void test_uncalibrated_block_uses_the_factory_table(void) {
    Settings s;
    settingsApplyDefaults(s);
    JoyBands b = settingsJoyBands(s);
    for (uint8_t i = 0; i < JOY_BAND_COUNT; i++) {
        TEST_ASSERT_EQUAL_INT16(JOY_BANDS[i].maxAdc, b.entry[i].maxAdc);
        TEST_ASSERT_EQUAL_UINT8(JOY_BANDS[i].dir, b.entry[i].dir);
    }
}

static void test_calibrated_block_uses_the_stored_values(void) {
    Settings s;
    settingsApplyDefaults(s);
    const int16_t levels[JOY_BAND_COUNT] = { 150, 350, 550, 60, 750 };
    s.calibrated = 1;
    s.joyIdle = 1020;
    for (uint8_t i = 0; i < JOY_BAND_COUNT; i++) {
        s.joyCentre[i] = levels[i];
    }
    settingsSeal(s);
    TEST_ASSERT_TRUE(settingsValid(s));

    JoyBands b = settingsJoyBands(s);
    for (uint8_t i = 0; i < JOY_BAND_COUNT; i++) {
        TEST_ASSERT_EQUAL_UINT8(CALIB_ORDER[i], joyDecodeBand(b, levels[i]));
    }
}

// A block that claims to be calibrated but cannot produce a ladder must
// not leave the device with an unusable table.
static void test_unusable_stored_values_fall_back_to_the_factory_table(void) {
    Settings s;
    settingsApplyDefaults(s);
    s.calibrated = 1;
    s.joyIdle = 1020;
    for (uint8_t i = 0; i < JOY_BAND_COUNT; i++) {
        s.joyCentre[i] = 500;   // all the same: no ladder
    }
    settingsSeal(s);

    JoyBands b = settingsJoyBands(s);
    TEST_ASSERT_EQUAL_INT16(JOY_BANDS[0].maxAdc, b.entry[0].maxAdc);
}

static void test_out_of_range_calibration_fails_validation(void) {
    Settings s;
    settingsApplyDefaults(s);
    s.calibrated = 1;
    s.joyIdle = 5000;
    settingsSeal(s);
    TEST_ASSERT_FALSE(settingsValid(s));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_defaults_are_valid);
    RUN_TEST(test_defaults_reproduce_original_firmware);
    RUN_TEST(test_blank_eeprom_block_is_invalid);
    RUN_TEST(test_a_field_changed_without_resealing_is_invalid);
    RUN_TEST(test_seal_makes_a_modified_block_valid_again);
    RUN_TEST(test_out_of_range_enum_is_rejected_even_with_good_crc);
    RUN_TEST(test_preset_lookups);
    RUN_TEST(test_flush_waits_for_the_quiet_period);
    RUN_TEST(test_flush_survives_millis_rollover);
    RUN_TEST(test_block_has_no_padding);
    RUN_TEST(test_defaults_are_uncalibrated);
    RUN_TEST(test_uncalibrated_block_uses_the_factory_table);
    RUN_TEST(test_calibrated_block_uses_the_stored_values);
    RUN_TEST(test_unusable_stored_values_fall_back_to_the_factory_table);
    RUN_TEST(test_out_of_range_calibration_fails_validation);
    return UNITY_END();
}
