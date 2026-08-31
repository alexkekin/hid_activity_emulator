#include "joy_calib.h"

const uint8_t CALIB_ORDER[JOY_BAND_COUNT] = {
    JOY_UP, JOY_DOWN, JOY_LEFT, JOY_RIGHT, JOY_PUSH
};

static int16_t absDiff(int16_t a, int16_t b) {
    return (int16_t)(a > b ? a - b : b - a);
}

static void runReset(JoyCalibState& c) {
    c.stable = 0;
    c.accum = 0;
    c.first = 0;
}

static void enterPhase(JoyCalibState& c, uint8_t phase, uint32_t nowMs) {
    c.phase = phase;
    c.phaseStartedMs = nowMs;
    runReset(c);
}

// Accumulates a run of samples that agree within CALIB_REST_TOLERANCE.
// A sample outside tolerance does not merely reset the run, it starts a new
// one from itself — that is what rejects the transit readings a resistor
// ladder produces while the stick travels between positions.
static bool stableRun(JoyCalibState& c, int16_t adc, uint8_t needed) {
    if (c.stable == 0 || absDiff(adc, c.first) > CALIB_REST_TOLERANCE) {
        c.first = adc;
        c.accum = adc;
        c.stable = 1;
    } else {
        c.accum += adc;
        c.stable++;
    }
    return c.stable >= needed;
}

static int16_t runAverage(const JoyCalibState& c) {
    return (int16_t)(c.accum / (int32_t)c.stable);
}

void joyCalibBegin(JoyCalibState& c, uint32_t nowMs) {
    c.step = 0;
    c.failReason = CAL_FAIL_NONE;
    c.idle = 0;
    for (uint8_t i = 0; i < JOY_BAND_COUNT; i++) {
        c.centre[i] = 0;
    }
    enterPhase(c, CAL_MEASURE_REST, nowMs);
}

static bool fail(JoyCalibState& c, uint8_t reason, uint32_t nowMs) {
    c.failReason = reason;
    enterPhase(c, CAL_FAILED, nowMs);
    return true;
}

bool joyCalibUpdate(JoyCalibState& c, int16_t adc, uint32_t nowMs) {
    if (c.phase == CAL_DONE || c.phase == CAL_FAILED) {
        return false;
    }

    // Unsigned subtraction, so this stays correct across the millis rollover.
    if ((uint32_t)(nowMs - c.phaseStartedMs) >= CALIB_STEP_TIMEOUT_MS) {
        return fail(c, CAL_FAIL_TIMEOUT, nowMs);
    }

    switch (c.phase) {
        case CAL_MEASURE_REST:
            if (stableRun(c, adc, CALIB_REST_SAMPLES)) {
                c.idle = runAverage(c);
                enterPhase(c, CAL_CAPTURE, nowMs);
                return true;
            }
            return false;

        case CAL_CAPTURE:
            if (absDiff(adc, c.idle) <= CALIB_MIN_DEVIATION) {
                runReset(c);   // still at rest; nothing to capture
                return false;
            }
            if (stableRun(c, adc, CALIB_CAPTURE_SAMPLES)) {
                c.centre[c.step] = runAverage(c);
                enterPhase(c, CAL_AWAIT_RELEASE, nowMs);
                return true;
            }
            return false;

        case CAL_AWAIT_RELEASE:
            if (absDiff(adc, c.idle) > CALIB_MIN_DEVIATION) {
                runReset(c);   // still held
                return false;
            }
            if (stableRun(c, adc, CALIB_REST_SAMPLES)) {
                c.step++;
                if (c.step < JOY_BAND_COUNT) {
                    enterPhase(c, CAL_CAPTURE, nowMs);
                    return true;
                }
                JoyBands probe;
                if (!joyBandsDerive(c.idle, c.centre, CALIB_ORDER, probe)) {
                    return fail(c, CAL_FAIL_BANDS_OVERLAP, nowMs);
                }
                enterPhase(c, CAL_DONE, nowMs);
                return true;
            }
            return false;

        default:
            return false;
    }
}

bool joyCalibBands(const JoyCalibState& c, JoyBands& out) {
    if (c.phase != CAL_DONE) {
        return false;
    }
    return joyBandsDerive(c.idle, c.centre, CALIB_ORDER, out);
}
