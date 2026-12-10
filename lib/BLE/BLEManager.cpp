#include "BLEManager.h"
#include "AppleServices.h"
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

static uint16_t activeConnHandle = BLE_HS_CONN_HANDLE_NONE;
static uint32_t pendingSecurityAtMs = 0;
static bool securityRequested = false;

static void enqueueCommand(const BLECommand& cmd) {
    if (!cmdQueue) return;
    xQueueSend(cmdQueue, &cmd, 0);
}

class ServerCallbacks: public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* pServer, ble_gap_conn_desc* desc) {
        telemetry.connected = true;
        activeConnHandle = desc ? desc->conn_handle : BLE_HS_CONN_HANDLE_NONE;
        securityRequested = false;

        if (desc && desc->sec_state.encrypted) {
            telemetry.paired = true;
            pendingSecurityAtMs = 0;
            Serial.println("[BLE] iPhone connected (already encrypted)!");
            AppleServices::onEncrypted(desc->conn_handle);
        } else {
            telemetry.paired = false;
            pendingSecurityAtMs = millis() + 700; // Start pairing cleanly right after GATT connect
            Serial.println("[BLE] iPhone connected! Requesting pairing for ANCS/AMS...");
        }

        BLECommand cmd;
        cmd.type = BLE_CMD_STATUS_REQ;
        enqueueCommand(cmd);
    }

    void onAuthenticationComplete(ble_gap_conn_desc* desc) {
        if (desc && desc->sec_state.encrypted) {
            telemetry.paired = true;
            pendingSecurityAtMs = 0;
            Serial.printf("[BLE] Pairing/Encryption complete! Bonded=%d\n", desc->sec_state.bonded);
            AppleServices::onEncrypted(desc->conn_handle);
            BLECommand cmd;
            cmd.type = BLE_CMD_STATUS_REQ;
            enqueueCommand(cmd);
        } else {
            Serial.println("[BLE] Pairing was declined or failed.");
        }
    }

    void onDisconnect(NimBLEServer* pServer) {
        telemetry.connected = false;
        telemetry.paired = false;
        telemetry.hasGps = false;
        activeConnHandle = BLE_HS_CONN_HANDLE_NONE;
        pendingSecurityAtMs = 0;
        securityRequested = false;
        AppleServices::onDisconnected();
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
    Serial.println("[BLE] Initializing NimBLE SmallFrand-HUD (UART + Apple ANCS/AMS)...");
    if (!cmdQueue) {
        cmdQueue = xQueueCreate(20, sizeof(BLECommand));
    }

    NimBLEDevice::init("SmallFrand-HUD");
    NimBLEDevice::setMTU(256);
    NimBLEDevice::setPower(ESP_PWR_LVL_P9);

    // Enable Just-Works Bonding + Secure Connections so iOS exposes ANCS (WhatsApp/Calls) & AMS (Music)
    NimBLEDevice::setSecurityAuth(true, false, true);
    NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
    NimBLEDevice::setSecurityInitKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);
    NimBLEDevice::setSecurityRespKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);

    // Register GAP event listener for ANCS & AMS incoming notifications
    AppleServices::init();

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
    // Trigger pairing/encryption shortly after iPhone connects so iOS exposes ANCS & AMS
    if (telemetry.connected && !telemetry.paired && !securityRequested &&
        activeConnHandle != BLE_HS_CONN_HANDLE_NONE &&
        pendingSecurityAtMs > 0 && (int32_t)(millis() - pendingSecurityAtMs) >= 0) {
        securityRequested = true;
        pendingSecurityAtMs = 0;
        int rc = NimBLEDevice::startSecurity(activeConnHandle);
        Serial.printf("[BLE] startSecurity(conn=%u) rc=%d\n", activeConnHandle, rc);
    }

    // Check GPS timeout (if no update for 12 seconds, mark GPS as stale)
    if (telemetry.hasGps && (millis() - telemetry.lastUpdateMs > 12000)) {
        telemetry.hasGps = false;
        Serial.println("[BLE-GPS] Telemetry stream timed out.");
    }
}

bool BLEManager::isConnected() {
    return telemetry.connected;
}

