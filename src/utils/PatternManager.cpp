#include "PatternManager.h"

// Static pattern data
const uint16_t PatternManager::startupBeeps[] = {BUZZER_STARTUP_BEEP, BUZZER_STARTUP_BEEP, BUZZER_SUCCESS_BEEP};
const uint16_t PatternManager::startupPauses[] = {BUZZER_STARTUP_PAUSE, BUZZER_STARTUP_PAUSE, 0};

const uint16_t PatternManager::successBeeps[] = {BUZZER_SUCCESS_BEEP, BUZZER_SUCCESS_BEEP};
const uint16_t PatternManager::successPauses[] = {BUZZER_STARTUP_PAUSE, 0};

const uint16_t PatternManager::alertBeeps[] = {BUZZER_ALERT_BEEP};
const uint16_t PatternManager::alertPauses[] = {BUZZER_ALERT_PAUSE};

const uint16_t PatternManager::errorBeeps[] = {BUZZER_ERROR_BEEP, BUZZER_ERROR_BEEP, BUZZER_ERROR_BEEP, BUZZER_ERROR_BEEP, BUZZER_ERROR_BEEP};
const uint16_t PatternManager::errorPauses[] = {BUZZER_ERROR_PAUSE, BUZZER_ERROR_PAUSE, BUZZER_ERROR_PAUSE, BUZZER_ERROR_PAUSE, 0};

const uint16_t PatternManager::buttonBeeps[] = {BUZZER_BUTTON_FEEDBACK};
const uint16_t PatternManager::buttonPauses[] = {0};

PatternManager::PatternManager()
    : currentPattern(PATTERN_NONE), currentAlert(ALERT_NONE), currentPriority(PATTERN_PRIORITY_IDLE),
      alertActive(false), buzzerSilenced(false), patternStartTime(0), ledLastToggle(0),
      buzzerLastToggle(0), alertStartTime(0), ledState(false), ledRepeatCount(0),
      buzzerState(false), buzzerRepeatCount(0), currentBeepIndex(0)
{
}

void PatternManager::begin()
{
    // Initialize GPIO pins
    pinMode(LED_PIN, OUTPUT);
    pinMode(BUZZER_PIN, OUTPUT);

    // Ensure both are off initially
    setLED(false);
    setBuzzer(false);

    // Initialize patterns
    initializePatterns();

    Serial.println("PatternManager: Initialized");
}

void PatternManager::setPattern(PatternType pattern, uint8_t priority)
{
    if (shouldInterruptPattern(priority))
    {
        startPattern(pattern, priority);
    }
}

void PatternManager::setAlertPattern(AlertType alertType)
{
    currentAlert = alertType;
    alertActive = true;
    alertStartTime = millis();
    buzzerSilenced = false;

    // Alert patterns have highest priority
    startPattern(PATTERN_ALERT_ACTIVE, PATTERN_PRIORITY_ALERT);

    Serial.print("PatternManager: Alert pattern started - Type: ");
    Serial.println(alertType);
}

void PatternManager::clearPattern()
{
    stopCurrentPattern();
    currentPattern = PATTERN_IDLE;
    currentPriority = PATTERN_PRIORITY_IDLE;
}

void PatternManager::silenceBuzzer()
{
    buzzerSilenced = true;
    setBuzzer(false);
    Serial.println("PatternManager: Buzzer silenced by user");
}

void PatternManager::update()
{
    uint32_t currentTime = millis();

    // Check alert timeout
    if (alertActive)
    {
        checkAlertTimeout();
    }

    // Update LED pattern
    updateLEDPattern();

    // Update buzzer pattern (if not silenced)
    if (!buzzerSilenced)
    {
        updateBuzzerPattern();
    }

    // Check if current pattern has completed
    if (currentLEDPattern.totalDuration > 0 &&
        currentTime - patternStartTime >= currentLEDPattern.totalDuration)
    {
        if (currentPattern == PATTERN_STARTUP || currentPattern == PATTERN_SUCCESS ||
            currentPattern == PATTERN_BUTTON_FEEDBACK)
        {
            // These patterns auto-complete
            clearPattern();
        }
    }
}

void PatternManager::updateLEDPattern()
{
    uint32_t currentTime = millis();

    if (currentLEDPattern.solidOn)
    {
        setLED(true);
        return;
    }

    uint32_t elapsed = currentTime - ledLastToggle;
    uint32_t targetTime = ledState ? currentLEDPattern.onTime : currentLEDPattern.offTime;

    if (elapsed >= targetTime)
    {
        ledState = !ledState;
        setLED(ledState);
        ledLastToggle = currentTime;

        // Count repeats (one cycle = on + off)
        if (!ledState && currentLEDPattern.repeatCount > 0)
        {
            ledRepeatCount++;
            if (ledRepeatCount >= currentLEDPattern.repeatCount)
            {
                // Pattern completed
                setLED(false);
                if (currentPattern == PATTERN_SUCCESS || currentPattern == PATTERN_BUTTON_FEEDBACK)
                {
                    clearPattern();
                }
            }
        }
    }
}

