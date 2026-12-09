#include "BLEManager.h"
#include "NetworkManager.h"
#include <NimBLEDevice.h>
#include <ArduinoJson.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#define SERVICE_UUID           "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define CHARACTERISTIC_UUID_RX "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
#define CHARACTERISTIC_UUID_TX "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"

static NimBLEServer* pServer = nullptr;
static NimBLECharacteristic* pTxCharacteristic = nullptr;
static PhoneTelemetry telemetry;
static QueueHandle_t cmdQueue = nullptr;

static void enqueueCommand(const BLECommand& cmd) {
    if (!cmdQueue) return;
    xQueueSend(cmdQueue, &cmd, 0);
}

class ServerCallbacks: public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* pServer) {
        telemetry.connected = true;
        Serial.println("[BLE] iPhone connected to SmallFrand-HUD!");
        BLECommand cmd;
        cmd.type = BLE_CMD_STATUS_REQ;
        enqueueCommand(cmd);
    };

    void onDisconnect(NimBLEServer* pServer) {
        telemetry.connected = false;
        telemetry.hasGps = false;
        Serial.println("[BLE] iPhone disconnected. Resuming advertising...");
        NimBLEDevice::startAdvertising();
    }
};

class CharacteristicCallbacks: public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic *pCharacteristic) {
        std::string rxValue = pCharacteristic->getValue();

        // Support Adafruit Bluefruit LE Connect "Location" Stream (!L + 12 bytes float)
        if (rxValue.length() >= 14 && rxValue[0] == '!' && rxValue[1] == 'L') {
            float lat = 0, lon = 0, alt = 0;
            memcpy(&lat, rxValue.data() + 2, 4);
            memcpy(&lon, rxValue.data() + 6, 4);
            memcpy(&alt, rxValue.data() + 10, 4);

            if (lat != 0.0f && lon != 0.0f) {
                telemetry.hasGps = true;
                telemetry.lat = lat;
                telemetry.lon = lon;
                telemetry.alt = alt;
                telemetry.lastUpdateMs = millis();
                NetworkManager::setPhoneGps(lat, lon, alt, 0.0f, 0.0f);
                Serial.printf("[BLE-ADAFRUIT-GPS] Live iPhone GPS: Lat=%.5f, Lon=%.5f, Alt=%.1fm\n", lat, lon, alt);
                return;
            }
        }

        if (rxValue.length() > 0) {
            String val = String(rxValue.c_str());
            val.trim();
            BLEManager::parsePayload(val);
        }
    }
};

void BLEManager::init() {
    Serial.println("[BLE] Initializing NimBLE SmallFrand-HUD...");
    if (!cmdQueue) {
        cmdQueue = xQueueCreate(16, sizeof(BLECommand));
    }

    NimBLEDevice::init("SmallFrand-HUD");
    NimBLEDevice::setMTU(256);
    NimBLEDevice::setPower(ESP_PWR_LVL_P9);

    pServer = NimBLEDevice::createServer();
    pServer->setCallbacks(new ServerCallbacks());

    NimBLEService *pService = pServer->createService(SERVICE_UUID);

    pTxCharacteristic = pService->createCharacteristic(
        CHARACTERISTIC_UUID_TX,
        NIMBLE_PROPERTY::NOTIFY
    );

    NimBLECharacteristic *pRxCharacteristic = pService->createCharacteristic(
        CHARACTERISTIC_UUID_RX,
        NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR
    );
    pRxCharacteristic->setCallbacks(new CharacteristicCallbacks());

    pService->start();

    NimBLEAdvertising *pAdvertising = NimBLEDevice::getAdvertising();
    pAdvertising->addServiceUUID(SERVICE_UUID);
    pAdvertising->setName("SmallFrand-HUD");
    pAdvertising->setScanResponse(true);
    pAdvertising->start();

    Serial.println("[BLE] Advertising started as 'SmallFrand-HUD'. Waiting for iPhone...");
}

void BLEManager::loop() {
    // Check GPS timeout (if no update for 12 seconds, mark GPS as stale)
    if (telemetry.hasGps && (millis() - telemetry.lastUpdateMs > 12000)) {
        telemetry.hasGps = false;
        Serial.println("[BLE-GPS] Telemetry stream timed out.");
    }
}

