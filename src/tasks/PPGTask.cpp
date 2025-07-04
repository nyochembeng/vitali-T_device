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
        Serial.println("PPGTask: Starting PPG monitoring task");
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
    Serial.print("PPGTask: Running with ");
    Serial.print(PPG_SAMPLING_RATE);
    Serial.println(" Hz sampling rate");

    while (isRunning)
    {
        if (ppgDriver.checkInterrupt())
        {
            uint32_t red, ir;
            if (ppgDriver.readData(red, ir))
            {
                // Check finger detection and control LED visibility
                bool fingerDetected = ppgDriver.isFingerDetected(ir);
                ppgDriver.setLEDVisibility(fingerDetected);

                if (fingerDetected)
                {
                    processSample(red, ir, filter);
                }
                else
                {
                    Serial.println("PPGTask: No finger detected - place finger on sensor");
                }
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

void PPGTask::processSample(uint32_t red, uint32_t ir, Filters &filter)
{
    // Apply moving average filter to IR signal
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

        Serial.print("PPGTask: Pulse detected - HR=");
        Serial.print(heartRate, 1);
        Serial.print(" bpm, SpO2=");
        Serial.print(spO2, 1);
        Serial.println("%");
    }

    // Print every sample for debugging
    Serial.print("PPGTask: Red=");
    Serial.print(red);
    Serial.print(", IR=");
    Serial.print(ir);
    Serial.print(", Filtered IR=");
    Serial.print(filteredIR, 0);
    Serial.print(", SpO2=");
    Serial.print(spO2, 1);
    Serial.println("%");
}

bool PPGTask::detectPulseWave(uint32_t ir)
{
    // Improved threshold-based pulse wave detection
    static uint32_t lastIR = 0;
    static bool rising = false;
    static uint32_t peakValue = 0;
    const uint32_t minThreshold = 10000; // Minimum signal strength

    if (ir < minThreshold)
        return false; // Signal too weak

    if (ir > lastIR && !rising)
    {
        rising = true;
        peakValue = ir;
    }
    else if (ir < lastIR && rising)
    {
        // Check if we had a significant peak
        if (peakValue > lastIR * 1.1) // 10% increase required
        {
            rising = false;
            lastIR = ir;
            return true; // Pulse wave detected
        }
        rising = false;
    }
    else if (rising && ir > peakValue)
    {
        peakValue = ir; // Update peak value
    }

    lastIR = ir;
    return false;
}

float PPGTask::calculateSpO2(uint32_t red, uint32_t ir)
{
    // Improved SpO2 calculation using standard algorithm
    if (ir == 0)
        return 0.0;

    // Calculate ratio of ratios (R)
    static uint32_t redAC = 0, redDC = 0, irAC = 0, irDC = 0;
    static uint32_t redMax = 0, redMin = UINT32_MAX;
    static uint32_t irMax = 0, irMin = UINT32_MAX;

    // Track min/max for AC/DC calculation
    if (red > redMax)
        redMax = red;
    if (red < redMin)
        redMin = red;
    if (ir > irMax)
        irMax = ir;
    if (ir < irMin)
        irMin = ir;

    // Calculate AC and DC components
    redAC = redMax - redMin;
    redDC = (redMax + redMin) / 2;
    irAC = irMax - irMin;
    irDC = (irMax + irMin) / 2;

    if (redDC == 0 || irAC == 0 || irDC == 0)
        return 0.0;

    // Calculate R = (RedAC/RedDC) / (IRAC/IRDC)
    float R = ((float)redAC / (float)redDC) / ((float)irAC / (float)irDC);

    // Standard SpO2 calculation using empirical formula
    // SpO2 = 110 - 25*R (simplified version)
    // More accurate: SpO2 = -45.060*R^2 + 30.354*R + 94.845
    float spO2 = -45.060 * R * R + 30.354 * R + 94.845;

    // Clamp values to reasonable range
    if (spO2 < 70)
        spO2 = 70;
    if (spO2 > 100)
        spO2 = 100;

    // Reset min/max periodically to adapt to signal changes
    static uint32_t lastReset = 0;
    if (millis() - lastReset > 5000) // Reset every 5 seconds
    {
        redMax = red;
        redMin = red;
        irMax = ir;
        irMin = ir;
        lastReset = millis();
    }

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