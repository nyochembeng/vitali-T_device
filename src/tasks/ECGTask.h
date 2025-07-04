#ifndef ECG_TASK_H
#define ECG_TASK_H

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "drivers/AD8232Driver.h"
#include "config/Config.h"
#include "utils/Filters.h"

class ECGTask
{
public:
    ECGTask(AD8232Driver &driver);
    void start();                // Start the FreeRTOS task
    float getFHR();              // Get latest fetal heart rate (bpm)
    float getMHR();              // Get latest maternal heart rate (bpm)
    uint32_t getLastRPeakTime(); // Get timestamp of last R-peak (ms)

private:
    static void taskWrapper(void *param);                        // FreeRTOS task entry point
    void run();                                                  // Main task loop
    void processSample(float filteredVoltage, float rawVoltage); // Process each ECG sample with signal separation
    bool detectRPeak(float voltage, bool isFHR);                 // Detect R-peak in separated signals
    void updateHeartRate(bool isFHR);                            // Update heart rate for FHR or MHR

    AD8232Driver &ecgDriver; // Reference to ECG driver
    TaskHandle_t taskHandle; // FreeRTOS task handle
    float fhr;               // Fetal heart rate (bpm)
    float mhr;               // Maternal heart rate (bpm)
    uint32_t lastRPeakTime;  // Timestamp of last R-peak (ms)
    float rrIntervals[10];   // Buffer for R-R intervals (ms)
    uint8_t rrIndex;         // Current index in R-R buffer
    bool isRunning;          // Task running status
};

#endif // ECG_TASK_H
