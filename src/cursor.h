#pragma once

#include <stdint.h>

#include "settings.h"

void cursorBegin();

// Moves the cursor one step when the mouse is active for the current
// state and mode. Does nothing otherwise.
void cursorTask(const Settings& s, bool running);

int16_t cursorX();
int16_t cursorY();
