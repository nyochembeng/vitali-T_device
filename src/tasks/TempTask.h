#ifndef TEMP_TASK_H
#define TEMP_TASK_H

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "drivers/LM35Driver.h"
#include "config/Config.h"

class TempTask
{
public:
    TempTask(LM35Driver &driver);
    void start();            // Start the FreeRTOS task
    float getTemperature();  // Get latest temperature (°C)
    bool isTempOutOfRange(); // Check if temperature is outside safe range

private:
    static void taskWrapper(void *param); // FreeRTOS task entry point
    void run();                           // Main task loop
    float processSample();                // Read and average temperature samples

    LM35Driver &tempDriver;  // Reference to LM35 driver
    TaskHandle_t taskHandle; // FreeRTOS task handle
    float temperature;       // Current temperature (°C)
    bool isOutOfRange;       // Flag for temperature out of safe range
    float tempBuffer[5];     // Buffer for averaging (5 samples)
    uint8_t bufferIndex;     // Current index in buffer
    bool isRunning;          // Task running status
};

#endif // TEMP_TASK_H