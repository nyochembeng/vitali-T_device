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
        Serial.println("TempTask: Starting temperature monitoring task");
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
    Serial.print("TempTask: Running with ");
    Serial.print(TEMP_SAMPLING_RATE);
    Serial.println(" Hz sampling rate");

    while (isRunning)
    {
        temperature = processSample();

        // Check if temperature is out of range
        isOutOfRange = (temperature < TEMP_MIN || temperature > TEMP_MAX);

        // Serial output for temperature monitoring
        Serial.print("TempTask: Averaged Temperature=");
        Serial.print(temperature, 2);
        Serial.print("°C, Range Status=");
        Serial.println(isOutOfRange ? "OUT_OF_RANGE" : "NORMAL");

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
        // Count all samples (including 0.0) for proper averaging
        sum += tempBuffer[i];
        validSamples++;
    }

    float avgTemp = validSamples > 0 ? sum / validSamples : temp;

    Serial.print("TempTask: Current=");
    Serial.print(temp, 2);
    Serial.print("°C, 5-sample Average=");
    Serial.print(avgTemp, 2);
    Serial.println("°C");

    return avgTemp;
}

float TempTask::getTemperature()
{
    return temperature;
}

bool TempTask::isTempOutOfRange()
{
    return isOutOfRange;
}
