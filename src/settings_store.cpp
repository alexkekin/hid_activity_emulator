#include "settings_store.h"

#include <EEPROM.h>

static bool storeDirty = false;
static uint32_t storeDirtySinceMs = 0;

static void writeBlock(const Settings& s) {
    const uint8_t* raw = (const uint8_t*)&s;
    for (uint8_t i = 0; i < sizeof(Settings); i++) {
        // update() skips cells that already hold the value, so an
        // unchanged byte costs no write cycle.
        EEPROM.update(SETTINGS_EEPROM_ADDR + i, raw[i]);
    }
}

void settingsStoreLoad(Settings& s) {
    uint8_t* raw = (uint8_t*)&s;
    for (uint8_t i = 0; i < sizeof(Settings); i++) {
        raw[i] = EEPROM.read(SETTINGS_EEPROM_ADDR + i);
    }

    if (!settingsValid(s)) {
        settingsApplyDefaults(s);
        writeBlock(s);
    }

    storeDirty = false;
    storeDirtySinceMs = 0;
}

void settingsStoreMarkDirty(uint32_t nowMs) {
    if (!storeDirty) {
        storeDirty = true;
        storeDirtySinceMs = nowMs;
    }
}

void settingsStoreTick(const Settings& s, uint32_t nowMs) {
    if (settingsShouldFlush(storeDirty, storeDirtySinceMs, nowMs)) {
        writeBlock(s);
        storeDirty = false;
    }
}
