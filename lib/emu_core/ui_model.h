#pragma once

#include <stdint.h>

#include "config.h"
#include "input_logic.h"
#include "settings.h"

enum UiScreen : uint8_t {
    SCREEN_STATUS = 0,
    SCREEN_MENU,
    SCREEN_DIAG,
    SCREEN_CALIB
};

enum MenuRow : uint8_t {
    ROW_MODE = 0,
    ROW_TYPE_SPEED,
    ROW_CYCLE_PAUSE,
    ROW_AUTO_CLEAR,
    ROW_BACKLIGHT,
    ROW_CALIBRATE,
    ROW_RESET,       // destructive, so it stays last
    ROW_COUNT
};

// Body height is 47 px and the body font is 10 px tall, so four rows fit.
#define MENU_VISIBLE_ROWS 4
#define UI_BANNER_MS      1000

struct UiModel {
    uint8_t screen;           // UiScreen
    uint8_t menuRow;          // MenuRow
    uint8_t menuTop;          // first row of the visible viewport
    bool running;             // RUN when true, STOP when false
    uint32_t bannerUntilMs;   // reset confirmation, 0 when hidden
    bool settingsChanged;     // a setting was modified; store should flush
    bool dirty;               // the frame needs reassembly
    bool calibRequested;      // the adapter should start the procedure
};

void uiInit(UiModel& m);

// Applies one joystick event. Mutates both the UI state and the
// settings block; a modified block is resealed here, so the caller can
// persist it as-is.
void uiHandleEvent(UiModel& m, Settings& s, const JoyEvent& ev, uint32_t nowMs);

// Once-per-second housekeeping: expires the banner.
void uiTick(UiModel& m, uint32_t nowMs);

// Leaves the calibration screen. Called by the adapter that owns the
// calibration state machine, which is the only thing that knows the
// procedure is over.
void uiCalibFinished(UiModel& m);
