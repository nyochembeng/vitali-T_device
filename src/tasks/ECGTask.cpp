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
            processSample(filtered);
            lastSampleTime = currentTime;
        }
        vTaskDelay(1 / portTICK_PERIOD_MS); // Yield to other tasks
    }
}

void ECGTask::processSample(float voltage)
{
    // Detect R-peak and update heart rates
    if (detectRPeak(voltage))
    {
        uint32_t currentTime = millis();
        float rrInterval = currentTime - lastRPeakTime; // R-R interval (ms)
        lastRPeakTime = currentTime;

        // Store R-R interval
        rrIntervals[rrIndex] = rrInterval;
        rrIndex = (rrIndex + 1) % 10;

        // Calculate heart rate (bpm)
        float avgRR = 0.0;
        uint8_t validIntervals = 0;
        for (uint8_t i = 0; i < 10; i++)
        {
            if (rrIntervals[i] > 0.0)
            {
                avgRR += rrIntervals[i];
                validIntervals++;
            }
        }
        if (validIntervals > 0)
        {
            avgRR /= validIntervals;
            float hr = 60000.0 / avgRR; // Convert ms to bpm

            // Assign to FHR or MHR based on range
            if (hr >= FHR_MIN && hr <= FHR_MAX)
            {
                fhr = hr;
            }
            else if (hr >= MHR_MIN && hr <= MHR_MAX)
            {
                mhr = hr;
            }
        }
    }
}

bool ECGTask::detectRPeak(float voltage)
{
    // Simple threshold-based R-peak detection (placeholder)
    static float lastVoltage = 0.0;
    static bool aboveThreshold = false;
    const float threshold = ADC_VREF / 2.0; // Midpoint voltage (~1.65V)

    if (voltage > threshold && lastVoltage <= threshold)
    {
        aboveThreshold = true;
    }
    else if (voltage <= threshold && lastVoltage > threshold && aboveThreshold)
    {
        aboveThreshold = false;
        lastVoltage = voltage;
        return true; // R-peak detected
    }
    lastVoltage = voltage;
    return false;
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