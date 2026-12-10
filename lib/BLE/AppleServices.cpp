#include "AppleServices.h"
#include "BLEManager.h"
#include <cstring>

// ============================================================================
// Official Apple 128-bit UUIDs (Little-Endian byte order for NimBLE)
// ============================================================================

// ANCS Service: 7905F431-B5CE-4E99-A40F-4B1E122D00D0
static const ble_uuid128_t UUID_ANCS_SVC = BLE_UUID128_INIT(
    0xD0, 0x00, 0x2D, 0x12, 0x1E, 0x4B, 0x0F, 0xA4,
    0x99, 0x4E, 0xCE, 0xB5, 0x31, 0xF4, 0x05, 0x79
);
// ANCS Notification Source: 9FBF120D-6301-42D9-8C58-25E699A21DBD
static const ble_uuid128_t UUID_ANCS_NS = BLE_UUID128_INIT(
    0xBD, 0x1D, 0xA2, 0x99, 0xE6, 0x25, 0x58, 0x8C,
    0xD9, 0x42, 0x01, 0x63, 0x0D, 0x12, 0xBF, 0x9F
);
// ANCS Control Point: 69D1D8F3-45E1-49A8-9821-9BBDFDAAD9D9
static const ble_uuid128_t UUID_ANCS_CP = BLE_UUID128_INIT(
    0xD9, 0xD9, 0xAA, 0xFD, 0xBD, 0x9B, 0x21, 0x98,
    0xA8, 0x49, 0xE1, 0x45, 0xF3, 0xD8, 0xD1, 0x69
);
// ANCS Data Source: 22EAC6E9-24D6-4BB5-BE44-B36ACE7C7BFB
static const ble_uuid128_t UUID_ANCS_DS = BLE_UUID128_INIT(
    0xFB, 0x7B, 0x7C, 0xCE, 0x6A, 0xB3, 0x44, 0xBE,
    0xB5, 0x4B, 0xD6, 0x24, 0xE9, 0xC6, 0xEA, 0x22
);

// AMS Service: 89D3502B-0F36-433A-8EF4-C502AD55F8DC
static const ble_uuid128_t UUID_AMS_SVC = BLE_UUID128_INIT(
    0xDC, 0xF8, 0x55, 0xAD, 0x02, 0xC5, 0xF4, 0x8E,
    0x3A, 0x43, 0x36, 0x0F, 0x2B, 0x50, 0xD3, 0x89
);
// AMS Remote Command: 9B3C81D8-57B1-4A8A-B8DF-0E56F7CA51C2
static const ble_uuid128_t UUID_AMS_RC = BLE_UUID128_INIT(
    0xC2, 0x51, 0xCA, 0xF7, 0x56, 0x0E, 0xDF, 0xB8,
    0x8A, 0x4A, 0xB1, 0x57, 0xD8, 0x81, 0x3C, 0x9B
);
// AMS Entity Update: 2F7CABCE-808D-411F-9A0C-BB92BA96C102
static const ble_uuid128_t UUID_AMS_EU = BLE_UUID128_INIT(
    0x02, 0xC1, 0x96, 0xBA, 0x92, 0xBB, 0x0C, 0x9A,
    0x1F, 0x41, 0x8D, 0x80, 0xCE, 0xAB, 0x7C, 0x2F
);

static const ble_uuid16_t UUID_CCCD = BLE_UUID16_INIT(0x2902);

// ============================================================================
// State Machine Variables
// ============================================================================

enum SetupStep : uint8_t {
    STEP_IDLE = 0,
    STEP_DISC_ANCS_SVC,
    STEP_DISC_ANCS_CHRS,
    STEP_DISC_ANCS_DSCS,
    STEP_DISC_AMS_SVC,
    STEP_DISC_AMS_CHRS,
    STEP_DISC_AMS_DSCS,
    STEP_SUB_ANCS_DS,
    STEP_SUB_ANCS_NS,
    STEP_SUB_AMS_EU,
    STEP_REG_AMS_PLAYER,
    STEP_REG_AMS_TRACK,
    STEP_READY
};

