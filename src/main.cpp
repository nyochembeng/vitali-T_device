#include <Arduino.h>
#include "board/PinMap.h"
#include "config/Config.h"
#include "drivers/AD8232Driver.h"
#include "drivers/MAX30100Driver.h"
#include "drivers/LM35Driver.h"
#include "tasks/ECGTask.h"
#include "tasks/PPGTask.h"
#include "tasks/TempTask.h"
#include "tasks/ComputeTask.h"
#include "BleService.h"
#include "utils/Filters.h"

// Global driver and task instances
AD8232Driver ecgDriver;
MAX30100Driver ppgDriver;
LM35Driver tempDriver;
Filters ecgFilters(ECG_SAMPLING_RATE);
Filters ppgFilters(PPG_SAMPLING_RATE);
ECGTask ecgTask(ecgDriver);
PPGTask ppgTask(ppgDriver);
TempTask tempTask(tempDriver);
ComputeTask computeTask(ecgTask, ppgTask, tempTask);
BleService bleService(computeTask);

// System status variables
uint32_t systemStartTime = 0;
uint32_t lastHealthCheck = 0;
uint32_t healthCheckInterval = 30000; // 30 seconds
bool systemHealthy = true;

// Driver status tracking
bool ecgDriverOK = false;
bool ppgDriverOK = false;
bool tempDriverOK = false;
bool bleServiceOK = false;

// LED status patterns
enum SystemStatus
{
  STATUS_INITIALIZING,
  STATUS_READY,
  STATUS_MONITORING,
  STATUS_BLE_CONNECTED,
  STATUS_ERROR,
  STATUS_LOW_BATTERY,
  STATUS_PARTIAL_FAILURE
};

SystemStatus currentStatus = STATUS_INITIALIZING;

void indicateError(uint8_t blinkCount, uint16_t buzzerDuration)
{
  Serial.print("System: ERROR indication - ");
  Serial.print(blinkCount);
  Serial.println(" blinks");

  // Indicate error with LED blinks and buzzer beeps
  for (uint8_t i = 0; i < blinkCount; i++)
  {
    digitalWrite(LED_PIN, HIGH);
    digitalWrite(BUZZER_PIN, HIGH);
    delay(buzzerDuration);
    digitalWrite(LED_PIN, LOW);
    digitalWrite(BUZZER_PIN, LOW);
    delay(200);
  }
}

void updateSystemStatusLED()
{
  static uint32_t lastLEDUpdate = 0;
  static bool ledState = false;
  uint32_t currentTime = millis();
  uint16_t blinkInterval = LED_BLINK_SLOW;

  switch (currentStatus)
  {
  case STATUS_INITIALIZING:
    blinkInterval = LED_BLINK_FAST; // Fast blink during init
    break;

  case STATUS_READY:
    blinkInterval = LED_BLINK_SLOW; // Slow blink when ready
    break;

  case STATUS_MONITORING:
    blinkInterval = 500; // Medium blink during monitoring
    break;

  case STATUS_BLE_CONNECTED:
    // Solid on when BLE connected
    digitalWrite(LED_PIN, HIGH);
    return;

  case STATUS_ERROR:
    blinkInterval = LED_BLINK_FAST; // Fast blink on error
    break;

  case STATUS_LOW_BATTERY:
    blinkInterval = 200; // Very fast blink for low battery
    break;

  case STATUS_PARTIAL_FAILURE:
    blinkInterval = 300; // Moderate fast blink for partial failure
    break;
  }

  if (currentTime - lastLEDUpdate >= blinkInterval)
  {
    ledState = !ledState;
    digitalWrite(LED_PIN, ledState);
    lastLEDUpdate = currentTime;
  }
}

bool restartFailedTask(const char *taskName, void (*startFunction)())
{
  Serial.print("System: Attempting to restart failed task: ");
  Serial.println(taskName);

  try
  {
    startFunction();
    Serial.print("System: Successfully restarted task: ");
    Serial.println(taskName);
    return true;
  }
  catch (...)
  {
    Serial.print("System: Failed to restart task: ");
    Serial.println(taskName);
    return false;
  }
}

