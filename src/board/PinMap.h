#ifndef PIN_MAP_H
#define PIN_MAP_H

// Pin definitions for ESP32DOIT-DEVKIT-V1
// Based on hardware setup for pregnancy monitoring system

// ECG Sensor (AD8232 module)
#define ECG_SIG_PIN 34 // Analog input for ECG signal

// MAX30100 (PPG and SpO2 sensor)
#define MAX30100_SDA_PIN 21 // I2C SDA
#define MAX30100_SCL_PIN 22 // I2C SCL
#define MAX30100_INT_PIN 19 // Interrupt pin for data-ready signals

// LM35 (Temperature sensor)
#define LM35_VOUT_PIN 35 // Analog input for temperature

// Buzzer
#define BUZZER_PIN 23 // Digital output for buzzer (active high)

// Push Button
#define BUTTON_PIN 13 // Digital input with external pull-up resistor

// Built-in LED
#define LED_PIN 2 // Built-in LED on ESP32DOIT-DEVKIT-V1 (active high)

// Battery Monitoring
#define BATTERY_VOLTAGE_PIN 36 // Analog input for battery voltage (via voltage divider)

#endif // PIN_MAP_H