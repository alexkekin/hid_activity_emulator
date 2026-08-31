#pragma once

#include <stdint.h>

#include "settings.h"

// Loads the settings block from EEPROM. A block that fails validation --
// including the blank 0xFF EEPROM of a freshly flashed board -- is
// replaced by defaults and written back immediately.
void settingsStoreLoad(Settings& s);

// Records that the in-memory block differs from EEPROM.
void settingsStoreMarkDirty(uint32_t nowMs);

// Writes the block once it has been dirty for SETTINGS_FLUSH_DELAY_MS.
// Call once per second.
void settingsStoreTick(const Settings& s, uint32_t nowMs);
