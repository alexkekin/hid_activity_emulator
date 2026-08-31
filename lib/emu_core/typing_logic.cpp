#include "typing_logic.h"

#include "emu_rand.h"
#include "typing_text.h"

enum TypingState : uint8_t {
    TS_IDLE = 0,
    TS_KEY_PRESS,
    TS_KEY_RELEASE,
    TS_ENTER_PRESS,
    TS_ENTER_RELEASE,
    TS_WAIT_AFTER_ENTER,
    TS_WAIT_AFTER_CYCLE,
    TS_CTRL_PRESS,
    TS_A_PRESS,
    TS_CTRL_RELEASE,
    TS_A_RELEASE,
    TS_WAIT_BEFORE_DEL,
    TS_DEL_PRESS,
    TS_DEL_RELEASE
};

static TypingAction act(uint8_t kind, uint8_t key, uint32_t nextMs) {
    TypingAction a;
    a.kind = kind;
    a.key = key;
    a.nextMs = nextMs;
    return a;
}

static void loadLine(TypingFsm& f, uint8_t block, uint8_t line) {
    f.line = typingLine(block, line);
    uint16_t n = 0;
    // charIndex is uint8_t, so 255 is the wrap point: without a cap here,
    // a line of 255+ characters would wrap charIndex back to 0 before
    // TS_KEY_PRESS below ever reaches the real terminator, retyping the
    // same prefix forever instead of finishing the line. Truncating a
    // pathological line is preferable to that -- and TS_KEY_PRESS is
    // bounded by this same lineLength, not just by scanning for '\0'
    // directly, which is what makes this cap actually truncate typing
    // rather than merely under-report the length while still typing past
    // it. In practice test_typing_text's bounds test is what keeps every
    // payload line well under this limit, so this cap is a structural
    // backstop the current payload never exercises.
    while (f.line[n] != '\0' && n < 254) {
        n++;
    }
    f.status.lineLength = (uint8_t)n;
    f.status.charIndex = 0;
}

static uint32_t keystrokeInterval(const Settings& s) {
    RangeMs r = settingsTypeSpeed(s);
    return (uint32_t)emuRandom((int32_t)r.minMs, (int32_t)r.maxMs);
}

static uint8_t drawCycleCount() {
    return (uint8_t)emuRandom(CYCLE_MIN, CYCLE_MAX);
}

void typingFsmBegin(TypingFsm& f) {
    f.state = TS_IDLE;
    f.activeArray = 0;
    f.wordIndex = 0;
    f.line = "";

    f.status.inPause = false;
    f.status.lineIndex = 1;
    f.status.lineCount = TYPING_LINES_PER_ARRAY;
    f.status.stringNumber = 1;
    f.status.charIndex = 0;
    f.status.lineLength = 0;
    f.status.cyclesLeft = drawCycleCount();
    f.status.pauseRemainingMs = 0;
}

