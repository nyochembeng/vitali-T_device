#include "./TempTask.h"

TempTask::TempTask(LM35Driver &driver)
    : tempDriver(driver), taskHandle(nullptr), temperature(0.0),
      isOutOfRange(false), bufferIndex(0), isRunning(false)
{
    // Initialize temperature buffer
    for (uint8_t i = 0; i < 5; i++)
    {
        tempBuffer[i] = 0.0;
    }
}

void TempTask::start()
{
    if (!isRunning)
    {
        isRunning = true;
        xTaskCreatePinnedToCore(
            taskWrapper, "TempTask", 2048, this, 1, &taskHandle, 1);
    }
}

void TempTask::taskWrapper(void *param)
{
    TempTask *task = static_cast<TempTask *>(param);
    task->run();
}

void TempTask::run()
{
    const uint32_t sampleIntervalMs = 1000 / TEMP_SAMPLING_RATE; // Milliseconds per sample

    while (isRunning)
    {
        temperature = processSample();

        // Check if temperature is out of range
        isOutOfRange = (temperature < TEMP_MIN || temperature > TEMP_MAX);

        vTaskDelay(sampleIntervalMs / portTICK_PERIOD_MS); // Wait for next sample
    }
}

float TempTask::processSample()
{
    // Read temperature
    float temp = tempDriver.readTemperature();

    // Store in buffer for averaging
    tempBuffer[bufferIndex] = temp;
    bufferIndex = (bufferIndex + 1) % 5;

    // Calculate moving average
    float sum = 0.0;
    uint8_t validSamples = 0;
    for (uint8_t i = 0; i < 5; i++)
    {
        if (tempBuffer[i] > 0.0)
        {
            sum += tempBuffer[i];
            validSamples++;
        }
    }
    return validSamples > 0 ? sum / validSamples : temp;
}

float TempTask::getTemperature()
{
    return temperature;
}

bool TempTask::isTempOutOfRange()
{
    return isOutOfRange;
}