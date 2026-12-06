#include "PPGTask.h"

PPGTask::PPGTask(MAX30100Driver &driver)
    : ppgDriver(driver), taskHandle(nullptr), spO2(0.0), lastPulseTime(0),
      fingerDetected(false), isRunning(false), lastStatusPrint(0)
{
}

void PPGTask::start()
{
    if (!isRunning)
    {
        isRunning = true;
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
    Serial.println("PPGTask: Running with MAX30100lib (dual class approach)");

    while (isRunning)
    {
        processSample();

        // Print status every 10 seconds
        uint32_t currentTime = millis();
        if (currentTime - lastStatusPrint >= 10000)
        {
            Serial.print("PPGTask: SpO2=");
            Serial.print(spO2, 1);
            Serial.print("%, Finger=");
            Serial.println(fingerDetected ? "Detected" : "Not detected");
            lastStatusPrint = currentTime;
        }

        vTaskDelay(100 / portTICK_PERIOD_MS); // Update every 100ms
    }
}

void PPGTask::processSample()
{
    // Update sensor readings
    ppgDriver.update();

    // Get raw data for PAT calculation and finger detection
    uint32_t red, ir;
    if (ppgDriver.readData(red, ir))
    {
        // Check finger detection based on IR signal
        fingerDetected = ppgDriver.isFingerDetected(ir);

        // Control LED visibility based on finger detection
        ppgDriver.setLEDVisibility(fingerDetected);

        if (fingerDetected)
        {
            // Get SpO2 from PulseOximeter
            spO2 = ppgDriver.getSpO2();
            lastPulseTime = ppgDriver.getLastPulseTime();
        }
        else
        {
            Serial.println("PPGTask: No finger detected - place finger on sensor");
            spO2 = 0.0;
        }
    }
    else
    {
        // No data available
        fingerDetected = false;
        spO2 = 0.0;
    }
}

float PPGTask::getSpO2()
{
    return spO2;
}

uint32_t PPGTask::getLastPulseTime()
{
    return lastPulseTime;
}

bool PPGTask::isFingerDetected()
{
    return fingerDetected;
}