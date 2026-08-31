#include "cursor.h"

#include <Arduino.h>
#include <Mouse.h>

#include "emu_rand.h"
#include "mouse_walk.h"

static MouseWalkState walk = { 0, 0 };

void cursorBegin() {
    Mouse.begin();
    walk.posX = 0;
    walk.posY = 0;
}

void cursorTask(const Settings& s, bool running) {
    if (!running) {
        return;
    }
    if (s.mode != MODE_KBD_MOUSE && s.mode != MODE_MOUSE) {
        return;
    }

    MouseStep step = mouseWalkStep(walk, MOUSE_RADIUS_PX,
                                   (int8_t)emuRandom(-5, 5),
                                   (int8_t)emuRandom(-5, 5));
    if (step.dx != 0 || step.dy != 0) {
        Mouse.move(step.dx, step.dy);
    }
}

int16_t cursorX() {
    return walk.posX;
}

int16_t cursorY() {
    return walk.posY;
}
