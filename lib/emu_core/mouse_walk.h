#pragma once

#include <stdint.h>

struct MouseWalkState {
    int16_t posX;
    int16_t posY;
};

struct MouseStep {
    int8_t dx;
    int8_t dy;
};

// Advances the random walk by one step and returns the displacement that
// should be handed to Mouse.move(). The random offsets are arguments so
// the walk is deterministic under test; production passes emuRandom(-5, 5).
//
// A centre-pull term proportional to the current displacement keeps the
// cursor from parking against the radius boundary. There is no ceiling on
// radius: the returned step is clamped to fit int8_t, so a radius large
// enough to want a bigger step just costs more ticks working the overshoot
// off rather than overflowing. That clamp is also a contract on the
// position: st.posX/posY advance by exactly the step that was returned,
// not by the (possibly unreachable) clamped target, so the position may
// sit transiently outside [-radius, radius] until the overshoot retires.
MouseStep mouseWalkStep(MouseWalkState& st, int16_t radius, int8_t rndX,
                        int8_t rndY);