void PatternManager::updateBuzzerPattern()
{
    uint32_t currentTime = millis();
    uint32_t elapsed = currentTime - buzzerLastToggle;

    if (currentBuzzerPattern.beepCount == 0)
        return;

    if (buzzerState)
    {
        // Currently beeping
        if (elapsed >= currentBuzzerPattern.beepDurations[currentBeepIndex])
        {
            setBuzzer(false);
            buzzerState = false;
            buzzerLastToggle = currentTime;
        }
    }
    else
    {
        // Currently in pause
        uint32_t pauseTime = (currentBeepIndex < currentBuzzerPattern.beepCount - 1)
                                 ? currentBuzzerPattern.pauseDurations[currentBeepIndex]
                                 : 1000; // Pause between pattern repeats

        if (elapsed >= pauseTime)
        {
            currentBeepIndex++;

            // Check if pattern sequence is complete
            if (currentBeepIndex >= currentBuzzerPattern.beepCount)
            {
                buzzerRepeatCount++;
                currentBeepIndex = 0;

                // Check if all repeats are done
                if (currentBuzzerPattern.repeatCount > 0 &&
                    buzzerRepeatCount >= currentBuzzerPattern.repeatCount)
                {
                    // Pattern completed
                    if (currentPattern == PATTERN_SUCCESS || currentPattern == PATTERN_BUTTON_FEEDBACK)
                    {
                        clearPattern();
                    }
                    return;
                }
            }

            // Start next beep
            setBuzzer(true);
            buzzerState = true;
            buzzerLastToggle = currentTime;
        }
    }
}

void PatternManager::startPattern(PatternType pattern, uint8_t priority)
{
    stopCurrentPattern();

    currentPattern = pattern;
    currentPriority = priority;
    patternStartTime = millis();
    ledLastToggle = millis();
    buzzerLastToggle = millis();
    ledRepeatCount = 0;
    buzzerRepeatCount = 0;
    currentBeepIndex = 0;
    ledState = false;
    buzzerState = false;

    // Load pattern data
    currentLEDPattern = getLEDPattern(pattern);
    currentBuzzerPattern = getBuzzerPattern(pattern);

    Serial.print("PatternManager: Started pattern ");
    Serial.print(pattern);
    Serial.print(" with priority ");
    Serial.println(priority);
}

void PatternManager::stopCurrentPattern()
{
    setLED(false);
    setBuzzer(false);
    ledState = false;
    buzzerState = false;
}

void PatternManager::checkAlertTimeout()
{
    uint32_t currentTime = millis();

    if (currentTime - alertStartTime >= ALERT_AUTO_SILENCE_TIMEOUT)
    {
        alertActive = false;
        buzzerSilenced = true;
        currentAlert = ALERT_NONE;

        Serial.println("PatternManager: Alert auto-silenced due to timeout");

        // Return to previous pattern or idle
        clearPattern();
    }
}

bool PatternManager::shouldInterruptPattern(uint8_t newPriority)
{
    return newPriority >= currentPriority;
}

LEDPattern PatternManager::getLEDPattern(PatternType pattern)
{
    LEDPattern ledPattern;

    switch (pattern)
    {
    case PATTERN_STARTUP:
        ledPattern = {LED_BLINK_STARTUP, LED_BLINK_STARTUP, 6, STARTUP_SEQUENCE_DURATION, false};
        break;

    case PATTERN_WAITING_BLE:
        ledPattern = {LED_BLINK_WAITING_BLE, LED_BLINK_WAITING_BLE, 0, 0, false};
        break;

    case PATTERN_BLE_CONNECTED:
    case PATTERN_MONITORING_ACTIVE:
        ledPattern = {0, 0, 0, 0, true}; // Solid on
        break;

    case PATTERN_ALERT_ACTIVE:
        ledPattern = {LED_BLINK_ALERT, LED_BLINK_ALERT, 0, 0, false};
        break;

    case PATTERN_ERROR_STATE:
        ledPattern = {LED_BLINK_ERROR, LED_BLINK_ERROR, 0, 0, false};
        break;

    case PATTERN_SUCCESS:
        ledPattern = {LED_BLINK_SUCCESS, LED_BLINK_SUCCESS, 3, SUCCESS_PATTERN_DURATION, false};
        break;

    case PATTERN_BUTTON_FEEDBACK:
        ledPattern = {LED_BLINK_SUCCESS, LED_BLINK_SUCCESS, 1, BUTTON_FEEDBACK_DURATION, false};
        break;

    case PATTERN_IDLE:
    default:
        ledPattern = {0, 1000, 0, 0, false}; // Off
        break;
    }

    return ledPattern;
}

