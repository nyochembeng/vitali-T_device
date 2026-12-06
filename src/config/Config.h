#ifndef CONFIG_H
#define CONFIG_H

// Configuration constants for pregnancy monitoring system
// All values are in SI units or clearly specified units where applicable

// Device Identification
#define DEVICE_ID "VT-001"          // Device ID (format: VT- followed by numbers)
#define DEVICE_MODEL "Vitali-T_Pro" // Device model name
#define FIRMWARE_VERSION "1.0.0"    // Firmware version (format: X.Y.Z)

// Sampling Rates (Hz)
#define ECG_SAMPLING_RATE 250 // ECG sampling rate for AD8232 (Hz)
#define PPG_SAMPLING_RATE 100 // PPG sampling rate for MAX30100 (Hz)
#define TEMP_SAMPLING_RATE 1  // Temperature sampling rate for LM35 (Hz)

// Signal Processing
#define ECG_BANDPASS_LOW 0.5    // ECG band-pass filter low cutoff (Hz)
#define ECG_BANDPASS_HIGH 40.0  // ECG band-pass filter high cutoff (Hz)
#define ECG_NOTCH_FREQ 50.0     // Notch filter frequency for powerline Nigeria (50 Hz)
#define PPG_MOVING_AVG_WINDOW 5 // Moving average window size for PPG smoothing (samples)

// Calibration Constants
#define LM35_MV_PER_C 10.0  // LM35 sensitivity (mV/°C)
#define LM35_OFFSET 0.0     // LM35 calibration offset (°C, adjust based on testing)
#define ADC_VREF 3300       // ADC reference voltage (mV, ESP32 default at 3.3V)
#define ADC_RESOLUTION 4096 // ADC resolution (12-bit)

// Alert Thresholds
#define FHR_MIN 110         // Minimum fetal heart rate (bpm)
#define FHR_MAX 160         // Maximum fetal heart rate (bpm)
#define MHR_MIN 60          // Minimum maternal heart rate (bpm)
#define MHR_MAX 100         // Maximum maternal heart rate (bpm)
#define SPO2_MIN 95         // Minimum SpO2 (%)
#define TEMP_MIN 36.0       // Minimum body temperature (°C)
#define TEMP_MAX 38.0       // Maximum body temperature (°C)
#define SHOCK_INDEX_MAX 0.7 // Maximum shock index (HR/SBP)

// BLE Settings
#define BLE_DEVICE_NAME "Vitali-T"                                       // BLE advertising name
#define BLE_SERVICE_UUID "4fafc201-1fb5-459e-8fcc-c5c9c331914b"          // Custom service UUID
#define BLE_VITALS_CHAR_UUID "beb5483e-36e1-4688-b7f5-ea07361b26a8"      // Vitals characteristic UUID
#define BLE_DEVICE_INFO_CHAR_UUID "d771e6a2-3e7b-4a1c-8b9b-4c4f1e1d3a8c" // Device info characteristic UUID
#define BLE_STATUS_CHAR_UUID "e8c7d4f3-2a9c-4b3d-9e6a-5b5e2f2c4b9d"      // Status characteristic UUID
#define BLE_UPDATE_INTERVAL 1000                                         // BLE notification interval for vitals (ms)
#define BLE_STATUS_UPDATE_INTERVAL 5000                                  // BLE status update interval (ms)

// Battery Monitoring
#define BATTERY_VOLTAGE_MIN 3000    // Minimum battery voltage for low battery alert (mV)
#define BATTERY_VOLTAGE_MAX 4200    // Maximum battery voltage (mV, fully charged 18650)
#define BATTERY_READ_INTERVAL 60000 // Battery level check interval (ms)

// Button Configuration
#define BUTTON_DEBOUNCE_MS 50     // Button debounce time (ms)
#define BUTTON_LONG_PRESS_MS 2000 // Long press duration for BLE restart (ms)

