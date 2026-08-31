#include "mouse_walk.h"

static int16_t clampToRadius(int16_t value, int16_t radius) {
    if (value > radius) {
        return radius;
    }
    if (value < -radius) {
        return (int16_t)(-radius);
    }
    return value;
}

// A HID mouse report carries one signed byte per axis, so a delta larger
// than that cannot be expressed. Truncating the cast would report a step
// that disagrees with the move — at position 700 with radius 100 the true
// delta is -600, which casts to -88, the wrong sign included. Clamp
// instead and let the remaining overshoot retire over the next ticks, so
// "previous position + reported step == new position" holds for any input.
static int8_t clampToStep(int16_t delta) {
    if (delta > 127) {
        return 127;
    }
    if (delta < -127) {
        return -127;
    }
    return (int8_t)delta;
}

MouseStep mouseWalkStep(MouseWalkState& st, int16_t radius, int8_t rndX,
                        int8_t rndY) {
    // Integer arithmetic instead of the original * 0.15f: identical
    // behaviour without pulling the AVR float library into the build.
    int16_t dx = (int16_t)rndX - (int16_t)(st.posX * 15 / 100);
    int16_t dy = (int16_t)rndY - (int16_t)(st.posY * 15 / 100);

    int16_t nextX = clampToRadius((int16_t)(st.posX + dx), radius);
    int16_t nextY = clampToRadius((int16_t)(st.posY + dy), radius);

    MouseStep step;
    step.dx = clampToStep((int16_t)(nextX - st.posX));
    step.dy = clampToStep((int16_t)(nextY - st.posY));

    // The position advances by the step that was actually reported, never
    // by the unreachable target.
    st.posX = (int16_t)(st.posX + step.dx);
    st.posY = (int16_t)(st.posY + step.dy);
    return step;
}
