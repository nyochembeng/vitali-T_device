#ifndef PPG_TASK_H
#define PPG_TASK_H

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "drivers/MAX30100Driver.h"
#include "config/Config.h"
#include "utils/Filters.h"

class PPGTask
{
public:
    PPGTask(MAX30100Driver &driver);
    void start();                // Start the FreeRTOS task
    float getSpO2();             // Get latest SpO2 value (%)
    float getHeartRate();        // Get latest heart rate (bpm)
    float getTemperature();      // Get latest MAX30100 temperature (°C)
    uint32_t getLastPulseTime(); // Get timestamp of last pulse wave (ms)

private:
    static void taskWrapper(void *param);                           // FreeRTOS task entry point
    void run();                                                     // Main task loop
    void processSample(uint32_t red, uint32_t ir, Filters &filter); // Process PPG sample
    bool detectPulseWave(uint32_t ir);                              // Detect pulse wave foot
    float calculateSpO2(uint32_t red, uint32_t ir);                 // Calculate SpO2

    MAX30100Driver &ppgDriver;                // Reference to MAX30100 driver
    TaskHandle_t taskHandle;                  // FreeRTOS task handle
    float spO2;                               // Current SpO2 value (%)
    float heartRate;                          // Current heart rate (bpm)
    float temperature;                        // MAX30100 temperature (°C)
    uint32_t lastPulseTime;                   // Timestamp of last pulse wave (ms)
    uint32_t irBuffer[PPG_MOVING_AVG_WINDOW]; // Buffer for moving average
    uint8_t bufferIndex;                      // Current index in buffer
    bool isRunning;                           // Task running status
};

#endif // PPG_TASK_H
