#pragma once

#include <stdint.h>

// The project's only source of randomness. It lives here rather than in an
// adapter because the typing state machine needs draws and is tested on the
// host, where Arduino's random() does not exist.

// Seeds the generator. A zero seed is replaced: xorshift32 has a fixed
// point at zero, and micros() can legitimately return 0.
void emuRandomSeed(uint32_t seed);

// Uniform in [minInclusive, maxInclusive]. Inclusive on purpose: Arduino's
// random() is max-exclusive, and every call site in this project had to
// add a +1 to compensate. Returns minInclusive when the range is inverted.
int32_t emuRandom(int32_t minInclusive, int32_t maxInclusive);
