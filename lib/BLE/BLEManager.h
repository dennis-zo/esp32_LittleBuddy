#pragma once
#include <Arduino.h>

enum BLECommandType : uint8_t {
    BLE_CMD_NONE = 0,
    BLE_CMD_EXPR,
    BLE_CMD_ACTION,
    BLE_CMD_TAB_INDEX,
    BLE_CMD_TAB_NEXT,
    BLE_CMD_TAB_PREV,
    BLE_CMD_BRIGHTNESS,
    BLE_CMD_MESSAGE,
    BLE_CMD_POWER_OFF,
    BLE_CMD_STATUS_REQ,
    BLE_CMD_MUSIC_STATE,
    BLE_CMD_APPLE_NOTIF,
    BLE_CMD_REACTION_CFG,
    BLE_CMD_POMODORO,
    BLE_CMD_DRIVE_MODE
};

struct BLECommand {
    BLECommandType type = BLE_CMD_NONE;
    int intVal = 0;
    int intVal2 = 0;
    int intVal3 = 0;
    int intVal4 = -1;
    char arg1[48] = "";
    char arg2[64] = "";
    char arg3[96] = "";
};

struct PhoneTelemetry {
    bool connected = false;
    bool paired = false;
    bool hasGps = false;
    float lat = 0.0f;
    float lon = 0.0f;
    float alt = 0.0f;
    float speedKmh = 0.0f;
    float heading = 0.0f;
    int battery = -1;
    char lastNotif[64] = "";
    uint32_t lastUpdateMs = 0;
};

class BLEManager {
public:
    static void init();
    static void loop();
    static bool isConnected();
    static bool isPaired();
    static bool hasGps();
    static const PhoneTelemetry& getTelemetry();
    static void sendToPhone(const char* message);
    static void sendEvent(const char* name, int mood, const char* expr, int extra = 0);
    static void sendState(int bat, bool chg, int mood, const char* expr, int tab, uint8_t bright,
                          bool wifi, const char* ssid, bool musicPlaying,
                          bool reactMusic, bool reactNotif, bool reactCall,
                          bool reactHealth, int pomoRemainSec, bool driveActive);
    static void enqueueMessage(const char* title, const char* body);
    static void enqueueMusicState(bool playing, const char* track, const char* artist, const char* rawQuery = nullptr);
    static void enqueueAppleNotif(uint8_t categoryId, const char* appTag, const char* title, const char* body);
    static bool popCommand(BLECommand& outCmd);
    static void parsePayload(const String& payload);
};
