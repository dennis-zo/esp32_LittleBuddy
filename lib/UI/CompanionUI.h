#pragma once
#include <Arduino.h>
#include <lvgl.h>
#include "NetworkManager.h"

enum PetExpression {
    PET_NORMAL = 0,
    PET_HAPPY,
    PET_TICKLED,
    PET_LOVE,
    PET_CURIOUS,
    PET_SURPRISED,
    PET_GRUMPY,
    PET_SAD,
    PET_BORED,
    PET_SLEEPY,
    PET_SLEEPING,
    PET_DIZZY,
    PET_WAKING_GENTLE,
    PET_DANCING,
    PET_MAIL_ALERT,
    PET_CALL_RINGING,
    PET_CALENDAR_ALERT,
    PET_FOCUSED,
    PET_DRIVING,
    PET_WATER_REMINDER
};

class CompanionUI {
public:
    static void init();
    static void updateClock(const char* timeStr, const char* dateStr = nullptr);
    static void updateEnvironment(const EnvironmentalData& env);
    static void updateNetwork(bool connected, const char* ssid, int rssi);
    static void updatePhoneTelemetry(bool bleConnected, bool hasGps, float speedKmh, int phoneBat);
    static void updateBattery(int percentage, bool isCharging = false);
    static void updateRadar(const RadarFlight* flights, int count);
    static void updateRadarDisplay();
    static void updateSensors(float ax, float ay, float az);
    static void tick();
    static void setPetExpression(PetExpression expr);
    static PetExpression getPetExpression();
    static const char* getExpressionName(PetExpression expr);
    static PetExpression parseExpressionName(const char* name);
    static int getPetMood();
    static void triggerRemoteAction(const char* action);
    static void setTab(uint16_t idx);
    static uint16_t getCurrentTab();
    static void nextTab();
    static void prevTab();
    static void showChargingPopup(int percentage);
    static void showMessagePopup(const char* title, const char* body);
    static void showAppleNotification(const char* appTag, const char* title, const char* body);
    static void showPhoneLowBattery(int phoneBatPct);
    static void triggerWaterReminder();
    static void startPomodoro(int minutes);
    static int getPomodoroRemainingSec();
    static void setDrivingMode(bool manualOverride, float speedKmh);
    static bool isDrivingMode();
    static void onPhoneDisconnected();
    static void setMusicState(bool playing, const char* track, const char* artist);
    static void setMusicGenre(MusicGenre genre, const char* genreLabel);
    static bool isMusicPlaying();
    static void showShutdownPopup();

private:
    static void buildRadarTab(lv_obj_t *parent);
    static void buildWatchTab(lv_obj_t *parent);
    static void buildDeskPetTab(lv_obj_t *parent);
    static void updateCelestialOrb();
};
