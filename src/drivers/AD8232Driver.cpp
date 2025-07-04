#include "AD8232Driver.h"

AD8232Driver::AD8232Driver() : isInitialized(false) {}

bool AD8232Driver::begin()
{
    // Configure ADC for ECG signal pin
    pinMode(ECG_SIG_PIN, INPUT);
    analogReadResolution(12);                       // 12-bit ADC (0–4095)
    analogSetPinAttenuation(ECG_SIG_PIN, ADC_11db); // Full range for 3.3V

    isInitialized = true;
    Serial.println("AD8232Driver: Initialized successfully");
    Serial.println("AD8232Driver: 3.5mm connector - Red(RA), Yellow(LA), Green(RL)");
    return true;
}

uint16_t AD8232Driver::readRaw()
{
    if (!isInitialized)
    {
        Serial.println("AD8232Driver: Error - Not initialized");
        return 0; // Return 0 if not initialized
    }

    uint16_t raw = analogRead(ECG_SIG_PIN); // Read raw ADC value

    Serial.print("AD8232Driver: Raw ADC=");
    Serial.print(raw);
    Serial.print(", Voltage=");
    Serial.print(convertToVoltage(raw), 2);
    Serial.println("mV");

    return raw;
}

float AD8232Driver::convertToVoltage(uint16_t raw)
{
    // Convert ADC value to voltage (mV)
    return (raw * ADC_VREF) / (float)ADC_RESOLUTION;
}
