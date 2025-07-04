#include "MAX30100Driver.h"

MAX30100Driver::MAX30100Driver() : isInitialized(false) {}

bool MAX30100Driver::begin()
{
    // Initialize I2C with specified pins
    Wire.begin(MAX30100_SDA_PIN, MAX30100_SCL_PIN);
    Serial.println("MAX30100Driver: Initializing I2C...");

    // Initialize MAX30100 sensor
    if (!sensor.begin(Wire, I2C_SPEED_FAST))
    {
        Serial.println("MAX30100Driver: Failed to initialize sensor");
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
    Serial.println("MAX30100Driver: Initialized successfully");
    Serial.println("MAX30100Driver: Red LED=6.4mA, IR LED=6.4mA, Sample Rate=100Hz");
    return true;
}

bool MAX30100Driver::readData(uint32_t &red, uint32_t &ir)
{
    if (!isInitialized)
    {
        Serial.println("MAX30100Driver: Error - Not initialized");
        return false;
    }

    // Check if data is available
    if (sensor.available())
    {
        red = sensor.getRed();
        ir = sensor.getIR();
        sensor.nextSample(); // Clear sample from FIFO

        Serial.print("MAX30100Driver: Red=");
        Serial.print(red);
        Serial.print(", IR=");
        Serial.println(ir);

        return true;
    }
    return false;
}

float MAX30100Driver::readTemperature()
{
    if (!isInitialized)
    {
        Serial.println("MAX30100Driver: Error - Not initialized for temperature");
        return 0.0;
    }

    float temp = sensor.readTemperature();
    Serial.print("MAX30100Driver: Internal Temperature=");
    Serial.print(temp, 2);
    Serial.println("°C");

    return temp;
}

void MAX30100Driver::enableInterrupt()
{
    if (isInitialized)
    {
        sensor.enableAFULL(); // Enable interrupt when FIFO is almost full
        Serial.println("MAX30100Driver: FIFO interrupt enabled");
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

void MAX30100Driver::setLEDVisibility(bool fingerDetected)
{
    if (!isInitialized)
        return;

    if (fingerDetected)
    {
        // Make LEDs more visible during monitoring
        sensor.setPulseAmplitudeRed(0x3F); // Increase to 12.5mA
        sensor.setPulseAmplitudeIR(0x3F);  // Increase to 12.5mA
        Serial.println("MAX30100Driver: LEDs set to high visibility (monitoring active)");
    }
    else
    {
        // Normal LED levels
        sensor.setPulseAmplitudeRed(0x1F); // 6.4mA
        sensor.setPulseAmplitudeIR(0x1F);  // 6.4mA
        Serial.println("MAX30100Driver: LEDs set to normal levels");
    }
}

bool MAX30100Driver::isFingerDetected(uint32_t ir)
{
    // Finger detection based on IR signal strength
    const uint32_t FINGER_THRESHOLD = 50000; // Adjust based on testing
    return (ir > FINGER_THRESHOLD);
}
