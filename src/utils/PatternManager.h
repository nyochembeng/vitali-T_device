#ifndef PATTERN_MANAGER_H
#define PATTERN_MANAGER_H

#include <Arduino.h>
#include "config/Config.h"
#include "board/PinMap.h"

// Pattern Types
enum PatternType
{
    PATTERN_STARTUP,
    PATTERN_WAITING_BLE,
    PATTERN_BLE_CONNECTED,
    PATTERN_MONITORING_ACTIVE,
    PATTERN_ALERT_ACTIVE,
    PATTERN_ERROR_STATE,
    PATTERN_SUCCESS,
    PATTERN_BUTTON_FEEDBACK,
    PATTERN_IDLE,
    PATTERN_NONE
};

// Alert Types
enum AlertType
{
    ALERT_NONE,
    ALERT_FHR_ABNORMAL,
    ALERT_MHR_ABNORMAL,
    ALERT_SPO2_LOW,
    ALERT_TEMP_ABNORMAL,
    ALERT_BP_ABNORMAL,
    ALERT_SYSTEM_ERROR,
    ALERT_LOW_BATTERY
};

// LED Pattern Structure
struct LEDPattern
{
    uint16_t onTime;        // Time LED is on (ms)
    uint16_t offTime;       // Time LED is off (ms)
    uint8_t repeatCount;    // Number of repeats (0 = infinite)
    uint16_t totalDuration; // Total pattern duration (ms, 0 = infinite)
    bool solidOn;           // True for solid on
};

// Buzzer Pattern Structure
struct BuzzerPattern
{
    uint16_t *beepDurations;  // Array of beep durations (ms)
    uint16_t *pauseDurations; // Array of pause durations (ms)
    uint8_t beepCount;        // Number of beeps in pattern
    uint8_t repeatCount;      // Number of pattern repeats (0 = infinite)
    uint16_t totalDuration;   // Total pattern duration (ms, 0 = infinite)
};

class PatternManager
{
public:
    PatternManager();

    // Initialization
    void begin();

    // Pattern Control
    void setPattern(PatternType pattern, uint8_t priority = PATTERN_PRIORITY_NORMAL);
    void setAlertPattern(AlertType alertType);
    void clearPattern();
    void silenceBuzzer();

    // Update (call in main loop)
    void update();

    // Status
    PatternType getCurrentPattern();
    bool isAlertActive();
    bool isBuzzerActive();
    uint8_t getCurrentPriority();

    // Manual Control
    void playStartupSequence();
    void playSuccessPattern();
    void playButtonFeedback();
    void playErrorPattern();

private:
    // Current state
    PatternType currentPattern;
    AlertType currentAlert;
    uint8_t currentPriority;
    bool alertActive;
    bool buzzerSilenced;

    // Timing
    uint32_t patternStartTime;
    uint32_t ledLastToggle;
    uint32_t buzzerLastToggle;
    uint32_t alertStartTime;

    // LED state
    bool ledState;
    uint8_t ledRepeatCount;
    LEDPattern currentLEDPattern;

    // Buzzer state
    bool buzzerState;
    uint8_t buzzerRepeatCount;
    uint8_t currentBeepIndex;
    BuzzerPattern currentBuzzerPattern;

    // Pattern definitions
    void initializePatterns();
    LEDPattern getLEDPattern(PatternType pattern);
    BuzzerPattern getBuzzerPattern(PatternType pattern);
    BuzzerPattern getAlertBuzzerPattern(AlertType alertType);

    // Pattern execution
    void updateLEDPattern();
    void updateBuzzerPattern();
    void startPattern(PatternType pattern, uint8_t priority);
    void stopCurrentPattern();

    // Alert management
    void checkAlertTimeout();
    bool shouldInterruptPattern(uint8_t newPriority);

    // Hardware control
    void setLED(bool state);
    void setBuzzer(bool state);

    // Pattern data storage
    static const LEDPattern ledPatterns[];
    static const uint16_t startupBeeps[];
    static const uint16_t startupPauses[];
    static const uint16_t successBeeps[];
    static const uint16_t successPauses[];
    static const uint16_t alertBeeps[];
    static const uint16_t alertPauses[];
    static const uint16_t errorBeeps[];
    static const uint16_t errorPauses[];
    static const uint16_t buttonBeeps[];
    static const uint16_t buttonPauses[];
};

#endif // PATTERN_MANAGER_H