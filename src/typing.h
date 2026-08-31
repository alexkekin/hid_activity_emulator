#pragma once

#include <stdint.h>

#include "settings.h"
#include "typing_logic.h"

// Thin adapter over the typing state machine in lib/emu_core. All the
// decisions live there; this file only turns one command into one
// Keyboard call.

void typingBegin();

// Advances the machine by one action and returns the delay, in
// milliseconds, before the next call. Passing running == false still lets
// a pressed key be released.
uint32_t typingTask(const Settings& s, bool running);

const TypingStatus& typingStatus();