BuzzerPattern PatternManager::getBuzzerPattern(PatternType pattern)
{
    BuzzerPattern buzzerPattern;

    switch (pattern)
    {
    case PATTERN_STARTUP:
        buzzerPattern = {(uint16_t *)startupBeeps, (uint16_t *)startupPauses, 3, 1, STARTUP_SEQUENCE_DURATION};
        break;

    case PATTERN_SUCCESS:
        buzzerPattern = {(uint16_t *)successBeeps, (uint16_t *)successPauses, 2, 1, SUCCESS_PATTERN_DURATION};
        break;

    case PATTERN_ALERT_ACTIVE:
        buzzerPattern = {(uint16_t *)alertBeeps, (uint16_t *)alertPauses, 1, 0, 0}; // Infinite repeats
        break;

    case PATTERN_ERROR_STATE:
        buzzerPattern = {(uint16_t *)errorBeeps, (uint16_t *)errorPauses, 5, 1, ERROR_PATTERN_DURATION};
        break;

    case PATTERN_BUTTON_FEEDBACK:
        buzzerPattern = {(uint16_t *)buttonBeeps, (uint16_t *)buttonPauses, 1, 1, BUTTON_FEEDBACK_DURATION};
        break;

    case PATTERN_WAITING_BLE:
    case PATTERN_BLE_CONNECTED:
    case PATTERN_MONITORING_ACTIVE:
    case PATTERN_IDLE:
    default:
        buzzerPattern = {nullptr, nullptr, 0, 0, 0}; // No sound
        break;
    }

    return buzzerPattern;
}

BuzzerPattern PatternManager::getAlertBuzzerPattern(AlertType alertType)
{
    // Different alert types can have different patterns
    BuzzerPattern buzzerPattern;

    switch (alertType)
    {
    case ALERT_FHR_ABNORMAL:
    case ALERT_MHR_ABNORMAL:
        // Heart rate alerts - urgent
        buzzerPattern = {(uint16_t *)alertBeeps, (uint16_t *)alertPauses, 1, 0, 0};
        break;

    case ALERT_SPO2_LOW:
        // SpO2 alert - critical
        buzzerPattern = {(uint16_t *)errorBeeps, (uint16_t *)errorPauses, 5, 0, 0};
        break;

    case ALERT_TEMP_ABNORMAL:
    case ALERT_BP_ABNORMAL:
        // Other vital signs - moderate
        buzzerPattern = {(uint16_t *)alertBeeps, (uint16_t *)alertPauses, 1, 0, 0};
        break;

    case ALERT_SYSTEM_ERROR:
    case ALERT_LOW_BATTERY:
        // System alerts - attention needed
        buzzerPattern = {(uint16_t *)errorBeeps, (uint16_t *)errorPauses, 5, 3, 0};
        break;

    default:
        buzzerPattern = {(uint16_t *)alertBeeps, (uint16_t *)alertPauses, 1, 0, 0};
        break;
    }

    return buzzerPattern;
}

void PatternManager::initializePatterns()
{
    // Initialize with idle pattern
    currentPattern = PATTERN_IDLE;
    currentPriority = PATTERN_PRIORITY_IDLE;
    currentLEDPattern = getLEDPattern(PATTERN_IDLE);
    currentBuzzerPattern = getBuzzerPattern(PATTERN_IDLE);
}

void PatternManager::setLED(bool state)
{
    digitalWrite(LED_PIN, state);
}

void PatternManager::setBuzzer(bool state)
{
    digitalWrite(BUZZER_PIN, state);
}

// Public convenience methods
void PatternManager::playStartupSequence()
{
    setPattern(PATTERN_STARTUP, PATTERN_PRIORITY_SUCCESS);
}

void PatternManager::playSuccessPattern()
{
    setPattern(PATTERN_SUCCESS, PATTERN_PRIORITY_SUCCESS);
}

void PatternManager::playButtonFeedback()
{
    setPattern(PATTERN_BUTTON_FEEDBACK, PATTERN_PRIORITY_SUCCESS);
}

void PatternManager::playErrorPattern()
{
    setPattern(PATTERN_ERROR_STATE, PATTERN_PRIORITY_ERROR);
}

// Getters
PatternType PatternManager::getCurrentPattern()
{
    return currentPattern;
}

bool PatternManager::isAlertActive()
{
    return alertActive;
}

bool PatternManager::isBuzzerActive()
{
    return buzzerState && !buzzerSilenced;
}

uint8_t PatternManager::getCurrentPriority()
{
    return currentPriority;
}