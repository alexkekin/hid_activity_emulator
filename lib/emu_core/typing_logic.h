#pragma once

#include <stdint.h>

#include "config.h"
#include "settings.h"

// The typing state machine. It performs exactly one HID action per call and
// returns the delay before the next call, which is what keeps the firmware
// free of sleeps: main.cpp feeds nextMs straight into the task interval.
//
// It returns a command rather than calling Keyboard directly so that it can
// live here, in the pure core, and be tested on the host. Translating the
// logical keys below into Arduino key codes is the adapter's whole job.

enum TypingActionKind : uint8_t {
    TA_NONE = 0,
    TA_PRESS,
    TA_RELEASE
};

// Logical keys sit above printable ASCII, so one byte carries both cases.
enum TypingKey : uint8_t {
    TKEY_ENTER = 0x80,
    TKEY_CTRL = 0x81,
    TKEY_DELETE = 0x82
};

struct TypingAction {
    uint8_t kind;     // TypingActionKind
    uint8_t key;      // 0x20..0x7E: that character; >= 0x80: TypingKey
    uint32_t nextMs;  // delay before the next call, always > 0
};

struct TypingStatus {
    bool inPause;               // the long inter-block pause is running
    uint8_t lineIndex;          // 1-based position within the block
    uint8_t lineCount;          // lines per block
    uint8_t stringNumber;       // 1-based, shown as "STRING n"
    uint8_t charIndex;          // characters typed of the current line
    uint8_t lineLength;         // characters in the current line
    uint8_t cyclesLeft;         // blocks remaining before auto-clear
    uint32_t pauseRemainingMs;  // 0 when not pausing
};

struct TypingFsm {
    uint8_t state;
    uint8_t activeArray;
    uint8_t wordIndex;
    const char* line;
    TypingStatus status;
};

void typingFsmBegin(TypingFsm& f);

// Advances by exactly one action. Passing running == false still lets a
// pressed key be released, so no key is ever left held on the host.
TypingAction typingFsmStep(TypingFsm& f, const Settings& s, bool running);
