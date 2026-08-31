#include <unity.h>
#include <string.h>

#include "emu_rand.h"
#include "typing_logic.h"
#include "typing_text.h"

static Settings s;
static TypingFsm f;

void setUp(void) {
    settingsApplyDefaults(s);
    emuRandomSeed(4242);
    typingFsmBegin(f);
}

void tearDown(void) {}

// Steps until an action of the given kind appears, or n steps elapse.
static TypingAction stepUntil(uint8_t kind, uint16_t n, bool running) {
    TypingAction a;
    a.kind = TA_NONE;
    a.key = 0;
    a.nextMs = 0;
    for (uint16_t i = 0; i < n; i++) {
        a = typingFsmStep(f, s, running);
        if (a.kind == kind) {
            return a;
        }
    }
    a.kind = TA_NONE;
    return a;
}

static void test_first_line_is_typed_character_by_character(void) {
    const char* line = typingLine(0, 0);
    typingFsmStep(f, s, true);   // TS_IDLE loads the line
    for (uint8_t i = 0; line[i] != '\0'; i++) {
        TypingAction p = typingFsmStep(f, s, true);
        TEST_ASSERT_EQUAL_UINT8(TA_PRESS, p.kind);
        TEST_ASSERT_EQUAL_UINT8((uint8_t)line[i], p.key);
        TypingAction r = typingFsmStep(f, s, true);
        TEST_ASSERT_EQUAL_UINT8(TA_RELEASE, r.kind);
        TEST_ASSERT_EQUAL_UINT8((uint8_t)line[i], r.key);
    }
}

static void test_line_ends_with_enter(void) {
    const char* line = typingLine(0, 0);
    typingFsmStep(f, s, true);
    for (uint8_t i = 0; line[i] != '\0'; i++) {
        typingFsmStep(f, s, true);
        typingFsmStep(f, s, true);
    }
    TypingAction p = stepUntil(TA_PRESS, 4, true);
    TEST_ASSERT_EQUAL_UINT8(TKEY_ENTER, p.key);
    TypingAction r = typingFsmStep(f, s, true);
    TEST_ASSERT_EQUAL_UINT8(TA_RELEASE, r.kind);
    TEST_ASSERT_EQUAL_UINT8(TKEY_ENTER, r.key);
}

// The invariant that matters most: a key pressed just before the user hits
// STOP is still released. Otherwise the host sees it held forever.
static void test_stop_after_a_press_still_releases_that_key(void) {
    typingFsmStep(f, s, true);
    TypingAction p = typingFsmStep(f, s, true);
    TEST_ASSERT_EQUAL_UINT8(TA_PRESS, p.kind);
    TypingAction r = typingFsmStep(f, s, false);
    TEST_ASSERT_EQUAL_UINT8(TA_RELEASE, r.kind);
    TEST_ASSERT_EQUAL_UINT8(p.key, r.key);
}

static void test_stop_before_enter_still_releases_enter(void) {
    const char* line = typingLine(0, 0);
    typingFsmStep(f, s, true);
    for (uint8_t i = 0; line[i] != '\0'; i++) {
        typingFsmStep(f, s, true);
        typingFsmStep(f, s, true);
    }
    TypingAction p = stepUntil(TA_PRESS, 4, true);
    TEST_ASSERT_EQUAL_UINT8(TKEY_ENTER, p.key);
    TypingAction r = typingFsmStep(f, s, false);
    TEST_ASSERT_EQUAL_UINT8(TA_RELEASE, r.kind);
    TEST_ASSERT_EQUAL_UINT8(TKEY_ENTER, r.key);
}

