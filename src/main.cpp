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

void indicateError(uint8_t blinkCount, uint16_t buzzerDuration)
{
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

void setup()
{
  // Initialize serial for debugging
  Serial.begin(115200);
  delay(1000); // Allow serial to stabilize

  // Initialize GPIO pins
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(BUTTON_PIN, INPUT);

  // Initialize drivers
  if (!ecgDriver.begin())
  {
    Serial.println("ECG Driver initialization failed!");
    indicateError(3, BUZZER_ALERT_DURATION);
    while (1)
      ; // Halt on critical failure
  }

  if (!ppgDriver.begin())
  {
    Serial.println("MAX30100 Driver initialization failed!");
    indicateError(4, BUZZER_ALERT_DURATION);
    while (1)
      ;
  }

  if (!tempDriver.begin())
  {
    Serial.println("LM35 Driver initialization failed!");
    indicateError(5, BUZZER_ALERT_DURATION);
    while (1)
      ;
  }

  // Initialize BLE service
  if (!bleService.begin())
  {
    Serial.println("BLE Service initialization failed!");
    indicateError(6, BUZZER_ALERT_DURATION);
    while (1)
      ;
  }

  // Start FreeRTOS tasks
  ecgTask.start();
  ppgTask.start();
  tempTask.start();
  computeTask.start();
  bleService.start();

  // Indicate successful initialization with slow LED blink
  digitalWrite(LED_PIN, HIGH);
  delay(LED_BLINK_SLOW);
  digitalWrite(LED_PIN, LOW);
}

void loop()
{
  // Main loop is empty as all work is handled by FreeRTOS tasks
  vTaskDelay(portMAX_DELAY); // Suspend loop task
}