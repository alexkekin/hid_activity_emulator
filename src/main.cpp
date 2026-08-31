#include <Arduino.h>
#include <Keyboard.h>
#include <TaskScheduler.h>

#include "display.h"
#include "emu_rand.h"
#include "input.h"
#include "joy_calib.h"
#include "cursor.h"
#include "settings_store.h"
#include "typing.h"
#include "ui_model.h"

/***************************************************************************
 * Hardware
 *   Mainboard: Arduino Uno R4 Minima
 *   Shield: DFRobot Gravity LCD12864 Display Shield with Joystick (DFR0287)
 *
 * Controls
 *   STATUS: push toggles RUN/STOP, up/down cycle the emulation mode,
 *           left/right switch the backlight, hold push opens the menu —
 *           only while stopped; while running, a hold shows STOP FIRST
 *           instead.
 *   MENU:   up/down select a row, left/right change its value (or trigger
 *           an action row: Calibrate joystick, Reset defaults),
 *           push returns to STATUS, hold push opens DIAG.
 *   DIAG:   push returns to STATUS.
 ***************************************************************************/

static Settings settings;
static UiModel ui;
static UiSnapshot snapshot;
static JoyCalibState calib;

static uint32_t uptimeSec = 0;
static uint32_t pauseEndMs = 0;
static bool seeded = false;

void scanKeyCB();
void renderCB();
void tickCB();
void typeTextCB();
void moveMouseCB();

Scheduler runner;

Task taskScanKey(50, TASK_FOREVER, &scanKeyCB);
Task taskRender(40, TASK_FOREVER, &renderCB);
Task taskTick(1000, TASK_FOREVER, &tickCB);
Task taskTypeText(100, TASK_FOREVER, &typeTextCB);
Task taskMoveMouse(100, TASK_FOREVER, &moveMouseCB);

// Bytes between the top of the stack and the top of the heap. newlib
// exposes the heap break through sbrk(0); the AVR __heap_start/__brkval
// symbols this used before do not exist on ARM.
extern "C" char* sbrk(int incr);

static int32_t freeRam() {
    char probe;
    return (int32_t)(&probe - sbrk(0));
}

static void fillSnapshot() {
    const TypingStatus& t = typingStatus();

    snapshot.inPause = t.inPause;
    snapshot.lineIndex = t.lineIndex;
    snapshot.lineCount = t.lineCount;
    snapshot.stringNumber = t.stringNumber;
    snapshot.charIndex = t.charIndex;
    snapshot.lineLength = t.lineLength;
    snapshot.cyclesLeft = t.cyclesLeft;

    uint32_t now = millis();
    if (t.inPause && pauseEndMs != 0 && (int32_t)(pauseEndMs - now) > 0) {
        snapshot.pauseRemainingMs = pauseEndMs - now;
    } else {
        snapshot.pauseRemainingMs = 0;
    }

    snapshot.mouseX = cursorX();
    snapshot.mouseY = cursorY();
    snapshot.mouseRadius = MOUSE_RADIUS_PX;

    snapshot.rawAdc = inputRawAdc();
    snapshot.decodedDir = inputDecodedDir();
    snapshot.uptimeSec = uptimeSec;
    snapshot.freeRam = freeRam();

    snapshot.calibPhase = calib.phase;
    snapshot.calibStep = calib.step;
    snapshot.calibFail = calib.failReason;
    // DIAG must report what is actually installed, not this session's
    // transient calibration run: on a calibrated board that boots
    // normally, joyCalibBegin() is never called, so `calib` would stay at
    // its zero-initialised default and DIAG would claim "factory" while
    // settingsJoyBands() is in fact using the stored table. calibPhase/
    // calibStep/calibFail stay sourced from `calib` above -- the SCREEN_
    // CALIB body needs the live phase -- but the DIAG numbers come from
    // settings, gated on settings.calibrated exactly like settingsJoyBands()
    // itself is.
    snapshot.calibValid = (settings.calibrated != 0);
    if (settings.calibrated) {
        snapshot.calibIdle = settings.joyIdle;
        for (uint8_t i = 0; i < JOY_BAND_COUNT; i++) {
            snapshot.calibCentre[i] = settings.joyCentre[i];
        }
    } else {
        snapshot.calibIdle = 0;
        for (uint8_t i = 0; i < JOY_BAND_COUNT; i++) {
            snapshot.calibCentre[i] = 0;
        }
    }
}

// Installs the just-finished procedure's table in RAM only -- settings is
// not touched here. Called the moment the state machine reaches CAL_DONE,
// before the success screen appears: the confirming press has to be
// decodable, which requires the fresh table to already be live.
static void calibrationInstall(const JoyCalibState& c) {
    JoyBands b;
    if (joyCalibBands(c, b)) {
        inputSetBands(b);
    }
}

// Persists the just-confirmed calibration and marks the store dirty.
// Called only on the confirming press at CAL_DONE (see scanKeyCB), so a
// user who never confirms leaves settings untouched: a power cycle simply
// runs the procedure again. That is intended -- losing five measurements
// the user can redo in fifteen seconds is strictly better than committing
// a table that turns out to have no reachable gesture and cannot be
// escaped short of the boot probe below.
static void calibrationConfirm(const JoyCalibState& c, uint32_t nowMs) {
    settings.calibrated = 1;
    settings.joyIdle = c.idle;
    for (uint8_t i = 0; i < JOY_BAND_COUNT; i++) {
        settings.joyCentre[i] = c.centre[i];
    }
    settingsSeal(settings);
    settingsStoreMarkDirty(nowMs);
    uiCalibFinished(ui);
}