// Applies one TypingAction to a small held-key set, asserting the two
// things that actually matter: a PRESS never lands on a key that is
// already down (a double press without an intervening release is a real
// defect), and a RELEASE never targets a key that was never pressed (a
// phantom release is also a real defect). Shared between the main loop
// and the wind-down loop below so both check identically.
static void trackHeld(uint8_t heldSet[], uint8_t& heldCount, TypingAction a) {
    if (a.kind == TA_PRESS) {
        for (uint8_t j = 0; j < heldCount; j++) {
            TEST_ASSERT_TRUE(heldSet[j] != a.key);
        }
        TEST_ASSERT_TRUE(heldCount < 4);
        heldSet[heldCount] = a.key;
        heldCount++;
    } else if (a.kind == TA_RELEASE) {
        uint8_t idx = 0xFF;
        for (uint8_t j = 0; j < heldCount; j++) {
            if (heldSet[j] == a.key) {
                idx = j;
                break;
            }
        }
        TEST_ASSERT_TRUE(idx != 0xFF);
        for (uint8_t j = idx; (uint8_t)(j + 1) < heldCount; j++) {
            heldSet[j] = heldSet[j + 1];
        }
        heldCount--;
    }
}

// The general form of the invariant, over a long run with STOP toggling:
// every key that goes down eventually comes back up, nothing is pressed
// twice without an intervening release, and nothing is released that was
// never pressed. This tracks a small held SET rather than a single slot,
// because Ctrl+A legitimately holds two keys down at once -- that is what
// a modifier chord is -- so "at most one key is ever held" is not the
// right invariant to check; "every held key is eventually released, and
// the bookkeeping is never inconsistent" is.
static void test_no_key_is_ever_left_held(void) {
    uint8_t heldSet[4];
    uint8_t heldCount = 0;
    bool running = true;
    for (uint16_t i = 0; i < 20000; i++) {
        if (i % 137 == 0) {
            running = !running;
        }
        TypingAction a = typingFsmStep(f, s, running);
        trackHeld(heldSet, heldCount, a);
    }
    // Wind down with STOP: whatever was held must come back up. 16 steps,
    // not the single keystroke's 8: from TS_A_PRESS the path to empty is
    // press 'a' (unconditional, completing the already-started Ctrl+A) ->
    // release Ctrl -> release 'a', one step longer than releasing a lone
    // character.
    for (uint8_t i = 0; i < 16 && heldCount > 0; i++) {
        TypingAction a = typingFsmStep(f, s, false);
        trackHeld(heldSet, heldCount, a);
    }
    TEST_ASSERT_EQUAL_UINT8(0, heldCount);
}

// Which kinds of press have been observed. 'a' following Ctrl is tracked
// separately from an ordinary printable character, even though they can
// share the same byte value, because the property under test ("STOP right
// after this exact press still drains it") only means something distinct
// for the chord's second key if it is checked against that key in
// context, not against any old 'a' that happened to appear in typed text.
enum PressKind { PK_NONE, PK_CHAR, PK_ENTER, PK_CTRL, PK_CTRLA, PK_DELETE };

struct PressKindsSeen {
    bool sawChar;
    bool sawEnter;
    bool sawCtrl;
    bool sawCtrlA;
    bool sawDelete;
    bool prevWasCtrlPress;
};

// A press of 'a' counts as "following Ctrl" only when the immediately
// preceding action, with no release in between, was a press of
// TKEY_CTRL -- which is exactly what the FSM guarantees for the two
// halves of the Ctrl+A chord, since TS_A_PRESS is the unconditional next
// state after TS_CTRL_PRESS with nothing between.
static PressKind classifyPressKind(TypingAction a, bool prevWasCtrlPress) {
    if (a.kind != TA_PRESS) return PK_NONE;
    if (a.key == TKEY_ENTER) return PK_ENTER;
    if (a.key == TKEY_CTRL) return PK_CTRL;
    if (a.key == TKEY_DELETE) return PK_DELETE;
    if (a.key == 'a' && prevWasCtrlPress) return PK_CTRLA;
    if (a.key >= 0x20 && a.key <= 0x7E) return PK_CHAR;
    return PK_NONE;
}

static bool kindAlreadySeen(PressKind k, const PressKindsSeen& seen) {
    switch (k) {
        case PK_CHAR: return seen.sawChar;
        case PK_ENTER: return seen.sawEnter;
        case PK_CTRL: return seen.sawCtrl;
        case PK_CTRLA: return seen.sawCtrlA;
        case PK_DELETE: return seen.sawDelete;
        default: return true;  // PK_NONE is never "new"
    }
}

