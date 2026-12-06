#ifndef PPG_TASK_H
#define PPG_TASK_H

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "drivers/MAX30100Driver.h"
#include "config/Config.h"

class PPGTask
{
public:
    PPGTask(MAX30100Driver &driver);
    void start();                // Start the FreeRTOS task
    float getSpO2();             // Get latest SpO2 value (%)
    uint32_t getLastPulseTime(); // Get timestamp of last pulse wave (ms)
    bool isFingerDetected();     // Check if finger is detected

private:
    static void taskWrapper(void *param); // FreeRTOS task entry point
    void run();                           // Main task loop
    void processSample();                 // Process PPG sample

    MAX30100Driver &ppgDriver; // Reference to MAX30100 driver
    TaskHandle_t taskHandle;   // FreeRTOS task handle
    float spO2;                // Current SpO2 value (%)
    uint32_t lastPulseTime;    // Timestamp of last pulse wave (ms)
    bool fingerDetected;       // Finger detection status
    bool isRunning;            // Task running status
    uint32_t lastStatusPrint;  // Last time status was printed
};

#endif // PPG_TASK_H