static uint16_t s_connHandle = BLE_HS_CONN_HANDLE_NONE;
static SetupStep s_step = STEP_IDLE;

// ANCS Handles
static uint16_t s_ancsStart = 0, s_ancsEnd = 0;
static uint16_t s_ancsNsVal = 0, s_ancsNsCccd = 0;
static uint16_t s_ancsCpVal = 0;
static uint16_t s_ancsDsVal = 0, s_ancsDsCccd = 0;

// AMS Handles
static uint16_t s_amsStart = 0, s_amsEnd = 0;
static uint16_t s_amsRcVal = 0;
static uint16_t s_amsEuVal = 0, s_amsEuCccd = 0;

// Runtime Apple State
static bool s_ancsReady = false;
static bool s_amsReady = false;
static AppleMusicData s_music;
static uint8_t s_lastNotifCat = 0;
static uint32_t s_lastNotifUid = 0;

// Forward declaration
static void advanceSetup();

// Sanitize UTF-8 keeping printable ASCII AND Hebrew (U+05D0..U+05EA, U+05F3..U+05F4) for lv_font_hebrew_14!
static void sanitizeDisplayUtf8(const uint8_t* src, size_t len, char* dst, size_t dstSize, const char* fallback) {
    if (!dst || dstSize == 0) return;
    size_t out = 0;
    int validChars = 0;
    bool prevSpace = true;

    for (size_t i = 0; i < len && out + 1 < dstSize; ) {
        uint8_t c = src[i];
        if (c >= 0x20 && c <= 0x7E) {
            if (c == ' ') {
                if (!prevSpace) {
                    dst[out++] = ' ';
                    prevSpace = true;
                }
            } else {
                dst[out++] = (char)c;
                prevSpace = false;
                if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
                    validChars++;
                }
            }
            i++;
        } else if (c == 0xD7 && i + 1 < len) {
            // UTF-8 Hebrew block: 0xD7 0x90..0xAA (א..ת) and 0xD7 0xB3..0xB4 (׳ ״)
            uint8_t c2 = src[i + 1];
            if (((c2 >= 0x90 && c2 <= 0xAA) || c2 == 0xB3 || c2 == 0xB4) && out + 2 < dstSize) {
                dst[out++] = (char)c;
                dst[out++] = (char)c2;
                prevSpace = false;
                validChars++;
            }
            i += 2;
        } else if ((c & 0xE0) == 0xC0) {
            i += 2;
        } else if ((c & 0xF0) == 0xE0) {
            i += 3;
        } else if ((c & 0xF8) == 0xF0) {
            i += 4;
        } else {
            i++;
        }
    }
    while (out > 0 && dst[out - 1] == ' ') out--;
    dst[out] = '\0';

    if (validChars < 1 && fallback) {
        strncpy(dst, fallback, dstSize - 1);
        dst[dstSize - 1] = '\0';
    }
}

static bool containsCaseInsensitive(const char* hay, const char* needle) {
    if (!hay || !needle) return false;
    String h(hay);
    h.toLowerCase();
    return h.indexOf(needle) >= 0;
}

// ============================================================================
// NimBLE GATT Discovery & Write Callbacks
// ============================================================================