static void markSeen(PressKind k, PressKindsSeen& seen) {
    switch (k) {
        case PK_CHAR: seen.sawChar = true; break;
        case PK_ENTER: seen.sawEnter = true; break;
        case PK_CTRL: seen.sawCtrl = true; break;
        case PK_CTRLA: seen.sawCtrlA = true; break;
        case PK_DELETE: seen.sawDelete = true; break;
        default: break;
    }
}

// Tracks the held set (reusing trackHeld) and the seen-kinds bookkeeping
// for one action, unconditionally -- this always runs, whether the action
// came from the outer running=true walk or from inside a drain, because a
// press occurring during a drain is expected (see the test's own comment)
// and must be classified the same as any other press. Returns whether
// this action was the very first sighting of its kind, which the caller
// uses to decide whether to trigger a fresh drain; it does not decide
// that itself, so that presses observed *inside* an ongoing drain are
// recorded without starting a second, nested drain.
static bool trackAndClassify(TypingAction a, uint8_t heldSet[],
                              uint8_t& heldCount, PressKindsSeen& seen) {
    trackHeld(heldSet, heldCount, a);
    bool isNewKind = false;
    if (a.kind == TA_PRESS) {
        PressKind k = classifyPressKind(a, seen.prevWasCtrlPress);
        isNewKind = !kindAlreadySeen(k, seen);
        markSeen(k, seen);
        seen.prevWasCtrlPress = (a.key == TKEY_CTRL);
    } else {
        seen.prevWasCtrlPress = false;
    }
    return isNewKind;
}

// The general form of test_stop_after_a_press_still_releases_that_key,
// generalised the way the task-13 review demanded: the underlying
// invariant is not "a stop right after THIS press releases it" for one
// press, but "a stop right after ANY press state releases it" for all of
// them -- because any press state whose release is unreachable while
// stopped strands a key, and the specific state that was broken
// (TS_A_PRESS, see typing_logic.cpp) was only found by auditing every
// press state, not by picking one in advance. autoClear/cyclePause/
// cyclesLeft are forced the way test_ctrl_a_delete_runs_when_the_cycle_
// count_expires does, so the Ctrl+A/Delete path is reachable in bounded
// time and all five press kinds actually get exercised.
//
// A drain fires only on the FIRST sighting of each kind, not on every
// single press: draining unconditionally after every press interrupts
// every line after its first character (TS_KEY_RELEASE redirects to
// TS_IDLE when running is false, which is correct -- a real STOP abandons
// the in-flight line rather than leaving a remnant), so no line would
// ever reach '\0' and TKEY_ENTER, and everything downstream of it
// (TKEY_CTRL, 'a', TKEY_DELETE), would be permanently unreachable. Once a
// kind has been drained once, later presses of that same kind are left to
// run normally so the machine can make progress toward the rest.
static void test_stop_immediately_after_any_press_releases_it(void) {
    s.autoClear = 1;
    s.cyclePause = PAUSE_OFF;
    typingFsmBegin(f);
    f.status.cyclesLeft = 1;

    PressKindsSeen seen = {false, false, false, false, false, false};
    uint8_t heldSet[4];
    uint8_t heldCount = 0;

    for (uint32_t iter = 0; iter < 200000UL; iter++) {
        TypingAction a = typingFsmStep(f, s, true);
        bool isNewKind = trackAndClassify(a, heldSet, heldCount, seen);

        if (a.kind == TA_PRESS && isNewKind) {
            // STOP the instant this not-yet-seen kind goes down. A press
            // occurring during the drain is expected, not a violation
            // (ruling R6): draining right here at the Ctrl press is what
            // makes 'a' reachable, because TS_A_PRESS presses it
            // unconditionally next; and once that drain empties the held
            // set, the machine is parked at TS_WAIT_BEFORE_DEL, so
            // resuming running=true afterward is what makes TKEY_DELETE
            // reachable too. Both are classified here like any press.
            for (uint8_t i = 0; i < 16 && heldCount > 0; i++) {
                TypingAction d = typingFsmStep(f, s, false);
                trackAndClassify(d, heldSet, heldCount, seen);
            }
            TEST_ASSERT_EQUAL_UINT8(0, heldCount);
        }

        if (seen.sawChar && seen.sawEnter && seen.sawCtrl && seen.sawCtrlA &&
            seen.sawDelete) {
            break;
        }
    }

    TEST_ASSERT_TRUE(seen.sawChar);
    TEST_ASSERT_TRUE(seen.sawEnter);
    TEST_ASSERT_TRUE(seen.sawCtrl);
    TEST_ASSERT_TRUE(seen.sawCtrlA);
    TEST_ASSERT_TRUE(seen.sawDelete);
}

