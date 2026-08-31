#include "emu_rand.h"

// Non-zero on purpose, so an unseeded generator still produces a sequence.
static uint32_t state = 0xA5A5A5A5UL;

void emuRandomSeed(uint32_t seed) {
    state = (seed != 0) ? seed : 0xA5A5A5A5UL;
}

static uint32_t nextState() {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

int32_t emuRandom(int32_t minInclusive, int32_t maxInclusive) {
    if (maxInclusive <= minInclusive) {
        return minInclusive;
    }
    uint32_t span = (uint32_t)(maxInclusive - minInclusive) + 1U;
    return minInclusive + (int32_t)(nextState() % span);
}