void performSystemHealthCheck()
{
  Serial.println("========== SYSTEM HEALTH CHECK ==========");

  uint32_t currentTime = millis();
  uint32_t uptime = currentTime - systemStartTime;

  // System uptime
  Serial.print("System: Uptime = ");
  Serial.print(uptime / 1000);
  Serial.println(" seconds");

  // Memory usage
  uint32_t freeHeap = ESP.getFreeHeap();
  uint32_t totalHeap = ESP.getHeapSize();
  uint32_t usedHeap = totalHeap - freeHeap;
  float memoryUsage = (float)usedHeap / totalHeap * 100.0;

  Serial.print("System: Memory usage = ");
  Serial.print(memoryUsage, 1);
  Serial.print("% (");
  Serial.print(usedHeap);
  Serial.print("/");
  Serial.print(totalHeap);
  Serial.println(" bytes)");

  // Driver status report
  Serial.println("System: Driver Status:");
  Serial.print("  ECG Driver: ");
  Serial.println(ecgDriverOK ? "OK" : "FAILED");
  Serial.print("  PPG Driver: ");
  Serial.println(ppgDriverOK ? "OK" : "FAILED");
  Serial.print("  Temp Driver: ");
  Serial.println(tempDriverOK ? "OK" : "FAILED");
  Serial.print("  BLE Service: ");
  Serial.println(bleServiceOK ? "OK" : "FAILED");

  // Task health checks (only for working drivers)
  bool tasksHealthy = true;

  // Check if tasks are producing data
  float fhr = ecgDriverOK ? ecgTask.getFHR() : 0.0;
  float mhr = ecgDriverOK ? ecgTask.getMHR() : 0.0;
  float spO2 = ppgDriverOK ? ppgTask.getSpO2() : 0.0;
  float temp = tempDriverOK ? tempTask.getTemperature() : 0.0;

  Serial.print("System: ECG Task - FHR=");
  Serial.print(fhr, 1);
  Serial.print(" bpm, MHR=");
  Serial.print(mhr, 1);
  Serial.print(" bpm");
  Serial.println(ecgDriverOK ? "" : " (ECG DRIVER FAILED)");

  Serial.print("System: PPG Task - SpO2=");
  Serial.print(spO2, 1);
  Serial.print("%");
  Serial.println(ppgDriverOK ? "" : " (PPG DRIVER FAILED)");

  Serial.print("System: Temp Task - ");
  Serial.print(temp, 1);
  Serial.print("°C");
  Serial.println(tempDriverOK ? "" : " (TEMP DRIVER FAILED)");

  // Check for task failures and attempt restart (only for working drivers)
  static uint32_t lastECGData = 0;
  static uint32_t lastPPGData = 0;
  static uint32_t lastTempData = 0;
  static uint8_t ecgRestartAttempts = 0;
  static uint8_t ppgRestartAttempts = 0;
  static uint8_t tempRestartAttempts = 0;

  const uint8_t maxRestartAttempts = 3;
  const uint32_t dataTimeout = 60000; // 60 seconds without data = failure

  // ECG task health check (only if driver is OK)
  if (ecgDriverOK)
  {
    if (ecgTask.getLastRPeakTime() > lastECGData)
    {
      lastECGData = ecgTask.getLastRPeakTime();
      ecgRestartAttempts = 0; // Reset restart attempts on successful data
    }
    else if (currentTime - lastECGData > dataTimeout && ecgRestartAttempts < maxRestartAttempts)
    {
      Serial.println("System: ECG task appears to have failed - attempting restart");
      if (restartFailedTask("ECGTask", []()
                            { ecgTask.start(); }))
      {
        ecgRestartAttempts++;
      }
      else
      {
        Serial.println("System: ECG task restart failed - continuing with other sensors");
      }
    }
  }

  // PPG task health check (only if driver is OK)
  if (ppgDriverOK)
  {
    if (ppgTask.getLastPulseTime() > lastPPGData)
    {
      lastPPGData = ppgTask.getLastPulseTime();
      ppgRestartAttempts = 0;
    }
    else if (currentTime - lastPPGData > dataTimeout && ppgRestartAttempts < maxRestartAttempts)
    {
      Serial.println("System: PPG task appears to have failed - attempting restart");
      if (restartFailedTask("PPGTask", []()
                            { ppgTask.start(); }))
      {
        ppgRestartAttempts++;
      }
      else
      {
        Serial.println("System: PPG task restart failed - continuing with other sensors");
      }
    }
  }

  // Temperature task health check (only if driver is OK)
  if (tempDriverOK)
  {
    static float lastValidTemp = 0;
    if (temp > 20.0 && temp < 50.0) // Reasonable temperature range
    {
      lastValidTemp = temp;
      tempRestartAttempts = 0;
    }
    else if (tempRestartAttempts < maxRestartAttempts)
    {
      Serial.println("System: Temperature task appears to have failed - attempting restart");
      if (restartFailedTask("TempTask", []()
                            { tempTask.start(); }))
      {
        tempRestartAttempts++;
      }
      else
      {
        Serial.println("System: Temperature task restart failed - continuing with other sensors");
      }
    }
  }

  // BLE service health check (only if service is OK)
  bool bleHealthy = true;
  if (bleServiceOK)
  {
    String vitalsJson = computeTask.getVitalsJson();
    if (vitalsJson.length() == 0)
    {
      Serial.println("System: WARNING - BLE service not producing data");
      bleHealthy = false;
    }
  }

  // Battery level check
  pinMode(BATTERY_VOLTAGE_PIN, INPUT);
  uint16_t batteryRaw = analogRead(BATTERY_VOLTAGE_PIN);
  float batteryVoltage = (batteryRaw * ADC_VREF * 2.0) / ADC_RESOLUTION; // 2.0 for voltage divider
  float batteryPercent = ((batteryVoltage - BATTERY_VOLTAGE_MIN) / (BATTERY_VOLTAGE_MAX - BATTERY_VOLTAGE_MIN)) * 100.0;
  if (batteryPercent < 0)
    batteryPercent = 0;
  if (batteryPercent > 100)
    batteryPercent = 100;

  Serial.print("System: Battery = ");
  Serial.print(batteryPercent, 1);
  Serial.print("% (");
  Serial.print(batteryVoltage, 0);
  Serial.println("mV)");

  // Count working drivers
  uint8_t workingDrivers = 0;
  if (ecgDriverOK)
    workingDrivers++;
  if (ppgDriverOK)
    workingDrivers++;
  if (tempDriverOK)
    workingDrivers++;
  if (bleServiceOK)
    workingDrivers++;

  // Update system status based on health checks
  if (workingDrivers == 0)
  {
    currentStatus = STATUS_ERROR;
    systemHealthy = false;
    Serial.println("System: CRITICAL - All drivers failed");
  }
  else if (batteryPercent < 15.0)
  {
    currentStatus = STATUS_LOW_BATTERY;
    Serial.println("System: LOW BATTERY WARNING");
  }
  else if (workingDrivers < 4)
  {
    currentStatus = STATUS_PARTIAL_FAILURE;
    systemHealthy = true; // Still functional with some sensors
    Serial.print("System: PARTIAL FAILURE - ");
    Serial.print(workingDrivers);
    Serial.println("/4 drivers working");
  }
  else if (bleService.instance && bleService.instance->isConnected)
  {
    currentStatus = STATUS_BLE_CONNECTED;
    systemHealthy = true;
    Serial.println("System: HEALTHY - BLE connected and monitoring");
  }
  else if (fhr > 0 || mhr > 0 || spO2 > 0)
  {
    currentStatus = STATUS_MONITORING;
    systemHealthy = true;
    Serial.println("System: HEALTHY - Monitoring active");
  }
  else
  {
    currentStatus = STATUS_READY;
    systemHealthy = true;
    Serial.println("System: HEALTHY - Ready for monitoring");
  }

  // Alert handling (only if compute task is working)
  if (workingDrivers > 0)
  {
    bool alertActive = computeTask.isAlertActive();
    if (alertActive)
    {
      Serial.println("System: *** MEDICAL ALERT ACTIVE ***");
      // Brief buzzer alert (non-blocking)
      digitalWrite(BUZZER_PIN, HIGH);
      delay(100);
      digitalWrite(BUZZER_PIN, LOW);
    }
  }

  Serial.println("========================================");
}