static void test_ctrl_a_delete_runs_when_the_cycle_count_expires(void) {
    s.autoClear = 1;
    s.cyclePause = PAUSE_OFF;
    typingFsmBegin(f);
    f.status.cyclesLeft = 1;

    bool sawCtrl = false;
    bool sawA = false;
    bool sawDelete = false;
    for (uint16_t i = 0; i < 40000; i++) {
        TypingAction a = typingFsmStep(f, s, true);
        if (a.kind == TA_PRESS && a.key == TKEY_CTRL) sawCtrl = true;
        if (sawCtrl && a.kind == TA_PRESS && a.key == 'a') sawA = true;
        if (a.kind == TA_PRESS && a.key == TKEY_DELETE) sawDelete = true;
        if (sawDelete) break;
    }
    TEST_ASSERT_TRUE(sawCtrl);
    TEST_ASSERT_TRUE(sawA);
    TEST_ASSERT_TRUE(sawDelete);
}

static void test_no_cleanup_when_auto_clear_is_off(void) {
    s.autoClear = 0;
    s.cyclePause = PAUSE_OFF;
    typingFsmBegin(f);
    f.status.cyclesLeft = 1;

    for (uint16_t i = 0; i < 40000; i++) {
        TypingAction a = typingFsmStep(f, s, true);
        if (a.kind == TA_PRESS) {
            TEST_ASSERT_TRUE(a.key != TKEY_CTRL);
            TEST_ASSERT_TRUE(a.key != TKEY_DELETE);
        }
    }
}

// The pause flag means one thing only: the long inter-block pause is
// running and pauseRemainingMs carries its length. Raising it for the
// gap between lines used to flip the display to a 0:00 countdown after
// every single line.
static void test_pause_flag_is_raised_only_with_a_deadline(void) {
    for (uint16_t i = 0; i < 40000; i++) {
        typingFsmStep(f, s, true);
        if (f.status.inPause) {
            TEST_ASSERT_TRUE(f.status.pauseRemainingMs > 0);
        }
    }
}

// Coverage gap found by mutation review: the test above only asserts that
// *when* inPause is true, pauseRemainingMs is positive -- nothing requires
// the flag to ever be raised in the first place. Replacing
// `f.status.inPause = true` with `false` at TS_WAIT_AFTER_ENTER's
// long-pause branch in typing_logic.cpp left all 13 tests in this suite
// passing, this one included, purely because its loop body never executes
// when the flag is never raised. s.cyclePause is PAUSE_LONG (the default
// set in setUp(), not PAUSE_OFF), so a block must complete and reach that
// branch at least once within 40000 steps -- assert that it actually does,
// with a positive deadline.
static void test_pause_flag_is_actually_raised_after_a_block(void) {
    bool sawPause = false;
    for (uint16_t i = 0; i < 40000; i++) {
        typingFsmStep(f, s, true);
        if (f.status.inPause) {
            TEST_ASSERT_TRUE(f.status.pauseRemainingMs > 0);
            sawPause = true;
        }
    }
    TEST_ASSERT_TRUE(sawPause);
}

static void test_a_single_line_does_not_raise_the_pause_flag(void) {
    const char* line = typingLine(0, 0);
    typingFsmStep(f, s, true);
    for (uint8_t i = 0; i < 2 * (uint8_t)strlen(line) + 4; i++) {
        typingFsmStep(f, s, true);
        TEST_ASSERT_FALSE(f.status.inPause);
    }
}

