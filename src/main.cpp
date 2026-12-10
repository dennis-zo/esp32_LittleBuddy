#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <time.h>
#include "config.h"
#include "PowerManager.h"
#include "DisplayManager.h"
#include "CompanionUI.h"
#include "NetworkManager.h"
#include "BLEManager.h"
#include "SensorQMI8658.hpp"

static SensorQMI8658 qmi;
static IMUdata acc;
static IMUdata gyr;

static uint32_t lastClockUpdate = 0;
static uint32_t lastBatteryCheck = 0;
static uint32_t lastSensorCheck = 0;
static uint32_t lastBleStatePush = 0;
static uint32_t lastLowBatAlert = 0;
static uint32_t lastPhoneLowBatAlert = 0;
static uint32_t lastWaterReminderMs = 0;
static bool wasBleConnected = false;
static bool manualDriveMode = false;

// Persistent iPhone Activity Reaction Settings (saved in NVS)
static bool reactToMusic  = true;
static bool reactToNotif  = true;
static bool reactToCall   = true;
static bool reactToHealth = true;

static void loadReactionConfig() {
    Preferences p;
    p.begin("buddy_cfg", true);
    reactToMusic  = p.getBool("r_music", true);
    reactToNotif  = p.getBool("r_notif", true);
    reactToCall   = p.getBool("r_call", true);
    reactToHealth = p.getBool("r_health", true);
    p.end();
}

static void saveReactionConfig() {
    Preferences p;
    p.begin("buddy_cfg", false);
    p.putBool("r_music", reactToMusic);
    p.putBool("r_notif", reactToNotif);
    p.putBool("r_call", reactToCall);
    p.putBool("r_health", reactToHealth);
    p.end();
}

static void sendBuddyStateToPhone() {
    if (!BLEManager::isConnected()) return;
    BLEManager::sendState(
        PowerManager::getBatteryPercentage(),
        PowerManager::isCharging(),
        CompanionUI::getPetMood(),
        CompanionUI::getExpressionName(CompanionUI::getPetExpression()),
        (int)CompanionUI::getCurrentTab(),
        PowerManager::getBrightness(),
        NetworkManager::isConnected(),
        NetworkManager::getSSID(),
        CompanionUI::isMusicPlaying(),
        reactToMusic,
        reactToNotif,
        reactToCall,
        reactToHealth,
        CompanionUI::getPomodoroRemainingSec(),
        CompanionUI::isDrivingMode()
    );
}

static void performGracefulShutdown() {
    BLEManager::sendEvent("shutdown", CompanionUI::getPetMood(), "sleeping", 1);
    CompanionUI::showShutdownPopup();
    uint32_t t0 = millis();
    while (millis() - t0 < 850) {
        DisplayManager::update();
        delay(5);
    }
    // Smooth backlight fade-out before cutting power
    for (int b = PowerManager::getBrightness(); b >= 0; b -= 5) {
        PowerManager::setBrightness((uint8_t)b);
        delay(18);
    }
    PowerManager::shutdown();
}

static void handlePendingBLECommands() {
    BLECommand cmd;
    while (BLEManager::popCommand(cmd)) {
        switch (cmd.type) {
            case BLE_CMD_EXPR:
                CompanionUI::setPetExpression(CompanionUI::parseExpressionName(cmd.arg1));
                sendBuddyStateToPhone();
                break;

            case BLE_CMD_ACTION:
                CompanionUI::triggerRemoteAction(cmd.arg1);
                sendBuddyStateToPhone();
                break;

            case BLE_CMD_TAB_INDEX:
                CompanionUI::setTab((uint16_t)constrain(cmd.intVal, 0, 2));
                sendBuddyStateToPhone();
                break;

            case BLE_CMD_TAB_NEXT:
                CompanionUI::nextTab();
                sendBuddyStateToPhone();
                break;

            case BLE_CMD_TAB_PREV:
                CompanionUI::prevTab();
                sendBuddyStateToPhone();
                break;

            case BLE_CMD_BRIGHTNESS:
                PowerManager::setBrightness((uint8_t)constrain(cmd.intVal, 5, 100));
                sendBuddyStateToPhone();
                break;

            case BLE_CMD_MESSAGE:
                CompanionUI::showMessagePopup(cmd.arg1, cmd.arg2);
                sendBuddyStateToPhone();
                break;

            case BLE_CMD_MUSIC_STATE: {
                bool playing = (cmd.intVal == 1);
                if (reactToMusic || !playing) {
                    CompanionUI::setMusicState(playing, cmd.arg1, cmd.arg2);
                    if (playing && cmd.arg3[0] != '\0') {
                        NetworkManager::requestMusicGenreLookup(cmd.arg3);
                    } else if (!playing) {
                        NetworkManager::clearMusicGenre();
                    }
                    sendBuddyStateToPhone();
                }
                break;
            }

            case BLE_CMD_APPLE_NOTIF: {
                bool isCall = (cmd.intVal == 1 || cmd.intVal == 2 ||
                               strcmp(cmd.arg1, "CALL") == 0 ||
                               strcmp(cmd.arg1, "CALL_END") == 0 ||
                               strcmp(cmd.arg1, "MISSED_CALL") == 0);
                if ((isCall && reactToCall) || (!isCall && reactToNotif)) {
                    CompanionUI::showAppleNotification(cmd.arg1, cmd.arg2, cmd.arg3);
                    sendBuddyStateToPhone();
                }
                break;
            }

            case BLE_CMD_REACTION_CFG: {
                if (cmd.intVal  >= 0) reactToMusic  = (cmd.intVal  == 1);
                if (cmd.intVal2 >= 0) reactToNotif  = (cmd.intVal2 == 1);
                if (cmd.intVal3 >= 0) reactToCall   = (cmd.intVal3 == 1);
                if (cmd.intVal4 >= 0) reactToHealth = (cmd.intVal4 == 1);
                saveReactionConfig();
                if (!reactToMusic && CompanionUI::isMusicPlaying()) {
                    CompanionUI::setMusicState(false, "", "");
                }
                sendBuddyStateToPhone();
                break;
            }

            case BLE_CMD_POMODORO:
                CompanionUI::startPomodoro(cmd.intVal);
                sendBuddyStateToPhone();
                break;

            case BLE_CMD_DRIVE_MODE:
                manualDriveMode = (cmd.intVal == 1);
                CompanionUI::setDrivingMode(manualDriveMode, BLEManager::hasGps() ? BLEManager::getTelemetry().speedKmh : 0.0f);
                sendBuddyStateToPhone();
                break;

            case BLE_CMD_POWER_OFF:
                performGracefulShutdown();
                break;

            case BLE_CMD_STATUS_REQ:
                sendBuddyStateToPhone();
                break;

            default:
                break;
        }
    }
}

