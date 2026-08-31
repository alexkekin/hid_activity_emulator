#include "display.h"

#include <Arduino.h>
#include <U8g2lib.h>

#include "text_format.h"

static U8G2_ST7565_NHD_C12864_F_4W_HW_SPI u8g2(
    LCD_ROTATE_180 ? U8G2_R2 : U8G2_R0,
    /* cs=*/PIN_LCD_CS, /* dc=*/PIN_LCD_DC, /* reset=*/PIN_LCD_RST);

// Plain string literals throughout. On this part they live in .rodata and
// are read from Flash directly, so the PROGMEM/F() machinery the AVR build
// needed is gone. drawBadge measures its strings with getStrWidth, which
// reads them like any other pointer.

// ------------------------------------------------------------ helpers
static void drawBadge(uint8_t x, uint8_t y, const char* text, bool filled) {
    uint8_t w = (uint8_t)(u8g2.getStrWidth(text) + 6);
    if (filled) {
        u8g2.drawBox(x, y, w, 13);
        u8g2.setDrawColor(0);
        u8g2.drawStr(x + 3, y + 10, text);
        u8g2.setDrawColor(1);
    } else {
        u8g2.drawFrame(x, y, w, 13);
        u8g2.drawStr(x + 3, y + 10, text);
    }
}

static const char* modeLabel(uint8_t mode) {
    switch (mode) {
        case MODE_KBD:
            return "K";
        case MODE_MOUSE:
            return "M";
        default:
            return "K+M";
    }
}

// Appends src to out, never overrunning outSize.
static void appendStr(char* out, uint8_t outSize, const char* src) {
    uint8_t i = 0;
    while (out[i] != '\0' && i < (uint8_t)(outSize - 1)) {
        i++;
    }
    uint8_t j = 0;
    while (src[j] != '\0' && i < (uint8_t)(outSize - 1)) {
        out[i++] = src[j++];
    }
    out[i] = '\0';
}

static void drawTopBar(const UiModel& m, const Settings& s,
                       const UiSnapshot& snap) {
    u8g2.setFont(u8g2_font_7x13B_tr);
    if (m.screen == SCREEN_CALIB) {
        if (snap.calibPhase == CAL_CAPTURE) {
            u8g2.setCursor(0, 12);
            u8g2.print("CALIBRATION ");
            u8g2.print((int)(snap.calibStep + 1));
            u8g2.print("/5");
        } else if (snap.calibPhase == CAL_DONE) {
            u8g2.setCursor(0, 12);
            u8g2.print("CALIBRATED");
        } else if (snap.calibPhase == CAL_FAILED) {
            u8g2.setCursor(0, 12);
            u8g2.print("CALIB FAILED");
        } else {
            u8g2.setCursor(0, 12);
            u8g2.print("CALIBRATION");
        }
        u8g2.drawHLine(0, 16, LCD_WIDTH);
        return;
    }
    drawBadge(0, 1, m.running ? "RUN" : "STOP", m.running);
    drawBadge(46, 1, modeLabel(s.mode), false);
    drawBadge(101, 1, "BL", s.backlight != 0);
    u8g2.drawHLine(0, 16, LCD_WIDTH);
}

static void drawProgressBar(uint8_t x, uint8_t y, uint8_t w, uint8_t h,
                            uint8_t done, uint8_t total) {
    u8g2.drawFrame(x, y, w, h);
    if (total == 0) {
        return;
    }
    if (done > total) {
        done = total;
    }
    uint8_t inner = (uint8_t)(w - 4);
    uint8_t filled = (uint8_t)(((uint16_t)inner * done) / total);
    if (filled > 0) {
        u8g2.drawBox((uint8_t)(x + 2), (uint8_t)(y + 2), filled,
                     (uint8_t)(h - 4));
    }
}

