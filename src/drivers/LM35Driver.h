#ifndef LM35_DRIVER_H
#define LM35_DRIVER_H

#include <Arduino.h>
#include "board/PinMap.h"
#include "config/Config.h"

class LM35Driver
{
public:
    LM35Driver();
    bool begin();            // Initialize ADC for LM35
    float readTemperature(); // Read temperature in Celsius

private:
    bool isInitialized;                   // Track initialization status
    float convertToCelsius(uint16_t raw); // Convert ADC value to temperature
};

#endif // LM35_DRIVER_H