void setup() {
    // 1. Immediately latch hardware power to stay ON when running on battery!
    PowerManager::init();
    loadReactionConfig();

    Serial.begin(115200);
    delay(200);
    Serial.println("\n==============================================");
    Serial.println("  Starting ESP32-S3 'SmallFrand' Multi-OS UI  ");
    Serial.println("==============================================");
    Serial.printf("[POWER] Power-Hold GPIO %d latched HIGH. Battery: %.2fV (%d%%)\n",
                  PIN_SYS_EN, PowerManager::getBatteryVoltage(), PowerManager::getBatteryPercentage());
    Serial.printf("[MEM] Free Heap: %u bytes | PSRAM Total: %u bytes | Free PSRAM: %u bytes\n",
                  ESP.getFreeHeap(), ESP.getPsramSize(), ESP.getFreePsram());

    // 2. Initialize I2C Bus for Touch, IMU and RTC
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(400000);

    // 3. Initialize IMU via SensorLib
    if (qmi.begin(Wire, QMI8658_L_SLAVE_ADDRESS, PIN_I2C_SDA, PIN_I2C_SCL)) {
        Serial.println("[IMU] SensorLib QMI8658 initialized successfully!");
        qmi.configAccelerometer(SensorQMI8658::ACC_RANGE_4G, SensorQMI8658::ACC_ODR_250Hz, SensorQMI8658::LPF_MODE_0);
        qmi.configGyroscope(SensorQMI8658::GYR_RANGE_512DPS, SensorQMI8658::GYR_ODR_224_2Hz, SensorQMI8658::LPF_MODE_0);
        qmi.enableAccelerometer();
        qmi.enableGyroscope();
    } else {
        Serial.println("[IMU] SensorLib QMI8658 begin failed!");
    }

    // 4. Network (Wi-Fi, NTP, OTA) & Bluetooth Low Energy (BLE + Apple ANCS/AMS)
    NetworkManager::init([](const char* title, const char* msg) {
        BLEManager::enqueueMessage(title, msg);
    });
    BLEManager::init();

    // 5. Initialize Display, LVGL & CST816T Touch via DriveBus
    DisplayManager::init();

    // 6. Build Multi-Page Dashboard UI (Radar, Watch, DeskPet)
    CompanionUI::init();
    lastWaterReminderMs = millis();
}

