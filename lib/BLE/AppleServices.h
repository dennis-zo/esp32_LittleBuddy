#pragma once
#include <Arduino.h>
#include <NimBLEDevice.h>

struct AppleNotifData {
    uint8_t categoryId = 0; // 1 = Incoming Call, 4 = Social (WhatsApp/SMS), etc.
    char appTag[20] = "";   // "WHATSAPP", "CALL", "SMS", "TELEGRAM", "INSTAGRAM", "NOTIF"
    char title[40] = "";
    char body[72] = "";
};

struct AppleMusicData {
    bool playing = false;
    char player[24] = "";
    char artist[36] = "";
    char track[48] = "";
    char rawArtist[48] = "";
    char rawTrack[64] = "";
};

class AppleServices {
public:
    static void init();
    static void onEncrypted(uint16_t connHandle);
    static void onDisconnected();
    static int handleGapEvent(struct ble_gap_event *event, void *arg);
    static bool isReady();
    static bool isAncsReady();
    static bool isAmsReady();
    static const AppleMusicData& getMusic();
    static void sendMediaCommand(uint8_t cmdId); // 0=Play, 1=Pause, 2=Toggle, 3=Next, 4=Prev
};