// Rewritten twice. First (task-13 ruling): the brief's original assertion
// sat inside the guard that selects for the condition it asserts
// (f.status.stringNumber != last), a tautology that could not fail even
// against an implementation that always returns the same block. Second
// (fix round 1): that rewrite recorded a block number only when it
// differed from the last one *recorded* -- "dedup by value" -- which
// removes exactly the consecutive repeats the adjacency check below
// exists to catch (3,3,5 collapses to 3,5 and passes either way). This
// version edge-detects on f.status.lineIndex instead: it records
// f.status.stringNumber on the transition into a block's first line
// (lineIndex == 1 immediately after a call where it was not), which
// happens exactly once per block regardless of how many FSM steps that
// line takes, and preserves genuine repeats in the recorded sequence
// instead of collapsing them.
static void test_block_never_repeats_twice_in_a_row(void) {
    s.cyclePause = PAUSE_OFF;
    typingFsmBegin(f);
    uint8_t seenBlocks[64];
    uint8_t seenCount = 0;
    uint8_t prevLineIndex = 0;  // 0 is never a real lineIndex (1-based),
                                // so the very first "line 1" counts as a
                                // transition and gets recorded too.
    for (uint32_t i = 0; i < 200000UL; i++) {
        typingFsmStep(f, s, true);
        if (f.status.lineIndex == 1 && prevLineIndex != 1) {
            seenBlocks[seenCount] = f.status.stringNumber;
            seenCount++;
            if (seenCount >= 40) break;
        }
        prevLineIndex = f.status.lineIndex;
    }
    TEST_ASSERT_TRUE(seenCount >= 20);

    // The property in this test's name: no block repeats immediately.
    for (uint8_t i = 1; i < seenCount; i++) {
        TEST_ASSERT_TRUE(seenBlocks[i] != seenBlocks[i - 1]);
    }

    // This only proves at least two distinct block numbers appear
    // somewhere in the recorded run -- it does NOT prove the selector
    // ranges over more than two blocks. A selector that only ever
    // alternates between two fixed blocks (1,2,1,2,...) satisfies both
    // this check and the adjacency check above; distinguishing that from
    // genuine seven-way selection is not something this test attempts,
    // and no stronger claim should be read into it passing.
    bool sawDifferentBlock = false;
    for (uint8_t i = 1; i < seenCount; i++) {
        if (seenBlocks[i] != seenBlocks[0]) {
            sawDifferentBlock = true;
            break;
        }
    }
    TEST_ASSERT_TRUE(sawDifferentBlock);
}

static void test_mouse_only_mode_types_nothing(void) {
    s.mode = MODE_MOUSE;
    for (uint16_t i = 0; i < 200; i++) {
        TypingAction a = typingFsmStep(f, s, true);
        TEST_ASSERT_EQUAL_UINT8(TA_NONE, a.kind);
    }
}

static void test_every_action_asks_for_a_positive_delay(void) {
    for (uint16_t i = 0; i < 5000; i++) {
        TypingAction a = typingFsmStep(f, s, true);
        TEST_ASSERT_TRUE(a.nextMs > 0);
    }
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_first_line_is_typed_character_by_character);
    RUN_TEST(test_line_ends_with_enter);
    RUN_TEST(test_stop_after_a_press_still_releases_that_key);
    RUN_TEST(test_stop_before_enter_still_releases_enter);
    RUN_TEST(test_no_key_is_ever_left_held);
    RUN_TEST(test_stop_immediately_after_any_press_releases_it);
    RUN_TEST(test_ctrl_a_delete_runs_when_the_cycle_count_expires);
    RUN_TEST(test_no_cleanup_when_auto_clear_is_off);
    RUN_TEST(test_pause_flag_is_raised_only_with_a_deadline);
    RUN_TEST(test_pause_flag_is_actually_raised_after_a_block);
    RUN_TEST(test_a_single_line_does_not_raise_the_pause_flag);
    RUN_TEST(test_block_never_repeats_twice_in_a_row);
    RUN_TEST(test_mouse_only_mode_types_nothing);
    RUN_TEST(test_every_action_asks_for_a_positive_delay);
    return UNITY_END();
}