void setup()
{
  // Initialize serial for debugging
  Serial.begin(115200);
  delay(1000); // Allow serial to stabilize

  systemStartTime = millis();
  Serial.println("========================================");
  Serial.println("    VITALI-T PREGNANCY MONITOR v1.0    ");
  Serial.println("========================================");
  Serial.print("System: Starting initialization at ");
  Serial.print(systemStartTime);
  Serial.println("ms");
  Serial.println("System: FAULT-TOLERANT MODE - System will continue even if drivers fail");

  // Initialize GPIO pins
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(BUTTON_PIN, INPUT);
  Serial.println("System: GPIO pins configured");

  // Set initial status
  currentStatus = STATUS_INITIALIZING;

  // Initialize drivers with error handling but NO HALTING
  Serial.println("System: Initializing drivers (fault-tolerant mode)...");

  // ECG Driver
  Serial.print("System: Initializing ECG Driver... ");
  if (ecgDriver.begin())
  {
    ecgDriverOK = true;
    Serial.println("SUCCESS");
  }
  else
  {
    Serial.println("FAILED - System will continue without ECG");
    indicateError(3, BUZZER_ALERT_DURATION);
    // Try once more
    delay(1000);
    Serial.print("System: Retrying ECG Driver... ");
    if (ecgDriver.begin())
    {
      ecgDriverOK = true;
      Serial.println("SUCCESS on retry");
    }
    else
    {
      ecgDriverOK = false;
      Serial.println("FAILED on retry - ECG monitoring disabled");
    }
  }

  // PPG Driver
  Serial.print("System: Initializing PPG Driver... ");
  if (ppgDriver.begin())
  {
    ppgDriverOK = true;
    Serial.println("SUCCESS");
  }
  else
  {
    Serial.println("FAILED - System will continue without PPG/SpO2");
    indicateError(4, BUZZER_ALERT_DURATION);
    delay(1000);
    Serial.print("System: Retrying PPG Driver... ");
    if (ppgDriver.begin())
    {
      ppgDriverOK = true;
      Serial.println("SUCCESS on retry");
    }
    else
    {
      ppgDriverOK = false;
      Serial.println("FAILED on retry - PPG/SpO2 monitoring disabled");
    }
  }

  // Temperature Driver
  Serial.print("System: Initializing Temperature Driver... ");
  if (tempDriver.begin())
  {
    tempDriverOK = true;
    Serial.println("SUCCESS");
  }
  else
  {
    Serial.println("FAILED - System will continue without temperature");
    indicateError(5, BUZZER_ALERT_DURATION);
    delay(1000);
    Serial.print("System: Retrying Temperature Driver... ");
    if (tempDriver.begin())
    {
      tempDriverOK = true;
      Serial.println("SUCCESS on retry");
    }
    else
    {
      tempDriverOK = false;
      Serial.println("FAILED on retry - Temperature monitoring disabled");
    }
  }

  // Initialize BLE service
  Serial.print("System: Initializing BLE Service... ");
  if (bleService.begin())
  {
    bleServiceOK = true;
    Serial.println("SUCCESS");
  }
  else
  {
    Serial.println("FAILED - System will continue without BLE");
    indicateError(6, BUZZER_ALERT_DURATION);
    delay(1000);
    Serial.print("System: Retrying BLE Service... ");
    if (bleService.begin())
    {
      bleServiceOK = true;
      Serial.println("SUCCESS on retry");
    }
    else
    {
      bleServiceOK = false;
      Serial.println("FAILED on retry - BLE communication disabled");
    }
  }

  // Start FreeRTOS tasks (only for working drivers)
  Serial.println("System: Starting FreeRTOS tasks for working drivers...");

  if (ecgDriverOK)
  {
    ecgTask.start();
    Serial.println("System: ECG Task started");
  }
  else
  {
    Serial.println("System: ECG Task SKIPPED - driver failed");
  }

  if (ppgDriverOK)
  {
    ppgTask.start();
    Serial.println("System: PPG Task started");
  }
  else
  {
    Serial.println("System: PPG Task SKIPPED - driver failed");
  }

  if (tempDriverOK)
  {
    tempTask.start();
    Serial.println("System: Temperature Task started");
  }
  else
  {
    Serial.println("System: Temperature Task SKIPPED - driver failed");
  }

  // Always start compute task (it will handle missing data gracefully)
  computeTask.start();
  Serial.println("System: Compute Task started");

  if (bleServiceOK)
  {
    bleService.start();
    Serial.println("System: BLE Service Task started");
  }
  else
  {
    Serial.println("System: BLE Service Task SKIPPED - service failed");
  }

  // Determine initial system status
  uint8_t workingDrivers = 0;
  if (ecgDriverOK)
    workingDrivers++;
  if (ppgDriverOK)
    workingDrivers++;
  if (tempDriverOK)
    workingDrivers++;
  if (bleServiceOK)
    workingDrivers++;

  if (workingDrivers == 4)
  {
    currentStatus = STATUS_READY;
    Serial.println("System: ALL DRIVERS WORKING - Full functionality available");
  }
  else if (workingDrivers > 0)
  {
    currentStatus = STATUS_PARTIAL_FAILURE;
    Serial.print("System: PARTIAL FUNCTIONALITY - ");
    Serial.print(workingDrivers);
    Serial.println("/4 drivers working");
  }
  else
  {
    currentStatus = STATUS_ERROR;
    Serial.println("System: CRITICAL - No drivers working, system in error state");
  }

  Serial.println("========================================");
  Serial.println("System: INITIALIZATION COMPLETE");
  Serial.print("System: Working drivers: ");
  Serial.print(workingDrivers);
  Serial.println("/4");
  Serial.print("System: Free heap memory: ");
  Serial.print(ESP.getFreeHeap());
  Serial.println(" bytes");

  // Print detailed status
  Serial.println("System: Driver Status Summary:");
  Serial.print("  ECG (AD8232): ");
  Serial.println(ecgDriverOK ? "WORKING" : "FAILED");
  Serial.print("  PPG (MAX30100): ");
  Serial.println(ppgDriverOK ? "WORKING" : "FAILED");
  Serial.print("  Temperature (LM35): ");
  Serial.println(tempDriverOK ? "WORKING" : "FAILED");
  Serial.print("  BLE Service: ");
  Serial.println(bleServiceOK ? "WORKING" : "FAILED");

  if (workingDrivers > 0)
  {
    Serial.println("System: Entering monitoring mode with available sensors...");
  }
  else
  {
    Serial.println("System: No sensors available - system will monitor for recovery...");
  }
  Serial.println("========================================");

  // Indicate initialization complete with different patterns based on status
  if (workingDrivers == 4)
  {
    // All working - 3 quick blinks
    for (int i = 0; i < 3; i++)
    {
      digitalWrite(LED_PIN, HIGH);
      delay(200);
      digitalWrite(LED_PIN, LOW);
      delay(200);
    }
  }
  else if (workingDrivers > 0)
  {
    // Partial working - 2 long blinks
    for (int i = 0; i < 2; i++)
    {
      digitalWrite(LED_PIN, HIGH);
      delay(500);
      digitalWrite(LED_PIN, LOW);
      delay(300);
    }
  }
  else
  {
    // Nothing working - 1 very long blink
    digitalWrite(LED_PIN, HIGH);
    delay(1000);
    digitalWrite(LED_PIN, LOW);
  }

  lastHealthCheck = millis();
}

