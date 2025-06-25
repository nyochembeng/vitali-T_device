#include "MAX30100Driver.h"

MAX30100Driver::MAX30100Driver() : isInitialized(false) {}

bool MAX30100Driver::begin()
{
    // Initialize I2C with specified pins
    Wire.begin(MAX30100_SDA_PIN, MAX30100_SCL_PIN);

    // Initialize MAX30100 sensor
    if (!sensor.begin(Wire, I2C_SPEED_FAST))
    {
        return false; // Failed to initialize
    }

    // Configure sensor
    sensor.setup(0x1F);                // 6.4mA LED current, 411us pulse width, 100 samples/s
    sensor.setSampleRate(100);         // Match PPG_SAMPLING_RATE (100 Hz)
    sensor.setPulseAmplitudeRed(0x1F); // 6.4mA for red LED
    sensor.setPulseAmplitudeIR(0x1F);  // 6.4mA for IR LED
    sensor.enableDIETEMPRDY();         // Enable temperature interrupt

    // Configure interrupt pin
    pinMode(MAX30100_INT_PIN, INPUT);

    isInitialized = true;
    return true;
}

bool MAX30100Driver::readData(uint32_t &red, uint32_t &ir)
{
    if (!isInitialized)
    {
        return false;
    }

    // Check if data is available
    if (sensor.available())
    {
        red = sensor.getRed();
        ir = sensor.getIR();
        sensor.nextSample(); // Clear sample from FIFO
        return true;
    }
    return false;
}

float MAX30100Driver::readTemperature()
{
    if (!isInitialized)
    {
        return 0.0;
    }
    return sensor.readTemperature();
}

void MAX30100Driver::enableInterrupt()
{
    if (isInitialized)
    {
        sensor.enableAFULL(); // Enable interrupt when FIFO is almost full
    }
}

bool MAX30100Driver::checkInterrupt()
{
    if (!isInitialized)
    {
        return false;
    }
    return digitalRead(MAX30100_INT_PIN) == LOW; // Active low interrupt
}