bool BLEManager::isConnected() {
    return telemetry.connected;
}

bool BLEManager::hasGps() {
    return telemetry.connected && telemetry.hasGps;
}

const PhoneTelemetry& BLEManager::getTelemetry() {
    return telemetry;
}

void BLEManager::sendToPhone(const char* message) {
    if (pTxCharacteristic && telemetry.connected && message && message[0] != '\0') {
        pTxCharacteristic->setValue(message);
        pTxCharacteristic->notify();
    }
}

void BLEManager::sendEvent(const char* name, int mood, const char* expr, int extra) {
    if (!telemetry.connected || !name) return;
    JsonDocument doc;
    doc["type"] = "event";
    doc["name"] = name;
    doc["mood"] = mood;
    if (expr && expr[0] != '\0') {
        doc["expr"] = expr;
    }
    if (extra != 0) {
        doc["val"] = extra;
    }
    char buf[192];
    size_t len = serializeJson(doc, buf, sizeof(buf) - 1);
    buf[len] = '\0';
    sendToPhone(buf);
}

void BLEManager::sendState(int bat, bool chg, int mood, const char* expr, int tab, uint8_t bright, bool wifi, const char* ssid) {
    if (!telemetry.connected) return;
    JsonDocument doc;
    doc["type"] = "state";
    doc["bat"] = bat;
    doc["chg"] = chg;
    doc["mood"] = mood;
    doc["expr"] = expr ? expr : "normal";
    doc["tab"] = tab;
    doc["bright"] = bright;
    doc["wifi"] = wifi;
    doc["ssid"] = (wifi && ssid) ? ssid : "";
    char buf[224];
    size_t len = serializeJson(doc, buf, sizeof(buf) - 1);
    buf[len] = '\0';
    sendToPhone(buf);
}

void BLEManager::enqueueMessage(const char* title, const char* body) {
    BLECommand cmd;
    cmd.type = BLE_CMD_MESSAGE;
    strncpy(cmd.arg1, (title && title[0]) ? title : "Alert", sizeof(cmd.arg1) - 1);
    cmd.arg1[sizeof(cmd.arg1) - 1] = '\0';
    strncpy(cmd.arg2, body ? body : "", sizeof(cmd.arg2) - 1);
    cmd.arg2[sizeof(cmd.arg2) - 1] = '\0';
    enqueueCommand(cmd);
}

bool BLEManager::popCommand(BLECommand& outCmd) {
    if (!cmdQueue) return false;
    return xQueueReceive(cmdQueue, &outCmd, 0) == pdTRUE;
}

