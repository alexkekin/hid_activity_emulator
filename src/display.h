#pragma once

#include <stdint.h>

#include "joy_calib.h"
#include "settings.h"
#include "ui_model.h"

// Everything the renderer needs, flattened by main.cpp so that the
// display module depends on no other src/ module.
struct UiSnapshot {
    // typing engine
    bool inPause;
    uint8_t lineIndex;         // 1-based position within the current block
    uint8_t lineCount;         // lines per block
    uint8_t stringNumber;      // shown as "STRING n"
    uint8_t charIndex;         // characters typed of the current line
    uint8_t lineLength;        // total characters in the current line
    uint8_t cyclesLeft;        // blocks remaining before auto-clear
    uint32_t pauseRemainingMs; // 0 when not pausing

    // mouse
    int16_t mouseX;
    int16_t mouseY;
    int16_t mouseRadius;

    // diagnostics
    int16_t rawAdc;
    uint8_t decodedDir;
    uint32_t uptimeSec;
    int32_t freeRam;           // 32 KB does not fit int16_t

    // calibration
    uint8_t calibPhase;                 // JoyCalibPhase
    uint8_t calibStep;                  // 0..JOY_BAND_COUNT-1
    uint8_t calibFail;                  // JoyCalibFail
    // Whether calibIdle/calibCentre carry a stored calibration. Kept as its
    // own field rather than inferred from calibIdle == 0: a measured rest
    // level of 0 would mean a wiring fault, not an uncalibrated board, and
    // deriving validity from a data value is what made DIAG lie once already.
    bool calibValid;
    int16_t calibIdle;
    int16_t calibCentre[JOY_BAND_COUNT];
};

// Initialises U8g2, applies contrast and rotation, drives the backlight
// pin from the stored setting, and paints the first frame.
void displayBegin(const Settings& s);

// Drives the backlight pin from the settings block.
void displayApplyBacklight(const Settings& s);

// Reassembles the frame from the model and transmits it, then clears
// m.dirty. Returns immediately when the flag is already clear, so the
// caller may guard or not; the flag is cleared here, once the frame has
// actually reached the panel.
void displayRender(UiModel& m, const Settings& s, const UiSnapshot& snap);
