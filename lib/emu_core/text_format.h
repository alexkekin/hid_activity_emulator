#pragma once

#include <stdint.h>

// Writes remainingMs as "M:SS" (or "MM:SS") into out, rounding up so a
// partial second still reads as one second. Caps at "99:59". Requires
// outSize >= 6; writes an empty string when the buffer is smaller.
void formatCountdown(uint32_t remainingMs, char* out, uint8_t outSize);
