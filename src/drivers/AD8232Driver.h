#ifndef AD8232_DRIVER_H
#define AD8232_DRIVER_H

#include <Arduino.h>
#include "board/PinMap.h"
#include "config/Config.h"

class AD8232Driver
{
public:
    AD8232Driver();
    bool begin();                         // Initialize ADC for ECG
    uint16_t readRaw();                   // Read raw ADC value from ECG signal pin
    float convertToVoltage(uint16_t raw); // Convert ADC value to voltage (mV)

private:
    bool isInitialized; // Track initialization status
};

#endif // AD8232_DRIVER_H