#pragma once
#include <Arduino.h>
#include "config.h"

class PowerManager {
public:
    static void init();
    static float getBatteryVoltage();
    static int getBatteryPercentage();
    static bool isCharging();
    static void setBrightness(uint8_t percentage); // 0 - 100%
    static uint8_t getBrightness();
    static void enterSleep(bool deepSleep = false);
    static void shutdown();
    static int checkPowerButton(); // Returns 1 on short PWR click, 2 on 1.5s long-press shutdown trigger, 0 otherwise
    static bool checkBootButton(); // Returns true on single click of Middle (BOOT / GPIO0) button

private:
    static const uint8_t PWM_CHANNEL = 0;
    static const uint32_t PWM_FREQ = 5000;
    static const uint8_t PWM_RESOLUTION = 8;

    static float filteredVoltage;
    static uint8_t currentBrightness;
    static int calculatePercentageFromVoltage(float v);
};