void loop()
{
  uint32_t currentTime = millis();

  // Update LED status pattern
  updateSystemStatusLED();

  // Perform system health check every 30 seconds
  if (currentTime - lastHealthCheck >= healthCheckInterval)
  {
    performSystemHealthCheck();
    lastHealthCheck = currentTime;
  }

  // Handle button press for manual health check
  static bool lastButtonState = HIGH;
  static uint32_t lastButtonPress = 0;
  bool currentButtonState = digitalRead(BUTTON_PIN);

  if (currentButtonState == LOW && lastButtonState == HIGH &&
      (currentTime - lastButtonPress > BUTTON_DEBOUNCE_MS))
  {
    Serial.println("System: Button pressed - Manual health check triggered");
    performSystemHealthCheck();
    lastButtonPress = currentTime;
  }
  lastButtonState = currentButtonState;

  // Attempt to recover failed drivers every 5 minutes
  static uint32_t lastRecoveryAttempt = 0;
  const uint32_t recoveryInterval = 300000; // 5 minutes

  if (currentTime - lastRecoveryAttempt >= recoveryInterval)
  {
    Serial.println("System: Attempting driver recovery...");

    // Try to recover failed ECG driver
    if (!ecgDriverOK)
    {
      Serial.print("System: Attempting ECG driver recovery... ");
      if (ecgDriver.begin())
      {
        ecgDriverOK = true;
        ecgTask.start();
        Serial.println("SUCCESS - ECG driver recovered!");
      }
      else
      {
        Serial.println("FAILED - ECG driver still not working");
      }
    }

    // Try to recover failed PPG driver
    if (!ppgDriverOK)
    {
      Serial.print("System: Attempting PPG driver recovery... ");
      if (ppgDriver.begin())
      {
        ppgDriverOK = true;
        ppgTask.start();
        Serial.println("SUCCESS - PPG driver recovered!");
      }
      else
      {
        Serial.println("FAILED - PPG driver still not working");
      }
    }

    // Try to recover failed temperature driver
    if (!tempDriverOK)
    {
      Serial.print("System: Attempting Temperature driver recovery... ");
      if (tempDriver.begin())
      {
        tempDriverOK = true;
        tempTask.start();
        Serial.println("SUCCESS - Temperature driver recovered!");
      }
      else
      {
        Serial.println("FAILED - Temperature driver still not working");
      }
    }

    // Try to recover failed BLE service
    if (!bleServiceOK)
    {
      Serial.print("System: Attempting BLE service recovery... ");
      if (bleService.begin())
      {
        bleServiceOK = true;
        bleService.start();
        Serial.println("SUCCESS - BLE service recovered!");
      }
      else
      {
        Serial.println("FAILED - BLE service still not working");
      }
    }

    lastRecoveryAttempt = currentTime;
  }

  // Small delay to prevent overwhelming the system
  delay(100);
}