// ------------------------------------------------------- status screen
static void drawStatusBody(const Settings& s, const UiModel& m,
                           const UiSnapshot& snap) {
    u8g2.setFont(u8g2_font_6x10_tf);

    if (m.bannerUntilMs != 0) {
        u8g2.setCursor(2, 40);
        u8g2.print("STOP FIRST");
        return;
    }

    if (!m.running) {
        u8g2.setCursor(38, 44);
        u8g2.print("- idle -");
        return;
    }

    if (s.mode == MODE_MOUSE) {
        u8g2.setCursor(2, 30);
        u8g2.print("x=");
        u8g2.print(snap.mouseX);
        u8g2.print(" y=");
        u8g2.print(snap.mouseY);
        u8g2.setCursor(2, 42);
        u8g2.print("radius ");
        u8g2.print(snap.mouseRadius);
        return;
    }

    if (snap.inPause) {
        u8g2.setCursor(2, 28);
        u8g2.print("PAUSE");
        char countdown[8];
        formatCountdown(snap.pauseRemainingMs, countdown, sizeof(countdown));
        u8g2.setFont(u8g2_font_logisoso16_tn);
        uint8_t w = (uint8_t)u8g2.getStrWidth(countdown);
        u8g2.drawStr((uint8_t)((LCD_WIDTH - w) / 2), 48, countdown);
        u8g2.setFont(u8g2_font_6x10_tf);
        u8g2.setCursor(2, 62);
        u8g2.print("until next block");
        return;
    }

    u8g2.setCursor(2, 28);
    u8g2.print("TYPING ");
    u8g2.print(snap.lineIndex);
    u8g2.print("/");
    u8g2.print(snap.lineCount);

    u8g2.setCursor(2, 40);
    u8g2.print("STRING ");
    u8g2.print(snap.stringNumber);
    drawProgressBar(2, 44, 96, 8, snap.charIndex, snap.lineLength);

    u8g2.setCursor(2, 62);
    u8g2.print("clear in ");
    u8g2.print(snap.cyclesLeft);
}

// --------------------------------------------------------- menu screen
// Trailing spaces align the values into a column.
static const char* rowLabel(uint8_t row) {
    switch (row) {
        case ROW_MODE:
            return "Mode      ";
        case ROW_TYPE_SPEED:
            return "Speed     ";
        case ROW_CYCLE_PAUSE:
            return "Pause     ";
        case ROW_AUTO_CLEAR:
            return "Clear     ";
        case ROW_BACKLIGHT:
            return "Backlight ";
        case ROW_CALIBRATE:
            return "Calibrate joystick";
        default:
            return "Reset defaults";
    }
}

static void appendValueLabel(char* out, uint8_t outSize, uint8_t row,
                             const Settings& s) {
    const char* value = "";
    switch (row) {
        case ROW_MODE:
            value = modeLabel(s.mode);
            break;
        case ROW_TYPE_SPEED:
            value = (s.typeSpeed == SPEED_FAST)     ? "fast"
                    : (s.typeSpeed == SPEED_NORMAL) ? "normal"
                                                    : "slow";
            break;
        case ROW_CYCLE_PAUSE:
            value = (s.cyclePause == PAUSE_LONG)    ? "long"
                    : (s.cyclePause == PAUSE_SHORT) ? "short"
                                                    : "off";
            break;
        case ROW_AUTO_CLEAR:
            value = s.autoClear ? "on" : "off";
            break;
        case ROW_BACKLIGHT:
            value = s.backlight ? "on" : "off";
            break;
        default:
            break;
    }
    appendStr(out, outSize, value);
}

static void drawMenuBody(const UiModel& m, const Settings& s) {
    u8g2.setFont(u8g2_font_6x10_tf);

    if (m.bannerUntilMs != 0) {
        u8g2.setCursor(2, 40);
        u8g2.print("Defaults restored");
        return;
    }

    for (uint8_t i = 0; i < MENU_VISIBLE_ROWS; i++) {
        uint8_t row = (uint8_t)(m.menuTop + i);
        if (row >= ROW_COUNT) {
            break;
        }

        char line[28];
        line[0] = '\0';
        appendStr(line, sizeof(line), rowLabel(row));
        appendValueLabel(line, sizeof(line), row, s);

        uint8_t y = (uint8_t)(19 + i * 11);
        bool selected = (row == m.menuRow);
        if (selected) {
            u8g2.drawBox(0, y, LCD_WIDTH, 11);
            u8g2.setDrawColor(0);
        }
        u8g2.drawStr(3, (uint8_t)(y + 9), line);
        if (selected) {
            u8g2.setDrawColor(1);
        }
    }
}

