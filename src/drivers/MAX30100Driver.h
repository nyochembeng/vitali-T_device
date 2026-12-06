#ifndef MAX30100_DRIVER_H
#define MAX30100_DRIVER_H

#include <Arduino.h>
#include <MAX30100.h>
#include <MAX30100_PulseOximeter.h>
#include "board/PinMap.h"
#include "config/Config.h"

class MAX30100Driver
{
public:
    MAX30100Driver();
    bool begin();                               // Initialize I2C and MAX30100
    bool readData(uint32_t &red, uint32_t &ir); // Read red and IR PPG data
    float getSpO2();                            // Get SpO2 value (%)
    uint32_t getLastPulseTime();                // Get timestamp of last pulse (ms)
    void setLEDVisibility(bool fingerDetected); // Control LED visibility for monitoring indication
    bool isFingerDetected(uint32_t ir);         // Check if finger is detected based on IR signal
    void update();                              // Update sensor readings (call regularly)

private:
    MAX30100 sensor;        // MAX30100 object for raw data access
    PulseOximeter pox;      // PulseOximeter object for SpO2 calculation
    bool isInitialized;     // Track initialization status
    uint32_t lastPulseTime; // Timestamp of last pulse

    static void onBeatDetected();    // Callback for beat detection
    static MAX30100Driver *instance; // Static instance for callback
};

#endif // MAX30100_DRIVER_H
