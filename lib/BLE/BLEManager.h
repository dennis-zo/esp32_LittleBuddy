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
    BLE_CMD_STATUS_REQ
};

struct BLECommand {
    BLECommandType type = BLE_CMD_NONE;
    int intVal = 0;
    char arg1[32] = "";
    char arg2[96] = "";
};

struct PhoneTelemetry {
    bool connected = false;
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
    static bool hasGps();
    static const PhoneTelemetry& getTelemetry();
    static void sendToPhone(const char* message);
    static void sendEvent(const char* name, int mood, const char* expr, int extra = 0);
    static void sendState(int bat, bool chg, int mood, const char* expr, int tab, uint8_t bright, bool wifi, const char* ssid);
    static void enqueueMessage(const char* title, const char* body);
    static bool popCommand(BLECommand& outCmd);
    static void parsePayload(const String& payload);
};
