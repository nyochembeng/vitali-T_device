#include "MAX30100Driver.h"
#include <Wire.h>

// Static instance for callback
MAX30100Driver *MAX30100Driver::instance = nullptr;

MAX30100Driver::MAX30100Driver()
    : isInitialized(false), lastPulseTime(0)
{
    instance = this;
}

bool MAX30100Driver::begin()
{
    Serial.println("=== Initializing MAX30100 Driver ===");

    // Initialize I2C with specified pins
    Wire.begin(MAX30100_SDA_PIN, MAX30100_SCL_PIN);

    // Initialize MAX30100 sensor for raw data access
    if (!sensor.begin())
    {
        Serial.println("❌ MAX30100 sensor initialization failed");
        return false;
    }

    // Configure MAX30100 sensor
    sensor.setMode(MAX30100_MODE_SPO2_HR);
    sensor.setLedsCurrent(MAX30100_LED_CURR_24MA, MAX30100_LED_CURR_24MA);
    sensor.setLedsPulseWidth(MAX30100_SPC_PW_1600US_16BITS);
    sensor.setSamplingRate(MAX30100_SAMPRATE_100HZ);

    // Initialize PulseOximeter for SpO2 calculation
    if (!pox.begin())
    {
        Serial.println("❌ PulseOximeter initialization failed");
        return false;
    }

    // Set up beat detection callback
    pox.setOnBeatDetectedCallback(onBeatDetected);

    isInitialized = true;
    Serial.println("✅ MAX30100 Driver initialized");
    Serial.println("   Raw data access: MAX30100 class");
    Serial.println("   SpO2 calculation: PulseOximeter class");

    return true;
}

void MAX30100Driver::update()
{
    if (!isInitialized)
        return;

    // Update both sensor and pulse oximeter
    sensor.update();
    pox.update();
}

bool MAX30100Driver::readData(uint32_t &red, uint32_t &ir)
{
    if (!isInitialized)
        return false;

    // Update sensor
    sensor.update();

    // Get raw values from MAX30100 sensor
    uint16_t rawRed, rawIR;
    if (sensor.getRawValues(&rawIR, &rawRed))
    {
        red = rawRed;
        ir = rawIR;

        Serial.print("MAX30100: Red=");
        Serial.print(red);
        Serial.print(", IR=");
        Serial.println(ir);

        return true;
    }

    return false;
}

float MAX30100Driver::getSpO2()
{
    if (!isInitialized)
        return 0.0;

    return pox.getSpO2();
}

uint32_t MAX30100Driver::getLastPulseTime()
{
    return lastPulseTime;
}

void MAX30100Driver::setLEDVisibility(bool fingerDetected)
{
    if (!isInitialized)
        return;

    if (fingerDetected)
    {
        // Increase LED current for better visibility during monitoring
        sensor.setLedsCurrent(MAX30100_LED_CURR_50MA, MAX30100_LED_CURR_50MA);
        pox.setIRLedCurrent(MAX30100_LED_CURR_50MA);
        Serial.println("MAX30100: LEDs set to high visibility");
    }
    else
    {
        // Normal LED current
        sensor.setLedsCurrent(MAX30100_LED_CURR_24MA, MAX30100_LED_CURR_24MA);
        pox.setIRLedCurrent(MAX30100_LED_CURR_24MA);
    }
}

bool MAX30100Driver::isFingerDetected(uint32_t ir)
{
    // Finger detection based on IR signal strength
    const uint32_t FINGER_THRESHOLD = 10000; // Adjust based on testing
    return (ir > FINGER_THRESHOLD);
}

void MAX30100Driver::onBeatDetected()
{
    if (instance)
    {
        instance->lastPulseTime = millis();
        Serial.println("💓 Pulse detected");
    }
}
