#include "ComputeTask.h"
#include <math.h>

ComputeTask::ComputeTask(ECGTask &ecg, PPGTask &ppg, TempTask &temp)
    : ecgTask(ecg), ppgTask(ppg), tempTask(temp), taskHandle(nullptr),
      sbp(0.0), dbp(0.0), bp("0/0"), shockIndex(0.0), hrv(0.0), rr("0"),
      alertActive(false), vitalsJson(""), isRunning(false) {}

void ComputeTask::start()
{
    if (!isRunning)
    {
        isRunning = true;
        Serial.println("ComputeTask: Starting vital signs computation task");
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
    Serial.print("ComputeTask: Running with ");
    Serial.print(BLE_UPDATE_INTERVAL);
    Serial.println("ms update interval");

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

    // Calculate PAT (Pulse Arrival Time) in milliseconds
    float pat = 0.0;
    if (rPeakTime > 0 && pulseTime > 0 && pulseTime > rPeakTime)
    {
        pat = pulseTime - rPeakTime; // Time from R-peak to PPG pulse foot
        Serial.print("ComputeTask: PAT = ");
        Serial.print(pat, 1);
        Serial.println(" ms");
    }
    else if (rPeakTime > 0 && pulseTime > 0)
    {
        // Handle case where pulse comes before R-peak (timing issue)
        pat = (pulseTime + 1000) - rPeakTime; // Assume next cardiac cycle
        Serial.print("ComputeTask: PAT (adjusted) = ");
        Serial.print(pat, 1);
        Serial.println(" ms");
    }

    // Estimate BP using standard literature values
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

    // Calculate shock index (HR/SBP)
    if (sbp > 0.0 && mhr > 0.0)
    {
        shockIndex = mhr / sbp;
    }
    else
    {
        shockIndex = 0.0;
    }

    // Respiratory rate remains zero (no sensor)
    rr = "0";

    // Check alerts and set status
    alertActive = false;
    if (fhr > 0 && (fhr < FHR_MIN || fhr > FHR_MAX))
        alertActive = true;
    if (mhr > 0 && (mhr < MHR_MIN || mhr > MHR_MAX))
        alertActive = true;
    if (spO2 > 0 && spO2 < SPO2_MIN)
        alertActive = true;
    if (temp > 0 && (temp < TEMP_MIN || temp > TEMP_MAX))
        alertActive = true;
    if (shockIndex > SHOCK_INDEX_MAX)
        alertActive = true;
    if (sbp > 140 || dbp > 90 || (sbp > 0 && sbp < 90) || (dbp > 0 && dbp < 60))
        alertActive = true;

    // Print computed vitals every update
    Serial.println("=== ComputeTask: Vital Signs ===");
    Serial.print("FHR: ");
    Serial.print(fhr, 1);
    Serial.println(" bpm");
    Serial.print("MHR: ");
    Serial.print(mhr, 1);
    Serial.println(" bpm");
    Serial.print("BP: ");
    Serial.println(bp);
    Serial.print("SpO2: ");
    Serial.print(spO2, 1);
    Serial.println("%");
    Serial.print("Temp: ");
    Serial.print(temp, 1);
    Serial.println("°C");
    Serial.print("HRV: ");
    Serial.print(hrv, 1);
    Serial.println(" ms");
    Serial.print("Shock Index: ");
    Serial.print(shockIndex, 3);
    Serial.print("RR: ");
    Serial.println(rr);
    Serial.print("Alert: ");
    Serial.println(alertActive ? "ACTIVE" : "NORMAL");
    Serial.println("===============================");
}

void ComputeTask::estimateBP(float pat, float &sbp, float &dbp)
{
    // Standard literature-based PAT-to-BP estimation
    // Based on research: BP inversely related to PAT
    // Typical PAT range: 150-300ms, BP range: 90-140 mmHg (SBP), 60-90 mmHg (DBP)

    if (pat <= 0.0 || pat > 500.0) // Invalid PAT
    {
        sbp = 0.0;
        dbp = 0.0;
        Serial.println("ComputeTask: Invalid PAT for BP estimation");
        return;
    }

    // Literature-based linear regression coefficients
    // SBP = a1 + b1*PAT, DBP = a2 + b2*PAT
    // Typical values from studies:
    const float a1 = 200.0; // SBP intercept
    const float b1 = -0.4;  // SBP slope (negative correlation)
    const float a2 = 120.0; // DBP intercept
    const float b2 = -0.2;  // DBP slope (negative correlation)

    sbp = a1 + (b1 * pat);
    dbp = a2 + (b2 * pat);

    // Apply physiological constraints
    if (sbp < 70)
        sbp = 70; // Minimum viable SBP
    if (sbp > 200)
        sbp = 200; // Maximum reasonable SBP
    if (dbp < 40)
        dbp = 40; // Minimum viable DBP
    if (dbp > 120)
        dbp = 120; // Maximum reasonable DBP

    // Ensure SBP > DBP
    if (dbp >= sbp)
    {
        dbp = sbp - 20; // Maintain minimum 20 mmHg difference
    }

    Serial.print("ComputeTask: BP Estimation - PAT=");
    Serial.print(pat, 1);
    Serial.print("ms -> SBP=");
    Serial.print(sbp, 0);
    Serial.print("mmHg, DBP=");
    Serial.print(dbp, 0);
    Serial.println("mmHg");
}

float ComputeTask::calculateHRV()
{
    // Get current maternal heart rate for HRV calculation
    float currentMHR = ecgTask.getMHR();

    if (currentMHR <= 0)
    {
        return 0.0;
    }

    // Convert HR to RR interval (ms)
    float currentRR = 60000.0 / currentMHR; // 60000 ms per minute

    // Store in a moving buffer for RMSSD calculation
    static float rrBuffer[10] = {0};
    static uint8_t bufferIndex = 0;
    static bool bufferFull = false;

    // Add current RR to buffer
    rrBuffer[bufferIndex] = currentRR;
    bufferIndex = (bufferIndex + 1) % 10;
    if (bufferIndex == 0)
        bufferFull = true;

    // Calculate RMSSD (Root Mean Square of Successive Differences)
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
        float rmssd = sqrt(sumSquaredDiff / validDiffs);
        Serial.print("ComputeTask: HRV (RMSSD) = ");
        Serial.print(rmssd, 1);
        Serial.println(" ms");
        return rmssd;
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
    doc["rr"] = rr; // Always "0" for respiratory rate
    doc["alert"] = alertActive;

    // Serialize to string
    vitalsJson = "";
    serializeJson(doc, vitalsJson);

    Serial.print("ComputeTask: JSON = ");
    Serial.println(vitalsJson);
}

String ComputeTask::getVitalsJson()
{
    return vitalsJson;
}

bool ComputeTask::isAlertActive()
{
    return alertActive;
}
