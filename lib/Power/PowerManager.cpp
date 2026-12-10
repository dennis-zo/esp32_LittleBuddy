#include "PowerManager.h"
#include <esp_sleep.h>
#include <soc/usb_serial_jtag_struct.h>

float PowerManager::filteredVoltage = -1.0f;
uint8_t PowerManager::currentBrightness = 100;

struct LiPoPoint {
    float voltage;
    float percentage;
};

// Standard 1S 3.7V LiPo discharge curve under typical MCU load (~120mA)
static const LiPoPoint LIPO_CURVE[] = {
    { 4.18f, 100.0f },
    { 4.08f,  90.0f },
    { 3.98f,  80.0f },
    { 3.90f,  70.0f },
    { 3.84f,  60.0f },
    { 3.79f,  50.0f },
    { 3.74f,  40.0f },
    { 3.69f,  30.0f },
    { 3.63f,  20.0f },
    { 3.55f,  10.0f },
    { 3.45f,   5.0f },
    { 3.30f,   0.0f }
};
static const int LIPO_POINTS_COUNT = sizeof(LIPO_CURVE) / sizeof(LIPO_CURVE[0]);

int PowerManager::calculatePercentageFromVoltage(float v) {
    if (v >= LIPO_CURVE[0].voltage) return 100;
    if (v <= LIPO_CURVE[LIPO_POINTS_COUNT - 1].voltage) return 0;

    for (int i = 0; i < LIPO_POINTS_COUNT - 1; i++) {
        if (v <= LIPO_CURVE[i].voltage && v >= LIPO_CURVE[i + 1].voltage) {
            float vHigh = LIPO_CURVE[i].voltage;
            float vLow = LIPO_CURVE[i + 1].voltage;
            float pHigh = LIPO_CURVE[i].percentage;
            float pLow = LIPO_CURVE[i + 1].percentage;

            float ratio = (v - vLow) / (vHigh - vLow);
            int pct = (int)(pLow + ratio * (pHigh - pLow) + 0.5f);
            return constrain(pct, 0, 100);
        }
    }
    return 0;
}

void PowerManager::init() {
    // 1. Latch hardware power switch HIGH immediately so board stays ON on battery!
    pinMode(PIN_SYS_EN, OUTPUT);
    digitalWrite(PIN_SYS_EN, HIGH);

#ifndef BOARD_HAS_PSRAM
    // Older PCB revision pin (GPIO 35 is used by OPI PSRAM on ESP32-S3R8 — NEVER touch when PSRAM is enabled!)
    pinMode(PIN_SYS_EN_ALT, OUTPUT);
    digitalWrite(PIN_SYS_EN_ALT, HIGH);
#endif

    // Physical PWR and BOOT buttons input
    pinMode(PIN_PWR_KEY, INPUT_PULLUP);
#ifndef BOARD_HAS_PSRAM
    // GPIO 36 is used by OPI PSRAM on ESP32-S3R8 — NEVER touch when PSRAM is enabled!
    pinMode(PIN_PWR_KEY_ALT, INPUT_PULLUP);
#endif
    pinMode(PIN_BOOT_BTN, INPUT_PULLUP);

    // Turn Backlight ON immediately
    pinMode(PIN_LCD_BL, OUTPUT);
    digitalWrite(PIN_LCD_BL, HIGH);

    // Configure Battery ADC pin
    pinMode(PIN_BAT_ADC, INPUT);
    analogReadResolution(12); // 12-bit ADC (0..4095)
    analogSetAttenuation(ADC_11db); // Full range up to ~3.1V on pin

    // Configure LCD Backlight via LEDC PWM
    ledcSetup(PWM_CHANNEL, PWM_FREQ, PWM_RESOLUTION);
    ledcAttachPin(PIN_LCD_BL, PWM_CHANNEL);
    setBrightness(100); // 100% full brightness

    // Seed the initial filtered voltage
    filteredVoltage = -1.0f;
    float initialV = getBatteryVoltage();
    filteredVoltage = initialV;

    Serial.printf("[POWER] Power-Hold active (GPIO %d & %d = HIGH). Battery: %.2fV (%d%%)\n",
                  PIN_SYS_EN, PIN_SYS_EN_ALT, initialV, getBatteryPercentage());
}

float PowerManager::getBatteryVoltage() {
    // Read calibrated millivolts using ESP32-S3 eFuse factory calibration
    uint32_t mvSum = 0;
    const int SAMPLES = 32;
    for (int i = 0; i < SAMPLES; i++) {
        mvSum += analogReadMilliVolts(PIN_BAT_ADC);
        delayMicroseconds(100);
    }
    float pinMilliVolts = (float)mvSum / SAMPLES;

    // Convert to actual battery voltage using 200k/100k voltage divider (ratio 3.0)
    float currentV = (pinMilliVolts * BAT_VOLTAGE_DIVIDER_RATIO) / 1000.0f;

    // Apply Exponential Moving Average (EMA) filter for stable readings
    if (filteredVoltage < 0.0f) {
        filteredVoltage = currentV;
    } else {
        // Alpha = 0.25 (75% history, 25% new sample) - smooths out noise and spikes
        filteredVoltage = (filteredVoltage * 0.75f) + (currentV * 0.25f);
    }

    return filteredVoltage;
}

int PowerManager::getBatteryPercentage() {
    float v = getBatteryVoltage();
    return calculatePercentageFromVoltage(v);
}

