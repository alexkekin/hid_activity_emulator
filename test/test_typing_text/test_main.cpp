#include <unity.h>
#include <string.h>

#include "typing_text.h"

void setUp(void) {}
void tearDown(void) {}

static void test_every_line_is_non_empty_and_bounded(void) {
    for (uint8_t b = 0; b < TYPING_ARRAY_COUNT; b++) {
        for (uint8_t l = 0; l < TYPING_LINES_PER_ARRAY; l++) {
            const char* s = typingLine(b, l);
            TEST_ASSERT_TRUE(s != NULL);
            size_t n = strlen(s);
            // typing_logic.cpp's loadLine() caps its scan at 254 characters
            // and silently truncates anything longer, which is the real
            // bound here -- tighter than the uint8_t range charIndex/
            // lineLength happen to live in.
            TEST_ASSERT_TRUE(n > 0 && n < 255);
        }
    }
}

// A single Cyrillic character or typographic dash pasted in from a
// clipboard would type as garbage on the host, and the only place it would
// show up is someone else's screen.
static void test_every_line_is_printable_ascii(void) {
    for (uint8_t b = 0; b < TYPING_ARRAY_COUNT; b++) {
        for (uint8_t l = 0; l < TYPING_LINES_PER_ARRAY; l++) {
            const char* s = typingLine(b, l);
            for (size_t i = 0; s[i] != '\0'; i++) {
                unsigned char ch = (unsigned char)s[i];
                TEST_ASSERT_TRUE(ch >= 0x20 && ch <= 0x7E);
            }
        }
    }
}

static void test_all_42_lines_are_distinct(void) {
    for (uint8_t b1 = 0; b1 < TYPING_ARRAY_COUNT; b1++) {
        for (uint8_t l1 = 0; l1 < TYPING_LINES_PER_ARRAY; l1++) {
            for (uint8_t b2 = 0; b2 < TYPING_ARRAY_COUNT; b2++) {
                for (uint8_t l2 = 0; l2 < TYPING_LINES_PER_ARRAY; l2++) {
                    if (b1 == b2 && l1 == l2) {
                        continue;
                    }
                    TEST_ASSERT_TRUE(
                        strcmp(typingLine(b1, l1), typingLine(b2, l2)) != 0);
                }
            }
        }
    }
}

static void test_out_of_range_indices_are_clamped(void) {
    TEST_ASSERT_EQUAL_STRING(typingLine(0, 0),
                             typingLine(TYPING_ARRAY_COUNT, 0));
    TEST_ASSERT_EQUAL_STRING(typingLine(0, 0),
                             typingLine(0, TYPING_LINES_PER_ARRAY));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_every_line_is_non_empty_and_bounded);
    RUN_TEST(test_every_line_is_printable_ascii);
    RUN_TEST(test_all_42_lines_are_distinct);
    RUN_TEST(test_out_of_range_indices_are_clamped);
    return UNITY_END();
}