static int onSvcDiscovered(uint16_t conn_handle, const struct ble_gatt_error *error,
                           const struct ble_gatt_svc *service, void *arg) {
    if (conn_handle != s_connHandle) return 0;

    if (error->status == 0 && service != nullptr) {
        if (s_step == STEP_DISC_ANCS_SVC) {
            s_ancsStart = service->start_handle;
            s_ancsEnd = service->end_handle;
            Serial.printf("[ANCS] Found service handles %u..%u\n", s_ancsStart, s_ancsEnd);
        } else if (s_step == STEP_DISC_AMS_SVC) {
            s_amsStart = service->start_handle;
            s_amsEnd = service->end_handle;
            Serial.printf("[AMS] Found service handles %u..%u\n", s_amsStart, s_amsEnd);
        }
    } else if (error->status == BLE_HS_EDONE) {
        advanceSetup();
    } else {
        Serial.printf("[AppleBLE] Svc disc status=%d step=%d\n", error->status, (int)s_step);
        advanceSetup();
    }
    return 0;
}

static int onChrDiscovered(uint16_t conn_handle, const struct ble_gatt_error *error,
                           const struct ble_gatt_chr *chr, void *arg) {
    if (conn_handle != s_connHandle) return 0;

    if (error->status == 0 && chr != nullptr) {
        if (s_step == STEP_DISC_ANCS_CHRS) {
            if (ble_uuid_cmp(&chr->uuid.u, &UUID_ANCS_NS.u) == 0) {
                s_ancsNsVal = chr->val_handle;
            } else if (ble_uuid_cmp(&chr->uuid.u, &UUID_ANCS_CP.u) == 0) {
                s_ancsCpVal = chr->val_handle;
            } else if (ble_uuid_cmp(&chr->uuid.u, &UUID_ANCS_DS.u) == 0) {
                s_ancsDsVal = chr->val_handle;
            }
        } else if (s_step == STEP_DISC_AMS_CHRS) {
            if (ble_uuid_cmp(&chr->uuid.u, &UUID_AMS_RC.u) == 0) {
                s_amsRcVal = chr->val_handle;
            } else if (ble_uuid_cmp(&chr->uuid.u, &UUID_AMS_EU.u) == 0) {
                s_amsEuVal = chr->val_handle;
            }
        }
    } else if (error->status == BLE_HS_EDONE) {
        advanceSetup();
    } else {
        Serial.printf("[AppleBLE] Chr disc status=%d step=%d\n", error->status, (int)s_step);
        advanceSetup();
    }
    return 0;
}

static int onDscDiscovered(uint16_t conn_handle, const struct ble_gatt_error *error,
                           uint16_t chr_val_handle, const struct ble_gatt_dsc *dsc, void *arg) {
    if (conn_handle != s_connHandle) return 0;

    if (error->status == 0 && dsc != nullptr) {
        if (ble_uuid_cmp(&dsc->uuid.u, &UUID_CCCD.u) == 0) {
            if (s_step == STEP_DISC_ANCS_DSCS) {
                // Find which ANCS characteristic owns this CCCD (largest val_handle < dsc->handle)
                uint16_t bestVal = 0;
                uint16_t candidates[3] = { s_ancsNsVal, s_ancsCpVal, s_ancsDsVal };
                for (int i = 0; i < 3; i++) {
                    if (candidates[i] != 0 && candidates[i] < dsc->handle && candidates[i] > bestVal) {
                        bestVal = candidates[i];
                    }
                }
                if (bestVal == s_ancsNsVal && s_ancsNsCccd == 0) s_ancsNsCccd = dsc->handle;
                else if (bestVal == s_ancsDsVal && s_ancsDsCccd == 0) s_ancsDsCccd = dsc->handle;
            } else if (s_step == STEP_DISC_AMS_DSCS) {
                uint16_t bestVal = 0;
                uint16_t candidates[2] = { s_amsRcVal, s_amsEuVal };
                for (int i = 0; i < 2; i++) {
                    if (candidates[i] != 0 && candidates[i] < dsc->handle && candidates[i] > bestVal) {
                        bestVal = candidates[i];
                    }
                }
                if (bestVal == s_amsEuVal && s_amsEuCccd == 0) s_amsEuCccd = dsc->handle;
            }
        }
    } else if (error->status == BLE_HS_EDONE) {
        // Fallback: Apple CCCD is almost always val_handle + 1 if range scan missed it
        if (s_step == STEP_DISC_ANCS_DSCS) {
            if (s_ancsNsVal != 0 && s_ancsNsCccd == 0) s_ancsNsCccd = s_ancsNsVal + 1;
            if (s_ancsDsVal != 0 && s_ancsDsCccd == 0) s_ancsDsCccd = s_ancsDsVal + 1;
            Serial.printf("[ANCS] Handles NS=%u(cccd=%u) CP=%u DS=%u(cccd=%u)\n",
                          s_ancsNsVal, s_ancsNsCccd, s_ancsCpVal, s_ancsDsVal, s_ancsDsCccd);
        } else if (s_step == STEP_DISC_AMS_DSCS) {
            if (s_amsEuVal != 0 && s_amsEuCccd == 0) s_amsEuCccd = s_amsEuVal + 1;
            Serial.printf("[AMS] Handles RC=%u EU=%u(cccd=%u)\n", s_amsRcVal, s_amsEuVal, s_amsEuCccd);
        }
        advanceSetup();
    } else {
        advanceSetup();
    }
    return 0;
}

