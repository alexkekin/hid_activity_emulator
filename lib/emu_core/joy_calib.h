#pragma once

#include <stdint.h>

#include "config.h"
#include "input_logic.h"

// Joystick calibration. The procedure cannot decode bands — it is what
// produces them — and does not need to: the on-screen prompt supplies the
// direction, and the ADC reading is the measurement. Everything here works
// on the raw sample plus two notions, deviation from rest and stability
// over consecutive samples.

enum JoyCalibPhase : uint8_t {
    CAL_MEASURE_REST = 0,  // establishing the idle level
    CAL_CAPTURE,           // waiting for the prompted direction
    CAL_AWAIT_RELEASE,     // waiting for the stick to return to rest
    CAL_DONE,              // validated; joyCalibBands() is meaningful
    CAL_FAILED             // nothing was measured that can be used
};

enum JoyCalibFail : uint8_t {
    CAL_FAIL_NONE = 0,
    CAL_FAIL_TIMEOUT,       // a phase never settled
    CAL_FAIL_BANDS_OVERLAP  // the five centres do not form a ladder
};

// Prompt order. Natural for the user; the pairs are sorted by value when
// the table is derived, so this order carries no other meaning.
extern const uint8_t CALIB_ORDER[JOY_BAND_COUNT];

struct JoyCalibState {
    uint8_t phase;                     // JoyCalibPhase
    uint8_t step;                      // 0..JOY_BAND_COUNT-1, indexes CALIB_ORDER
    uint8_t failReason;                // JoyCalibFail
    int16_t idle;                      // measured rest level
    int16_t centre[JOY_BAND_COUNT];    // measured centres, in prompt order

    // Run tracking, not for display.
    uint8_t stable;                    // samples in the current run
    int32_t accum;                     // their sum
    int16_t first;                     // the run's first sample
    uint32_t phaseStartedMs;
};

void joyCalibBegin(JoyCalibState& c, uint32_t nowMs);

// One sample per poll. Returns true when something the screen shows
// changed, so the caller can mark the frame dirty.
bool joyCalibUpdate(JoyCalibState& c, int16_t adc, uint32_t nowMs);

// Fills out from the measured values. True only in CAL_DONE.
bool joyCalibBands(const JoyCalibState& c, JoyBands& out);
