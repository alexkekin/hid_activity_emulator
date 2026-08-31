#pragma once

#include <stdint.h>

// Hardware configuration for the DFRobot LCD12864 Display Shield with
// Joystick (DFR0287) on an Arduino Uno R4 Minima.
//
// The joystick band mapping is not in that category: it is no
// longer an assumption, it is measured by the calibration procedure
// (lib/emu_core/joy_calib.h) and persisted in Settings. JOY_BANDS below
// is only the compiled-in fallback used until a board has been
// calibrated (Settings::calibrated == 0).

// ---------------------------------------------------------------- pins
// SCK and MOSI are not listed: the display runs on the hardware SPI
// peripheral, so the SPI library owns them. On the Uno form factor they
// are D13 and D11, which is exactly how the shield is wired.
#define PIN_LCD_CS         10
#define PIN_LCD_DC          9
#define PIN_LCD_RST         8
#define PIN_BACKLIGHT       7

// A0, the core macro — never the literal 0. On the Renesas core the
// analogRead(pin_size_t) overload maps its argument through
// digitalPinToAnalogPin(), so analogRead(0) addresses digital pin 0 (RX),
// which has no ADC input. Nothing would report it: the firmware would
// build, flash, run, and see a dead joystick, with DIAG unreachable
// because reaching it needs the joystick.
//
// A0 is an Arduino concept and this header also compiles on the host.
// That is safe only because host code never expands this macro.
#define PIN_JOYSTICK_ADC   A0

// ------------------------------------------------------ display tuning
#define LCD_CONTRAST       50   // DFRobot wiki recommends 0
#define LCD_ROTATE_180      1   // set to 0 if mounted inverted
#define LCD_WIDTH         128

// ------------------------------------------------------------ joystick
enum JoyDir : uint8_t {
    JOY_NONE = 0,
    JOY_RIGHT,
    JOY_UP,
    JOY_DOWN,
    JOY_LEFT,
    JOY_PUSH
};

struct JoyBand {
    int16_t maxAdc;
    uint8_t dir;
};

// Ascending by maxAdc, first match wins; anything at or above the last
// entry decodes as JOY_NONE. Bands are taken from a working open-source
// project for this shield. This table is only the compiled-in factory
// fallback, used while Settings::calibrated == 0; a calibrated board
// gets its live table from joyCalibBands()/settingsJoyBands() instead,
// measured directly against the physical stick.
//
// The gap between the top press band and the 1023 idle rail is an idle
// guard band, not slack: the resting reading is nominally 1023, and
// without the band an untrimmed divider that rests a little low decodes
// as a held PUSH. That is not a cosmetic fault — JoyDetector re-arms a
// gesture only on a sample at rest, so a board that never reads as idle
// stays disarmed: every direction is dead on first power-up, and DIAG,
// the one screen that would show why, is out of reach.
// 850 is the value the reference project uses for this boundary, so the
// guard band spans 850..1023 (173 counts) rather than 124.
static const JoyBand JOY_BANDS[] = {
    { 100, JOY_RIGHT },
    { 300, JOY_UP    },
    { 500, JOY_DOWN  },
    { 700, JOY_LEFT  },
    { 850, JOY_PUSH  }
};
static const uint8_t JOY_BAND_COUNT = 5;

// The live decode table, passed by reference instead of reached for as a
// global: after calibration it is derived at runtime, and JOY_BANDS above
// is only what an uncalibrated board falls back to.
struct JoyBands {
    JoyBand entry[JOY_BAND_COUNT];
};

// ---------------------------------------------------- calibration
// All in ADC counts on the 0..1023 scale. UNVERIFIED until measured on
// the board; these are the values most likely to need one revision after
// the first real run, which is why they are named here.
#define CALIB_REST_TOLERANCE   8   // spread allowed within one stable run
#define CALIB_REST_SAMPLES     5   // samples that establish rest
#define CALIB_MIN_DEVIATION   40   // below this, a sample still counts as rest
#define CALIB_CAPTURE_SAMPLES  3   // samples that establish a press centre
#define CALIB_MIN_GAP         60   // smallest accepted gap between centres
#define CALIB_STEP_TIMEOUT_MS 15000UL

#define JOY_LONG_PRESS_MS 800

// ------------------------------------------------------------- presets
struct RangeMs {
    uint16_t minMs;
    uint16_t maxMs;
};

enum EmuMode : uint8_t {
    MODE_KBD = 0,
    MODE_MOUSE = 1,
    MODE_KBD_MOUSE = 2,
    MODE_COUNT = 3
};

enum TypeSpeed : uint8_t {
    SPEED_FAST = 0,
    SPEED_NORMAL = 1,
    SPEED_SLOW = 2,
    SPEED_COUNT = 3
};

// Per-keystroke delay. SPEED_NORMAL is a single range standing in for
// two the original firmware used separately: random(30, 100) while a
// key was held and random(20, 100) between keystrokes.
static const RangeMs TYPE_SPEED_PRESETS[SPEED_COUNT] = {
    { 10, 40 },
    { 20, 100 },
    { 60, 200 }
};

enum CyclePause : uint8_t {
    PAUSE_LONG = 0,
    PAUSE_SHORT = 1,
    PAUSE_OFF = 2,
    PAUSE_COUNT = 3
};

// Pause between blocks, in seconds. PAUSE_LONG reproduces the original.
static const RangeMs CYCLE_PAUSE_PRESETS_S[PAUSE_COUNT] = {
    { 30, 180 },
    { 5, 15 },
    { 0, 0 }
};

// Bound on how far the emulated cursor drifts from its starting position.
// There is no ceiling this value must respect: mouse_walk.cpp clamps the
// returned step to fit int8_t, so a larger radius cannot overflow — it
// just produces a clamped step whose overshoot retires over several ticks.
//
// Fixed at compile time rather than user-selectable: the pull coefficient
// dominates any radius in this range, so a menu row offering a choice
// here would change nothing observable and was decoration, not a setting.
static const int16_t MOUSE_RADIUS_PX = 400;

// ------------------------------------------------------ typing engine
#define CYCLE_MIN            6
#define CYCLE_MAX            9   // inclusive
#define TYPING_ARRAY_COUNT   7
#define TYPING_LINES_PER_ARRAY 6

// ------------------------------------------------------------ settings
#define SETTINGS_MAGIC          0xA6   // 0xA5 was the 7-byte AVR layout
#define SETTINGS_EEPROM_ADDR    0
#define SETTINGS_FLUSH_DELAY_MS 2000