static int onSetupWriteComplete(uint16_t conn_handle, const struct ble_gatt_error *error,
                                struct ble_gatt_attr *attr, void *arg) {
    if (conn_handle != s_connHandle) return 0;
    if (error->status != 0) {
        Serial.printf("[AppleBLE] Write failed nextStep=%d status=%d\n", (int)s_step, error->status);
    }
    advanceSetup();
    return 0;
}

static void advanceSetup() {
    if (s_connHandle == BLE_HS_CONN_HANDLE_NONE) {
        s_step = STEP_IDLE;
        return;
    }

    static const uint8_t CCCD_ENABLE[2] = { 0x01, 0x00 };

    while (true) {
        switch (s_step) {
            case STEP_DISC_ANCS_SVC:
                if (s_ancsStart != 0 && s_ancsEnd != 0) {
                    s_step = STEP_DISC_ANCS_CHRS;
                    if (ble_gattc_disc_all_chrs(s_connHandle, s_ancsStart, s_ancsEnd, onChrDiscovered, nullptr) == 0) return;
                }
                s_step = STEP_DISC_AMS_SVC;
                if (ble_gattc_disc_svc_by_uuid(s_connHandle, &UUID_AMS_SVC.u, onSvcDiscovered, nullptr) == 0) return;
                s_step = STEP_READY;
                return;

            case STEP_DISC_ANCS_CHRS:
                if (s_ancsNsVal != 0 || s_ancsDsVal != 0) {
                    s_step = STEP_DISC_ANCS_DSCS;
                    if (ble_gattc_disc_all_dscs(s_connHandle, s_ancsStart, s_ancsEnd, onDscDiscovered, nullptr) == 0) return;
                }
                s_step = STEP_DISC_AMS_SVC;
                if (ble_gattc_disc_svc_by_uuid(s_connHandle, &UUID_AMS_SVC.u, onSvcDiscovered, nullptr) == 0) return;
                s_step = STEP_READY;
                return;

            case STEP_DISC_ANCS_DSCS:
                s_step = STEP_DISC_AMS_SVC;
                if (ble_gattc_disc_svc_by_uuid(s_connHandle, &UUID_AMS_SVC.u, onSvcDiscovered, nullptr) == 0) return;
                // Fall through to subscriptions if AMS discovery couldn't start
                continue;

            case STEP_DISC_AMS_SVC:
                if (s_amsStart != 0 && s_amsEnd != 0) {
                    s_step = STEP_DISC_AMS_CHRS;
                    if (ble_gattc_disc_all_chrs(s_connHandle, s_amsStart, s_amsEnd, onChrDiscovered, nullptr) == 0) return;
                }
                s_step = STEP_SUB_ANCS_DS;
                continue;

            case STEP_DISC_AMS_CHRS:
                if (s_amsEuVal != 0) {
                    s_step = STEP_DISC_AMS_DSCS;
                    if (ble_gattc_disc_all_dscs(s_connHandle, s_amsStart, s_amsEnd, onDscDiscovered, nullptr) == 0) return;
                }
                s_step = STEP_SUB_ANCS_DS;
                continue;

            case STEP_DISC_AMS_DSCS:
                s_step = STEP_SUB_ANCS_DS;
                continue;

            case STEP_SUB_ANCS_DS:
                if (s_ancsDsCccd != 0) {
                    if (ble_gattc_write_flat(s_connHandle, s_ancsDsCccd, CCCD_ENABLE, sizeof(CCCD_ENABLE), onSetupWriteComplete, nullptr) == 0) {
                        s_step = STEP_SUB_ANCS_NS;
                        return;
                    }
                }
                s_step = STEP_SUB_ANCS_NS;
                continue;

            case STEP_SUB_ANCS_NS:
                if (s_ancsNsCccd != 0) {
                    if (ble_gattc_write_flat(s_connHandle, s_ancsNsCccd, CCCD_ENABLE, sizeof(CCCD_ENABLE), onSetupWriteComplete, nullptr) == 0) {
                        s_ancsReady = true;
                        s_step = STEP_SUB_AMS_EU;
                        return;
                    }
                }
                s_step = STEP_SUB_AMS_EU;
                continue;

            case STEP_SUB_AMS_EU:
                if (s_amsEuCccd != 0) {
                    if (ble_gattc_write_flat(s_connHandle, s_amsEuCccd, CCCD_ENABLE, sizeof(CCCD_ENABLE), onSetupWriteComplete, nullptr) == 0) {
                        s_step = STEP_REG_AMS_PLAYER;
                        return;
                    }
                }
                s_step = STEP_READY;
                continue;

            case STEP_REG_AMS_PLAYER:
                if (s_amsEuVal != 0) {
                    // EntityID=0 (Player), Attr 0 (Name), Attr 1 (PlaybackInfo)
                    static const uint8_t regPlayer[3] = { 0x00, 0x00, 0x01 };
                    if (ble_gattc_write_flat(s_connHandle, s_amsEuVal, regPlayer, sizeof(regPlayer), onSetupWriteComplete, nullptr) == 0) {
                        s_step = STEP_REG_AMS_TRACK;
                        return;
                    }
                }
                s_step = STEP_READY;
                continue;

            case STEP_REG_AMS_TRACK:
                if (s_amsEuVal != 0) {
                    // EntityID=2 (Track), Attr 0 (Artist), Attr 2 (Title)
                    static const uint8_t regTrack[3] = { 0x02, 0x00, 0x02 };
                    if (ble_gattc_write_flat(s_connHandle, s_amsEuVal, regTrack, sizeof(regTrack), onSetupWriteComplete, nullptr) == 0) {
                        s_amsReady = true;
                        s_step = STEP_READY;
                        return;
                    }
                }
                s_step = STEP_READY;
                continue;

            case STEP_READY:
            default:
                Serial.printf("[AppleBLE] Ready! ANCS=%s AMS=%s\n",
                              s_ancsReady ? "ON" : "OFF", s_amsReady ? "ON" : "OFF");
                return;
        }
    }
}

