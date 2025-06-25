#include "Filters.h"
#include <math.h>

Filters::Filters(float sampleRate)
    : sampleRate(sampleRate), maBuffer(nullptr), maIndex(0), maWindowSize(0), maSum(0.0)
{
    // Initialize band-pass and notch filter states
    for (uint8_t i = 0; i < 4; i++)
    {
        bpState[i] = 0.0;
    }
    for (uint8_t i = 0; i < 2; i++)
    {
        notchState[i] = 0.0;
    }
}

float Filters::applyBandPass(float input)
{
    // Simple 2nd-order IIR band-pass filter (0.5–40 Hz)
    // Coefficients calculated for 250 Hz sampling rate (ECG_SAMPLING_RATE)
    // Placeholder: Tune coefficients for better performance
    const float a0 = 0.02008337, a1 = 0.0, a2 = -0.02008337;
    const float b1 = -1.56101808, b2 = 0.64135154;

    float output = a0 * input + a1 * bpState[0] + a2 * bpState[1] - b1 * bpState[2] - b2 * bpState[3];

    // Update state
    bpState[1] = bpState[0];
    bpState[0] = input;
    bpState[3] = bpState[2];
    bpState[2] = output;

    return output;
}

float Filters::applyNotch(float input)
{
    // Simple 2nd-order IIR notch filter (50 Hz)
    // Coefficients calculated for 250 Hz sampling rate
    // Placeholder: Tune for 50 Hz in Nigeria
    const float a0 = 0.95241398, a1 = -1.80984807, a2 = 0.95241398;
    const float b1 = -1.80984807, b2 = 0.90482796;

    float output = a0 * input + a1 * notchState[0] + a2 * notchState[1] - b1 * notchState[2] - b2 * notchState[3];

    // Update state
    notchState[1] = notchState[0];
    notchState[0] = input;
    notchState[3] = notchState[2];
    notchState[2] = output;

    return output;
}

float Filters::applyMovingAverage(float input, uint8_t windowSize)
{
    // Initialize buffer if window size changes or first use
    if (maWindowSize != windowSize || maBuffer == nullptr)
    {
        if (maBuffer != nullptr)
        {
            delete[] maBuffer;
        }
        maWindowSize = windowSize;
        maBuffer = new float[windowSize];
        for (uint8_t i = 0; i < windowSize; i++)
        {
            maBuffer[i] = 0.0;
        }
        maIndex = 0;
        maSum = 0.0;
    }

    // Update moving average
    maSum -= maBuffer[maIndex];
    maBuffer[maIndex] = input;
    maSum += input;
    maIndex = (maIndex + 1) % maWindowSize;

    return maSum / maWindowSize;
}
