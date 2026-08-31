#include "typing.h"

#include <Arduino.h>
#include <Keyboard.h>

static TypingFsm fsm;

// The logical keys the state machine emits, mapped to the Arduino codes.
// This mapping is the entire reason src/ still has a typing file.
static uint8_t hidKey(uint8_t key) {
    switch (key) {
        case TKEY_ENTER:
            return KEY_RETURN;
        case TKEY_CTRL:
            return KEY_LEFT_CTRL;
        case TKEY_DELETE:
            return KEY_DELETE;
        default:
            return key;
    }
}

void typingBegin() {
    typingFsmBegin(fsm);
}

const TypingStatus& typingStatus() {
    return fsm.status;
}

uint32_t typingTask(const Settings& s, bool running) {
    TypingAction a = typingFsmStep(fsm, s, running);
    switch (a.kind) {
        case TA_PRESS:
            Keyboard.press(hidKey(a.key));
            break;
        case TA_RELEASE:
            Keyboard.release(hidKey(a.key));
            break;
        default:
            break;
    }
    return a.nextMs;
}
