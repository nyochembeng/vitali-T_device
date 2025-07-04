#include "ECGTask.h"

ECGTask::ECGTask(AD8232Driver &driver)
    : ecgDriver(driver), taskHandle(nullptr), fhr(0.0), mhr(0.0), lastRPeakTime(0),
      rrIndex(0), isRunning(false)
{
    // Initialize R-R interval buffer
    for (uint8_t i = 0; i < 10; i++)
    {
        rrIntervals[i] = 0.0;
    }
}

void ECGTask::start()
{
    if (!isRunning)
    {
        isRunning = true;
        Serial.println("ECGTask: Starting ECG monitoring task");
        Serial.println("ECGTask: Signal separation - RL(FHR), RA(MHR), LA(HRV)");
        xTaskCreatePinnedToCore(
            taskWrapper, "ECGTask", 4096, this, 2, &taskHandle, 1);
    }
}

void ECGTask::taskWrapper(void *param)
{
    ECGTask *task = static_cast<ECGTask *>(param);
    task->run();
}

void ECGTask::run()
{
    const uint32_t sampleIntervalUs = 1000000 / ECG_SAMPLING_RATE; // Microseconds per sample
    uint32_t lastSampleTime = 0;

    // Initialize filters
    Filters filter(ECG_SAMPLING_RATE);

    Serial.print("ECGTask: Running with ");
    Serial.print(ECG_SAMPLING_RATE);
    Serial.println(" Hz sampling rate");

    while (isRunning)
    {
        uint32_t currentTime = micros();
        if (currentTime - lastSampleTime >= sampleIntervalUs)
        {
            uint16_t raw = ecgDriver.readRaw();
            float voltage = ecgDriver.convertToVoltage(raw);

            // Apply filters
            float filtered = filter.applyBandPass(voltage);
            filtered = filter.applyNotch(filtered);

            // Process sample with signal separation
            processSample(filtered, voltage);

            lastSampleTime = currentTime;
        }
        vTaskDelay(1 / portTICK_PERIOD_MS); // Yield to other tasks
    }
}

void ECGTask::processSample(float filteredVoltage, float rawVoltage)
{
    // Signal separation algorithm based on frequency and amplitude characteristics
    // FHR: 110-160 bpm (1.83-2.67 Hz fundamental)
    // MHR: 60-100 bpm (1.0-1.67 Hz fundamental)

    static float fhrBuffer[5] = {0};
    static float mhrBuffer[5] = {0};
    static uint8_t bufferIdx = 0;

    // Simple frequency-based separation (placeholder for more sophisticated algorithm)
    // High-pass filter for FHR (higher frequency components)
    static float fhrPrev = 0;
    float fhrSignal = filteredVoltage - 0.95 * fhrPrev;
    fhrPrev = filteredVoltage;

    // Low-pass filter for MHR (lower frequency components)
    static float mhrPrev = 0;
    float mhrSignal = 0.1 * filteredVoltage + 0.9 * mhrPrev;
    mhrPrev = mhrSignal;

    // Store in buffers
    fhrBuffer[bufferIdx] = fhrSignal;
    mhrBuffer[bufferIdx] = mhrSignal;
    bufferIdx = (bufferIdx + 1) % 5;

    // Detect R-peaks in separated signals
    if (detectRPeak(fhrSignal, true)) // FHR detection
    {
        updateHeartRate(true);
        Serial.println("ECGTask: FHR R-peak detected (RL cathode)");
    }

    if (detectRPeak(mhrSignal, false)) // MHR detection
    {
        updateHeartRate(false);
        Serial.println("ECGTask: MHR R-peak detected (RA cathode)");
    }

    // Print every sample for debugging
    Serial.print("ECGTask: Raw=");
    Serial.print(rawVoltage, 2);
    Serial.print("mV, Filtered=");
    Serial.print(filteredVoltage, 2);
    Serial.print("mV, FHR_sig=");
    Serial.print(fhrSignal, 2);
    Serial.print("mV, MHR_sig=");
    Serial.print(mhrSignal, 2);
    Serial.println("mV");
}

bool ECGTask::detectRPeak(float voltage, bool isFHR)
{
    // Separate detection for FHR and MHR with different thresholds
    static float fhrLastVoltage = 0.0, mhrLastVoltage = 0.0;
    static bool fhrAboveThreshold = false, mhrAboveThreshold = false;
    static uint32_t fhrLastPeak = 0, mhrLastPeak = 0;

    float threshold = isFHR ? 0.5 : 0.3;      // Different thresholds for FHR/MHR
    uint32_t minInterval = isFHR ? 375 : 600; // Min interval: FHR=160bpm, MHR=100bpm
    uint32_t currentTime = millis();

    if (isFHR)
    {
        // FHR R-peak detection
        if (voltage > threshold && fhrLastVoltage <= threshold)
        {
            fhrAboveThreshold = true;
        }
        else if (voltage <= threshold && fhrLastVoltage > threshold && fhrAboveThreshold)
        {
            if (currentTime - fhrLastPeak > minInterval)
            {
                fhrAboveThreshold = false;
                fhrLastVoltage = voltage;
                fhrLastPeak = currentTime;
                return true;
            }
        }
        fhrLastVoltage = voltage;
    }
    else
    {
        // MHR R-peak detection
        if (voltage > threshold && mhrLastVoltage <= threshold)
        {
            mhrAboveThreshold = true;
        }
        else if (voltage <= threshold && mhrLastVoltage > threshold && mhrAboveThreshold)
        {
            if (currentTime - mhrLastPeak > minInterval)
            {
                mhrAboveThreshold = false;
                mhrLastVoltage = voltage;
                mhrLastPeak = currentTime;
                return true;
            }
        }
        mhrLastVoltage = voltage;
    }

    return false;
}

void ECGTask::updateHeartRate(bool isFHR)
{
    uint32_t currentTime = millis();
    static uint32_t lastFHRPeak = 0, lastMHRPeak = 0;

    if (isFHR)
    {
        if (lastFHRPeak > 0)
        {
            float rrInterval = currentTime - lastFHRPeak;
            if (rrInterval > 0)
            {
                float hr = 60000.0 / rrInterval;
                if (hr >= FHR_MIN && hr <= FHR_MAX)
                {
                    fhr = hr;
                    lastRPeakTime = currentTime;
                    Serial.print("ECGTask: FHR updated = ");
                    Serial.print(fhr, 1);
                    Serial.println(" bpm");
                }
            }
        }
        lastFHRPeak = currentTime;
    }
    else
    {
        if (lastMHRPeak > 0)
        {
            float rrInterval = currentTime - lastMHRPeak;
            if (rrInterval > 0)
            {
                float hr = 60000.0 / rrInterval;
                if (hr >= MHR_MIN && hr <= MHR_MAX)
                {
                    mhr = hr;

                    // Store R-R interval for HRV calculation
                    rrIntervals[rrIndex] = rrInterval;
                    rrIndex = (rrIndex + 1) % 10;

                    Serial.print("ECGTask: MHR updated = ");
                    Serial.print(mhr, 1);
                    Serial.println(" bpm");
                }
            }
        }
        lastMHRPeak = currentTime;
    }
}

float ECGTask::getFHR()
{
    return fhr;
}

float ECGTask::getMHR()
{
    return mhr;
}

uint32_t ECGTask::getLastRPeakTime()
{
    return lastRPeakTime;
}
