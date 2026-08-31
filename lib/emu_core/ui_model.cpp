#include "ui_model.h"

static uint8_t cycleForward(uint8_t value, uint8_t count) {
    return (uint8_t)((value + 1) % count);
}

static uint8_t cycleBackward(uint8_t value, uint8_t count) {
    return (uint8_t)((value + count - 1) % count);
}

static void scrollIntoView(UiModel& m) {
    if (m.menuRow < m.menuTop) {
        m.menuTop = m.menuRow;
    } else if (m.menuRow >= (uint8_t)(m.menuTop + MENU_VISIBLE_ROWS)) {
        m.menuTop = (uint8_t)(m.menuRow - MENU_VISIBLE_ROWS + 1);
    }
}

// Applies one step to the value of the selected row. step is +1 or -1.
// Returns true when a setting was actually modified.
static bool stepRowValue(UiModel& m, Settings& s, int8_t step, uint32_t nowMs) {
    switch (m.menuRow) {
        case ROW_MODE:
            s.mode = (step > 0) ? cycleForward(s.mode, MODE_COUNT)
                                : cycleBackward(s.mode, MODE_COUNT);
            return true;
        case ROW_TYPE_SPEED:
            s.typeSpeed = (step > 0) ? cycleForward(s.typeSpeed, SPEED_COUNT)
                                     : cycleBackward(s.typeSpeed, SPEED_COUNT);
            return true;
        case ROW_CYCLE_PAUSE:
            s.cyclePause = (step > 0) ? cycleForward(s.cyclePause, PAUSE_COUNT)
                                      : cycleBackward(s.cyclePause, PAUSE_COUNT);
            return true;
        case ROW_AUTO_CLEAR:
            s.autoClear = s.autoClear ? 0 : 1;
            return true;
        case ROW_BACKLIGHT:
            s.backlight = s.backlight ? 0 : 1;
            return true;
        case ROW_CALIBRATE:
            if (step > 0) {
                m.screen = SCREEN_CALIB;
                m.calibRequested = true;
                // The procedure owns the ADC; nothing may be typed while
                // it runs.
                m.running = false;
                m.dirty = true;
            }
            return false;   // nothing persisted changed here
        case ROW_RESET:
            if (step > 0) {
                settingsApplyDefaults(s);
                m.bannerUntilMs = nowMs + UI_BANNER_MS;
                return true;
            }
            return false;
        default:
            return false;
    }
}

void uiInit(UiModel& m) {
    m.screen = SCREEN_STATUS;
    m.menuRow = ROW_MODE;
    m.menuTop = 0;
    m.running = false;
    m.bannerUntilMs = 0;
    m.settingsChanged = false;
    m.dirty = true;
    m.calibRequested = false;
}

void uiHandleEvent(UiModel& m, Settings& s, const JoyEvent& ev, uint32_t nowMs) {
    if (ev.type == JOY_EVENT_NONE) {
        return;
    }

    bool changed = false;  // a persisted setting was modified
    bool touched = false;  // something the frame shows was modified

    if (ev.type == JOY_EVENT_LONG_PRESS) {
        if (ev.dir != JOY_PUSH) {
            return;
        }
        if (m.screen == SCREEN_STATUS) {
            if (m.running) {
                // A hold that silently does nothing reads as a fault.
                m.bannerUntilMs = nowMs + UI_BANNER_MS;
                m.dirty = true;
                return;
            }
            m.screen = SCREEN_MENU;
            m.menuRow = ROW_MODE;
            m.menuTop = 0;
            m.dirty = true;
        } else if (m.screen == SCREEN_MENU) {
            m.screen = SCREEN_DIAG;
            m.dirty = true;
        }
        // A hold on DIAG or CALIB goes nowhere: leave the frame alone so an
        // unnecessary redraw does not cost a frame reassembly plus a
        // blocking SPI transfer.
        return;
    }

    switch (m.screen) {
        case SCREEN_STATUS:
            switch (ev.dir) {
                case JOY_PUSH:
                    m.running = !m.running;
                    touched = true;
                    break;
                case JOY_UP:
                    s.mode = cycleBackward(s.mode, MODE_COUNT);
                    changed = true;
                    break;
                case JOY_DOWN:
                    s.mode = cycleForward(s.mode, MODE_COUNT);
                    changed = true;
                    break;
                case JOY_LEFT:
                    if (s.backlight != 0) {
                        s.backlight = 0;
                        changed = true;
                    }
                    break;
                case JOY_RIGHT:
                    if (s.backlight != 1) {
                        s.backlight = 1;
                        changed = true;
                    }
                    break;
                default:
                    break;
            }
            break;

        case SCREEN_MENU:
            switch (ev.dir) {
                case JOY_PUSH:
                    m.screen = SCREEN_STATUS;
                    touched = true;
                    break;
                case JOY_UP:
                    m.menuRow = cycleBackward(m.menuRow, ROW_COUNT);
                    scrollIntoView(m);
                    touched = true;
                    break;
                case JOY_DOWN:
                    m.menuRow = cycleForward(m.menuRow, ROW_COUNT);
                    scrollIntoView(m);
                    touched = true;
                    break;
                case JOY_RIGHT:
                    changed = stepRowValue(m, s, +1, nowMs);
                    break;
                case JOY_LEFT:
                    changed = stepRowValue(m, s, -1, nowMs);
                    break;
                default:
                    break;
            }
            break;

        case SCREEN_DIAG:
            if (ev.dir == JOY_PUSH) {
                m.screen = SCREEN_STATUS;
                touched = true;
            }
            break;

        case SCREEN_CALIB:
            // Raw ADC drives this screen, not gestures. The adapter
            // decides when it is over.
            break;

        default:
            break;
    }

    if (changed) {
        settingsSeal(s);
        m.settingsChanged = true;
    }
    // Only a real change marks the frame dirty: an unnecessary redraw costs
    // a full frame reassembly plus a blocking ~2-4 ms SPI transfer, so an
    // event the current screen ignores must not trigger one.
    if (changed || touched) {
        m.dirty = true;
    }
}

void uiTick(UiModel& m, uint32_t nowMs) {
    if (m.bannerUntilMs != 0 && (int32_t)(nowMs - m.bannerUntilMs) >= 0) {
        m.bannerUntilMs = 0;
        m.dirty = true;
    }
}

void uiCalibFinished(UiModel& m) {
    m.screen = SCREEN_STATUS;
    m.calibRequested = false;
    m.dirty = true;
}