bool BLEManager::isPaired() {
    return telemetry.connected && telemetry.paired;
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

void BLEManager::sendState(int bat, bool chg, int mood, const char* expr, int tab, uint8_t bright,
                           bool wifi, const char* ssid, bool musicPlaying,
                           bool reactMusic, bool reactNotif, bool reactCall,
                           bool reactHealth, int pomoRemainSec, bool driveActive) {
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
    doc["ancs"] = AppleServices::isAncsReady();
    doc["ams"] = AppleServices::isAmsReady();
    doc["music"] = musicPlaying;
    doc["rMusic"] = reactMusic;
    doc["rNotif"] = reactNotif;
    doc["rCall"] = reactCall;
    doc["rHealth"] = reactHealth;
    doc["pomo"] = pomoRemainSec;
    doc["drive"] = driveActive;
    char buf[300];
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

void BLEManager::enqueueMusicState(bool playing, const char* track, const char* artist, const char* rawQuery) {
    BLECommand cmd;
    cmd.type = BLE_CMD_MUSIC_STATE;
    cmd.intVal = playing ? 1 : 0;
    strncpy(cmd.arg1, track ? track : "", sizeof(cmd.arg1) - 1);
    cmd.arg1[sizeof(cmd.arg1) - 1] = '\0';
    strncpy(cmd.arg2, artist ? artist : "", sizeof(cmd.arg2) - 1);
    cmd.arg2[sizeof(cmd.arg2) - 1] = '\0';
    strncpy(cmd.arg3, rawQuery ? rawQuery : "", sizeof(cmd.arg3) - 1);
    cmd.arg3[sizeof(cmd.arg3) - 1] = '\0';
    enqueueCommand(cmd);
}

void BLEManager::enqueueAppleNotif(uint8_t categoryId, const char* appTag, const char* title, const char* body) {
    BLECommand cmd;
    cmd.type = BLE_CMD_APPLE_NOTIF;
    cmd.intVal = (int)categoryId;
    strncpy(cmd.arg1, appTag ? appTag : "NOTIF", sizeof(cmd.arg1) - 1);
    cmd.arg1[sizeof(cmd.arg1) - 1] = '\0';
    strncpy(cmd.arg2, title ? title : "", sizeof(cmd.arg2) - 1);
    cmd.arg2[sizeof(cmd.arg2) - 1] = '\0';
    strncpy(cmd.arg3, body ? body : "", sizeof(cmd.arg3) - 1);
    cmd.arg3[sizeof(cmd.arg3) - 1] = '\0';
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
                if (strcmp(cmdStr, "cfg") == 0) {
                    cmd.type = BLE_CMD_REACTION_CFG;
                    cmd.intVal  = doc["music"].is<bool>()  ? (doc["music"].as<bool>()  ? 1 : 0) : -1;
                    cmd.intVal2 = doc["notif"].is<bool>()  ? (doc["notif"].as<bool>()  ? 1 : 0) : -1;
                    cmd.intVal3 = doc["call"].is<bool>()   ? (doc["call"].as<bool>()   ? 1 : 0) : -1;
                    cmd.intVal4 = doc["health"].is<bool>() ? (doc["health"].as<bool>() ? 1 : 0) : -1;
                    enqueueCommand(cmd);
                    return;
                }
                if (strcmp(cmdStr, "pomo") == 0 && doc["min"].is<int>()) {
                    cmd.type = BLE_CMD_POMODORO;
                    cmd.intVal = constrain(doc["min"].as<int>(), 0, 120);
                    enqueueCommand(cmd);
                    return;
                }
                if (strcmp(cmdStr, "drive") == 0 && doc["val"].is<bool>()) {
                    cmd.type = BLE_CMD_DRIVE_MODE;
                    cmd.intVal = doc["val"].as<bool>() ? 1 : 0;
                    enqueueCommand(cmd);
                    return;
                }
                if (strcmp(cmdStr, "test") == 0 && doc["val"].is<const char*>()) {
                    const char* tv = doc["val"];
                    if (strcmp(tv, "music_on") == 0) {
                        enqueueMusicState(true, "Random Groove", "iPhone Music", "");
                    } else if (strcmp(tv, "music_off") == 0) {
                        enqueueMusicState(false, "", "", "");
                    } else if (strcmp(tv, "music_rock") == 0) {
                        enqueueMusicState(true, "Enter Sandman", "Metallica", "Metallica Enter Sandman");
                    } else if (strcmp(tv, "music_dance") == 0) {
                        enqueueMusicState(true, "Titanium", "David Guetta", "David Guetta Titanium");
                    } else if (strcmp(tv, "music_pop") == 0) {
                        enqueueMusicState(true, "נועה קירל", "Pop Hit", "נועה קירל");
                    } else if (strcmp(tv, "whatsapp") == 0) {
                        enqueueAppleNotif(4, "WHATSAPP", "WhatsApp", "הודעה חדשה בעברית!");
                    } else if (strcmp(tv, "call") == 0) {
                        enqueueAppleNotif(1, "CALL", "שיחה נכנסת", "מצלצל באייפון...");
                    } else if (strcmp(tv, "call_end") == 0) {
                        enqueueAppleNotif(1, "CALL_END", "", "");
                    } else if (strcmp(tv, "missed_call") == 0) {
                        enqueueAppleNotif(2, "MISSED_CALL", "שיחה שלא נענתה", "אמא - לא נענתה");
                    } else if (strcmp(tv, "calendar") == 0) {
                        enqueueAppleNotif(5, "CALENDAR", "פגישת צוות", "מתחילה בעוד 10 דקות");
                    } else if (strcmp(tv, "water") == 0) {
                        BLECommand w;
                        w.type = BLE_CMD_ACTION;
                        strncpy(w.arg1, "water", sizeof(w.arg1) - 1);
                        enqueueCommand(w);
                    }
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
                enqueueMessage("iPhone", msg);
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
        enqueueMessage("iPhone", msg);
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