void loop() {
    uint32_t now = millis();

    // 0. Monitor physical buttons:
    //    - PWR short click: previous screen (left) | PWR hold 1.5s: Goodnight popup & power off
    //    - Middle (BOOT / GPIO0) single click: next screen (right, wraps to first)
    int pwrEvt = PowerManager::checkPowerButton();
    if (pwrEvt == 1) {
        CompanionUI::prevTab();
    } else if (pwrEvt == 2) {
        performGracefulShutdown();
    }
    if (PowerManager::checkBootButton()) {
        CompanionUI::nextTab();
    }

    // 0.5 Process incoming iPhone BLE / ANCS / AMS commands safely on Core 1 (LVGL thread)
    handlePendingBLECommands();

    // 0.6 Detect unexpected iPhone BLE disconnect -> "Don't forget me!" sad expression
    bool bleNow = BLEManager::isConnected();
    if (wasBleConnected && !bleNow) {
        CompanionUI::onPhoneDisconnected();
    }
    wasBleConnected = bleNow;

    // 1. Handle LVGL rendering, touches, and tab switches
    DisplayManager::update();

    // 1.1 Reactive radar + driving speed + iPhone low-battery check whenever telemetry arrives over BLE
    static uint32_t lastGpsPacketTime = 0;
    const PhoneTelemetry& phone = BLEManager::getTelemetry();
    uint32_t currentGpsTime = phone.lastUpdateMs;
    if (currentGpsTime != lastGpsPacketTime) {
        lastGpsPacketTime = currentGpsTime;
        CompanionUI::updateRadarDisplay();
        CompanionUI::updatePhoneTelemetry(bleNow, BLEManager::hasGps(), phone.speedKmh, phone.battery);
        CompanionUI::setDrivingMode(manualDriveMode, BLEManager::hasGps() ? phone.speedKmh : 0.0f);

        // iPhone Low Battery Guardian (alert once every 30 min when iPhone battery <= 20%)
        if (phone.battery > 0 && phone.battery <= 20 &&
            (lastPhoneLowBatAlert == 0 || now - lastPhoneLowBatAlert > 1800000UL)) {
            lastPhoneLowBatAlert = now;
            CompanionUI::showPhoneLowBattery(phone.battery);
        }
    }

    // 1.2 Reactive Music Genre update from Core 0 iTunes API lookup
    static uint32_t lastGenreVer = 0;
    uint32_t curGenreVer = NetworkManager::getGenreVersion();
    if (curGenreVer != lastGenreVer) {
        lastGenreVer = curGenreVer;
        CompanionUI::setMusicGenre(NetworkManager::getDetectedGenre(), NetworkManager::getDetectedGenreName());
    }

    // 2. Pet blinking & animations
    CompanionUI::tick();

    // 3. Update physics ball game, pet eye tracking & IMU at 60 FPS
    if (now - lastSensorCheck >= 16) {
        lastSensorCheck = now;
        if (qmi.getDataReady()) {
            qmi.getAccelerometer(acc.x, acc.y, acc.z);
            CompanionUI::updateSensors(acc.x, acc.y, acc.z);
        }
    }

    // 4. Update Cyberpunk HUD clock, date, weather & network status every second
    if (now - lastClockUpdate >= 1000) {
        lastClockUpdate = now;
        char timeStr[16];
        char dateStr[32];
        NetworkManager::getFormattedTime(timeStr, sizeof(timeStr));
        NetworkManager::getFormattedDate(dateStr, sizeof(dateStr));
        CompanionUI::updateClock(timeStr, dateStr);
        CompanionUI::updateEnvironment(NetworkManager::getEnvironment());

        // Hourly Daytime Health / Hydration Reminder (09:00..21:00, every 60 minutes)
        if (reactToHealth && (now - lastWaterReminderMs >= 3600000UL)) {
            struct tm ti;
            bool daytimeOk = true;
            if (getLocalTime(&ti, 5)) {
                daytimeOk = (ti.tm_hour >= 9 && ti.tm_hour <= 21);
            }
            if (daytimeOk) {
                lastWaterReminderMs = now;
                CompanionUI::triggerWaterReminder();
            }
        }

        static uint32_t lastNetCheck = 0;
        if (now - lastNetCheck >= 1500) {
            lastNetCheck = now;
            CompanionUI::updateNetwork(NetworkManager::isConnected(), NetworkManager::getSSID(), NetworkManager::getRSSI());
            CompanionUI::updateRadar(NetworkManager::getRadarFlights(), NetworkManager::getRadarFlightCount());
            CompanionUI::updatePhoneTelemetry(bleNow, BLEManager::hasGps(), phone.speedKmh, phone.battery);
        }
    }

    // 5. Update battery percentage & charging status every 500ms for snappy plug-in popup
    if (now - lastBatteryCheck >= 500) {
        lastBatteryCheck = now;
        float v = PowerManager::getBatteryVoltage();
        int pct = PowerManager::getBatteryPercentage();
        bool isCharging = PowerManager::isCharging();
        CompanionUI::updateBattery(pct, isCharging);

        if (!isCharging && pct <= 15 && bleNow && (lastLowBatAlert == 0 || now - lastLowBatAlert > 600000)) {
            lastLowBatAlert = now;
            BLEManager::sendEvent("low_bat", CompanionUI::getPetMood(), CompanionUI::getExpressionName(CompanionUI::getPetExpression()), pct);
        }

        static uint32_t lastBatLog = 0;
        if (now - lastBatLog >= 2000) {
            lastBatLog = now;
            Serial.printf("[BATTERY] Voltage: %.3fV | Pct: %d%% | CHG: %s | IMU: ax=%.2f ay=%.2f az=%.2f\n",
                          v, pct, isCharging ? "YES" : "NO", acc.x, acc.y, acc.z);
        }
    }

    // 5.5 Periodic BLE state push to iPhone every 2 seconds while connected
    if (bleNow && (now - lastBleStatePush >= 2000)) {
        lastBleStatePush = now;
        sendBuddyStateToPhone();
    }

    // 6. Background OTA, Network & BLE
    NetworkManager::loop();
    BLEManager::loop();

    delay(1);
}