// LED Pattern Timing (ms)
#define LED_BLINK_STARTUP 300      // LED blink rate during startup sequence
#define LED_BLINK_WAITING_BLE 1000 // LED blink rate while waiting for BLE connection
#define LED_BLINK_MONITORING 500   // LED blink rate during active monitoring
#define LED_BLINK_ALERT 200        // LED blink rate during alerts (fast)
#define LED_BLINK_ERROR 100        // LED blink rate for system errors (very fast)
#define LED_BLINK_SUCCESS 150      // LED blink rate for success patterns
#define LED_BLINK_FAST 100         // Fast LED blink interval (ms) - legacy
#define LED_BLINK_SLOW 1000        // Slow LED blink interval (ms) - legacy
#define LED_SOLID_ON 0             // Special value for solid on LED

// Buzzer Pattern Timing (ms)
#define BUZZER_STARTUP_BEEP 200   // Duration of startup beeps
#define BUZZER_STARTUP_PAUSE 100  // Pause between startup beeps
#define BUZZER_SUCCESS_BEEP 300   // Duration of success beeps
#define BUZZER_ALERT_BEEP 500     // Duration of alert beeps
#define BUZZER_ALERT_PAUSE 200    // Pause between alert beeps
#define BUZZER_ERROR_BEEP 100     // Duration of error beeps
#define BUZZER_ERROR_PAUSE 50     // Pause between error beeps
#define BUZZER_BUTTON_FEEDBACK 80 // Duration of button press feedback beep
#define BUZZER_ALERT_DURATION 150 // Legacy alert duration (ms)

// Pattern Durations (ms)
#define STARTUP_SEQUENCE_DURATION 3000 // Total startup sequence duration
#define SUCCESS_PATTERN_DURATION 1500  // Success pattern total duration
#define ALERT_PATTERN_DURATION 5000    // Alert pattern duration before repeat
#define ERROR_PATTERN_DURATION 2000    // Error pattern total duration
#define BUTTON_FEEDBACK_DURATION 200   // Button feedback pattern duration

// Alert System Configuration
#define ALERT_AUTO_SILENCE_TIMEOUT 30000 // Auto-silence alerts after 30 seconds
#define ALERT_ESCALATION_TIME 10000      // Time before alert escalation (ms)
#define ALERT_MAX_REPEATS 5              // Maximum alert pattern repetitions
#define ALERT_SNOOZE_DURATION 300000     // Alert snooze duration (5 minutes)

// System Health Monitoring
#define HEALTH_CHECK_INTERVAL 30000      // System health check interval (ms)
#define MEMORY_WARNING_THRESHOLD 10000   // Free heap warning threshold (bytes)
#define MEMORY_CRITICAL_THRESHOLD 5000   // Free heap critical threshold (bytes)
#define TASK_STACK_WARNING_THRESHOLD 100 // Task stack warning threshold (bytes)

// Pattern Priority Levels (higher number = higher priority)
#define PATTERN_PRIORITY_IDLE 0       // Idle state (LED off, no sound)
#define PATTERN_PRIORITY_NORMAL 1     // Normal operation patterns
#define PATTERN_PRIORITY_MONITORING 2 // Active monitoring patterns
#define PATTERN_PRIORITY_SUCCESS 3    // Success/feedback patterns
#define PATTERN_PRIORITY_ERROR 4      // Error state patterns
#define PATTERN_PRIORITY_ALERT 5      // Alert patterns
#define PATTERN_PRIORITY_CRITICAL 6   // Critical system alerts

// Timing Constants
#define SYSTEM_STARTUP_DELAY 2000  // Initial system startup delay (ms)
#define BLE_RESTART_DELAY 1000     // Delay before BLE restart (ms)
#define SENSOR_INIT_DELAY 500      // Delay between sensor initializations (ms)
#define PATTERN_UPDATE_INTERVAL 50 // Pattern manager update interval (ms)

// Debug and Logging
#define SERIAL_BAUD_RATE 115200   // Serial communication baud rate
#define DEBUG_PRINT_INTERVAL 5000 // Debug information print interval (ms)
#define VERBOSE_LOGGING false     // Enable/disable verbose logging

#endif // CONFIG_H