void BLEManager::parsePayload(const String& val) {
    if (val.length() == 0) return;

    String upper = val;
    upper.toUpperCase();

    // 1. Compact format: GPS:lat,lon,alt,spd_kmh,hdg,bat
    if (upper.startsWith("GPS:")) {
        float lat = 0, lon = 0, alt = 0, spd = 0, hdg = 0;
        int bat = -1;
        int parsed = sscanf(val.c_str() + 4, "%f,%f,%f,%f,%f,%d", &lat, &lon, &alt, &spd, &hdg, &bat);
        if (parsed >= 2 && lat != 0.0f && lon != 0.0f) {
            telemetry.hasGps = true;
            telemetry.lat = lat;
            telemetry.lon = lon;
            telemetry.alt = alt;
            telemetry.speedKmh = spd;
            telemetry.heading = hdg;
            if (parsed >= 6) telemetry.battery = bat;
            telemetry.lastUpdateMs = millis();

            NetworkManager::setPhoneGps(lat, lon, alt, spd, hdg);
            Serial.printf("[BLE-GPS] Received: Lat=%.5f, Lon=%.5f, Spd=%.1f km/h, Bat=%d%%\n", lat, lon, spd, bat);
            sendToPhone("{\"type\":\"ack\",\"cmd\":\"gps\"}");
            return;
        }
    }

    // 2. JSON commands & telemetry
    if (val.startsWith("{") && val.endsWith("}")) {
        JsonDocument doc;
        DeserializationError err = deserializeJson(doc, val);
        if (!err) {
            // 2a. Companion App Commands: {"cmd": "...", ...}
            if (doc["cmd"].is<const char*>()) {
                const char* cmdStr = doc["cmd"];
                BLECommand cmd;

                if (strcmp(cmdStr, "expr") == 0 && doc["val"].is<const char*>()) {
                    cmd.type = BLE_CMD_EXPR;
                    strncpy(cmd.arg1, doc["val"], sizeof(cmd.arg1) - 1);
                    enqueueCommand(cmd);
                    return;
                }
                if (strcmp(cmdStr, "act") == 0 && doc["val"].is<const char*>()) {
                    cmd.type = BLE_CMD_ACTION;
                    strncpy(cmd.arg1, doc["val"], sizeof(cmd.arg1) - 1);
                    enqueueCommand(cmd);
                    return;
                }
                if (strcmp(cmdStr, "tab") == 0) {
                    if (doc["val"].is<int>()) {
                        cmd.type = BLE_CMD_TAB_INDEX;
                        cmd.intVal = doc["val"].as<int>();
                        enqueueCommand(cmd);
                        return;
                    } else if (doc["val"].is<const char*>()) {
                        const char* tv = doc["val"];
                        if (strcmp(tv, "next") == 0) cmd.type = BLE_CMD_TAB_NEXT;
                        else if (strcmp(tv, "prev") == 0) cmd.type = BLE_CMD_TAB_PREV;
                        if (cmd.type != BLE_CMD_NONE) {
                            enqueueCommand(cmd);
                            return;
                        }
                    }
                }
                if (strcmp(cmdStr, "bright") == 0 && doc["val"].is<int>()) {
                    cmd.type = BLE_CMD_BRIGHTNESS;
                    cmd.intVal = constrain(doc["val"].as<int>(), 5, 100);
                    enqueueCommand(cmd);
                    return;
                }
                if (strcmp(cmdStr, "msg") == 0 && doc["body"].is<const char*>()) {
                    cmd.type = BLE_CMD_MESSAGE;
                    const char* title = doc["title"] | "iPhone";
                    const char* body = doc["body"];
                    strncpy(cmd.arg1, title, sizeof(cmd.arg1) - 1);
                    strncpy(cmd.arg2, body, sizeof(cmd.arg2) - 1);
                    strncpy(telemetry.lastNotif, body, sizeof(telemetry.lastNotif) - 1);
                    telemetry.lastNotif[sizeof(telemetry.lastNotif) - 1] = '\0';
                    enqueueCommand(cmd);
                    return;
                }
                if (strcmp(cmdStr, "power") == 0 && doc["val"].is<const char*>()) {
                    if (strcmp(doc["val"], "off") == 0) {
                        cmd.type = BLE_CMD_POWER_OFF;
                        enqueueCommand(cmd);
                        return;
                    }
                }
                if (strcmp(cmdStr, "status") == 0) {
                    cmd.type = BLE_CMD_STATUS_REQ;
                    enqueueCommand(cmd);
                    return;
                }
            }

            // 2b. Phone GPS JSON: {"lat":32.08,"lon":34.78,"spd":12.5,...}
            if (doc["lat"].is<float>() && doc["lon"].is<float>()) {
                float lat = doc["lat"];
                float lon = doc["lon"];
                float alt = doc["alt"] | 0.0f;
                float spd = doc["spd"] | 0.0f;
                float hdg = doc["hdg"] | 0.0f;
                int bat = doc["bat"] | -1;

                telemetry.hasGps = true;
                telemetry.lat = lat;
                telemetry.lon = lon;
                telemetry.alt = alt;
                telemetry.speedKmh = spd;
                telemetry.heading = hdg;
                if (bat >= 0) telemetry.battery = bat;
                telemetry.lastUpdateMs = millis();

                NetworkManager::setPhoneGps(lat, lon, alt, spd, hdg);
                Serial.printf("[BLE-JSON] Received: Lat=%.5f, Lon=%.5f, Spd=%.1f km/h\n", lat, lon, spd);
                sendToPhone("{\"type\":\"ack\",\"cmd\":\"gps\"}");
                return;
            }

            // 2c. Phone battery-only update: {"bat":82}
            if (doc["bat"].is<int>()) {
                telemetry.battery = doc["bat"].as<int>();
                telemetry.lastUpdateMs = millis();
                return;
            }

            // 2d. Legacy JSON notification: {"notif":"..."}
            if (doc["notif"].is<const char*>()) {
                const char* msg = doc["notif"];
                strncpy(telemetry.lastNotif, msg, sizeof(telemetry.lastNotif) - 1);
                telemetry.lastNotif[sizeof(telemetry.lastNotif) - 1] = '\0';
                Serial.printf("[BLE-NOTIF] %s\n", telemetry.lastNotif);
                BLECommand cmd;
                cmd.type = BLE_CMD_MESSAGE;
                strncpy(cmd.arg1, "iPhone", sizeof(cmd.arg1) - 1);
                strncpy(cmd.arg2, msg, sizeof(cmd.arg2) - 1);
                enqueueCommand(cmd);
                return;
            }
        }
    }

    // 3. Simple text notification: NOTIF:message
    if (upper.startsWith("NOTIF:")) {
        const char* msg = val.c_str() + 6;
        strncpy(telemetry.lastNotif, msg, sizeof(telemetry.lastNotif) - 1);
        telemetry.lastNotif[sizeof(telemetry.lastNotif) - 1] = '\0';
        Serial.printf("[BLE-NOTIF] %s\n", telemetry.lastNotif);
        BLECommand cmd;
        cmd.type = BLE_CMD_MESSAGE;
        strncpy(cmd.arg1, "iPhone", sizeof(cmd.arg1) - 1);
        strncpy(cmd.arg2, msg, sizeof(cmd.arg2) - 1);
        enqueueCommand(cmd);
        return;
    }

    // 4. Standard NMEA sentence ($GPRMC / $GNRMC)
    if (upper.startsWith("$GPRMC") || upper.startsWith("$GNRMC")) {
        char buf[128];
        strncpy(buf, val.c_str(), sizeof(buf));
        buf[sizeof(buf)-1] = '\0';
        char* token = strtok(buf, ",");
        int field = 0;
        bool valid = false;
        float rawLat = 0, rawLon = 0, speedKnots = 0, heading = 0;
        char latDir = 'N', lonDir = 'E';
        while (token != NULL) {
            if (field == 2 && token[0] == 'A') valid = true;
            if (field == 3) rawLat = atof(token);
            if (field == 4) latDir = token[0];
            if (field == 5) rawLon = atof(token);
            if (field == 6) lonDir = token[0];
            if (field == 7) speedKnots = atof(token);
            if (field == 8) heading = atof(token);
            token = strtok(NULL, ",");
            field++;
        }
        if (valid && rawLat != 0.0f && rawLon != 0.0f) {
            float latDeg = floorf(rawLat / 100.0f);
            float lat = latDeg + (rawLat - latDeg * 100.0f) / 60.0f;
            if (latDir == 'S') lat = -lat;

            float lonDeg = floorf(rawLon / 100.0f);
            float lon = lonDeg + (rawLon - lonDeg * 100.0f) / 60.0f;
            if (lonDir == 'W') lon = -lon;

            float spdKmh = speedKnots * 1.852f;
            telemetry.hasGps = true;
            telemetry.lat = lat;
            telemetry.lon = lon;
            telemetry.speedKmh = spdKmh;
            telemetry.heading = heading;
            telemetry.lastUpdateMs = millis();
            NetworkManager::setPhoneGps(lat, lon, 0.0f, spdKmh, heading);
            Serial.printf("[BLE-NMEA-GPS] Lat=%.5f, Lon=%.5f, Spd=%.1f km/h\n", lat, lon, spdKmh);
            return;
        }
    }

    Serial.printf("[BLE-RAW] %s\n", val.c_str());
    sendToPhone("{\"type\":\"ack\",\"cmd\":\"raw\"}");
}
