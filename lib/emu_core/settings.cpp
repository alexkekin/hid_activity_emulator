#include "settings.h"

#include "joy_calib.h"

// Both the CRC (taken over sizeof(Settings) - 1 raw bytes) and the EEPROM
// layout (written and read byte-wise from address 0) assume the struct has
// no padding. The int16_t members are ordered first in settings.h for
// exactly this reason. A field that reintroduces padding would silently
// break both, so pin the size down at compile time.
static_assert(sizeof(Settings) == 20,
              "Settings must stay 20 packed bytes: the CRC and the EEPROM "
              "block layout both depend on it");

// CRC-8/ATM, polynomial 0x07, zero init. Chosen for a small table-free
// implementation; the block is small, so speed is irrelevant.
uint8_t settingsCrc8(const uint8_t* data, uint8_t len) {
    uint8_t crc = 0x00;
    for (uint8_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t bit = 0; bit < 8; bit++) {
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07)
                               : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

bool settingsValid(const Settings& s) {
    if (s.magic != SETTINGS_MAGIC) {
        return false;
    }
    if (s.crc != settingsCrc8((const uint8_t*)&s, sizeof(Settings) - 1)) {
        return false;
    }
    if (s.mode >= MODE_COUNT) {
        return false;
    }
    if (s.typeSpeed >= SPEED_COUNT) {
        return false;
    }
    if (s.cyclePause >= PAUSE_COUNT) {
        return false;
    }
    if (s.autoClear > 1 || s.backlight > 1) {
        return false;
    }
    if (s.calibrated > 1) {
        return false;
    }
    if (s.joyIdle < 0 || s.joyIdle > 1023) {
        return false;
    }
    for (uint8_t i = 0; i < JOY_BAND_COUNT; i++) {
        if (s.joyCentre[i] < 0 || s.joyCentre[i] > 1023) {
            return false;
        }
    }
    return true;
}

void settingsApplyDefaults(Settings& s) {
    s.mode = MODE_KBD_MOUSE;
    s.typeSpeed = SPEED_NORMAL;
    s.cyclePause = PAUSE_LONG;
    s.autoClear = 1;
    s.backlight = 1;
    // Zeroed rather than seeded from JOY_BANDS: the factory table is used
    // directly while calibrated == 0, so there is no need to invent
    // centres by inverting its midpoints.
    s.calibrated = 0;
    s.joyIdle = 0;
    for (uint8_t i = 0; i < JOY_BAND_COUNT; i++) {
        s.joyCentre[i] = 0;
    }
    settingsSeal(s);
}

JoyBands settingsJoyBands(const Settings& s) {
    JoyBands b;
    if (s.calibrated &&
        joyBandsDerive(s.joyIdle, s.joyCentre, CALIB_ORDER, b)) {
        return b;
    }
    return joyBandsDefault();
}

void settingsSeal(Settings& s) {
    s.magic = SETTINGS_MAGIC;
    s.crc = settingsCrc8((const uint8_t*)&s, sizeof(Settings) - 1);
}

RangeMs settingsTypeSpeed(const Settings& s) {
    return TYPE_SPEED_PRESETS[s.typeSpeed];
}

uint32_t settingsCyclePauseMinMs(const Settings& s) {
    return (uint32_t)CYCLE_PAUSE_PRESETS_S[s.cyclePause].minMs * 1000UL;
}

uint32_t settingsCyclePauseMaxMs(const Settings& s) {
    return (uint32_t)CYCLE_PAUSE_PRESETS_S[s.cyclePause].maxMs * 1000UL;
}

bool settingsShouldFlush(bool dirty, uint32_t dirtySinceMs, uint32_t nowMs) {
    if (!dirty) {
        return false;
    }
    return (uint32_t)(nowMs - dirtySinceMs) >= SETTINGS_FLUSH_DELAY_MS;
}
