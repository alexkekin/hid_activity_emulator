#pragma once

#include <stdint.h>

#include "config.h"

enum JoyEventType : uint8_t {
    JOY_EVENT_NONE = 0,
    JOY_EVENT_PRESS,       // short click, emitted on release
    JOY_EVENT_LONG_PRESS   // emitted while held, once per hold
};

struct JoyEvent {
    uint8_t type;  // JoyEventType
    uint8_t dir;   // JoyDir
};

// Maps a raw ADC reading to a direction. Bands are ascending by maxAdc,
// first match wins; anything at or above the last entry is JOY_NONE.
uint8_t joyDecodeBand(const JoyBands& bands, int16_t adc);

// The compiled-in fallback table from config.h, for a board that has not
// been calibrated yet.
JoyBands joyBandsDefault();

// Builds a table from measured press centres and a measured rest level.
// centres and dirs are parallel arrays of JOY_BAND_COUNT entries in prompt
// order; the pairs are sorted by centre here. Boundaries land midway
// between adjacent centres, and the top one midway between the highest
// centre and idle.
//
// Returns false and leaves out untouched when the measurements cannot form
// a usable ladder: adjacent centres closer than CALIB_MIN_GAP, or a
// highest centre within CALIB_MIN_GAP of idle. Rest is assumed to be above
// every press band, which is what the idle guard band means.
bool joyBandsDerive(int16_t idle, const int16_t* centres, const uint8_t* dirs,
                    JoyBands& out);

// Turns a stream of sampled directions into discrete events. One
// update() call per poll; nowMs is a millis()-style timestamp.
//
// A gesture is re-armed only by a sample at rest, never by a change of
// direction. That is what keeps a resting reading which decodes as a
// direction — a miscalibrated divider — from firing a phantom long
// press after every press cycle: the detector starts spent, so nothing
// is reported until it has seen idle at least once, and a direction that
// never returns to idle is reported at most once.
class JoyDetector {
public:
    JoyDetector();
    JoyEvent update(uint8_t dir, uint32_t nowMs);

private:
    enum State : uint8_t {
        ST_IDLE = 0,   // at rest; the next direction starts a gesture
        ST_PRESSED,    // a direction is held and its click is still pending
        ST_CONSUMED    // gesture spent; only a sample at rest re-arms
    };

    uint8_t held;         // direction of the gesture in flight
    uint32_t pressedAtMs;
    uint8_t state;        // State
};