TypingAction typingFsmStep(TypingFsm& f, const Settings& s, bool running) {
    // Release states run regardless of RUN/STOP so that a key pressed just
    // before the user stopped the device is still released. Any new press
    // state must have its release handled in this prologue.
    switch (f.state) {
        case TS_KEY_RELEASE: {
            uint8_t key = (uint8_t)f.line[f.status.charIndex];
            f.status.charIndex++;
            f.state = running ? TS_KEY_PRESS : TS_IDLE;
            return act(TA_RELEASE, key,
                       running ? keystrokeInterval(s) : 100);
        }
        case TS_ENTER_RELEASE:
            f.state = running ? TS_WAIT_AFTER_ENTER : TS_IDLE;
            // inPause is deliberately NOT set here. The 200-800 ms gap
            // after a line is not the inter-block pause.
            return act(TA_RELEASE, TKEY_ENTER,
                       running ? (uint32_t)emuRandom(200, 800) : 100);
        case TS_CTRL_RELEASE:
            f.state = TS_A_RELEASE;
            return act(TA_RELEASE, TKEY_CTRL, 1);
        case TS_A_RELEASE:
            f.state = TS_WAIT_BEFORE_DEL;
            return act(TA_RELEASE, 'a', 1000);
        case TS_DEL_RELEASE:
            f.state = TS_IDLE;
            return act(TA_RELEASE, TKEY_DELETE, 100);
        // TS_A_PRESS runs here too, not just below with the other "start a
        // new action" states: by the time the machine is in TS_A_PRESS,
        // TS_CTRL_PRESS has already pressed Ctrl on a prior call, so this
        // state is a continuation of an already-held key, not a fresh
        // action gated on RUN. Leaving it in the gated switch below stuck
        // Ctrl held forever if STOP landed between the Ctrl press and the
        // 'a' press, because keyboardActive would then stay false and
        // nothing would ever carry the machine on to TS_CTRL_RELEASE.
        //
        // This is a deliberate trade, not just a release fix: because 'a'
        // now presses unconditionally, a STOP that lands mid-Ctrl+A still
        // fires the select-all on the host before the machine unwinds.
        // That is harmless -- it selects text and nothing more -- and it
        // is strictly better than the alternative of leaving Ctrl stuck
        // down. The rest of the cleanup sequence must NOT follow this
        // state into the unconditional prologue: TS_DEL_PRESS (below,
        // still gated on keyboardActive) would turn that same STOP into a
        // completed Delete, destroying the user's text. A selection is
        // recoverable; a deletion is not, so only the presses that merely
        // complete an already-held key move up here.
        case TS_A_PRESS:
            f.state = TS_CTRL_RELEASE;
            return act(TA_PRESS, 'a', 100);
        default:
            break;
    }

    bool keyboardActive =
        running && (s.mode == MODE_KBD_MOUSE || s.mode == MODE_KBD);
    if (!keyboardActive) {
        f.status.inPause = false;
        f.status.pauseRemainingMs = 0;
        return act(TA_NONE, 0, 100);
    }

    switch (f.state) {
        case TS_IDLE:
            loadLine(f, f.activeArray, f.wordIndex);
            // Published before activeArray is reassigned below, so both
            // numbers describe the line that is about to be typed.
            f.status.stringNumber = (uint8_t)(f.activeArray + 1);
            f.status.lineIndex = (uint8_t)(f.wordIndex + 1);
            f.wordIndex++;

            if (f.wordIndex >= TYPING_LINES_PER_ARRAY) {
                f.wordIndex = 0;
                if (f.status.cyclesLeft > 0) {
                    f.status.cyclesLeft--;
                }
                uint8_t nextArray;
                do {
                    nextArray = (uint8_t)emuRandom(0, TYPING_ARRAY_COUNT - 1);
                } while (nextArray == f.activeArray && TYPING_ARRAY_COUNT > 1);
                f.activeArray = nextArray;
            }

            f.status.inPause = false;
            f.state = TS_KEY_PRESS;
            return act(TA_NONE, 0, 1);

        case TS_KEY_PRESS: {
            // Bounded by lineLength (capped at 254 in loadLine above), not
            // just by scanning for '\0' directly: this is what makes that
            // cap actually truncate a pathological line instead of merely
            // under-reporting its length while still typing past it.
            if (f.status.charIndex < f.status.lineLength) {
                uint8_t ch = (uint8_t)f.line[f.status.charIndex];
                f.state = TS_KEY_RELEASE;
                return act(TA_PRESS, ch, keystrokeInterval(s));
            }
            f.state = TS_ENTER_PRESS;
            return act(TA_NONE, 0, 1);
        }

        case TS_ENTER_PRESS:
            f.state = TS_ENTER_RELEASE;
            return act(TA_PRESS, TKEY_ENTER, 100);

        case TS_WAIT_AFTER_ENTER:
            if (f.wordIndex == 0) {
                // A block just finished: take the long pause, unless it is
                // switched off.
                uint32_t minMs = settingsCyclePauseMinMs(s);
                uint32_t maxMs = settingsCyclePauseMaxMs(s);
                f.state = TS_WAIT_AFTER_CYCLE;
                if (maxMs == 0) {
                    f.status.inPause = false;
                    f.status.pauseRemainingMs = 0;
                    return act(TA_NONE, 0, 1);
                }
                uint32_t wait =
                    (uint32_t)emuRandom((int32_t)minMs, (int32_t)maxMs);
                // inPause is raised only here, together with the deadline
                // the UI counts down, so the two can never disagree.
                f.status.pauseRemainingMs = wait;
                f.status.inPause = true;
                return act(TA_NONE, 0, wait);
            }
            f.state = TS_IDLE;
            f.status.inPause = false;
            f.status.pauseRemainingMs = 0;
            return act(TA_NONE, 0, 100);

        case TS_WAIT_AFTER_CYCLE:
            // The pause is over in both branches, including the auto-clear
            // one, so the display must stop showing PAUSE before the
            // Ctrl+A / Delete sequence starts.
            f.status.pauseRemainingMs = 0;
            f.status.inPause = false;
            if (s.autoClear && f.status.cyclesLeft == 0) {
                f.status.cyclesLeft = drawCycleCount();
                f.state = TS_CTRL_PRESS;
            } else {
                if (!s.autoClear && f.status.cyclesLeft == 0) {
                    f.status.cyclesLeft = drawCycleCount();
                }
                f.state = TS_IDLE;
            }
            return act(TA_NONE, 0, 100);

        // Ctrl+A is two presses and two releases, and one action per call
        // means one state each. The releases mirror the press order.
        case TS_CTRL_PRESS:
            f.state = TS_A_PRESS;
            return act(TA_PRESS, TKEY_CTRL, 1);

        case TS_WAIT_BEFORE_DEL:
            f.state = TS_DEL_PRESS;
            return act(TA_NONE, 0, 1);

        // Deliberately still gated, unlike TS_A_PRESS above: no key is
        // held while this state is pending (Ctrl and 'a' were already
        // released back in TS_CTRL_RELEASE/TS_A_RELEASE), so a STOP here
        // simply pauses the sequence rather than stranding anything. It
        // must stay gated for a different reason -- completing the
        // Delete after STOP would erase the user's text with no way to
        // undo it, whereas letting an already-started Ctrl+A finish only
        // selects. See the TS_A_PRESS comment above for that contrast.
        case TS_DEL_PRESS:
            f.state = TS_DEL_RELEASE;
            return act(TA_PRESS, TKEY_DELETE, 100);

        default:
            f.state = TS_IDLE;
            return act(TA_NONE, 0, 100);
    }
}
