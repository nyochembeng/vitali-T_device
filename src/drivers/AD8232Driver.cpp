#include "AD8232Driver.h"

AD8232Driver::AD8232Driver() : isInitialized(false) {}

bool AD8232Driver::begin()
{
    // Configure ADC for ECG signal pin
    pinMode(ECG_SIG_PIN, INPUT);
    analogReadResolution(12);                       // 12-bit ADC (0–4095)
    analogSetPinAttenuation(ECG_SIG_PIN, ADC_11db); // Full range for 3.3V

    isInitialized = true;
    return true;
}

uint16_t AD8232Driver::readRaw()
{
    if (!isInitialized)
    {
        return 0; // Return 0 if not initialized
    }
    return analogRead(ECG_SIG_PIN); // Read raw ADC value
}

float AD8232Driver::convertToVoltage(uint16_t raw)
{
    // Convert ADC value to voltage (mV)
    return (raw * ADC_VREF) / (float)(ADC_RESOLUTION - 1);
}