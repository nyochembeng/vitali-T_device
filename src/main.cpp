#include <Arduino.h>
#include <Wire.h>
#include <Bounce2.h>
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
#include "utils/PatternManager.h"

// Global driver instances
AD8232Driver ecgDriver;
MAX30100Driver ppgDriver;
LM35Driver tempDriver;

// Global filter instances (only ECG needs external filtering now)
Filters ecgFilters(ECG_SAMPLING_RATE);

// Global task instances
ECGTask ecgTask(ecgDriver);
PPGTask ppgTask(ppgDriver);
TempTask tempTask(tempDriver);
ComputeTask computeTask(ecgTask, ppgTask, tempTask);
BleService bleService(computeTask);

// Pattern Manager
PatternManager patternManager;

// Button with Bounce2
Bounce2::Button button = Bounce2::Button();

// Button state tracking
unsigned long buttonPressTime = 0;

// System status variables
uint32_t systemStartTime = 0;
uint32_t lastHealthCheck = 0;
bool systemHealthy = true;

// Driver status tracking
bool ecgDriverOK = false;
bool ppgDriverOK = false;
bool tempDriverOK = false;
bool bleServiceOK = false;

// System states
enum SystemState
{
  STATE_STARTUP,
  STATE_WAITING_BLE,
  STATE_BLE_CONNECTED,
  STATE_MONITORING_ACTIVE,
  STATE_ALERT_ACTIVE,
  STATE_ERROR
};

SystemState currentState = STATE_STARTUP;
SystemState previousState = STATE_STARTUP;

void indicateError(uint8_t errorCode)
{
  Serial.print("System: ERROR - Code ");
  Serial.println(errorCode);
  patternManager.playErrorPattern();
}

void updateSystemState()
{
  SystemState newState = currentState;

  // Determine system state based on conditions
  if (!systemHealthy)
  {
    newState = STATE_ERROR;
  }
  else if (computeTask.isAlertActive())
  {
    newState = STATE_ALERT_ACTIVE;
  }
  else if (bleService.instance && bleService.instance->isConnected)
  {
    // Check if we have valid sensor data for monitoring
    float fhr = ecgDriverOK ? ecgTask.getFHR() : 0.0;
    float mhr = ecgDriverOK ? ecgTask.getMHR() : 0.0;
    float spO2 = ppgDriverOK ? ppgTask.getSpO2() : 0.0;

    if (fhr > 0 || mhr > 0 || spO2 > 0)
    {
      newState = STATE_MONITORING_ACTIVE;
    }
    else
    {
      newState = STATE_BLE_CONNECTED;
    }
  }
  else
  {
    newState = STATE_WAITING_BLE;
  }

  // Update state and patterns if changed
  if (newState != currentState)
  {
    previousState = currentState;
    currentState = newState;

    // Set appropriate pattern based on new state
    switch (currentState)
    {
    case STATE_WAITING_BLE:
      patternManager.setPattern(PATTERN_WAITING_BLE, PATTERN_PRIORITY_NORMAL);
      Serial.println("System: State -> Waiting for BLE connection");
      break;

    case STATE_BLE_CONNECTED:
      patternManager.setPattern(PATTERN_BLE_CONNECTED, PATTERN_PRIORITY_MONITORING);
      Serial.println("System: State -> BLE connected");
      break;

    case STATE_MONITORING_ACTIVE:
      patternManager.setPattern(PATTERN_MONITORING_ACTIVE, PATTERN_PRIORITY_MONITORING);
      Serial.println("System: State -> Monitoring active");
      break;

    case STATE_ALERT_ACTIVE:
      // Alert patterns are handled by alert detection
      Serial.println("System: State -> Alert active");
      break;

    case STATE_ERROR:
      patternManager.setPattern(PATTERN_ERROR_STATE, PATTERN_PRIORITY_ERROR);
      Serial.println("System: State -> Error");
      break;
    }
  }
}

void checkForAlerts()
{
  static uint32_t lastAlertCheck = 0;
  uint32_t currentTime = millis();

  if (currentTime - lastAlertCheck >= 2000) // Check every 2 seconds
  {
    lastAlertCheck = currentTime;

    if (!computeTask.isAlertActive())
      return;

    // Determine alert type based on sensor readings
    float fhr = ecgDriverOK ? ecgTask.getFHR() : 0.0;
    float mhr = ecgDriverOK ? ecgTask.getMHR() : 0.0;
    float spO2 = ppgDriverOK ? ppgTask.getSpO2() : 0.0;
    float temp = tempDriverOK ? tempTask.getTemperature() : 0.0;

    AlertType alertType = ALERT_NONE;

    if (fhr < FHR_MIN || fhr > FHR_MAX)
    {
      alertType = ALERT_FHR_ABNORMAL;
    }
    else if (mhr < MHR_MIN || mhr > MHR_MAX)
    {
      alertType = ALERT_MHR_ABNORMAL;
    }
    else if (spO2 < SPO2_MIN)
    {
      alertType = ALERT_SPO2_LOW;
    }
    else if (temp < TEMP_MIN || temp > TEMP_MAX)
    {
      alertType = ALERT_TEMP_ABNORMAL;
    }

    if (alertType != ALERT_NONE)
    {
      patternManager.setAlertPattern(alertType);
    }
  }
}

