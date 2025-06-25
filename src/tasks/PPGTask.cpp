#include "PPGTask.h"

PPGTask::PPGTask(MAX30100Driver &driver)
    : ppgDriver(driver), taskHandle(nullptr), spO2(0.0), heartRate(0.0),
      temperature(0.0), lastPulseTime(0), bufferIndex(0), isRunning(false)
{
    // Initialize IR buffer
    for (uint8_t i = 0; i < PPG_MOVING_AVG_WINDOW; i++)
    {
        irBuffer[i] = 0;
    }
}

void PPGTask::start()
{
    if (!isRunning)
    {
        isRunning = true;
        ppgDriver.enableInterrupt();
        xTaskCreatePinnedToCore(
            taskWrapper, "PPGTask", 4096, this, 2, &taskHandle, 1);
    }
}

void PPGTask::taskWrapper(void *param)
{
    PPGTask *task = static_cast<PPGTask *>(param);
    task->run();
}

void PPGTask::run()
{
    Filters filter(PPG_SAMPLING_RATE);
    while (isRunning)
    {
        if (ppgDriver.checkInterrupt())
        {
            uint32_t red, ir;
            if (ppgDriver.readData(red, ir))
            {
                processSample(red, ir);
            }
            // Read temperature every 10 seconds (low frequency to save power)
            static uint32_t lastTempRead = 0;
            uint32_t currentTime = millis();
            if (currentTime - lastTempRead >= 10000)
            {
                temperature = ppgDriver.readTemperature();
                lastTempRead = currentTime;
            }
        }
        vTaskDelay(10 / portTICK_PERIOD_MS); // Poll every 10ms
    }
}

void PPGTask::processSample(uint32_t red, uint32_t ir)
{
    // Apply moving average filter to IR signal
    Filters filter(PPG_SAMPLING_RATE);
    float filteredIR = filter.applyMovingAverage((float)ir, PPG_MOVING_AVG_WINDOW);

    // Calculate SpO2
    spO2 = calculateSpO2(red, (uint32_t)filteredIR);

    // Detect pulse wave for heart rate and PAT
    if (detectPulseWave((uint32_t)filteredIR))
    {
        uint32_t currentTime = millis();
        float rrInterval = currentTime - lastPulseTime; // R-R interval (ms)
        lastPulseTime = currentTime;

        // Calculate heart rate (bpm)
        if (rrInterval > 0)
        {
            heartRate = 60000.0 / rrInterval;
        }
    }
}

bool PPGTask::detectPulseWave(uint32_t ir)
{
    // Simple threshold-based pulse wave detection (placeholder)
    static uint32_t lastIR = 0;
    static bool rising = false;
    const uint32_t threshold = 10000; // Adjust based on signal amplitude

    if (ir > lastIR && ir > threshold && !rising)
    {
        rising = true;
    }
    else if (ir < lastIR && rising)
    {
        rising = false;
        lastIR = ir;
        return true; // Pulse wave foot detected
    }
    lastIR = ir;
    return false;
}

float PPGTask::calculateSpO2(uint32_t red, uint32_t ir)
{
    // Simplified SpO2 calculation (placeholder)
    if (ir == 0)
        return 0.0;
    float ratio = (float)red / (float)ir;
    float spO2 = 110.0 - 25.0 * ratio; // Linear approximation
    if (spO2 < 0)
        spO2 = 0;
    if (spO2 > 100)
        spO2 = 100;
    return spO2;
}

float PPGTask::getSpO2()
{
    return spO2;
}

float PPGTask::getHeartRate()
{
    return heartRate;
}

float PPGTask::getTemperature()
{
    return temperature;
}

uint32_t PPGTask::getLastPulseTime()
{
    return lastPulseTime;
}