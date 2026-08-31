#pragma once

#include <stdint.h>

#include "input_logic.h"

// Installs the decode table. Called once at boot and again whenever
// calibration produces a new one.
void inputSetBands(const JoyBands& b);

// Samples the ADC and decodes it, without touching the gesture detector.
// Calibration needs the raw value and must not feed the detector.
int16_t inputSample();

// Runs the gesture detector over the direction decoded by the last
// inputSample() call.
JoyEvent inputDetect(uint32_t nowMs);

// Samples the joystick and returns the resulting event, if any.
JoyEvent inputPoll(uint32_t nowMs);

// Last raw ADC reading, for the DIAG screen.
int16_t inputRawAdc();

// Last decoded direction, for the DIAG screen.
uint8_t inputDecodedDir();