// ============================================================================
// Incoming ANCS & AMS Notification Parsers
// ============================================================================

static void handleAncsNotificationSource(const uint8_t* data, size_t len) {
    if (len < 8) return;
    uint8_t eventId = data[0];
    uint8_t eventFlags = data[1];
    uint8_t categoryId = data[2];
    uint32_t uid = (uint32_t)data[4] | ((uint32_t)data[5] << 8) | ((uint32_t)data[6] << 16) | ((uint32_t)data[7] << 24);

    // Ignore pre-existing notifications sitting in Notification Center on connect
    if (eventFlags & 0x04) return;

    // Incoming Call removed (answered/declined) -> clear ringing
    if (eventId == 2 && categoryId == 1) {
        BLEManager::enqueueAppleNotif(1, "CALL_END", "", "");
        return;
    }

    // Only react to newly added notifications (eventId == 0)
    if (eventId != 0) return;

    s_lastNotifCat = categoryId;
    s_lastNotifUid = uid;
    Serial.printf("[ANCS] New notif uid=%lu cat=%u\n", (unsigned long)uid, categoryId);

    if (s_ancsCpVal != 0 && s_connHandle != BLE_HS_CONN_HANDLE_NONE) {
        // GetNotificationAttributes: cmd(0) + uid(4) + AppID(0) + Title(1, max 32) + Message(3, max 64)
        uint8_t req[12] = {
            0x00,
            (uint8_t)(uid & 0xFF),
            (uint8_t)((uid >> 8) & 0xFF),
            (uint8_t)((uid >> 16) & 0xFF),
            (uint8_t)((uid >> 24) & 0xFF),
            0x00,             // AppIdentifier
            0x01, 0x20, 0x00, // Title (32 bytes)
            0x03, 0x40, 0x00  // Message (64 bytes)
        };
        ble_gattc_write_flat(s_connHandle, s_ancsCpVal, req, sizeof(req), nullptr, nullptr);
    } else {
        const char* tag = (categoryId == 1) ? "CALL" : ((categoryId == 2) ? "MISSED_CALL" : ((categoryId == 5) ? "CALENDAR" : "NOTIF"));
        BLEManager::enqueueAppleNotif(categoryId, tag, tag, (categoryId == 2) ? "שיחה שלא נענתה" : ((categoryId == 5) ? "פגישה קרובה!" : "התראה חדשה"));
    }
}

