#ifndef COMPUTE_TASK_H
#define COMPUTE_TASK_H

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <ArduinoJson.h>
#include "ECGTask.h"
#include "PPGTask.h"
#include "TempTask.h"
#include "config/Config.h"

class ComputeTask
{
public:
    ComputeTask(ECGTask &ecg, PPGTask &ppg, TempTask &temp);
    void start();           // Start the FreeRTOS task
    String getVitalsJson(); // Get JSON string of latest vitals
    bool isAlertActive();   // Check if any alert is active

private:
    static void taskWrapper(void *param);               // FreeRTOS task entry point
    void run();                                         // Main task loop
    void computeVitals();                               // Calculate vital signs
    void estimateBP(float pat, float &sbp, float &dbp); // Estimate SBP and DBP from PAT
    float calculateHRV();                               // Calculate HRV (RMSSD, ms)
    void updateJsonPacket();                            // Update JSON packet with vitals

    ECGTask &ecgTask;        // Reference to ECG task
    PPGTask &ppgTask;        // Reference to PPG task
    TempTask &tempTask;      // Reference to temperature task
    TaskHandle_t taskHandle; // FreeRTOS task handle
    float sbp;               // Systolic blood pressure (mmHg)
    float dbp;               // Diastolic blood pressure (mmHg)
    String bp;               // Blood pressure as "sbp/dbp"
    float shockIndex;        // Shock index (MHR/SBP)
    float hrv;               // Heart rate variability (RMSSD, ms)
    String rr;               // Respiratory rate (empty string)
    bool alertActive;        // Flag for active alerts
    String vitalsJson;       // JSON string of vitals
    bool isRunning;          // Task running status
};

#endif // COMPUTE_TASK_H