#include "ComputeTask.h"
#include <math.h>

ComputeTask::ComputeTask(ECGTask &ecg, PPGTask &ppg, TempTask &temp)
    : ecgTask(ecg), ppgTask(ppg), tempTask(temp), taskHandle(nullptr),
      sbp(0.0), dbp(0.0), bp("0/0"), shockIndex(0.0), hrv(0.0), rr(""),
      alertActive(false), vitalsJson(""), isRunning(false) {}

void ComputeTask::start()
{
    if (!isRunning)
    {
        isRunning = true;
        xTaskCreatePinnedToCore(
            taskWrapper, "ComputeTask", 4096, this, 2, &taskHandle, 1);
    }
}

void ComputeTask::taskWrapper(void *param)
{
    ComputeTask *task = static_cast<ComputeTask *>(param);
    task->run();
}

void ComputeTask::run()
{
    while (isRunning)
    {
        computeVitals();
        updateJsonPacket();
        vTaskDelay(BLE_UPDATE_INTERVAL / portTICK_PERIOD_MS); // Update every BLE_UPDATE_INTERVAL
    }
}

void ComputeTask::computeVitals()
{
    // Get sensor data
    float fhr = ecgTask.getFHR();
    float mhr = ecgTask.getMHR();
    float spO2 = ppgTask.getSpO2();
    float temp = tempTask.getTemperature();
    uint32_t rPeakTime = ecgTask.getLastRPeakTime();
    uint32_t pulseTime = ppgTask.getLastPulseTime();

    // Calculate HRV (RMSSD)
    hrv = calculateHRV();

    // Calculate PAT (ms)
    float pat = 0.0;
    if (rPeakTime > 0 && pulseTime > 0 && pulseTime > rPeakTime)
    {
        pat = pulseTime - rPeakTime; // Time from R-peak to PPG pulse foot
    }

    // Estimate BP
    estimateBP(pat, sbp, dbp);
    if (sbp > 0 && dbp > 0)
    {
        char bpStr[16];
        snprintf(bpStr, sizeof(bpStr), "%.0f/%.0f", sbp, dbp);
        bp = String(bpStr);
    }
    else
    {
        bp = "0/0";
    }

    // Calculate shock index
    if (sbp > 0.0)
    {
        shockIndex = mhr / sbp;
    }
    else
    {
        shockIndex = 0.0;
    }

    // Respiratory rate remains empty
    rr = "";

    // Check alerts and set status
    alertActive = false;
    if (fhr < FHR_MIN || fhr > FHR_MAX)
        alertActive = true;
    if (mhr < MHR_MIN || mhr > MHR_MAX)
        alertActive = true;
    if (spO2 < SPO2_MIN)
        alertActive = true;
    if (temp < TEMP_MIN || temp > TEMP_MAX)
        alertActive = true;
    if (shockIndex > SHOCK_INDEX_MAX)
        alertActive = true;
    if (sbp > 140 || dbp > 90 || sbp < 90 || dbp < 60)
        alertActive = true; // BP thresholds
}

void ComputeTask::estimateBP(float pat, float &sbp, float &dbp)
{
    // Simplified PAT-to-BP estimation (linear model, placeholder)
    if (pat <= 0.0)
    {
        sbp = 0.0;
        dbp = 0.0;
        return;
    }
    sbp = 180.0 - (0.2 * pat); // Example: SBP = 180 - 0.2*PAT (mmHg)
    dbp = 100.0 - (0.1 * pat); // Example: DBP = 100 - 0.1*PAT (mmHg)
    if (sbp < 0)
        sbp = 0;
    if (dbp < 0)
        dbp = 0;
}

float ComputeTask::calculateHRV()
{
    // Get current heart rate
    float currentHR = ecgTask.getFHR();

    if (currentHR <= 0)
    {
        return 0.0;
    }

    // Convert HR to RR interval (ms)
    float currentRR = 60000.0 / currentHR; // 60000 ms per minute

    // Store in a simple moving buffer
    static float rrBuffer[10] = {0};
    static uint8_t bufferIndex = 0;
    static bool bufferFull = false;

    // Add current RR to buffer
    rrBuffer[bufferIndex] = currentRR;
    bufferIndex = (bufferIndex + 1) % 10;
    if (bufferIndex == 0)
        bufferFull = true;

    // Calculate RMSSD if we have enough data
    if (!bufferFull && bufferIndex < 2)
    {
        return 0.0; // Need at least 2 values
    }

    float sumSquaredDiff = 0.0;
    uint8_t validDiffs = 0;
    uint8_t maxIndex = bufferFull ? 10 : bufferIndex;

    for (uint8_t i = 1; i < maxIndex; i++)
    {
        if (rrBuffer[i] > 0 && rrBuffer[i - 1] > 0)
        {
            float diff = rrBuffer[i] - rrBuffer[i - 1];
            sumSquaredDiff += diff * diff;
            validDiffs++;
        }
    }

    if (validDiffs > 0)
    {
        return sqrt(sumSquaredDiff / validDiffs);
    }

    return 0.0;
}

void ComputeTask::updateJsonPacket()
{
    // Create JSON packet for vitals
    JsonDocument doc;
    doc["fhr"] = ecgTask.getFHR();
    doc["mhr"] = ecgTask.getMHR();
    doc["bp"] = bp;
    doc["spo2"] = ppgTask.getSpO2();
    doc["bt"] = tempTask.getTemperature();
    doc["hrv"] = hrv;
    doc["si"] = shockIndex;
    doc["rr"] = rr; // Empty string for respiratory rate
    doc["alert"] = alertActive;

    // Serialize to string
    vitalsJson = "";
    serializeJson(doc, vitalsJson);
}

String ComputeTask::getVitalsJson()
{
    return vitalsJson;
}

bool ComputeTask::isAlertActive()
{
    return alertActive;
}