#pragma once

#include <stdint.h>

#include "config.h"

// Persisted configuration block. Stored verbatim in EEPROM at
// SETTINGS_EEPROM_ADDR. Preset indices are stored, never milliseconds, so
// the preset tables can be retuned without migrating the block.
//
// Field order is load-bearing: the int16_t members come first so the
// struct needs no padding. The CRC covers every byte before the last, and
// padding would put indeterminate bytes under it. sizeof(Settings) == 20
// is asserted by the tests.
struct Settings {
    int16_t joyIdle;                    // measured rest level, 0 when uncalibrated
    int16_t joyCentre[JOY_BAND_COUNT];  // measured centres, in CALIB_ORDER order
    uint8_t magic;
    uint8_t mode;         // EmuMode
    uint8_t typeSpeed;    // TypeSpeed
    uint8_t cyclePause;   // CyclePause
    uint8_t autoClear;    // 0 or 1
    uint8_t backlight;    // 0 or 1
    uint8_t calibrated;   // 0 or 1
    uint8_t crc;          // CRC-8 over the preceding bytes, must stay last
};

uint8_t settingsCrc8(const uint8_t* data, uint8_t len);

// True when the block carries the magic marker, a matching CRC, and
// every field within range. Range checking prevents an out-of-bounds
// preset lookup from a block written by an older layout.
bool settingsValid(const Settings& s);

void settingsApplyDefaults(Settings& s);

// Recomputes magic and CRC after fields were modified.
void settingsSeal(Settings& s);

RangeMs settingsTypeSpeed(const Settings& s);
uint32_t settingsCyclePauseMinMs(const Settings& s);
uint32_t settingsCyclePauseMaxMs(const Settings& s);

// Deferred-write predicate: true once the block has been dirty for
// SETTINGS_FLUSH_DELAY_MS. Unsigned subtraction keeps this correct
// across the millis() rollover.
bool settingsShouldFlush(bool dirty, uint32_t dirtySinceMs, uint32_t nowMs);

// The live joystick decode table. Returns the factory table from config.h
// when the block is not calibrated, or when the stored values cannot form
// a usable ladder — a device must never be left with a table that decodes
// nothing, because the menu that would fix it is reached with the joystick.
JoyBands settingsJoyBands(const Settings& s);