static void handleAncsDataSource(const uint8_t* data, size_t len) {
    if (len < 8 || data[0] != 0x00) return;

    char appId[64] = "";
    char titleRaw[40] = "";
    char msgRaw[72] = "";

    size_t pos = 5; // skip cmdId(1) + uid(4)
    while (pos + 3 <= len) {
        uint8_t attrId = data[pos];
        uint16_t attrLen = (uint16_t)data[pos + 1] | ((uint16_t)data[pos + 2] << 8);
        pos += 3;
        if (pos + attrLen > len) {
            attrLen = (uint16_t)(len - pos);
        }

        if (attrId == 0) {
            size_t cpy = min((size_t)attrLen, sizeof(appId) - 1);
            memcpy(appId, data + pos, cpy);
            appId[cpy] = '\0';
        } else if (attrId == 1) {
            sanitizeDisplayUtf8(data + pos, attrLen, titleRaw, sizeof(titleRaw), "");
        } else if (attrId == 3) {
            sanitizeDisplayUtf8(data + pos, attrLen, msgRaw, sizeof(msgRaw), "");
        }
        pos += attrLen;
    }

    const char* tag = "NOTIF";
    if (s_lastNotifCat == 2) {
        tag = "MISSED_CALL";
    } else if (s_lastNotifCat == 1 || containsCaseInsensitive(appId, "mobilephone") || containsCaseInsensitive(appId, "facetime")) {
        tag = "CALL";
    } else if (s_lastNotifCat == 5 || containsCaseInsensitive(appId, "mobilecal") || containsCaseInsensitive(appId, "reminders") || containsCaseInsensitive(appId, "calendar")) {
        tag = "CALENDAR";
    } else if (containsCaseInsensitive(appId, "whatsapp")) {
        tag = "WHATSAPP";
    } else if (containsCaseInsensitive(appId, "mobilesms")) {
        tag = "SMS";
    } else if (containsCaseInsensitive(appId, "telegra")) {
        tag = "TELEGRAM";
    } else if (containsCaseInsensitive(appId, "instagram")) {
        tag = "INSTAGRAM";
    }

    if (titleRaw[0] == '\0') {
        if (strcmp(tag, "CALL") == 0) strcpy(titleRaw, "שיחה נכנסת");
        else if (strcmp(tag, "MISSED_CALL") == 0) strcpy(titleRaw, "שיחה שלא נענתה");
        else if (strcmp(tag, "CALENDAR") == 0) strcpy(titleRaw, "יומן פגישות");
        else if (strcmp(tag, "WHATSAPP") == 0) strcpy(titleRaw, "WhatsApp");
        else strcpy(titleRaw, tag);
    }
    if (msgRaw[0] == '\0') {
        if (strcmp(tag, "CALL") == 0) strcpy(msgRaw, "מצלצל באייפון...");
        else if (strcmp(tag, "MISSED_CALL") == 0) strcpy(msgRaw, "שיחה לא נענתה");
        else if (strcmp(tag, "CALENDAR") == 0) strcpy(msgRaw, "יש לך פגישה בקרוב!");
        else strcpy(msgRaw, "הודעה חדשה!");
    }

    Serial.printf("[ANCS-DATA] App=%s Tag=%s Title='%s' Body='%s'\n", appId, tag, titleRaw, msgRaw);
    BLEManager::enqueueAppleNotif(s_lastNotifCat, tag, titleRaw, msgRaw);
}

