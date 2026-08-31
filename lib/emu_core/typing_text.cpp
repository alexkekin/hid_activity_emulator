#include "typing_text.h"

static const char* const BLOCKS[TYPING_ARRAY_COUNT][TYPING_LINES_PER_ARRAY] = {
    { "block 1 line 1", "block 1 line 2", "block 1 line 3",
      "block 1 line 4", "block 1 line 5", "block 1 line 6" },
    { "block 2 line 1", "block 2 line 2", "block 2 line 3",
      "block 2 line 4", "block 2 line 5", "block 2 line 6" },
    { "block 3 line 1", "block 3 line 2", "block 3 line 3",
      "block 3 line 4", "block 3 line 5", "block 3 line 6" },
    { "block 4 line 1", "block 4 line 2", "block 4 line 3",
      "block 4 line 4", "block 4 line 5", "block 4 line 6" },
    { "block 5 line 1", "block 5 line 2", "block 5 line 3",
      "block 5 line 4", "block 5 line 5", "block 5 line 6" },
    { "block 6 line 1", "block 6 line 2", "block 6 line 3",
      "block 6 line 4", "block 6 line 5", "block 6 line 6" },
    { "block 7 line 1", "block 7 line 2", "block 7 line 3",
      "block 7 line 4", "block 7 line 5", "block 7 line 6" }
};

const char* typingLine(uint8_t block, uint8_t line) {
    if (block >= TYPING_ARRAY_COUNT) {
        block = 0;
    }
    if (line >= TYPING_LINES_PER_ARRAY) {
        line = 0;
    }
    return BLOCKS[block][line];
}
