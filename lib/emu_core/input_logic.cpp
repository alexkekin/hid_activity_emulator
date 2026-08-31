#include "input_logic.h"

uint8_t joyDecodeBand(const JoyBands& bands, int16_t adc) {
    for (uint8_t i = 0; i < JOY_BAND_COUNT; i++) {
        if (adc < bands.entry[i].maxAdc) {
            return bands.entry[i].dir;
        }
    }
    return JOY_NONE;
}

JoyBands joyBandsDefault() {
    JoyBands b;
    for (uint8_t i = 0; i < JOY_BAND_COUNT; i++) {
        b.entry[i] = JOY_BANDS[i];
    }
    return b;
}

bool joyBandsDerive(int16_t idle, const int16_t* centres, const uint8_t* dirs,
                    JoyBands& out) {
    int16_t c[JOY_BAND_COUNT];
    uint8_t d[JOY_BAND_COUNT];
    for (uint8_t i = 0; i < JOY_BAND_COUNT; i++) {
        c[i] = centres[i];
        d[i] = dirs[i];
    }

    // Insertion sort by centre. Five elements; nothing cleverer is warranted.
    for (uint8_t i = 1; i < JOY_BAND_COUNT; i++) {
        int16_t cv = c[i];
        uint8_t dv = d[i];
        uint8_t j = i;
        while (j > 0 && c[j - 1] > cv) {
            c[j] = c[j - 1];
            d[j] = d[j - 1];
            j--;
        }
        c[j] = cv;
        d[j] = dv;
    }

    for (uint8_t i = 1; i < JOY_BAND_COUNT; i++) {
        if (c[i] - c[i - 1] < CALIB_MIN_GAP) {
            return false;
        }
    }
    if (idle - c[JOY_BAND_COUNT - 1] < CALIB_MIN_GAP) {
        return false;
    }

    for (uint8_t i = 0; i < JOY_BAND_COUNT - 1; i++) {
        out.entry[i].maxAdc = (int16_t)((c[i] + c[i + 1]) / 2);
        out.entry[i].dir = d[i];
    }
    out.entry[JOY_BAND_COUNT - 1].maxAdc =
        (int16_t)((c[JOY_BAND_COUNT - 1] + idle) / 2);
    out.entry[JOY_BAND_COUNT - 1].dir = d[JOY_BAND_COUNT - 1];
    return true;
}

// Starting spent, not idle, is deliberate: a board whose resting reading
// already decodes as a direction must report nothing at all rather than
// walk the UI to the DIAG screen 800 ms after power-up.
JoyDetector::JoyDetector()
    : held(JOY_NONE), pressedAtMs(0), state(ST_CONSUMED) {}

JoyEvent JoyDetector::update(uint8_t dir, uint32_t nowMs) {
    JoyEvent out = { JOY_EVENT_NONE, JOY_NONE };

    switch (state) {
        case ST_IDLE:
            if (dir != JOY_NONE) {
                held = dir;
                pressedAtMs = nowMs;
                state = ST_PRESSED;
            }
            break;

        case ST_PRESSED:
            if (dir == held) {
                if ((uint32_t)(nowMs - pressedAtMs) >= JOY_LONG_PRESS_MS) {
                    out.type = JOY_EVENT_LONG_PRESS;
                    out.dir = held;
                    state = ST_CONSUMED;
                }
            } else {
                // Either the release itself or a transit sample on the way
                // to it — on a switch ladder the two are indistinguishable,
                // and the click the user meant belongs to the held
                // direction either way. A transit sample leaves the gesture
                // spent, so the band it passed through cannot claim a click
                // of its own when the reading reaches the idle rail.
                out.type = JOY_EVENT_PRESS;
                out.dir = held;
                state = (dir == JOY_NONE) ? ST_IDLE : ST_CONSUMED;
            }
            break;

        case ST_CONSUMED:
        default:
            // pressedAtMs is left alone: nothing short of rest re-arms the
            // long-press timer.
            if (dir == JOY_NONE) {
                held = JOY_NONE;
                state = ST_IDLE;
            }
            break;
    }
    return out;
}