static void handleAmsEntityUpdate(const uint8_t* data, size_t len) {
    if (len < 3) return;
    uint8_t entityId = data[0];
    uint8_t attrId = data[1];
    const uint8_t* valPtr = data + 3;
    size_t valLen = len - 3;

    bool changed = false;

    if (entityId == 0) {
        // Player entity
        if (attrId == 0) {
            sanitizeDisplayUtf8(valPtr, valLen, s_music.player, sizeof(s_music.player), "Music");
        } else if (attrId == 1 && valLen >= 1) {
            // PlaybackInfo: "1,1.0,12.3" -> '1' = Playing, '0' = Paused
            bool nowPlaying = (valPtr[0] == '1');
            if (nowPlaying != s_music.playing) {
                s_music.playing = nowPlaying;
                changed = true;
                Serial.printf("[AMS] Music playback state: %s\n", nowPlaying ? "PLAYING" : "PAUSED");
            }
        }
    } else if (entityId == 2) {
        // Track entity
        if (attrId == 0) {
            size_t cpy = min(valLen, sizeof(s_music.rawArtist) - 1);
            memcpy(s_music.rawArtist, valPtr, cpy);
            s_music.rawArtist[cpy] = '\0';
            sanitizeDisplayUtf8(valPtr, valLen, s_music.artist, sizeof(s_music.artist), "");
            changed = true;
        } else if (attrId == 2) {
            size_t cpy = min(valLen, sizeof(s_music.rawTrack) - 1);
            memcpy(s_music.rawTrack, valPtr, cpy);
            s_music.rawTrack[cpy] = '\0';
            sanitizeDisplayUtf8(valPtr, valLen, s_music.track, sizeof(s_music.track), "");
            changed = true;
        }
    }

    if (changed) {
        char rawQuery[116] = "";
        if (s_music.rawArtist[0] && s_music.rawTrack[0]) {
            snprintf(rawQuery, sizeof(rawQuery), "%s %s", s_music.rawArtist, s_music.rawTrack);
        } else if (s_music.rawTrack[0]) {
            strncpy(rawQuery, s_music.rawTrack, sizeof(rawQuery) - 1);
        } else if (s_music.rawArtist[0]) {
            strncpy(rawQuery, s_music.rawArtist, sizeof(rawQuery) - 1);
        }
        Serial.printf("[AMS-META] Playing=%d Artist='%s' Track='%s' Query='%s'\n",
                      s_music.playing ? 1 : 0, s_music.artist, s_music.track, rawQuery);
        BLEManager::enqueueMusicState(s_music.playing, s_music.track, s_music.artist, rawQuery);
    }
}

