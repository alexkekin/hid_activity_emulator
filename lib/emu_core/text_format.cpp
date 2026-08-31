#include "text_format.h"

void formatCountdown(uint32_t remainingMs, char* out, uint8_t outSize) {
    if (out == 0 || outSize == 0) {
        return;
    }
    if (outSize < 6) {
        out[0] = '\0';
        return;
    }

    // Clamp input before arithmetic to prevent overflow on 32-bit platforms
    if (remainingMs > 5999000UL) {
        remainingMs = 5999000UL;
    }
    uint32_t totalSec = (remainingMs + 999UL) / 1000UL;

    uint8_t minutes = (uint8_t)(totalSec / 60UL);
    uint8_t seconds = (uint8_t)(totalSec % 60UL);

    uint8_t i = 0;
    if (minutes >= 10) {
        out[i++] = (char)('0' + minutes / 10);
    }
    out[i++] = (char)('0' + minutes % 10);
    out[i++] = ':';
    out[i++] = (char)('0' + seconds / 10);
    out[i++] = (char)('0' + seconds % 10);
    out[i] = '\0';
}
