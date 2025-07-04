#include "LM35Driver.h"

LM35Driver::LM35Driver() : isInitialized(false) {}

bool LM35Driver::begin()
{
    // Configure ADC for LM35 VOUT pin
    pinMode(LM35_VOUT_PIN, INPUT);
    analogReadResolution(12);                         // 12-bit ADC (0–4095)
    analogSetPinAttenuation(LM35_VOUT_PIN, ADC_11db); // Full range for 3.3V

    isInitialized = true;
    Serial.println("LM35Driver: Initialized successfully");
    return true;
}

float LM35Driver::readTemperature()
{
    if (!isInitialized)
    {
        Serial.println("LM35Driver: Error - Not initialized");
        return 0.0; // Return 0 if not initialized
    }

    // Read raw ADC value
    uint16_t raw = analogRead(LM35_VOUT_PIN);

    // Convert to temperature
    float temperature = convertToCelsius(raw);

    // Serial output for debugging
    Serial.print("LM35Driver: Raw ADC=");
    Serial.print(raw);
    Serial.print(", Temperature=");
    Serial.print(temperature, 2);
    Serial.println("°C");

    return temperature;
}

float LM35Driver::convertToCelsius(uint16_t raw)
{
    // Convert ADC value to voltage (mV)
    float voltage = (raw * ADC_VREF) / (float)ADC_RESOLUTION;
    // Convert voltage to temperature (°C) using LM35 sensitivity
    float temperature = (voltage / LM35_MV_PER_C) + LM35_OFFSET;
    return temperature;
}