// ============================================================================
// Public Interface
// ============================================================================

void AppleServices::init() {
    NimBLEDevice::setCustomGapHandler(AppleServices::handleGapEvent);
}

void AppleServices::onEncrypted(uint16_t connHandle) {
    if (s_connHandle == connHandle && s_step != STEP_IDLE) {
        return; // Already running or ready for this connection
    }
    onDisconnected();
    s_connHandle = connHandle;
    s_step = STEP_DISC_ANCS_SVC;
    Serial.printf("[AppleBLE] Connection %u encrypted -> discovering ANCS & AMS...\n", connHandle);
    int rc = ble_gattc_disc_svc_by_uuid(s_connHandle, &UUID_ANCS_SVC.u, onSvcDiscovered, nullptr);
    if (rc != 0) {
        Serial.printf("[AppleBLE] ANCS disc start rc=%d, trying AMS...\n", rc);
        s_step = STEP_DISC_AMS_SVC;
        ble_gattc_disc_svc_by_uuid(s_connHandle, &UUID_AMS_SVC.u, onSvcDiscovered, nullptr);
    }
}

void AppleServices::onDisconnected() {
    bool wasPlaying = s_music.playing;
    s_connHandle = BLE_HS_CONN_HANDLE_NONE;
    s_step = STEP_IDLE;
    s_ancsStart = s_ancsEnd = 0;
    s_ancsNsVal = s_ancsNsCccd = s_ancsCpVal = s_ancsDsVal = s_ancsDsCccd = 0;
    s_amsStart = s_amsEnd = 0;
    s_amsRcVal = s_amsEuVal = s_amsEuCccd = 0;
    s_ancsReady = false;
    s_amsReady = false;
    s_music.playing = false;
    s_music.track[0] = '\0';
    s_music.artist[0] = '\0';
    s_music.rawTrack[0] = '\0';
    s_music.rawArtist[0] = '\0';
    if (wasPlaying) {
        BLEManager::enqueueMusicState(false, "", "", "");
    }
}

int AppleServices::handleGapEvent(struct ble_gap_event *event, void *arg) {
    if (!event) return 0;

    if (event->type == BLE_GAP_EVENT_NOTIFY_RX) {
        if (event->notify_rx.conn_handle != s_connHandle || !event->notify_rx.om) {
            return 0;
        }
        uint16_t attrHandle = event->notify_rx.attr_handle;
        uint16_t len = OS_MBUF_PKTLEN(event->notify_rx.om);
        if (len == 0) return 0;
        uint8_t buf[256];
        uint16_t copyLen = (len < sizeof(buf)) ? len : sizeof(buf);
        os_mbuf_copydata(event->notify_rx.om, 0, copyLen, buf);

        if (attrHandle == s_ancsNsVal && s_ancsNsVal != 0) {
            handleAncsNotificationSource(buf, copyLen);
        } else if (attrHandle == s_ancsDsVal && s_ancsDsVal != 0) {
            handleAncsDataSource(buf, copyLen);
        } else if (attrHandle == s_amsEuVal && s_amsEuVal != 0) {
            handleAmsEntityUpdate(buf, copyLen);
        }
    }
    return 0;
}

bool AppleServices::isReady() {
    return s_ancsReady || s_amsReady;
}

bool AppleServices::isAncsReady() {
    return s_ancsReady;
}

bool AppleServices::isAmsReady() {
    return s_amsReady;
}

const AppleMusicData& AppleServices::getMusic() {
    return s_music;
}

void AppleServices::sendMediaCommand(uint8_t cmdId) {
    if (s_connHandle == BLE_HS_CONN_HANDLE_NONE || s_amsRcVal == 0) return;
    ble_gattc_write_flat(s_connHandle, s_amsRcVal, &cmdId, 1, nullptr, nullptr);
}
