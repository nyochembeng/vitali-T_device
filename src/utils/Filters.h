#ifndef FILTERS_H
#define FILTERS_H

#include <Arduino.h>
#include "config/Config.h"

class Filters
{
public:
    Filters(float sampleRate);
    float applyBandPass(float input);                          // Apply band-pass filter (0.5–40 Hz for ECG)
    float applyNotch(float input);                             // Apply notch filter (50 Hz for powerline noise)
    float applyMovingAverage(float input, uint8_t windowSize); // Apply moving average filter

private:
    float sampleRate;     // Sampling rate (Hz)
    float bpState[4];     // Band-pass filter state (2nd order, 2 stages)
    float notchState[2];  // Notch filter state (2nd order)
    float *maBuffer;      // Moving average buffer (dynamic)
    uint8_t maIndex;      // Current index in moving average buffer
    uint8_t maWindowSize; // Moving average window size
    float maSum;          // Sum for moving average
};

#endif // FILTERS_H