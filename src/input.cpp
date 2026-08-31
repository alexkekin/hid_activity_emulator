#include "input.h"

#include <Arduino.h>

#include "config.h"

static JoyDetector detector;
static JoyBands bands;
static bool bandsReady = false;
static int16_t lastRaw = 0;
static uint8_t lastDir = JOY_NONE;

void inputSetBands(const JoyBands& b) {
    bands = b;
    bandsReady = true;
}

int16_t inputSample() {
    if (!bandsReady) {
        inputSetBands(joyBandsDefault());
    }
    lastRaw = (int16_t)analogRead(PIN_JOYSTICK_ADC);
    lastDir = joyDecodeBand(bands, lastRaw);
    return lastRaw;
}

JoyEvent inputDetect(uint32_t nowMs) {
    return detector.update(lastDir, nowMs);
}

JoyEvent inputPoll(uint32_t nowMs) {
    inputSample();
    return inputDetect(nowMs);
}

int16_t inputRawAdc() {
    return lastRaw;
}

uint8_t inputDecodedDir() {
    return lastDir;
}