// --------------------------------------------------------- diag screen
//
// The DIAG body already used all four available 11 px-pitch rows (28, 39,
// 50, 61) inside the 47 px area below the top bar's hairline (16) and
// above the panel's bottom edge (64) -- there is no room left to simply
// append rows. The five calibration centres plus the idle level also do
// not fit on one 128 px-wide row by themselves. Both problems are solved
// together: A0+DIR share row 1 and UP+RAM share row 2 (freeing rows 3 and
// 4, at the same unchanged y-coordinates 50 and 61), which leaves exactly
// two rows for "cal: <idle>" and the five centres -- full data, no
// truncation, no new coordinates, no collision with anything above.
static void drawDiagBody(const UiSnapshot& snap) {
    u8g2.setFont(u8g2_font_6x10_tf);

    u8g2.setCursor(2, 28);
    u8g2.print("A0 ");
    u8g2.print(snap.rawAdc);
    u8g2.print("  DIR ");
    u8g2.print(snap.decodedDir);

    u8g2.setCursor(2, 39);
    u8g2.print("UP ");
    u8g2.print(snap.uptimeSec);
    u8g2.print("s  RAM ");
    u8g2.print(snap.freeRam);

    u8g2.setCursor(2, 50);
    if (!snap.calibValid) {
        u8g2.print("cal: factory");
        return;
    }
    u8g2.print("cal: ");
    u8g2.print(snap.calibIdle);

    // u8g2_font_4x6_tr, not the body's 6x10: five centres space-separated
    // at up to 4 digits each is up to 24 characters, which does not fit
    // 128 px at 6 px/char (144 px) but does at 4 px/char (96 px, ~30 px
    // of margin). y=61 is unchanged from the 6x10 layout this replaces --
    // that baseline was already proven safe for a 10 px-tall font, so a
    // 6 px-tall font at the same baseline sits strictly inside the same
    // bounds, with more clearance both above (into row 3's ink) and below
    // (before the panel's bottom edge at 64).
    u8g2.setFont(u8g2_font_4x6_tr);
    u8g2.setCursor(2, 61);
    for (uint8_t i = 0; i < JOY_BAND_COUNT; i++) {
        if (i != 0) {
            u8g2.print(' ');
        }
        u8g2.print(snap.calibCentre[i]);
    }
    u8g2.setFont(u8g2_font_6x10_tf);
}

// --------------------------------------------------------- calib screen
static const char* calibDirName(uint8_t dir) {
    switch (dir) {
        case JOY_UP:
            return "UP";
        case JOY_DOWN:
            return "DOWN";
        case JOY_LEFT:
            return "LEFT";
        case JOY_RIGHT:
            return "RIGHT";
        default:
            return "CENTER";
    }
}

static void drawCalibBody(const UiSnapshot& snap) {
    u8g2.setFont(u8g2_font_6x10_tf);

    if (snap.calibPhase == CAL_DONE) {
        u8g2.setCursor(2, 30);
        u8g2.print("5/5 captured");
        u8g2.setCursor(2, 42);
        u8g2.print("Push to continue");
        return;
    }

    if (snap.calibPhase == CAL_FAILED) {
        u8g2.setCursor(2, 30);
        u8g2.print(snap.calibFail == CAL_FAIL_TIMEOUT ? "no stable reading"
                                                       : "bands overlap");
        u8g2.setCursor(2, 42);
        u8g2.print("Hold push to retry");
        return;
    }

    if (snap.calibPhase == CAL_MEASURE_REST) {
        u8g2.setCursor(2, 30);
        u8g2.print("Release the stick");
    } else if (snap.calibPhase == CAL_AWAIT_RELEASE) {
        u8g2.setCursor(2, 30);
        u8g2.print("Release");
    } else {
        u8g2.setFont(u8g2_font_7x13B_tr);
        const char* name = calibDirName(CALIB_ORDER[snap.calibStep]);
        uint8_t w = (uint8_t)u8g2.getStrWidth(name);
        u8g2.drawStr((uint8_t)((LCD_WIDTH - w) / 2), 34, name);
        u8g2.setFont(u8g2_font_6x10_tf);
        u8g2.setCursor(2, 46);
        u8g2.print("hold, then release");
    }

    // The live reading makes the procedure its own diagnostic.
    u8g2.setCursor(2, 62);
    u8g2.print("raw: ");
    u8g2.print(snap.rawAdc);
}

// ------------------------------------------------------------ exported
void displayBegin(const Settings& s) {
    pinMode(PIN_BACKLIGHT, OUTPUT);
    // The stored value, not HIGH: forcing the backlight on here made a
    // device configured with it off flash on at every boot.
    displayApplyBacklight(s);
    u8g2.begin();
    u8g2.setContrast(LCD_CONTRAST);
    u8g2.clearBuffer();
    u8g2.sendBuffer();
}

void displayApplyBacklight(const Settings& s) {
    digitalWrite(PIN_BACKLIGHT, s.backlight ? HIGH : LOW);
}

void displayRender(UiModel& m, const Settings& s, const UiSnapshot& snap) {
    if (!m.dirty) {
        return;
    }

    u8g2.clearBuffer();
    drawTopBar(m, s, snap);
    switch (m.screen) {
        case SCREEN_MENU:
            drawMenuBody(m, s);
            break;
        case SCREEN_DIAG:
            drawDiagBody(snap);
            break;
        case SCREEN_CALIB:
            drawCalibBody(snap);
            break;
        default:
            drawStatusBody(s, m, snap);
            break;
    }

    // Blocking, 2-4 ms for 1024 bytes. Sanctioned: keystroke timing is
    // deliberately random across 10-200 ms, so this is smaller than the
    // mechanism's own jitter. See CLAUDE.md.
    u8g2.sendBuffer();
    m.dirty = false;
}