// True when the stick is not at rest during the first 200 ms after
// power-up. That reading used to be a dead end: JoyDetector re-arms only
// on a sample at rest, so a board that never reads idle left every
// direction dead with DIAG out of reach. The same condition is now the
// way out — hold the stick while powering up to force recalibration.
//
// Table-independent by design: comparing the raw sample against a
// reference rest level, rather than decoding it through the installed
// bands, is what makes this rescue a stored table that decodes every
// press as JOY_NONE, not just one that decodes rest as a direction. The
// reference is the measured rest level from settings when the board is
// calibrated, or the nominal 1023 idle rail otherwise -- either way it is
// independent of whether the press bands themselves are any good.
//
// Blocking here is not a violation of the no-delay rule: setup() runs
// before runner.execute(), so there is no task to starve.
static bool stickHeldAtBoot() {
    int16_t reference = settings.calibrated ? settings.joyIdle : 1023;
    uint8_t held = 0;
    for (uint8_t i = 0; i < 20; i++) {
        int16_t raw = inputSample();
        int16_t deviation = (int16_t)(raw - reference);
        if (deviation < 0) {
            deviation = (int16_t)(-deviation);
        }
        if (deviation > CALIB_MIN_DEVIATION) {
            held++;
        }
        delayMicroseconds(10000);
    }
    return held >= 15;
}

void setup() {
    // The Renesas core defaults to 10 bits, which is what the JOY_BANDS
    // table assumes. Stated explicitly rather than inherited.
    analogReadResolution(10);

    settingsStoreLoad(settings);
    uiInit(ui);
    typingBegin();

    inputSetBands(settingsJoyBands(settings));

    if (!settings.calibrated || stickHeldAtBoot()) {
        joyCalibBegin(calib, millis());
        ui.screen = SCREEN_CALIB;
        ui.dirty = true;
    }

    displayBegin(settings);

    Keyboard.begin();
    cursorBegin();

    runner.addTask(taskScanKey);
    runner.addTask(taskRender);
    runner.addTask(taskTick);
    runner.addTask(taskTypeText);
    runner.addTask(taskMoveMouse);

    taskScanKey.enable();
    taskRender.enable();
    taskTick.enable();
    taskTypeText.enable();
    taskMoveMouse.enable();
}

void loop() {
    runner.execute();
}

void scanKeyCB() {
    uint32_t now = millis();

    if (ui.screen == SCREEN_CALIB) {
        if (ui.calibRequested) {
            joyCalibBegin(calib, now);
            ui.calibRequested = false;
        }
        int16_t raw = inputSample();
        uint8_t before = calib.phase;
        if (joyCalibUpdate(calib, raw, now)) {
            ui.dirty = true;
            if (before != CAL_DONE && calib.phase == CAL_DONE) {
                calibrationInstall(calib);
            }
        }
        // Only once the procedure has settled do gestures mean anything
        // again, and then they are decoded with the fresh table.
        if (calib.phase == CAL_DONE || calib.phase == CAL_FAILED) {
            JoyEvent ev = inputDetect(now);
            if (calib.phase == CAL_DONE && ev.type == JOY_EVENT_PRESS) {
                // Any decodable press confirms, not only JOY_PUSH: the push
                // was meant as a self-test of the band next to the idle
                // guard, but a self-test with no failure handler is a trap.
                // A wrong-but-passing table can mismap which physical
                // direction reads as which JoyDir, so requiring the exact
                // JOY_PUSH label could leave no reachable way to confirm at
                // all. Any click proves the table decodes at least one
                // press well enough to reach the menu.
                calibrationConfirm(calib, now);
            } else if (calib.phase == CAL_FAILED &&
                       ev.type == JOY_EVENT_LONG_PRESS) {
                // On CAL_FAILED the old table is still installed, because
                // nothing was saved. If that table is unusable the retry
                // gesture cannot be seen either, and the way out is a
                // power cycle with the stick held -- which is exactly
                // what stickHeldAtBoot() is for.
                joyCalibBegin(calib, now);
                ui.dirty = true;
            }
        }
        return;
    }

    JoyEvent ev = inputPoll(now);
    if (ev.type == JOY_EVENT_NONE) {
        return;
    }

    // The first physical interaction is the only unpredictable moment
    // this device has, so it is the seed. Without it every boot replays
    // an identical "random" sequence.
    if (!seeded) {
        emuRandomSeed(micros());
        seeded = true;
    }

    uint8_t backlightBefore = settings.backlight;
    uiHandleEvent(ui, settings, ev, now);

    if (settings.backlight != backlightBefore) {
        displayApplyBacklight(settings);
    }
    if (ui.settingsChanged) {
        settingsStoreMarkDirty(now);
        ui.settingsChanged = false;
    }
}

void renderCB() {
    if (ui.dirty) {
        fillSnapshot();
        displayRender(ui, settings, snapshot);
    }
}

void tickCB() {
    uptimeSec++;
    uiTick(ui, millis());
    settingsStoreTick(settings, millis());
    // The status body shows a live countdown and a live character
    // counter, so the frame is stale after every second.
    ui.dirty = true;
}

void typeTextCB() {
    uint32_t now = millis();
    bool wasPausing = typingStatus().inPause;

    uint32_t next = typingTask(settings, ui.running);

    const TypingStatus& t = typingStatus();
    if (t.pauseRemainingMs != 0) {
        pauseEndMs = now + t.pauseRemainingMs;
    } else if (!t.inPause) {
        pauseEndMs = 0;
    }
    if (wasPausing != t.inPause) {
        ui.dirty = true;
    }

    taskTypeText.setInterval(next);
}

void moveMouseCB() {
    cursorTask(settings, ui.running);
}