void handleButtonPress()
{
  button.update();

  if (button.fell())
  {
    buttonPressTime = millis();
  }

  if (button.rose())
  {
    if (millis() - buttonPressTime < BUTTON_LONG_PRESS_MS)
    {
      // Button press feedback
      patternManager.playButtonFeedback();
      Serial.println("Button: Short press - Silencing buzzer");

      // Silence buzzer
      patternManager.silenceBuzzer();
    }
    else
    {
      // Long press - restart BLE advertising
      Serial.println("Button: Long press - Restarting BLE advertising");
      patternManager.playButtonFeedback();

      // Restart BLE advertising
      if (bleService.instance)
      {
        // Stop and restart BLE service
        BLEDevice::startAdvertising();
        Serial.println("BLE: Advertising restarted");
      }
    }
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

  // Task health checks
  float fhr = ecgDriverOK ? ecgTask.getFHR() : 0.0;
  float mhr = ecgDriverOK ? ecgTask.getMHR() : 0.0;
  float spO2 = ppgDriverOK ? ppgTask.getSpO2() : 0.0;
  float temp = tempDriverOK ? tempTask.getTemperature() : 0.0;

  Serial.print("System: ECG Task - FHR=");
  Serial.print(fhr, 1);
  Serial.print(" bpm, MHR=");
  Serial.print(mhr, 1);
  Serial.println(" bpm");

  Serial.print("System: PPG Task - SpO2=");
  Serial.print(spO2, 1);
  Serial.println("%");

  Serial.print("System: Temp Task - ");
  Serial.print(temp, 1);
  Serial.println("°C");

  // Update system health status
  uint8_t workingDrivers = 0;
  if (ecgDriverOK)
    workingDrivers++;
  if (ppgDriverOK)
    workingDrivers++;
  if (tempDriverOK)
    workingDrivers++;
  if (bleServiceOK)
    workingDrivers++;

  systemHealthy = (workingDrivers > 0);

  Serial.print("System: Working drivers: ");
  Serial.print(workingDrivers);
  Serial.println("/4");
  Serial.println("========================================");
}

void setup()
{
  // Initialize serial for debugging
  Serial.begin(SERIAL_BAUD_RATE);
  delay(SYSTEM_STARTUP_DELAY);

  systemStartTime = millis();
  Serial.println("========================================");
  Serial.println("    VITALI-T PREGNANCY MONITOR v1.0    ");
  Serial.println("========================================");

  // Initialize Pattern Manager first
  patternManager.begin();

  // Start startup sequence
  patternManager.playStartupSequence();

  // Initialize button with Bounce2
  button.attach(BUTTON_PIN, INPUT_PULLUP);
  button.interval(BUTTON_DEBOUNCE_MS);
  button.setPressedState(LOW);
  Serial.println("System: Button configured with Bounce2");

  // Initialize I2C
  Wire.begin(MAX30100_SDA_PIN, MAX30100_SCL_PIN);
  delay(100);

  // Initialize drivers with error handling
  Serial.println("System: Initializing drivers...");

  // ECG Driver
  Serial.print("System: Initializing ECG Driver... ");
  if (ecgDriver.begin())
  {
    ecgDriverOK = true;
    Serial.println("SUCCESS");
  }
  else
  {
    Serial.println("FAILED");
    indicateError(3);
    ecgDriverOK = false;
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
    Serial.println("FAILED");
    indicateError(4);
    ppgDriverOK = false;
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
    Serial.println("FAILED");
    indicateError(5);
    tempDriverOK = false;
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
    Serial.println("FAILED");
    indicateError(6);
    bleServiceOK = false;
  }

  // Start FreeRTOS tasks
  Serial.println("System: Starting FreeRTOS tasks...");

  if (ecgDriverOK)
  {
    ecgTask.start();
    Serial.println("System: ECG Task started");
  }

  if (ppgDriverOK)
  {
    ppgTask.start();
    Serial.println("System: PPG Task started");
  }

  if (tempDriverOK)
  {
    tempTask.start();
    Serial.println("System: Temperature Task started");
  }

  // Always start compute task
  computeTask.start();
  Serial.println("System: Compute Task started");

  if (bleServiceOK)
  {
    bleService.start();
    Serial.println("System: BLE Service Task started");
  }

  // Determine initial system health
  uint8_t workingDrivers = 0;
  if (ecgDriverOK)
    workingDrivers++;
  if (ppgDriverOK)
    workingDrivers++;
  if (tempDriverOK)
    workingDrivers++;
  if (bleServiceOK)
    workingDrivers++;

  systemHealthy = (workingDrivers > 0);

  if (workingDrivers == 4)
  {
    Serial.println("System: ALL DRIVERS WORKING - Full functionality available");
    patternManager.playSuccessPattern();
  }
  else if (workingDrivers > 0)
  {
    Serial.print("System: PARTIAL FUNCTIONALITY - ");
    Serial.print(workingDrivers);
    Serial.println("/4 drivers working");
  }
  else
  {
    Serial.println("System: CRITICAL - No drivers working");
    currentState = STATE_ERROR;
  }

  Serial.println("========================================");
  Serial.println("System: INITIALIZATION COMPLETE");

  lastHealthCheck = millis();

  // Transition to waiting for BLE state
  if (systemHealthy)
  {
    currentState = STATE_WAITING_BLE;
  }
}

void loop()
{
  uint32_t currentTime = millis();

  // Update Pattern Manager (handles all LED/buzzer patterns)
  patternManager.update();

  // Handle button presses
  handleButtonPress();

  // Update system state and patterns
  updateSystemState();

  // Check for alerts
  checkForAlerts();

  // Perform system health check periodically
  if (currentTime - lastHealthCheck >= HEALTH_CHECK_INTERVAL)
  {
    performSystemHealthCheck();
    lastHealthCheck = currentTime;
  }

  // Small delay to prevent overwhelming the system
  delay(PATTERN_UPDATE_INTERVAL);
}