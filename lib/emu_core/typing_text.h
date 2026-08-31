#pragma once

#include <stdint.h>

#include "config.h"

// The typed payload: TYPING_ARRAY_COUNT blocks of TYPING_LINES_PER_ARRAY
// lines. All 42 lines are distinct, and the test suite enforces that along
// with printable-ASCII-only content — Keyboard.press() speaks HID
// scancodes for the US layout, so anything outside 0x20..0x7E types as
// garbage on the host.
//
// Plain literals: on this part they live in .rodata and are read from
// Flash directly, so the PROGMEM machinery the AVR build needed is gone.

// Returns the line, never NULL. Out-of-range indices clamp to 0.
const char* typingLine(uint8_t block, uint8_t line);
