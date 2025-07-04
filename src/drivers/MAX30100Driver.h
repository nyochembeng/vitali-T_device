#ifndef MAX30100_DRIVER_H
#define MAX30100_DRIVER_H

#include <Arduino.h>
#include <MAX30105.h>
#include "board/PinMap.h"
#include "config/Config.h"

class MAX30100Driver
{
public:
    MAX30100Driver();
    bool begin();                               // Initialize I2C and MAX30100
    bool readData(uint32_t &red, uint32_t &ir); // Read red and IR PPG data
    float readTemperature();                    // Read onboard temperature (°C)
    void enableInterrupt();                     // Enable FIFO almost full interrupt
    bool checkInterrupt();                      // Check if data-ready interrupt occurred
    void setLEDVisibility(bool fingerDetected); // Control LED visibility for monitoring indication
    bool isFingerDetected(uint32_t ir);         // Check if finger is detected based on IR signal

private:
    MAX30105 sensor;    // SparkFun MAX3010x library object
    bool isInitialized; // Track initialization status
};

#endif // MAX30100_DRIVER_H