bool PowerManager::isCharging() {
    // 1. Hardware USB-Serial/JTAG SOF frame counter: increments every 1ms when connected to any USB host (Mac/PC)
    static uint32_t lastSof = 0;
    static bool usbHostActive = false;
    static uint32_t lastSofChangeMs = 0;

    uint32_t curSof = USB_SERIAL_JTAG.fram_num.sof_frame_index;
    uint32_t now = millis();
    if (curSof != lastSof) {
        lastSof = curSof;
        lastSofChangeMs = now;
        usbHostActive = true;
    } else if (now - lastSofChangeMs > 250) {
        usbHostActive = false;
    }

    if (usbHostActive || bool(Serial)) {
        return true;
    }

    // 2. Wall-charger fallback: fast step detection + 1S LiPo >= 4.18V or steady rise
    static float fastBaseV = -1.0f;
    static uint32_t lastFastMs = 0;
    static float baselineV = -1.0f;
    static uint32_t lastBaselineMs = 0;
    static bool wallCharging = false;

    float v = filteredVoltage;
    if (v >= 4.18f) {
        wallCharging = true;
    } else {
        // Fast plug/unplug voltage step check (~1.5s window)
        if (fastBaseV < 0.0f) {
            fastBaseV = v;
            lastFastMs = now;
        } else if (now - lastFastMs >= 1500) {
            float fastDv = v - fastBaseV;
            if (fastDv >= 0.025f) wallCharging = true;
            else if (fastDv <= -0.025f) wallCharging = false;
            fastBaseV = v;
            lastFastMs = now;
        }

        // Slow 15s trend confirmation
        if (baselineV < 0.0f) {
            baselineV = v;
            lastBaselineMs = now;
        } else if (now - lastBaselineMs >= 15000) {
            float dv = v - baselineV;
            if (dv >= 0.018f) wallCharging = true;
            else if (dv <= -0.010f) wallCharging = false;
            baselineV = v;
            lastBaselineMs = now;
        }
    }

    return wallCharging;
}

void PowerManager::setBrightness(uint8_t percentage) {
    if (percentage > 100) percentage = 100;
    currentBrightness = percentage;
    uint32_t duty = (uint32_t)((percentage / 100.0f) * 255.0f);
    ledcWrite(PWM_CHANNEL, duty);
}

uint8_t PowerManager::getBrightness() {
    return currentBrightness;
}

void PowerManager::shutdown() {
    Serial.println("\n[POWER] >>> SHUTTING DOWN SYSTEM <<<");

    // 1. Immediately turn off backlight
    setBrightness(0);
    delay(50);

    // 2. Wait until PWR button is released so it doesn't immediately re-power on
    uint32_t waitStart = millis();
#ifndef BOARD_HAS_PSRAM
    while ((digitalRead(PIN_PWR_KEY) == LOW || digitalRead(PIN_PWR_KEY_ALT) == LOW) && (millis() - waitStart < 3000)) {
#else
    while ((digitalRead(PIN_PWR_KEY) == LOW) && (millis() - waitStart < 3000)) {
#endif
        delay(50);
    }
    delay(100);

    // 3. Drop SYS_EN LOW to physically cut battery power (AO3401 MOSFET turns OFF)
    digitalWrite(PIN_SYS_EN, LOW);
    pinMode(PIN_SYS_EN, INPUT);
#ifndef BOARD_HAS_PSRAM
    digitalWrite(PIN_SYS_EN_ALT, LOW);
    pinMode(PIN_SYS_EN_ALT, INPUT);
#endif

    // 4. In case USB is still connected to PC, enter Deep Sleep to halt completely
    esp_deep_sleep_start();
}

int PowerManager::checkPowerButton() {
    static uint32_t btnPressStartTime = 0;
    static bool btnWasPressed = false;
    static bool longFired = false;
    static bool startupGuard = true;

    // Check ONLY physical PWR button (Active LOW)
#ifndef BOARD_HAS_PSRAM
    bool isPressed = (digitalRead(PIN_PWR_KEY) == LOW) ||
                     (digitalRead(PIN_PWR_KEY_ALT) == LOW);
#else
    bool isPressed = (digitalRead(PIN_PWR_KEY) == LOW);
#endif

    // Ignore initial PWR press that powered on the device until released
    if (startupGuard) {
        if (!isPressed) startupGuard = false;
        return 0;
    }

    uint32_t now = millis();
    if (isPressed) {
        if (!btnWasPressed) {
            btnWasPressed = true;
            longFired = false;
            btnPressStartTime = now;
        } else if (!longFired && (now - btnPressStartTime >= 1500)) {
            longFired = true;
            return 2; // Long press (1.5s) -> show shutdown popup & power off
        }
    } else if (btnWasPressed) {
        btnWasPressed = false;
        uint32_t heldMs = now - btnPressStartTime;
        if (!longFired && heldMs >= 40 && heldMs < 1000) {
            return 1; // Short PWR click -> previous screen (left)
        }
    }
    return 0;
}

bool PowerManager::checkBootButton() {
    static uint32_t pressStartMs = 0;
    static bool wasPressed = false;
    static bool fired = false;

    bool isPressed = (digitalRead(PIN_BOOT_BTN) == LOW);
    uint32_t now = millis();

    if (isPressed) {
        if (!wasPressed) {
            wasPressed = true;
            fired = false;
            pressStartMs = now;
        } else if (!fired && (now - pressStartMs >= 40)) {
            fired = true;
            return true; // Debounced press on Middle (BOOT) button
        }
    } else {
        wasPressed = false;
        fired = false;
    }
    return false;
}
