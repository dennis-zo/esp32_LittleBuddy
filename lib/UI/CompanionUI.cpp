#include "CompanionUI.h"
#include "NetworkManager.h"
#include "BLEManager.h"
#include <time.h>
#include <math.h>

static lv_obj_t *tabview;
static lv_obj_t *nav_dots_lbl;

// ==========================================
// RADAR TAB WIDGETS
// ==========================================
static lv_obj_t *radar_scope;
static lv_obj_t *radar_sweep_line;
static lv_point_t sweep_points[2] = {{103, 103}, {103, 5}};
static int sweepAngle = 0;
static lv_obj_t *lbl_radar_target_cnt;
static lv_obj_t *radar_blips[MAX_RADAR_FLIGHTS];
static lv_point_t radar_plane_pts[MAX_RADAR_FLIGHTS][19];
static lv_obj_t *radar_blip_labels[MAX_RADAR_FLIGHTS];

// Zoom Range Presets (km radius)
static const float radarRangePresets[] = { 25.0f, 50.0f, 100.0f, 200.0f, 400.0f };
static const int numRadarRanges = sizeof(radarRangePresets) / sizeof(radarRangePresets[0]);
static int radarRangeIdx = 1; // Default: 50 km

static lv_obj_t *btn_zoom_out;
static lv_obj_t *btn_zoom_in;
static lv_obj_t *btn_close_flight;
static lv_obj_t *lbl_radar_footer;

// Geographic Terrain & Coastline Coordinates (Levant, Cyprus, Dead Sea, Kinneret, Red Sea)
struct GeoCoord {
    float lat;
    float lon;
};

static const GeoCoord levant_coast[] = {
    {31.25f, 32.30f}, {31.10f, 33.30f}, {31.13f, 33.80f}, {31.28f, 34.24f},
    {31.33f, 34.30f}, {31.52f, 34.45f}, {31.67f, 34.55f}, {31.80f, 34.64f},
    {32.06f, 34.77f}, {32.17f, 34.80f}, {32.33f, 34.85f}, {32.50f, 34.89f},
    {32.69f, 34.93f}, {32.83f, 34.97f}, {32.83f, 35.08f}, {32.93f, 35.07f},
    {33.01f, 35.09f}, {33.09f, 35.10f}, {33.27f, 35.19f}, {33.56f, 35.37f},
    {33.89f, 35.48f}, {34.12f, 35.64f}, {34.44f, 35.83f}, {34.89f, 35.88f},
    {35.52f, 35.78f}, {35.95f, 35.90f}
};
static const int levant_coast_count = sizeof(levant_coast) / sizeof(levant_coast[0]);

static const GeoCoord cyprus_outline[] = {
    {34.77f, 32.42f}, {34.66f, 32.90f}, {34.92f, 33.63f}, {34.97f, 34.08f},
    {35.12f, 33.94f}, {35.70f, 34.60f}, {35.34f, 33.32f}, {35.15f, 32.90f},
    {34.77f, 32.42f}
};
static const int cyprus_count = sizeof(cyprus_outline) / sizeof(cyprus_outline[0]);

static const GeoCoord dead_sea[] = {
    {31.75f, 35.55f}, {31.50f, 35.57f}, {31.25f, 35.48f}, {31.05f, 35.37f},
    {31.20f, 35.36f}, {31.46f, 35.39f}, {31.72f, 35.48f}, {31.75f, 35.55f}
};
static const int dead_sea_count = sizeof(dead_sea) / sizeof(dead_sea[0]);

static const GeoCoord kinneret[] = {
    {32.89f, 35.61f}, {32.80f, 35.64f}, {32.71f, 35.58f},
    {32.79f, 35.54f}, {32.85f, 35.51f}, {32.89f, 35.61f}
};
static const int kinneret_count = sizeof(kinneret) / sizeof(kinneret[0]);

static const GeoCoord red_sea[] = {
    {29.55f, 34.96f}, {29.49f, 34.89f}, {29.04f, 34.66f}, {28.50f, 34.52f},
    {27.73f, 34.25f}, {28.00f, 34.60f}, {29.00f, 34.90f}, {29.55f, 35.00f}
};
static const int red_sea_count = sizeof(red_sea) / sizeof(red_sea[0]);

static lv_point_t levant_pts[levant_coast_count];
static lv_point_t cyprus_pts[cyprus_count];
static lv_point_t deadsea_pts[dead_sea_count];
static lv_point_t kinneret_pts[kinneret_count];
static lv_point_t redsea_pts[red_sea_count];

static lv_obj_t *line_levant = nullptr;
static lv_obj_t *line_cyprus = nullptr;
static lv_obj_t *line_deadsea = nullptr;
static lv_obj_t *line_kinneret = nullptr;
static lv_obj_t *line_redsea = nullptr;

// Accurate Commercial Airplane 19-point 2D Mesh (Fuselage + Swept Wings + Tail Wings)
static const float plane_model_x[19] = {
    0.0f,  -1.2f, -1.2f, -8.0f, -8.0f, -1.2f, -1.0f, -4.0f, -4.0f,  0.0f,
    4.0f,   4.0f,  1.0f,  1.2f,  8.0f,  8.0f,  1.2f,  1.2f,  0.0f
};
static const float plane_model_y[19] = {
   -8.0f, -4.0f, -1.5f,  0.0f,  1.5f,  1.5f,  5.0f,  6.5f,  7.8f,  8.0f,
    7.8f,  6.5f,  5.0f,  1.5f,  1.5f,  0.0f, -1.5f, -4.0f, -8.0f
};

static lv_obj_t *card_flight;
static lv_obj_t *lbl_flight_cs;
static lv_obj_t *lbl_flight_alt;
static lv_obj_t *lbl_flight_spd;
static lv_obj_t *lbl_flight_dist;
static lv_obj_t *lbl_flight_hdg;

static RadarFlight currentFlights[MAX_RADAR_FLIGHTS];
static int currentRadarFlightCount = 4;
static int selectedFlightIdx = -1; // -1 = No flight selected (card hidden)

// ==========================================
// WATCH TAB WIDGETS
// ==========================================
static lv_obj_t *btn_wifi;
static lv_obj_t *wifi_bars[4];
static lv_obj_t *lbl_wifi_ssid;
static lv_obj_t *lbl_wifi_state;

static lv_obj_t *lbl_date_month;
static lv_obj_t *lbl_ticker;
static lv_obj_t *lbl_ampm;
static lv_obj_t *lbl_clock;
static lv_obj_t *lbl_clock_sec;

// Celestial / Weather porthole elements
static lv_obj_t *celestial_sky;
static lv_obj_t *sun_disc;
static lv_obj_t *sun_corona[4];
static lv_obj_t *moon_disc;
static lv_obj_t *moon_craters[2];
static lv_obj_t *moon_shadow;
static lv_obj_t *cloud_front;
static lv_obj_t *cloud_puff;
static lv_obj_t *rain_lines[3];
static lv_obj_t *stars[4];

// Telemetry widgets
static lv_obj_t *lbl_env_cond;
static lv_obj_t *lbl_env_rise;
static lv_obj_t *lbl_env_set;
static lv_obj_t *lbl_env_wind;

static lv_obj_t *lbl_env_temp;
static lv_obj_t *lbl_env_hum;
static lv_obj_t *lbl_env_pres;
static lv_obj_t *lbl_env_tilt;

// Battery widget
static lv_obj_t *bat_fill;
static lv_obj_t *lbl_bat_pct;
static lv_obj_t *lbl_bat_bolt = nullptr;

// Charging Plug-In Popup Overlay (on lv_layer_top, auto-hides after 3s)
static lv_obj_t *charge_popup_card = nullptr;
static lv_obj_t *charge_popup_fill = nullptr;
static lv_obj_t *charge_popup_pct  = nullptr;
static uint32_t chargePopupUntil   = 0;
static int chargePopupBasePct      = 50;
static bool prevChargingInit       = false;
static bool prevChargingState      = false;

// Incoming Phone/MQTT Message Toast Popup (on lv_layer_top)
static lv_obj_t *msg_popup_card    = nullptr;
static lv_obj_t *msg_popup_title   = nullptr;
static lv_obj_t *msg_popup_body    = nullptr;
static uint32_t msgPopupUntil      = 0;
static bool msgPopupPersistent     = false;

// Alert state restoration (10s message alert, continuous call ringing, missed call banner)
static PetExpression prevExprBeforeAlert = PET_NORMAL;
static uint16_t prevTabBeforeAlert       = 2;
static bool hasSavedAlertState           = false;
static bool alertIsWhatsApp              = false;
static bool isCallRinging                = false;
static uint32_t alertRestoreAtMs         = 0;

// Music Now-Playing Pill (on lv_layer_top, visible while iPhone music is playing)
static lv_obj_t *music_pill_card   = nullptr;
static lv_obj_t *music_pill_lbl    = nullptr;
static bool isMusicDancing         = false;
static MusicGenre currentMusicGenre = GENRE_UNKNOWN;
static char currentGenreLabel[16]  = "";
static char currentMusicTrack[48]  = "";
static char currentMusicArtist[36] = "";
static int currentDanceMode        = 0;
static uint32_t nextDanceSwitchMs  = 0;

static int pickRandomDanceMode(MusicGenre genre, int prevMode) {
    uint32_t r = esp_random() % 100;
    int chosen = prevMode;

    switch (genre) {
        case GENRE_ROCK:
            // Pure Rock vibe: Rock Horns (75%) + Rock Singing Mic (25%) — never DJ/Disco!
            chosen = (r < 75) ? 2 : 1;
            break;

        case GENRE_DANCE:
            // Pure Dance/EDM vibe: DJ Headphones+EQ (70%) + Disco Star (30%) — never Rock Horns!
            chosen = (r < 70) ? 3 : 4;
            break;

        case GENRE_HIPHOP:
            // Hip-Hop vibe: DJ Visor (55%) + Mic Vocals (45%)
            chosen = (r < 55) ? 3 : 1;
            break;

        case GENRE_POP: {
            // Pop vibe: Karaoke Mic, Disco Star, Classic Groove (no heavy Rock Horns)
            static const int popPool[3] = { 0, 1, 4 };
            chosen = popPool[esp_random() % 3];
            if (chosen == prevMode) chosen = popPool[(esp_random() % 2 + 1) % 3];
            break;
        }

        case GENRE_CHILL:
            // Chill vibe: Classic Groove & Soft Singing
            chosen = (prevMode == 0) ? 1 : 0;
            break;

        case GENRE_UNKNOWN:
        default: {
            // Unknown/offline: full random across all 5 dance modes, never repeating twice in a row
            chosen = (int)(esp_random() % 5);
            if (chosen == prevMode) chosen = (chosen + 1 + (int)(esp_random() % 4)) % 5;
            break;
        }
    }
    return chosen;
}

static void refreshMusicPillLabel() {
    if (!music_pill_lbl) return;
    char line[128];
    char tag[24] = "";
    if (currentGenreLabel[0] != '\0') {
        snprintf(tag, sizeof(tag), "[%s] ", currentGenreLabel);
    }
    if (currentMusicTrack[0] && currentMusicArtist[0]) {
        snprintf(line, sizeof(line), LV_SYMBOL_AUDIO " %s%s - %s", tag, currentMusicTrack, currentMusicArtist);
    } else if (currentMusicTrack[0]) {
        snprintf(line, sizeof(line), LV_SYMBOL_AUDIO " %s%s", tag, currentMusicTrack);
    } else {
        snprintf(line, sizeof(line), LV_SYMBOL_AUDIO " %sDANCING TO MUSIC", tag);
    }
    lv_label_set_text(music_pill_lbl, line);
}

static void dismissPersistentBannerIfAny() {
    if (msgPopupPersistent && msg_popup_card) {
        msgPopupPersistent = false;
        msgPopupUntil = 0;
        lv_obj_add_flag(msg_popup_card, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(msg_popup_card, LV_OBJ_FLAG_CLICKABLE);
    }
}

// Watch mini pet widgets
static lv_obj_t *watch_pet_eye_l;
static lv_obj_t *watch_pet_eye_r;
static lv_obj_t *watch_pet_pupil_l;
static lv_obj_t *watch_pet_pupil_r;
static lv_obj_t *lbl_day_badge;
static lv_obj_t *lbl_cityname;
static lv_obj_t *lbl_loctitle;
static lv_obj_t *lbl_radar_hdr;
static lv_obj_t *badge_adsb;

static const int PET_GRID_W = 26;
static const int PET_GRID_H = 18;
static const int PET_CELL   = 8; // 6x6 lit LED square + 2px dark gap
static const int PET_CANVAS_W = PET_GRID_W * PET_CELL; // 208 px
static const int PET_CANVAS_H = PET_GRID_H * PET_CELL; // 144 px

// ==========================================
// FULL DESK PET TAB WIDGETS (Pixel-Matrix LED Face)
// ==========================================
static lv_obj_t *pet_chassis;
static lv_obj_t *pet_canvas = nullptr;
// Allocate shared 208x144 RGB565 buffer (~60KB) in 8MB PSRAM so internal SRAM stays free for HTTPS TLS (iTunes/OpenSky)!
static lv_color_t *pet_canvas_buf = nullptr;

// CLAWD (Claude Code Mascot) Tab Widgets (Tab 3, right of DeskPet)
static lv_obj_t *clawd_chassis = nullptr;
static lv_obj_t *clawd_canvas = nullptr;
static lv_color_t *clawd_canvas_buf = nullptr;

// CODEX (OpenAI Codex Cyber-Terminal Bot) Tab Widgets (Tab 4, right of Clawd)
static lv_obj_t *codex_chassis = nullptr;
static lv_obj_t *codex_canvas = nullptr;
static lv_color_t *codex_canvas_buf = nullptr;
static uint32_t codexNextActionMs   = 0;
static uint32_t codexCodingUntil    = 0;
static uint32_t codexSuccessUntil   = 0;

// Clawd-specific extra lively behaviors (Walking, Thinking Sparkle, Celebration Dance)
static float clawdWalkX            = 0.0f;
static float clawdWalkTargetX      = 0.0f;
static uint32_t clawdNextActionMs  = 0;
static uint32_t clawdThinkingUntil = 0;
static uint32_t clawdDanceUntil    = 0;
static uint32_t clawdWaveUntil     = 0;

// ==========================================
// LIVING DESK PET STATE MACHINE & TELEMETRY
// ==========================================
static PetExpression currentExpression = PET_NORMAL;
static uint32_t expressionStartTime = 0;
static uint32_t lastInteractionTime = 0;
static uint32_t sleepStartTime      = 0;
static int petMood = 65; // 0..100 internal mood/affection meter

// Real-time Clock for Day/Night Circadian Sleep Schedule
static int currentHour = 12;
static bool hasValidClock = false;
static bool wasNightOnLastTick = false;

// Shake & Wake-up tracking
static uint32_t lastShakeTime = 0;
static bool isShaken = false;
static bool wokeByShake = false;

// Touch / Tap / Rubbing (Tickle/Pet) gesture tracking
static lv_point_t touchStartPt = {0, 0};
static lv_point_t touchLastPt  = {0, 0};
static uint32_t touchStartMs   = 0;
static float rubDistance       = 0.0f;
static int rubDirChanges       = 0;
static int lastRubDx           = 0;
static int lastRubDy           = 0;
static bool isRubbing          = false;
static uint32_t rubStartMs     = 0;
static uint32_t lastRubEventMs = 0;

static uint32_t lastTapTime    = 0;
static int tapCombo            = 0;

// Autonomous gaze (saccades) + IMU tilt blending
static float autoLookX         = 0.0f;
static float autoLookY         = 0.0f;
static uint32_t nextLookTime   = 0;
static float petSmoothX        = 0.0f;
static float petSmoothY        = 0.0f;
static float imuTiltX          = 0.0f;
static float imuTiltY          = 0.0f;
static bool gazeLockedToTouch  = false;
static uint32_t gazeLockUntil  = 0;

// Blinking (single + occasional double-blink)
static uint32_t lastBlinkTime  = 0;
static uint32_t nextBlinkDelay = 3200;
static bool isBlinking         = false;
static bool pendingDoubleBlink = false;

// Day / Night Sleep Schedule Timeouts (ms)
// Daytime (08:00 - 18:00): stays lively & awake for 25m, bored at 25m, sleepy at 38m, sleeps at 40m, auto-wakes after 15m nap
static const uint32_t PET_DAY_BORED_MS      = 25UL * 60UL * 1000UL;   // 25 min (stays lively!)
static const uint32_t PET_DAY_SLEEPY_MS     = 38UL * 60UL * 1000UL;   // 38 min
static const uint32_t PET_DAY_SLEEPING_MS   = 40UL * 60UL * 1000UL;   // 40 min
static const uint32_t PET_DAY_NAP_WAKE_MS   = 15UL * 60UL * 1000UL;   // 15 min nap -> auto wake!

// Nighttime (18:00 - 08:00): sleeps after 1 min untouched until 08:00; angry if woken!
static const uint32_t PET_NIGHT_SLEEPY_MS   = 45000UL;                // 45s
static const uint32_t PET_NIGHT_SLEEPING_MS = 60000UL;                // 1 min

// Lay-down sleep (on side or back): drowsy after 5s, asleep at 9s; wakes when stood back up!
static const uint32_t PET_LAYDOWN_SLEEPY_MS = 5000UL;                 // 5s -> starts falling asleep
static const uint32_t PET_LAYDOWN_SLEEP_MS  = 9000UL;                 // 9s -> deep sleep
static bool isLyingDown                     = false;
static uint32_t lyingDownStartMs            = 0;
static bool sleepingFromLayDown             = false;

static EnvironmentalData lastEnv;
static float currentTiltDeg = 0.0f;

static bool isNightBedtime() {
    // Only apply nighttime bedtime (18:00 - 08:00) when real NTP/RTC time is actually synced!
    // (Prevents unsynced uptime clock "00:00:xx" from triggering midnight sleep during the day.)
    time_t nowSec = time(nullptr);
    struct tm tmNow;
    localtime_r(&nowSec, &tmNow);
    if ((tmNow.tm_year + 1900) < 2024) {
        return false; // Clock not synced yet -> default to daytime schedule (40 min)
    }
    int h = tmNow.tm_hour;
    return (h >= 18 || h < 8);
}

static void btn_wifi_cb(lv_event_t * e) {
    if (NetworkManager::isPortalActive()) {
        NetworkManager::stopConfigPortal();
        CompanionUI::updateNetwork(NetworkManager::isConnected(), NetworkManager::getSSID(), NetworkManager::getRSSI());
    } else {
        NetworkManager::startConfigPortal();
        if (lbl_wifi_state) lv_label_set_text(lbl_wifi_state, "AP: SETUP");
    }
}

static bool isPetAsleepOrDrowsy() {
    return (currentExpression == PET_SLEEPING || currentExpression == PET_SLEEPY);
}

static void pet_touch_cb(lv_event_t * e) {
    lv_event_code_t code = lv_event_get_code(e);
    uint32_t now = millis();
    lv_indev_t * indev = lv_indev_get_act();
    lv_point_t pt = {120, 140};
    if (indev) lv_indev_get_point(indev, &pt);

    if (code == LV_EVENT_PRESSED) {
        dismissPersistentBannerIfAny();
        touchStartPt = pt;
        touchLastPt  = pt;
        touchStartMs = now;
        rubDistance  = 0.0f;
        rubDirChanges = 0;
        lastRubDx = 0;
        lastRubDy = 0;
        isRubbing = false;
    } else if (code == LV_EVENT_PRESSING) {
        int dx = pt.x - touchLastPt.x;
        int dy = pt.y - touchLastPt.y;
        float step = sqrtf((float)(dx * dx + dy * dy));

        if (step >= 3.0f) {
            rubDistance += step;
            if ((dx * lastRubDx < -6) || (dy * lastRubDy < -6)) {
                rubDirChanges++;
            }
            lastRubDx = dx;
            lastRubDy = dy;
            touchLastPt = pt;

            int totalDx = pt.x - touchStartPt.x;
            int totalDy = pt.y - touchStartPt.y;

            bool isRubGesture =
                (rubDirChanges >= 1 && rubDistance >= 26.0f) ||
                (abs(totalDy) >= 24 && rubDistance >= 28.0f) ||
                (rubDistance >= 42.0f && totalDx < 38);

            if (isRubGesture) {
                lastInteractionTime = now;
                lastRubEventMs = now;
                isShaken = false;
                wokeByShake = false;
                isBlinking = false;

                autoLookX = constrain((pt.x - 120) * 0.14f, -14.0f, 14.0f);
                autoLookY = constrain((pt.y - 140) * 0.10f, -10.0f, 10.0f);
                gazeLockedToTouch = true;
                gazeLockUntil = now + 900;

                if (isPetAsleepOrDrowsy()) {
                    if (isNightBedtime()) {
                        // Woken up during night bedtime (18:00-08:00) -> ANGRY!
                        isRubbing = false;
                        petMood = constrain(petMood - 18, 0, 100);
                        CompanionUI::setPetExpression(PET_GRUMPY);
                        BLEManager::sendEvent("pet", petMood, "grumpy", 0);
                    } else {
                        // Daytime nap: cozy gentle wake-up from petting/scratching!
                        isRubbing = true;
                        rubStartMs = now;
                        petMood = constrain(petMood + 12, 0, 100);
                        CompanionUI::setPetExpression(PET_WAKING_GENTLE);
                        BLEManager::sendEvent("pet", petMood, "waking", 1);
                    }
                } else {
                    if (!isRubbing) {
                        isRubbing = true;
                        rubStartMs = now;
                        petMood = constrain(petMood + 10, 0, 100);
                        CompanionUI::setPetExpression(PET_TICKLED);
                        BLEManager::sendEvent("pet", petMood, "tickled", 1);
                    } else if (currentExpression == PET_WAKING_GENTLE) {
                        if (now - rubStartMs > 900) {
                            CompanionUI::setPetExpression(PET_TICKLED);
                        }
                    } else if (now - rubStartMs > 1700) {
                        if (currentExpression != PET_LOVE) {
                            petMood = constrain(petMood + 18, 0, 100);
                            CompanionUI::setPetExpression(PET_LOVE);
                            BLEManager::sendEvent("love", petMood, "love", 1);
                        }
                    } else if (currentExpression != PET_TICKLED) {
                        CompanionUI::setPetExpression(PET_TICKLED);
                    }
                }
            }
        }
    } else if (code == LV_EVENT_RELEASED) {
        if (isRubbing) {
            isRubbing = false;
            lastInteractionTime = now;
            if (currentExpression == PET_TICKLED) {
                CompanionUI::setPetExpression(PET_HAPPY);
            } else if (currentExpression == PET_LOVE) {
                expressionStartTime = now;
            }
            return;
        }

        if (rubDistance < 24.0f && (now - touchStartMs) < 500) {
            lastInteractionTime = now;
            isShaken = false;
            wokeByShake = false;
            isBlinking = false;

            autoLookX = constrain((pt.x - 120) * 0.18f, -18.0f, 18.0f);
            autoLookY = constrain((pt.y - 140) * 0.14f, -12.0f, 12.0f);
            gazeLockedToTouch = true;
            gazeLockUntil = now + 1800;

            if (now - lastTapTime < 1400) {
                tapCombo++;
            } else {
                tapCombo = 1;
            }
            lastTapTime = now;

            if (isPetAsleepOrDrowsy()) {
                if (isNightBedtime()) {
                    // Woken up during night bedtime (18:00-08:00) -> ANGRY!
                    petMood = constrain(petMood - 18, 0, 100);
                    CompanionUI::setPetExpression(PET_GRUMPY);
                } else {
                    if (tapCombo >= 2) {
                        petMood = constrain(petMood - 10, 0, 100);
                        CompanionUI::setPetExpression(PET_SURPRISED);
                    } else {
                        CompanionUI::setPetExpression(PET_CURIOUS);
                    }
                }
            } else {
                if (tapCombo == 1) {
                    if (petMood >= 82) {
                        CompanionUI::setPetExpression(PET_HAPPY);
                    } else {
                        petMood = constrain(petMood + 3, 0, 100);
                        CompanionUI::setPetExpression(PET_CURIOUS);
                    }
                } else if (tapCombo == 2) {
                    CompanionUI::setPetExpression(PET_SURPRISED);
                } else {
                    petMood = constrain(petMood - 12, 0, 100);
                    CompanionUI::setPetExpression(PET_GRUMPY);
                }
            }
            BLEManager::sendEvent("tap", petMood, CompanionUI::getExpressionName(currentExpression), tapCombo);
        }
    } else if (code == LV_EVENT_PRESS_LOST) {
        isRubbing = false;
    }
}

// Moon phase calculation: 0 = New Moon, 4 = Full Moon, 7 = Waning Crescent
static int calculateMoonPhase(int year, int month, int day) {
    if (month < 3) {
        year--;
        month += 12;
    }
    ++month;
    int c = (int)(365.25f * year);
    int e = (int)(30.6f * month);
    float jd = c + e + day - 694039.09f;
    jd /= 29.5305882f;
    int b = (int)jd;
    jd -= b;
    return (int)(jd * 8.0f + 0.5f) & 7;
}

void CompanionUI::updateCelestialOrb() {
    if (!celestial_sky) return;

    bool isDay = lastEnv.isDay;
    const char* cond = lastEnv.condition;
    bool isRain = (strstr(cond, "Rain") != nullptr || strstr(cond, "Showers") != nullptr || strstr(cond, "Drizzle") != nullptr);
    bool isCloudy = (strstr(cond, "Cloud") != nullptr || strstr(cond, "Overcast") != nullptr || strstr(cond, "Fog") != nullptr || isRain);

    if (isDay) {
        // Daytime sky: Soft azure blue
        lv_obj_set_style_bg_color(celestial_sky, lv_color_hex(isRain ? 0x1E293B : (isCloudy ? 0x475569 : 0x0284C7)), 0);

        // Hide night elements
        if (moon_disc) lv_obj_add_flag(moon_disc, LV_OBJ_FLAG_HIDDEN);
        if (moon_shadow) lv_obj_add_flag(moon_shadow, LV_OBJ_FLAG_HIDDEN);
        for (int i = 0; i < 4; i++) {
            if (stars[i]) lv_obj_add_flag(stars[i], LV_OBJ_FLAG_HIDDEN);
        }

        // Show Sun disc & rays
        if (sun_disc) lv_obj_clear_flag(sun_disc, LV_OBJ_FLAG_HIDDEN);
        for (int i = 0; i < 4; i++) {
            if (sun_corona[i]) {
                if (isCloudy) lv_obj_add_flag(sun_corona[i], LV_OBJ_FLAG_HIDDEN);
                else lv_obj_clear_flag(sun_corona[i], LV_OBJ_FLAG_HIDDEN);
            }
        }

        // Clouds & Rain
        if (cloud_front) {
            if (isCloudy) lv_obj_clear_flag(cloud_front, LV_OBJ_FLAG_HIDDEN);
            else lv_obj_add_flag(cloud_front, LV_OBJ_FLAG_HIDDEN);
        }
        if (cloud_puff) {
            if (isCloudy) lv_obj_clear_flag(cloud_puff, LV_OBJ_FLAG_HIDDEN);
            else lv_obj_add_flag(cloud_puff, LV_OBJ_FLAG_HIDDEN);
        }
        for (int i = 0; i < 3; i++) {
            if (rain_lines[i]) {
                if (isRain) lv_obj_clear_flag(rain_lines[i], LV_OBJ_FLAG_HIDDEN);
                else lv_obj_add_flag(rain_lines[i], LV_OBJ_FLAG_HIDDEN);
            }
        }
    } else {
        // Night sky: Deep starry space
        lv_obj_set_style_bg_color(celestial_sky, lv_color_hex(0x080E1B), 0);

        // Hide Sun & rays
        if (sun_disc) lv_obj_add_flag(sun_disc, LV_OBJ_FLAG_HIDDEN);
        for (int i = 0; i < 4; i++) {
            if (sun_corona[i]) lv_obj_add_flag(sun_corona[i], LV_OBJ_FLAG_HIDDEN);
        }

        // Show stars & Moon
        for (int i = 0; i < 4; i++) {
            if (stars[i]) lv_obj_clear_flag(stars[i], LV_OBJ_FLAG_HIDDEN);
        }
        if (moon_disc) lv_obj_clear_flag(moon_disc, LV_OBJ_FLAG_HIDDEN);
        if (moon_shadow) lv_obj_clear_flag(moon_shadow, LV_OBJ_FLAG_HIDDEN);

        // Clouds / Rain at night
        if (cloud_front) {
            if (isCloudy) lv_obj_clear_flag(cloud_front, LV_OBJ_FLAG_HIDDEN);
            else lv_obj_add_flag(cloud_front, LV_OBJ_FLAG_HIDDEN);
        }
        if (cloud_puff) {
            if (isCloudy) lv_obj_clear_flag(cloud_puff, LV_OBJ_FLAG_HIDDEN);
            else lv_obj_add_flag(cloud_puff, LV_OBJ_FLAG_HIDDEN);
        }
        for (int i = 0; i < 3; i++) {
            if (rain_lines[i]) {
                if (isRain) lv_obj_clear_flag(rain_lines[i], LV_OBJ_FLAG_HIDDEN);
                else lv_obj_add_flag(rain_lines[i], LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
}

static void btn_zoom_out_cb(lv_event_t * e) {
    if (radarRangeIdx < numRadarRanges - 1) {
        radarRangeIdx++;
        CompanionUI::updateRadarDisplay();
    }
}

static void btn_zoom_in_cb(lv_event_t * e) {
    if (radarRangeIdx > 0) {
        radarRangeIdx--;
        CompanionUI::updateRadarDisplay();
    }
}

static void zoom_cycle_cb(lv_event_t * e) {
    radarRangeIdx = (radarRangeIdx + 1) % numRadarRanges;
    CompanionUI::updateRadarDisplay();
}

static void btn_close_flight_cb(lv_event_t * e) {
    selectedFlightIdx = -1;
    if (card_flight) lv_obj_add_flag(card_flight, LV_OBJ_FLAG_HIDDEN);
    CompanionUI::updateRadarDisplay();
}

static void card_flight_click_cb(lv_event_t * e) {
    if (currentRadarFlightCount > 0) {
        if (selectedFlightIdx < 0) selectedFlightIdx = 0;
        else selectedFlightIdx = (selectedFlightIdx + 1) % currentRadarFlightCount;
        CompanionUI::updateRadarDisplay();
    }
}

static void radar_scope_click_cb(lv_event_t * e) {
    lv_indev_t * indev = lv_indev_get_act();
    if (!indev) return;
    lv_point_t pt;
    lv_indev_get_point(indev, &pt);

    int clickedIdx = -1;
    float bestDist = 32.0f; // 32px touch tolerance

    for (int i = 0; i < currentRadarFlightCount; i++) {
        if (radar_blips[i] && !lv_obj_has_flag(radar_blips[i], LV_OBJ_FLAG_HIDDEN)) {
            lv_area_t blip_area;
            lv_obj_get_coords(radar_blips[i], &blip_area);
            int bX = (blip_area.x1 + blip_area.x2) / 2;
            int bY = (blip_area.y1 + blip_area.y2) / 2;
            float dist = sqrtf((pt.x - bX)*(pt.x - bX) + (pt.y - bY)*(pt.y - bY));
            if (dist < bestDist) {
                bestDist = dist;
                clickedIdx = i;
            }
        }
    }

    if (clickedIdx >= 0) {
        selectedFlightIdx = clickedIdx;
        CompanionUI::updateRadarDisplay();
    } else {
        if (selectedFlightIdx >= 0) {
            // Dismiss flight card on tapping empty space
            selectedFlightIdx = -1;
            CompanionUI::updateRadarDisplay();
        } else if (currentRadarFlightCount > 0) {
            // Select first flight if none was open
            selectedFlightIdx = 0;
            CompanionUI::updateRadarDisplay();
        }
    }
}

void CompanionUI::buildRadarTab(lv_obj_t *parent) {
    lv_obj_set_style_bg_color(parent, lv_color_hex(0x060C14), 0);
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);

    // ==========================================
    // 1. TOP HEADER BAR: [-] | RNG: XXKM | [+] | TGT: N
    // ==========================================
    lv_obj_t *top_bar = lv_obj_create(parent);
    lv_obj_set_size(top_bar, 228, 26);
    lv_obj_align(top_bar, LV_ALIGN_TOP_MID, 0, 3);
    lv_obj_set_style_bg_color(top_bar, lv_color_hex(0x0B1522), 0);
    lv_obj_set_style_border_color(top_bar, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_border_width(top_bar, 1, 0);
    lv_obj_set_style_radius(top_bar, 6, 0);
    lv_obj_set_style_pad_all(top_bar, 1, 0);
    lv_obj_clear_flag(top_bar, LV_OBJ_FLAG_SCROLLABLE);

    // Zoom OUT Button [-]
    btn_zoom_out = lv_btn_create(top_bar);
    lv_obj_set_size(btn_zoom_out, 34, 22);
    lv_obj_align(btn_zoom_out, LV_ALIGN_LEFT_MID, 2, 0);
    lv_obj_set_style_bg_color(btn_zoom_out, lv_color_hex(0x064E3B), 0);
    lv_obj_set_style_border_color(btn_zoom_out, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_border_width(btn_zoom_out, 1, 0);
    lv_obj_set_style_radius(btn_zoom_out, 4, 0);
    lv_obj_set_style_pad_all(btn_zoom_out, 0, 0);
    lv_obj_add_event_cb(btn_zoom_out, btn_zoom_out_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lbl_minus = lv_label_create(btn_zoom_out);
    lv_label_set_text(lbl_minus, "-");
    lv_obj_set_style_text_font(lbl_minus, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_minus, lv_color_hex(0x34D399), 0);
    lv_obj_align(lbl_minus, LV_ALIGN_CENTER, 0, -1);

    // Radius / Range Header Text (Clickable to cycle)
    lbl_radar_hdr = lv_label_create(top_bar);
    lv_label_set_text(lbl_radar_hdr, "RNG: 50KM");
    lv_obj_set_style_text_font(lbl_radar_hdr, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_radar_hdr, lv_color_hex(0x00F0FF), 0);
    lv_obj_align(lbl_radar_hdr, LV_ALIGN_LEFT_MID, 40, 0);
    lv_obj_add_flag(lbl_radar_hdr, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(lbl_radar_hdr, zoom_cycle_cb, LV_EVENT_CLICKED, NULL);

    // Zoom IN Button [+]
    btn_zoom_in = lv_btn_create(top_bar);
    lv_obj_set_size(btn_zoom_in, 34, 22);
    lv_obj_align(btn_zoom_in, LV_ALIGN_LEFT_MID, 118, 0);
    lv_obj_set_style_bg_color(btn_zoom_in, lv_color_hex(0x064E3B), 0);
    lv_obj_set_style_border_color(btn_zoom_in, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_border_width(btn_zoom_in, 1, 0);
    lv_obj_set_style_radius(btn_zoom_in, 4, 0);
    lv_obj_set_style_pad_all(btn_zoom_in, 0, 0);
    lv_obj_add_event_cb(btn_zoom_in, btn_zoom_in_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lbl_plus = lv_label_create(btn_zoom_in);
    lv_label_set_text(lbl_plus, "+");
    lv_obj_set_style_text_font(lbl_plus, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_plus, lv_color_hex(0x34D399), 0);
    lv_obj_align(lbl_plus, LV_ALIGN_CENTER, 0, -1);

    // Target Count
    lbl_radar_target_cnt = lv_label_create(top_bar);
    lv_label_set_text(lbl_radar_target_cnt, "TGT: 4");
    lv_obj_set_style_text_font(lbl_radar_target_cnt, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_radar_target_cnt, lv_color_hex(0x10B981), 0);
    lv_obj_align(lbl_radar_target_cnt, LV_ALIGN_RIGHT_MID, -6, 0);

    // ==========================================
    // 2. CENTER CIRCULAR RADAR SCOPE (206x206, Maximized!)
    // ==========================================
    radar_scope = lv_btn_create(parent);
    lv_obj_set_size(radar_scope, 206, 206);
    lv_obj_align(radar_scope, LV_ALIGN_TOP_MID, 0, 32);
    lv_obj_set_style_bg_color(radar_scope, lv_color_hex(0x03120C), 0);
    lv_obj_set_style_border_color(radar_scope, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_border_width(radar_scope, 2, 0);
    lv_obj_set_style_radius(radar_scope, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_pad_all(radar_scope, 0, 0);
    lv_obj_set_style_clip_corner(radar_scope, true, 0);
    lv_obj_clear_flag(radar_scope, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(radar_scope, radar_scope_click_cb, LV_EVENT_CLICKED, NULL);

    // Concentric Range Rings (1/3 and 2/3 of radius)
    lv_obj_t *ring1 = lv_obj_create(radar_scope);
    lv_obj_set_size(ring1, 66, 66);
    lv_obj_align(ring1, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_radius(ring1, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(ring1, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(ring1, lv_color_hex(0x064E3B), 0);
    lv_obj_set_style_border_width(ring1, 1, 0);

    lv_obj_t *ring2 = lv_obj_create(radar_scope);
    lv_obj_set_size(ring2, 132, 132);
    lv_obj_align(ring2, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_radius(ring2, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(ring2, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(ring2, lv_color_hex(0x064E3B), 0);
    lv_obj_set_style_border_width(ring2, 1, 0);

    // Tactical Crosshairs
    lv_obj_t *ch_h = lv_obj_create(radar_scope);
    lv_obj_set_size(ch_h, 202, 1);
    lv_obj_align(ch_h, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(ch_h, lv_color_hex(0x064E3B), 0);
    lv_obj_set_style_border_width(ch_h, 0, 0);

    lv_obj_t *ch_v = lv_obj_create(radar_scope);
    lv_obj_set_size(ch_v, 1, 202);
    lv_obj_align(ch_v, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(ch_v, lv_color_hex(0x064E3B), 0);
    lv_obj_set_style_border_width(ch_v, 0, 0);

    // Geographic Contour Lines (Coastline, Continents, Seas - crisp square ends to prevent edge dots)
    line_levant = lv_line_create(radar_scope);
    lv_obj_set_style_line_width(line_levant, 2, 0);
    lv_obj_set_style_line_color(line_levant, lv_color_hex(0x0F766E), 0);
    lv_obj_set_style_line_rounded(line_levant, false, 0);

    line_cyprus = lv_line_create(radar_scope);
    lv_obj_set_style_line_width(line_cyprus, 2, 0);
    lv_obj_set_style_line_color(line_cyprus, lv_color_hex(0x0F766E), 0);
    lv_obj_set_style_line_rounded(line_cyprus, false, 0);

    line_deadsea = lv_line_create(radar_scope);
    lv_obj_set_style_line_width(line_deadsea, 2, 0);
    lv_obj_set_style_line_color(line_deadsea, lv_color_hex(0x0284C7), 0);
    lv_obj_set_style_line_rounded(line_deadsea, false, 0);

    line_kinneret = lv_line_create(radar_scope);
    lv_obj_set_style_line_width(line_kinneret, 2, 0);
    lv_obj_set_style_line_color(line_kinneret, lv_color_hex(0x0284C7), 0);
    lv_obj_set_style_line_rounded(line_kinneret, false, 0);

    line_redsea = lv_line_create(radar_scope);
    lv_obj_set_style_line_width(line_redsea, 2, 0);
    lv_obj_set_style_line_color(line_redsea, lv_color_hex(0x0F766E), 0);
    lv_obj_set_style_line_rounded(line_redsea, false, 0);

    // Compass Cardinal Marker: North
    lv_obj_t *lbl_n = lv_label_create(radar_scope);
    lv_label_set_text(lbl_n, "N");
    lv_obj_set_style_text_font(lbl_n, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_n, lv_color_hex(0x10B981), 0);
    lv_obj_align(lbl_n, LV_ALIGN_TOP_MID, 0, 2);

    // Center Home Station Dot (Base)
    lv_obj_t *base_dot = lv_obj_create(radar_scope);
    lv_obj_set_size(base_dot, 6, 6);
    lv_obj_align(base_dot, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_radius(base_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(base_dot, lv_color_hex(0x34D399), 0);
    lv_obj_set_style_border_width(base_dot, 0, 0);

    // Rotating Radar Sweep Line
    radar_sweep_line = lv_line_create(radar_scope);
    sweep_points[0].x = 103; sweep_points[0].y = 103;
    sweep_points[1].x = 103; sweep_points[1].y = 5;
    lv_line_set_points(radar_sweep_line, sweep_points, 2);
    lv_obj_set_style_line_width(radar_sweep_line, 2, 0);
    lv_obj_set_style_line_color(radar_sweep_line, lv_color_hex(0x34D399), 0);
    lv_obj_set_style_line_rounded(radar_sweep_line, true, 0);

    // Aircraft blip objects inside radar scope
    for (int i = 0; i < MAX_RADAR_FLIGHTS; i++) {
        radar_blips[i] = lv_line_create(radar_scope);
        for (int p = 0; p < 19; p++) {
            radar_plane_pts[i][p].x = 0;
            radar_plane_pts[i][p].y = 0;
        }
        lv_line_set_points(radar_blips[i], radar_plane_pts[i], 19);
        lv_obj_set_style_line_width(radar_blips[i], 2, 0);
        lv_obj_set_style_line_color(radar_blips[i], lv_color_hex(0x00F0FF), 0);
        lv_obj_set_style_line_rounded(radar_blips[i], true, 0);
        lv_obj_add_flag(radar_blips[i], LV_OBJ_FLAG_HIDDEN);

        radar_blip_labels[i] = lv_label_create(radar_scope);
        lv_label_set_text(radar_blip_labels[i], "");
        lv_obj_set_style_text_font(radar_blip_labels[i], &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(radar_blip_labels[i], lv_color_hex(0x38BDF8), 0);
        lv_obj_add_flag(radar_blip_labels[i], LV_OBJ_FLAG_HIDDEN);
    }

    // ==========================================
    // 3. FLOATING FLIGHT CARD (Hidden until a plane is tapped)
    // ==========================================
    card_flight = lv_btn_create(parent);
    lv_obj_set_size(card_flight, 226, 88);
    lv_obj_align(card_flight, LV_ALIGN_BOTTOM_MID, 0, -4);
    lv_obj_set_style_bg_color(card_flight, lv_color_hex(0x09141D), 0);
    lv_obj_set_style_bg_opa(card_flight, LV_OPA_90, 0);
    lv_obj_set_style_border_color(card_flight, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_border_width(card_flight, 1, 0);
    lv_obj_set_style_radius(card_flight, 8, 0);
    lv_obj_set_style_pad_all(card_flight, 3, 0);
    lv_obj_clear_flag(card_flight, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(card_flight, card_flight_click_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_flag(card_flight, LV_OBJ_FLAG_HIDDEN); // Hidden by default!

    // Row 1: Callsign (Left) | Badge | Close Button [X] (Right)
    lbl_flight_cs = lv_label_create(card_flight);
    lv_label_set_text(lbl_flight_cs, "ELY001");
    lv_obj_set_style_text_font(lbl_flight_cs, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lbl_flight_cs, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_pos(lbl_flight_cs, 8, 2);

    badge_adsb = lv_label_create(card_flight);
    lv_label_set_text(badge_adsb, "[ ADS-B ]");
    lv_obj_set_style_text_font(badge_adsb, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(badge_adsb, lv_color_hex(0x10B981), 0);
    lv_obj_align(badge_adsb, LV_ALIGN_TOP_RIGHT, -34, 4);

    btn_close_flight = lv_btn_create(card_flight);
    lv_obj_set_size(btn_close_flight, 26, 22);
    lv_obj_align(btn_close_flight, LV_ALIGN_TOP_RIGHT, -4, 2);
    lv_obj_set_style_bg_color(btn_close_flight, lv_color_hex(0x7F1D1D), 0);
    lv_obj_set_style_border_color(btn_close_flight, lv_color_hex(0xEF4444), 0);
    lv_obj_set_style_border_width(btn_close_flight, 1, 0);
    lv_obj_set_style_radius(btn_close_flight, 4, 0);
    lv_obj_set_style_pad_all(btn_close_flight, 0, 0);
    lv_obj_add_event_cb(btn_close_flight, btn_close_flight_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lbl_x = lv_label_create(btn_close_flight);
    lv_label_set_text(lbl_x, "X");
    lv_obj_set_style_text_font(lbl_x, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_x, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(lbl_x, LV_ALIGN_CENTER, 0, 0);

    // Row 2: Altitude | Speed
    lbl_flight_alt = lv_label_create(card_flight);
    lv_label_set_text(lbl_flight_alt, "ALT: 3,200 m");
    lv_obj_set_style_text_font(lbl_flight_alt, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_flight_alt, lv_color_hex(0x38BDF8), 0);
    lv_obj_set_pos(lbl_flight_alt, 8, 26);

    lbl_flight_spd = lv_label_create(card_flight);
    lv_label_set_text(lbl_flight_spd, "SPD: 540 km/h");
    lv_obj_set_style_text_font(lbl_flight_spd, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_flight_spd, lv_color_hex(0xF59E0B), 0);
    lv_obj_align(lbl_flight_spd, LV_ALIGN_TOP_RIGHT, -10, 26);

    // Row 3: Distance | Heading
    lbl_flight_dist = lv_label_create(card_flight);
    lv_label_set_text(lbl_flight_dist, "DIST: 21 km");
    lv_obj_set_style_text_font(lbl_flight_dist, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_flight_dist, lv_color_hex(0x34D399), 0);
    lv_obj_set_pos(lbl_flight_dist, 8, 46);

    lbl_flight_hdg = lv_label_create(card_flight);
    lv_label_set_text(lbl_flight_hdg, "HDG: 290 deg");
    lv_obj_set_style_text_font(lbl_flight_hdg, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_flight_hdg, lv_color_hex(0xE2E8F0), 0);
    lv_obj_align(lbl_flight_hdg, LV_ALIGN_TOP_RIGHT, -10, 46);

    // Row 4: Centered tap-to-cycle hint
    lv_obj_t *lbl_tap_hint = lv_label_create(card_flight);
    lv_label_set_text(lbl_tap_hint, "[ TAP TO CYCLE // X TO CLOSE ]");
    lv_obj_set_style_text_font(lbl_tap_hint, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lbl_tap_hint, lv_color_hex(0x64748B), 0);
    lv_obj_align(lbl_tap_hint, LV_ALIGN_BOTTOM_MID, 0, -2);
}

void CompanionUI::buildWatchTab(lv_obj_t *parent) {
    lv_obj_set_style_bg_color(parent, lv_color_hex(0x080B12), 0);
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);

    // ==========================================
    // 1. TOP SECTOR: WI-FI | CELESTIAL ORB | DATE
    // ==========================================

    // Top Left: Wi-Fi Graphical Tactical Badge
    btn_wifi = lv_btn_create(parent);
    lv_obj_set_size(btn_wifi, 82, 38);
    lv_obj_set_pos(btn_wifi, 6, 4);
    lv_obj_set_style_bg_color(btn_wifi, lv_color_hex(0x0E1422), 0);
    lv_obj_set_style_border_color(btn_wifi, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_border_width(btn_wifi, 1, 0);
    lv_obj_set_style_radius(btn_wifi, 6, 0);
    lv_obj_set_style_pad_all(btn_wifi, 2, 0);
    lv_obj_add_event_cb(btn_wifi, btn_wifi_cb, LV_EVENT_CLICKED, NULL);

    // Graphical 4-bar signal meter
    int barHeights[4] = {4, 7, 10, 13};
    for (int i = 0; i < 4; i++) {
        wifi_bars[i] = lv_obj_create(btn_wifi);
        lv_obj_set_size(wifi_bars[i], 3, barHeights[i]);
        lv_obj_set_pos(wifi_bars[i], 4 + i * 5, 18 - barHeights[i]);
        lv_obj_set_style_bg_color(wifi_bars[i], lv_color_hex(0x10B981), 0);
        lv_obj_set_style_border_width(wifi_bars[i], 0, 0);
        lv_obj_set_style_radius(wifi_bars[i], 1, 0);
    }

    lbl_wifi_ssid = lv_label_create(btn_wifi);
    lv_label_set_text(lbl_wifi_ssid, "WIFI");
    lv_obj_set_style_text_font(lbl_wifi_ssid, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_wifi_ssid, lv_color_hex(0xF8FAFC), 0);
    lv_obj_set_pos(lbl_wifi_ssid, 26, 4);

    lbl_wifi_state = lv_label_create(btn_wifi);
    lv_label_set_text(lbl_wifi_state, "ONLINE");
    lv_obj_set_style_text_font(lbl_wifi_state, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_wifi_state, lv_color_hex(0x10B981), 0);
    lv_obj_set_pos(lbl_wifi_state, 6, 18);

    // Top Center: Day-of-Week Card (cleanly aligned between Wi-Fi and Date)
    lv_obj_t *card_day = lv_obj_create(parent);
    lv_obj_set_size(card_day, 58, 38);
    lv_obj_set_pos(card_day, 92, 4);
    lv_obj_set_style_bg_color(card_day, lv_color_hex(0x0E1422), 0);
    lv_obj_set_style_border_color(card_day, lv_color_hex(0xB45309), 0);
    lv_obj_set_style_border_width(card_day, 1, 0);
    lv_obj_set_style_radius(card_day, 6, 0);
    lv_obj_set_style_pad_all(card_day, 2, 0);
    lv_obj_clear_flag(card_day, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *lbl_day_hdr = lv_label_create(card_day);
    lv_label_set_text(lbl_day_hdr, "DAY");
    lv_obj_set_style_text_font(lbl_day_hdr, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_day_hdr, lv_color_hex(0x94A3B8), 0);
    lv_obj_align(lbl_day_hdr, LV_ALIGN_TOP_MID, 0, -1);

    lbl_day_badge = lv_label_create(card_day);
    lv_label_set_text(lbl_day_badge, "MON");
    lv_obj_set_style_text_font(lbl_day_badge, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_day_badge, lv_color_hex(0xF59E0B), 0);
    lv_obj_align(lbl_day_badge, LV_ALIGN_BOTTOM_MID, 0, 1);

    // Top Right: Date Inset Plaque
    lv_obj_t *card_date = lv_obj_create(parent);
    lv_obj_set_size(card_date, 80, 38);
    lv_obj_set_pos(card_date, 154, 4);
    lv_obj_set_style_bg_color(card_date, lv_color_hex(0x0E1422), 0);
    lv_obj_set_style_border_color(card_date, lv_color_hex(0x475569), 0);
    lv_obj_set_style_border_width(card_date, 1, 0);
    lv_obj_set_style_radius(card_date, 6, 0);
    lv_obj_set_style_pad_all(card_date, 2, 0);
    lv_obj_clear_flag(card_date, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *lbl_date_hdr = lv_label_create(card_date);
    lv_label_set_text(lbl_date_hdr, "DATE");
    lv_obj_set_style_text_font(lbl_date_hdr, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_date_hdr, lv_color_hex(0x94A3B8), 0);
    lv_obj_align(lbl_date_hdr, LV_ALIGN_TOP_MID, 0, -1);

    lbl_date_month = lv_label_create(card_date);
    lv_label_set_text(lbl_date_month, "NOV 23");
    lv_obj_set_style_text_font(lbl_date_month, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_date_month, lv_color_hex(0xF8FAFC), 0);
    lv_obj_align(lbl_date_month, LV_ALIGN_BOTTOM_MID, 0, 1);

    // ==========================================
    // 2. TICKER BAR
    // ==========================================
    lv_obj_t *ticker_bar = lv_obj_create(parent);
    lv_obj_set_size(ticker_bar, 228, 18);
    lv_obj_set_pos(ticker_bar, 6, 46);
    lv_obj_set_style_bg_color(ticker_bar, lv_color_hex(0x0F1420), 0);
    lv_obj_set_style_border_color(ticker_bar, lv_color_hex(0x7F1D1D), 0);
    lv_obj_set_style_border_width(ticker_bar, 1, 0);
    lv_obj_set_style_radius(ticker_bar, 4, 0);
    lv_obj_set_style_pad_all(ticker_bar, 0, 0);
    lv_obj_clear_flag(ticker_bar, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *ticker_pip = lv_obj_create(ticker_bar);
    lv_obj_set_size(ticker_pip, 4, 16);
    lv_obj_align(ticker_pip, LV_ALIGN_LEFT_MID, 1, 0);
    lv_obj_set_style_bg_color(ticker_pip, lv_color_hex(0xEF4444), 0);
    lv_obj_set_style_border_width(ticker_pip, 0, 0);

    lbl_ticker = lv_label_create(ticker_bar);
    lv_label_set_text(lbl_ticker, "ENV: Tel Aviv // Online");
    lv_obj_set_style_text_font(lbl_ticker, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_ticker, lv_color_hex(0xE2E8F0), 0);
    lv_obj_align(lbl_ticker, LV_ALIGN_LEFT_MID, 10, 0);

    // ==========================================
    // 3. MAIN DIGITAL LCD TIME PLATE (CENTERED HH:MM + XXs)
    // ==========================================
    lv_obj_t *clock_plate = lv_obj_create(parent);
    lv_obj_set_size(clock_plate, 228, 54);
    lv_obj_set_pos(clock_plate, 6, 68);
    lv_obj_set_style_bg_color(clock_plate, lv_color_hex(0x0C101A), 0);
    lv_obj_set_style_border_color(clock_plate, lv_color_hex(0x1E293B), 0);
    lv_obj_set_style_border_width(clock_plate, 1, 0);
    lv_obj_set_style_radius(clock_plate, 6, 0);
    lv_obj_set_style_pad_all(clock_plate, 2, 0);
    lv_obj_clear_flag(clock_plate, LV_OBJ_FLAG_SCROLLABLE);

    // Subtle accent trim
    lv_obj_t *plate_accent1 = lv_obj_create(clock_plate);
    lv_obj_set_size(plate_accent1, 14, 2);
    lv_obj_set_pos(plate_accent1, 2, 2);
    lv_obj_set_style_bg_color(plate_accent1, lv_color_hex(0xEF4444), 0);
    lv_obj_set_style_border_width(plate_accent1, 0, 0);

    // Centered flex row holding HH:MM + XXs in matching white!
    lv_obj_t *clock_row = lv_obj_create(clock_plate);
    lv_obj_set_size(clock_row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(clock_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(clock_row, 0, 0);
    lv_obj_set_style_pad_all(clock_row, 0, 0);
    lv_obj_set_style_pad_column(clock_row, 5, 0);
    lv_obj_set_flex_flow(clock_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(clock_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(clock_row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(clock_row, LV_ALIGN_CENTER, 0, 0);

    // 24-Hour Digital Clock (Montserrat 36, White)
    lbl_clock = lv_label_create(clock_row);
    lv_label_set_text(lbl_clock, "23:32");
    lv_obj_set_style_text_font(lbl_clock, &lv_font_montserrat_36, 0);
    lv_obj_set_style_text_color(lbl_clock, lv_color_hex(0xFFFFFF), 0);

    // Seconds right next to minutes in matching white (e.g. "00")
    lbl_clock_sec = lv_label_create(clock_row);
    lv_label_set_text(lbl_clock_sec, "00");
    lv_obj_set_style_text_font(lbl_clock_sec, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lbl_clock_sec, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_pad_bottom(lbl_clock_sec, 4, 0);

    // ==========================================
    // 4. ENVIRONMENTAL TELEMETRY PANELS
    // ==========================================

    // Left Panel: Weather & Solar System
    lv_obj_t *panel_left = lv_obj_create(parent);
    lv_obj_set_size(panel_left, 110, 80);
    lv_obj_set_pos(panel_left, 6, 126);
    lv_obj_set_style_bg_color(panel_left, lv_color_hex(0x0C101A), 0);
    lv_obj_set_style_border_color(panel_left, lv_color_hex(0x1E293B), 0);
    lv_obj_set_style_border_width(panel_left, 1, 0);
    lv_obj_set_style_radius(panel_left, 6, 0);
    lv_obj_set_style_pad_all(panel_left, 3, 0);
    lv_obj_clear_flag(panel_left, LV_OBJ_FLAG_SCROLLABLE);

    lbl_env_cond = lv_label_create(panel_left);
    lv_label_set_text(lbl_env_cond, "COND: Clear");
    lv_obj_set_style_text_font(lbl_env_cond, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_env_cond, lv_color_hex(0x38BDF8), 0);
    lv_obj_set_pos(lbl_env_cond, 6, 2);

    lbl_env_rise = lv_label_create(panel_left);
    lv_label_set_text(lbl_env_rise, "RISE: 06:12");
    lv_obj_set_style_text_font(lbl_env_rise, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_env_rise, lv_color_hex(0xF59E0B), 0);
    lv_obj_set_pos(lbl_env_rise, 6, 20);

    lbl_env_set = lv_label_create(panel_left);
    lv_label_set_text(lbl_env_set, "SET:  16:44");
    lv_obj_set_style_text_font(lbl_env_set, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_env_set, lv_color_hex(0xFB923C), 0);
    lv_obj_set_pos(lbl_env_set, 6, 38);

    lbl_env_wind = lv_label_create(panel_left);
    lv_label_set_text(lbl_env_wind, "WIND: 8 km/h");
    lv_obj_set_style_text_font(lbl_env_wind, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_env_wind, lv_color_hex(0xE2E8F0), 0);
    lv_obj_set_pos(lbl_env_wind, 6, 56);

    // Right Panel: Atmosphere & Earth Metrics
    lv_obj_t *panel_right = lv_obj_create(parent);
    lv_obj_set_size(panel_right, 112, 80);
    lv_obj_set_pos(panel_right, 122, 126);
    lv_obj_set_style_bg_color(panel_right, lv_color_hex(0x0C101A), 0);
    lv_obj_set_style_border_color(panel_right, lv_color_hex(0x1E293B), 0);
    lv_obj_set_style_border_width(panel_right, 1, 0);
    lv_obj_set_style_radius(panel_right, 6, 0);
    lv_obj_set_style_pad_all(panel_right, 3, 0);
    lv_obj_clear_flag(panel_right, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *lbl_thdr = lv_label_create(panel_right);
    lv_label_set_text(lbl_thdr, "TEMP");
    lv_obj_set_style_text_font(lbl_thdr, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_thdr, lv_color_hex(0x94A3B8), 0);
    lv_obj_set_pos(lbl_thdr, 6, 4);

    lbl_env_temp = lv_label_create(panel_right);
    lv_label_set_text(lbl_env_temp, "17°");
    lv_obj_set_style_text_font(lbl_env_temp, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lbl_env_temp, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_pos(lbl_env_temp, 52, 1);

    lbl_env_hum = lv_label_create(panel_right);
    lv_label_set_text(lbl_env_hum, "HUM:  55%");
    lv_obj_set_style_text_font(lbl_env_hum, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_env_hum, lv_color_hex(0x38BDF8), 0);
    lv_obj_set_pos(lbl_env_hum, 6, 26);

    lbl_env_pres = lv_label_create(panel_right);
    lv_label_set_text(lbl_env_pres, "PRES: 1018hPa");
    lv_obj_set_style_text_font(lbl_env_pres, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_env_pres, lv_color_hex(0xF59E0B), 0);
    lv_obj_set_pos(lbl_env_pres, 6, 44);

    lbl_env_tilt = lv_label_create(panel_right);
    lv_label_set_text(lbl_env_tilt, "TILT: +0 deg");
    lv_obj_set_style_text_font(lbl_env_tilt, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_env_tilt, lv_color_hex(0x10B981), 0);
    lv_obj_set_pos(lbl_env_tilt, 6, 60);

    // ==========================================
    // 5. BOTTOM SECTOR: MINI ROBOT VISOR & DAY PLAQUE & BATTERY
    // ==========================================

    // Left: Graphical Battery Module
    lv_obj_t *bat_card = lv_obj_create(parent);
    lv_obj_set_size(bat_card, 52, 46);
    lv_obj_set_pos(bat_card, 6, 212);
    lv_obj_set_style_bg_color(bat_card, lv_color_hex(0x0C101A), 0);
    lv_obj_set_style_border_color(bat_card, lv_color_hex(0x1E293B), 0);
    lv_obj_set_style_border_width(bat_card, 1, 0);
    lv_obj_set_style_radius(bat_card, 6, 0);
    lv_obj_set_style_pad_all(bat_card, 2, 0);
    lv_obj_clear_flag(bat_card, LV_OBJ_FLAG_SCROLLABLE);

    // Battery Shell (Horizontal graphical body)
    lv_obj_t *bat_shell = lv_obj_create(bat_card);
    lv_obj_set_size(bat_shell, 36, 16);
    lv_obj_set_pos(bat_shell, 4, 5);
    lv_obj_set_style_bg_color(bat_shell, lv_color_hex(0x090D16), 0);
    lv_obj_set_style_border_color(bat_shell, lv_color_hex(0x94A3B8), 0);
    lv_obj_set_style_border_width(bat_shell, 2, 0);
    lv_obj_set_style_radius(bat_shell, 3, 0);
    lv_obj_set_style_pad_all(bat_shell, 0, 0);
    lv_obj_clear_flag(bat_shell, LV_OBJ_FLAG_SCROLLABLE);

    // Positive terminal cap
    lv_obj_t *bat_cap = lv_obj_create(bat_card);
    lv_obj_set_size(bat_cap, 3, 8);
    lv_obj_set_pos(bat_cap, 40, 9);
    lv_obj_set_style_bg_color(bat_cap, lv_color_hex(0x94A3B8), 0);
    lv_obj_set_style_border_width(bat_cap, 0, 0);
    lv_obj_set_style_radius(bat_cap, 1, 0);

    // Battery Fill (Fills dynamically up to 32px width)
    bat_fill = lv_obj_create(bat_shell);
    lv_obj_set_size(bat_fill, 24, 12);
    lv_obj_set_pos(bat_fill, 0, 0);
    lv_obj_set_style_bg_color(bat_fill, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_border_width(bat_fill, 0, 0);
    lv_obj_set_style_radius(bat_fill, 1, 0);

    // Bright Yellow Charging Bolt inside battery shell (shown when charging)
    lbl_bat_bolt = lv_label_create(bat_shell);
    lv_label_set_text(lbl_bat_bolt, LV_SYMBOL_CHARGE);
    lv_obj_set_style_text_font(lbl_bat_bolt, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_bat_bolt, lv_color_hex(0xFDE047), 0);
    lv_obj_align(lbl_bat_bolt, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(lbl_bat_bolt, LV_OBJ_FLAG_HIDDEN);

    lbl_bat_pct = lv_label_create(bat_card);
    lv_label_set_text(lbl_bat_pct, "79%");
    lv_obj_set_style_text_font(lbl_bat_pct, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_bat_pct, lv_color_hex(0x10B981), 0);
    lv_obj_align(lbl_bat_pct, LV_ALIGN_BOTTOM_MID, 0, -2);

    // Center: Dynamic Weather / Celestial Sky Display (Sun / Moon / Clouds / Rain)
    watch_pet_eye_l = nullptr;
    watch_pet_eye_r = nullptr;
    watch_pet_pupil_l = nullptr;
    watch_pet_pupil_r = nullptr;

    lv_obj_t *center_crest = lv_obj_create(parent);
    lv_obj_set_size(center_crest, 92, 46);
    lv_obj_set_pos(center_crest, 62, 212);
    lv_obj_set_style_bg_color(center_crest, lv_color_hex(0x0C101A), 0);
    lv_obj_set_style_border_color(center_crest, lv_color_hex(0x334155), 0);
    lv_obj_set_style_border_width(center_crest, 1, 0);
    lv_obj_set_style_radius(center_crest, 6, 0);
    lv_obj_set_style_pad_all(center_crest, 3, 0);
    lv_obj_clear_flag(center_crest, LV_OBJ_FLAG_SCROLLABLE);

    // Sky Container (84 x 38)
    celestial_sky = lv_obj_create(center_crest);
    lv_obj_set_size(celestial_sky, 84, 38);
    lv_obj_align(celestial_sky, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_radius(celestial_sky, 5, 0);
    lv_obj_set_style_bg_color(celestial_sky, lv_color_hex(0x080E1B), 0);
    lv_obj_set_style_border_width(celestial_sky, 0, 0);
    lv_obj_set_style_clip_corner(celestial_sky, true, 0);
    lv_obj_clear_flag(celestial_sky, LV_OBJ_FLAG_SCROLLABLE);

    // Stars (spread cleanly across the night sky)
    int starCoords[4][2] = {{10, 7}, {20, 26}, {64, 7}, {74, 24}};
    for (int i = 0; i < 4; i++) {
        stars[i] = lv_obj_create(celestial_sky);
        lv_obj_set_size(stars[i], 2, 2);
        lv_obj_set_pos(stars[i], starCoords[i][0], starCoords[i][1]);
        lv_obj_set_style_bg_color(stars[i], lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_border_width(stars[i], 0, 0);
    }

    // Moon disc & craters
    moon_disc = lv_obj_create(celestial_sky);
    lv_obj_set_size(moon_disc, 24, 24);
    lv_obj_align(moon_disc, LV_ALIGN_CENTER, 0, -1);
    lv_obj_set_style_radius(moon_disc, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(moon_disc, lv_color_hex(0xFEF08A), 0);
    lv_obj_set_style_border_width(moon_disc, 0, 0);

    moon_craters[0] = lv_obj_create(moon_disc);
    lv_obj_set_size(moon_craters[0], 5, 5);
    lv_obj_set_pos(moon_craters[0], 4, 5);
    lv_obj_set_style_radius(moon_craters[0], LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(moon_craters[0], lv_color_hex(0xCA8A04), 0);
    lv_obj_set_style_border_width(moon_craters[0], 0, 0);

    moon_craters[1] = lv_obj_create(moon_disc);
    lv_obj_set_size(moon_craters[1], 4, 4);
    lv_obj_set_pos(moon_craters[1], 13, 12);
    lv_obj_set_style_radius(moon_craters[1], LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(moon_craters[1], lv_color_hex(0xA16207), 0);
    lv_obj_set_style_border_width(moon_craters[1], 0, 0);

    moon_shadow = lv_obj_create(celestial_sky);
    lv_obj_set_size(moon_shadow, 24, 24);
    lv_obj_set_pos(moon_shadow, 20, 6);
    lv_obj_set_style_radius(moon_shadow, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(moon_shadow, lv_color_hex(0x080E1B), 0);
    lv_obj_set_style_bg_opa(moon_shadow, LV_OPA_80, 0);
    lv_obj_set_style_border_width(moon_shadow, 0, 0);

    // Sun disc & corona rays
    sun_disc = lv_obj_create(celestial_sky);
    lv_obj_set_size(sun_disc, 20, 20);
    lv_obj_align(sun_disc, LV_ALIGN_CENTER, 0, -1);
    lv_obj_set_style_radius(sun_disc, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(sun_disc, lv_color_hex(0xFBBF24), 0);
    lv_obj_set_style_border_width(sun_disc, 0, 0);
    lv_obj_add_flag(sun_disc, LV_OBJ_FLAG_HIDDEN);

    int rayOffsets[4][2] = {{0, -13}, {0, 12}, {-13, -1}, {13, -1}};
    for (int i = 0; i < 4; i++) {
        sun_corona[i] = lv_obj_create(celestial_sky);
        lv_obj_set_size(sun_corona[i], (i < 2) ? 2 : 5, (i < 2) ? 5 : 2);
        lv_obj_align(sun_corona[i], LV_ALIGN_CENTER, rayOffsets[i][0], rayOffsets[i][1]);
        lv_obj_set_style_bg_color(sun_corona[i], lv_color_hex(0xF59E0B), 0);
        lv_obj_set_style_border_width(sun_corona[i], 0, 0);
        lv_obj_add_flag(sun_corona[i], LV_OBJ_FLAG_HIDDEN);
    }

    // Fluffy two-part Cloud overlay
    cloud_puff = lv_obj_create(celestial_sky);
    lv_obj_set_size(cloud_puff, 20, 14);
    lv_obj_align(cloud_puff, LV_ALIGN_BOTTOM_MID, -4, -9);
    lv_obj_set_style_radius(cloud_puff, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(cloud_puff, lv_color_hex(0xE2E8F0), 0);
    lv_obj_set_style_border_width(cloud_puff, 0, 0);
    lv_obj_add_flag(cloud_puff, LV_OBJ_FLAG_HIDDEN);

    cloud_front = lv_obj_create(celestial_sky);
    lv_obj_set_size(cloud_front, 40, 13);
    lv_obj_align(cloud_front, LV_ALIGN_BOTTOM_MID, 0, -5);
    lv_obj_set_style_radius(cloud_front, 7, 0);
    lv_obj_set_style_bg_color(cloud_front, lv_color_hex(0xCBD5E1), 0);
    lv_obj_set_style_border_width(cloud_front, 0, 0);
    lv_obj_add_flag(cloud_front, LV_OBJ_FLAG_HIDDEN);

    // Rain streaks underneath cloud
    for (int i = 0; i < 3; i++) {
        rain_lines[i] = lv_obj_create(celestial_sky);
        lv_obj_set_size(rain_lines[i], 2, 6);
        lv_obj_set_pos(rain_lines[i], 30 + i * 11, 30);
        lv_obj_set_style_bg_color(rain_lines[i], lv_color_hex(0x38BDF8), 0);
        lv_obj_set_style_border_width(rain_lines[i], 0, 0);
        lv_obj_set_style_radius(rain_lines[i], 1, 0);
        lv_obj_add_flag(rain_lines[i], LV_OBJ_FLAG_HIDDEN);
    }

    // Right: Wider City / GPS Location Plate (76px wide so "REHOVOT" fits comfortably!)
    lv_obj_t *loc_card = lv_obj_create(parent);
    lv_obj_set_size(loc_card, 76, 46);
    lv_obj_set_pos(loc_card, 158, 212);
    lv_obj_set_style_bg_color(loc_card, lv_color_hex(0x0C101A), 0);
    lv_obj_set_style_border_color(loc_card, lv_color_hex(0x1E293B), 0);
    lv_obj_set_style_border_width(loc_card, 1, 0);
    lv_obj_set_style_radius(loc_card, 6, 0);
    lv_obj_set_style_pad_all(loc_card, 2, 0);
    lv_obj_clear_flag(loc_card, LV_OBJ_FLAG_SCROLLABLE);

    lbl_loctitle = lv_label_create(loc_card);
    lv_label_set_text(lbl_loctitle, "LOC");
    lv_obj_set_width(lbl_loctitle, 70);
    lv_label_set_long_mode(lbl_loctitle, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_text_align(lbl_loctitle, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(lbl_loctitle, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_loctitle, lv_color_hex(0x94A3B8), 0);
    lv_obj_align(lbl_loctitle, LV_ALIGN_TOP_MID, 0, 2);

    lbl_cityname = lv_label_create(loc_card);
    lv_label_set_text(lbl_cityname, "TLV");
    lv_obj_set_width(lbl_cityname, 70);
    lv_label_set_long_mode(lbl_cityname, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_text_align(lbl_cityname, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(lbl_cityname, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_cityname, lv_color_hex(0x38BDF8), 0);
    lv_obj_align(lbl_cityname, LV_ALIGN_BOTTOM_MID, 0, -4);
}

// ==========================================
// 6. FULL-SCREEN DESK PET TAB (Pixel-Matrix LED Face)
// ==========================================
static inline void petCanvasClear(uint16_t bg565) {
    if (!pet_canvas_buf) return;
    int total = PET_CANVAS_W * PET_CANVAS_H;
    for (int i = 0; i < total; i++) {
        pet_canvas_buf[i].full = bg565;
    }
}

static inline void petDrawCell(int col, int row, lv_color_t col565) {
    if (!pet_canvas_buf || col < 0 || col >= PET_GRID_W || row < 0 || row >= PET_GRID_H) return;
    int x0 = col * PET_CELL + 1;
    int y0 = row * PET_CELL + 1;
    uint16_t raw = col565.full;
    for (int y = y0; y < y0 + (PET_CELL - 2); y++) {
        lv_color_t *line = &pet_canvas_buf[y * PET_CANVAS_W + x0];
        for (int x = 0; x < (PET_CELL - 2); x++) {
            line[x].full = raw;
        }
    }
}

// Rounded pixel-art eye with moving dark pupil cutout (matches concept art!)
// lidMode: 0=open, 1=angry(\ /), 2=sad(/ \), 3=flat-top(bored/sleepy)
static void petDrawRoundEye(float cx, float cy, float rx, float ry,
                            float pupDx, float pupDy, float pupR,
                            lv_color_t coreCol, lv_color_t edgeCol,
                            int lidMode, float lidParam, bool isRightEye) {
    int xMin = max(0, (int)floorf(cx - rx - 1));
    int xMax = min(PET_GRID_W - 1, (int)ceilf(cx + rx + 1));
    int yMin = max(0, (int)floorf(cy - ry - 1));
    int yMax = min(PET_GRID_H - 1, (int)ceilf(cy + ry + 1));

    float px = cx + pupDx;
    float py = cy + pupDy;

    for (int r = yMin; r <= yMax; r++) {
        for (int c = xMin; c <= xMax; c++) {
            float dx = (c - cx) / rx;
            float dy = (r - cy) / ry;
            float d2 = dx * dx + dy * dy;
            if (d2 > 1.02f) continue;

            // Eyelid masks
            if (lidMode == 1) {
                // Angry slanted inward: \ on left, / on right
                float slope = isRightEye ? -0.45f : 0.45f;
                float cutY = (cy - ry * 0.15f) + (c - cx) * slope;
                if (r < cutY) continue;
            } else if (lidMode == 2) {
                // Sad drooping outward: / on left, \ on right
                float slope = isRightEye ? 0.42f : -0.42f;
                float cutY = (cy - ry * 0.25f) + (c - cx) * slope;
                if (r < cutY) continue;
            } else if (lidMode == 3) {
                // Flat horizontal upper lid
                if (r < lidParam) continue;
            }

            // Dark pupil cutout inside eye
            float pdx = c - px;
            float pdy = r - py;
            if ((pdx * pdx + pdy * pdy) <= pupR * pupR) continue;

            // Soft cyan edge on outer ring, bright mint-aqua in core
            petDrawCell(c, r, (d2 > 0.72f) ? edgeCol : coreCol);
        }
    }
}

static void petDrawHappyArc(int cx, int cy, lv_color_t coreCol, lv_color_t edgeCol) {
    // Crisp 7x4 pixel ^ arc
    static const int8_t pts[][2] = {
        {-3, 1}, {-3, 0}, {-2, 0}, {-2, -1}, {-1, -1}, {-1, -2},
        { 0, -2}, { 0, -1},
        { 1, -2}, { 1, -1}, { 2, -1}, { 2, 0}, { 3, 0}, { 3, 1}
    };
    for (size_t i = 0; i < sizeof(pts) / sizeof(pts[0]); i++) {
        bool edge = (abs(pts[i][0]) == 3);
        petDrawCell(cx + pts[i][0], cy + pts[i][1], edge ? edgeCol : coreCol);
    }
}

static void petDrawHeart(int cx, int cy, bool big, lv_color_t coreCol, lv_color_t edgeCol) {
    static const char* heartSmall[6] = {
        ".##.##.",
        "#######",
        "#######",
        ".#####.",
        "..###..",
        "...#..."
    };
    static const char* heartBig[7] = {
        ".###.###.",
        "#########",
        "#########",
        "#########",
        ".#######.",
        "..#####..",
        "....#...."
    };
    if (big) {
        for (int r = 0; r < 7; r++) {
            for (int c = 0; c < 9; c++) {
                if (heartBig[r][c] == '#') {
                    bool rim = (r == 0 || r == 6 || c == 0 || c == 8);
                    petDrawCell(cx - 4 + c, cy - 3 + r, rim ? edgeCol : coreCol);
                }
            }
        }
    } else {
        for (int r = 0; r < 6; r++) {
            for (int c = 0; c < 7; c++) {
                if (heartSmall[r][c] == '#') {
                    bool rim = (r == 0 || r == 5 || c == 0 || c == 6);
                    petDrawCell(cx - 3 + c, cy - 3 + r, rim ? edgeCol : coreCol);
                }
            }
        }
    }
}

static void petDrawDizzyEye(int cx, int cy, int phase, lv_color_t coreCol, lv_color_t edgeCol) {
    for (int r = -3; r <= 3; r++) {
        for (int c = -3; c <= 3; c++) {
            float d = sqrtf((float)(c * c + r * r));
            if (d >= 2.2f && d <= 3.5f) {
                float ang = atan2f((float)r, (float)c);
                int seg = ((int)((ang + 3.14159f) * 2.5f) + phase) & 3;
                petDrawCell(cx + c, cy + r, (seg == 0) ? edgeCol : coreCol);
            } else if (d < 1.1f) {
                petDrawCell(cx + c, cy + r, edgeCol);
            }
        }
    }
}

static void petDrawSleepingEye(int cx, int cy, lv_color_t col, lv_color_t dimCol) {
    // Calm sleeping curved closed lash: # . . . . . # / . # # # # # .
    petDrawCell(cx - 3, cy, dimCol);
    petDrawCell(cx - 2, cy + 1, col);
    petDrawCell(cx - 1, cy + 1, col);
    petDrawCell(cx,     cy + 1, col);
    petDrawCell(cx + 1, cy + 1, col);
    petDrawCell(cx + 2, cy + 1, col);
    petDrawCell(cx + 3, cy, dimCol);
}

static void petDrawGlyphZ(int x, int y, bool big, lv_color_t col) {
    if (big) {
        // 4x5 pixel 'Z'
        for (int i = 0; i < 4; i++) {
            petDrawCell(x + i, y, col);
            petDrawCell(x + i, y + 4, col);
        }
        petDrawCell(x + 2, y + 1, col);
        petDrawCell(x + 1, y + 2, col);
        petDrawCell(x + 1, y + 3, col);
    } else {
        // 3x3 pixel 'z'
        petDrawCell(x, y, col); petDrawCell(x + 1, y, col); petDrawCell(x + 2, y, col);
        petDrawCell(x + 1, y + 1, col);
        petDrawCell(x, y + 2, col); petDrawCell(x + 1, y + 2, col); petDrawCell(x + 2, y + 2, col);
    }
}

// Render the complete Pixel-Matrix LED Face (Primary color: Mint-Cyan matching case!)
static void renderPetPixelFace(uint32_t now) {
    if (!pet_canvas || !pet_canvas_buf) return;

    // Pure deep OLED black background
    const uint16_t bg565 = lv_color_hex(0x020508).full;
    petCanvasClear(bg565);

    // Palette — Primary Mint-Cyan matching the SmallFrand mint stripes!
    const lv_color_t MINT_CORE  = lv_color_hex(0x4AF6E4);
    const lv_color_t MINT_EDGE  = lv_color_hex(0x18B5B8);
    const lv_color_t MINT_DIM   = lv_color_hex(0x1E6B70);
    const lv_color_t PINK_CORE  = lv_color_hex(0xF472B6);
    const lv_color_t PINK_EDGE  = lv_color_hex(0xBE185D);
    const lv_color_t CHEEK_COL  = lv_color_hex(0xF43F5E);
    const lv_color_t RED_CORE   = lv_color_hex(0xFF4D6D);
    const lv_color_t RED_EDGE   = lv_color_hex(0xB91C1C);
    const lv_color_t BLUE_CORE  = lv_color_hex(0x60A5FA);
    const lv_color_t BLUE_EDGE  = lv_color_hex(0x2563EB);
    const lv_color_t PURP_CORE  = lv_color_hex(0xA78BFA);
    const lv_color_t PURP_EDGE  = lv_color_hex(0x6D28D9);
    const lv_color_t YEL_CORE   = lv_color_hex(0x7CFCE8);
    const lv_color_t GOLD_CORE  = lv_color_hex(0xFACC15);
    const lv_color_t WA_GREEN   = lv_color_hex(0x4ADE80);
    const lv_color_t WA_DARK    = lv_color_hex(0x16A34A);
    const lv_color_t WHITE_HI   = lv_color_hex(0xF8FAFC);
    const lv_color_t ORANGE_HI  = lv_color_hex(0xFB923C);

    // Subtle gaze & pupil offsets mapped to pixel grid cells
    float gxCell = constrain(petSmoothX / 10.0f, -1.6f, 1.6f);
    float gyCell = constrain(petSmoothY / 10.0f, -1.2f, 1.2f);
    float pupDx  = constrain(petSmoothX / 9.0f, -1.6f, 1.6f);
    float pupDy  = constrain(petSmoothY / 9.0f, -1.2f, 1.2f);

    // Subtle breathing / animation vertical offset in cells
    float breath = (currentExpression == PET_SLEEPING)
        ? sinf(now * 0.0016f) * 0.5f
        : sinf(now * 0.0028f) * 0.35f;

    float baseLx = 6.5f + gxCell * 0.65f;
    float baseRx = 18.5f + gxCell * 0.65f;
    float baseY  = 7.5f + gyCell * 0.65f + breath;
    int mouthX   = 12 + (int)roundf(gxCell * 0.4f);
    int mouthY   = 13 + (int)roundf(gyCell * 0.35f + breath);

    // Blinking overrides open eyes with crisp mint horizontal lines
    bool blinkActive = isBlinking &&
        (currentExpression == PET_NORMAL || currentExpression == PET_CURIOUS ||
         currentExpression == PET_GRUMPY || currentExpression == PET_SAD ||
         currentExpression == PET_BORED  || currentExpression == PET_SLEEPY);

    if (blinkActive) {
        lv_color_t bCol = (currentExpression == PET_GRUMPY) ? RED_CORE :
                          (currentExpression == PET_SAD)    ? BLUE_CORE : MINT_CORE;
        int by = (int)roundf(baseY);
        int lx = (int)roundf(baseLx);
        int rx = (int)roundf(baseRx);
        for (int dx = -3; dx <= 3; dx++) {
            petDrawCell(lx + dx, by, bCol);
            petDrawCell(rx + dx, by, bCol);
        }
        // Keep cute little smile during blink
        petDrawCell(mouthX - 1, mouthY, bCol);
        petDrawCell(mouthX,     mouthY, bCol);
        petDrawCell(mouthX + 1, mouthY, bCol);
        lv_obj_invalidate(pet_canvas);
        return;
    }

    switch (currentExpression) {
        case PET_NORMAL: {
            // Exact concept-art SmallFrand look: Mint-Cyan round pixel eyes with dark pupils + cute u smile!
            petDrawRoundEye(baseLx, baseY, 3.8f, 3.9f, pupDx, pupDy, 1.55f, MINT_CORE, MINT_EDGE, 0, 0, false);
            petDrawRoundEye(baseRx, baseY, 3.8f, 3.9f, pupDx, pupDy, 1.55f, MINT_CORE, MINT_EDGE, 0, 0, true);
            // Cute u mouth: # . . . # / . # # # .
            petDrawCell(mouthX - 2, mouthY - 1, MINT_EDGE);
            petDrawCell(mouthX - 1, mouthY,     MINT_CORE);
            petDrawCell(mouthX,     mouthY,     MINT_CORE);
            petDrawCell(mouthX + 1, mouthY,     MINT_CORE);
            petDrawCell(mouthX + 2, mouthY - 1, MINT_EDGE);
            break;
        }

        case PET_CURIOUS: {
            // Asymmetric curious pixel eyes (one bigger, one smaller) + tiny 'o' mouth!
            bool leftBig = (autoLookX <= 0.0f);
            petDrawRoundEye(baseLx, baseY, leftBig ? 4.1f : 3.2f, leftBig ? 4.2f : 3.2f,
                            pupDx, pupDy, leftBig ? 1.5f : 1.2f, MINT_CORE, MINT_EDGE, 0, 0, false);
            petDrawRoundEye(baseRx, baseY, leftBig ? 3.2f : 4.1f, leftBig ? 3.2f : 4.2f,
                            pupDx, pupDy, leftBig ? 1.2f : 1.5f, MINT_CORE, MINT_EDGE, 0, 0, true);
            // Tiny curious 'o' mouth
            petDrawCell(mouthX,     mouthY - 1, MINT_CORE);
            petDrawCell(mouthX - 1, mouthY,     MINT_EDGE);
            petDrawCell(mouthX + 1, mouthY,     MINT_EDGE);
            petDrawCell(mouthX,     mouthY + 1, MINT_CORE);
            break;
        }

        case PET_SURPRISED: {
            // Wide startled bright eyes with tiny 1-cell dot pupils + open 'O' mouth!
            float jump = (now - expressionStartTime < 260) ? -1.0f : 0.0f;
            petDrawRoundEye(baseLx, baseY + jump, 4.2f, 4.4f, pupDx * 0.4f, pupDy * 0.4f, 0.95f, YEL_CORE, MINT_CORE, 0, 0, false);
            petDrawRoundEye(baseRx, baseY + jump, 4.2f, 4.4f, pupDx * 0.4f, pupDy * 0.4f, 0.95f, YEL_CORE, MINT_CORE, 0, 0, true);
            // Hollow 'O' surprised mouth
            petDrawCell(mouthX - 1, mouthY - 1, MINT_CORE); petDrawCell(mouthX, mouthY - 1, MINT_CORE); petDrawCell(mouthX + 1, mouthY - 1, MINT_CORE);
            petDrawCell(mouthX - 1, mouthY,     MINT_CORE);                                             petDrawCell(mouthX + 1, mouthY,     MINT_CORE);
            petDrawCell(mouthX - 1, mouthY + 1, MINT_CORE); petDrawCell(mouthX, mouthY + 1, MINT_CORE); petDrawCell(mouthX + 1, mouthY + 1, MINT_CORE);
            break;
        }

        case PET_HAPPY: {
            // Joyful ^ ^ pixel arcs + rosy cheeks + big cheerful smile!
            int bounce = (int)roundf(-fabsf(sinf(now * 0.008f)) * 0.8f);
            petDrawHappyArc((int)roundf(baseLx), (int)roundf(baseY) + bounce, MINT_CORE, MINT_EDGE);
            petDrawHappyArc((int)roundf(baseRx), (int)roundf(baseY) + bounce, MINT_CORE, MINT_EDGE);
            // Rosy cheeks
            petDrawCell(3, 11 + bounce, CHEEK_COL); petDrawCell(4, 11 + bounce, CHEEK_COL);
            petDrawCell(21, 11 + bounce, CHEEK_COL); petDrawCell(22, 11 + bounce, CHEEK_COL);
            // Big happy smile
            petDrawCell(mouthX - 2, mouthY - 1 + bounce, MINT_CORE);
            petDrawCell(mouthX - 2, mouthY + bounce,     MINT_EDGE);
            petDrawCell(mouthX - 1, mouthY + 1 + bounce, MINT_CORE);
            petDrawCell(mouthX,     mouthY + 1 + bounce, MINT_CORE);
            petDrawCell(mouthX + 1, mouthY + 1 + bounce, MINT_CORE);
            petDrawCell(mouthX + 2, mouthY + bounce,     MINT_EDGE);
            petDrawCell(mouthX + 2, mouthY - 1 + bounce, MINT_CORE);
            break;
        }

        case PET_TICKLED: {
            // Giggling ^ ^ eyes bouncing fast + rosy cheeks + laughing 'w' cat-mouth!
            int gx = (int)roundf(sinf(now * 0.028f) * 1.0f);
            int gy = (int)roundf(-fabsf(sinf(now * 0.022f)) * 1.2f);
            petDrawHappyArc(6 + gx, 8 + gy, MINT_CORE, MINT_EDGE);
            petDrawHappyArc(19 + gx, 8 + gy, MINT_CORE, MINT_EDGE);
            petDrawCell(3 + gx, 11 + gy, CHEEK_COL); petDrawCell(4 + gx, 11 + gy, CHEEK_COL);
            petDrawCell(21 + gx, 11 + gy, CHEEK_COL); petDrawCell(22 + gx, 11 + gy, CHEEK_COL);
            // Cute giggling 'w' mouth
            petDrawCell(mouthX - 2 + gx, mouthY - 1 + gy, MINT_CORE);
            petDrawCell(mouthX - 1 + gx, mouthY + gy,     MINT_CORE);
            petDrawCell(mouthX + gx,     mouthY - 1 + gy, MINT_CORE);
            petDrawCell(mouthX + 1 + gx, mouthY + gy,     MINT_CORE);
            petDrawCell(mouthX + 2 + gx, mouthY - 1 + gy, MINT_CORE);
            break;
        }

        case PET_LOVE: {
            // Pulsing pink pixel hearts (lub-dub!) + blush + cute u smile
            float t = (now % 900) / 900.0f;
            bool bigBeat = (t < 0.16f) || (t > 0.24f && t < 0.38f);
            petDrawHeart(7, 7, bigBeat, PINK_CORE, PINK_EDGE);
            petDrawHeart(18, 7, bigBeat, PINK_CORE, PINK_EDGE);
            petDrawCell(3, 12, CHEEK_COL); petDrawCell(4, 12, CHEEK_COL);
            petDrawCell(21, 12, CHEEK_COL); petDrawCell(22, 12, CHEEK_COL);
            petDrawCell(mouthX - 2, mouthY - 1, PINK_CORE);
            petDrawCell(mouthX - 1, mouthY,     PINK_CORE);
            petDrawCell(mouthX,     mouthY,     PINK_CORE);
            petDrawCell(mouthX + 1, mouthY,     PINK_CORE);
            petDrawCell(mouthX + 2, mouthY - 1, PINK_CORE);
            break;
        }

        case PET_GRUMPY: {
            // Angry coral-red eyes with slanted \ / brows + angry frown + tremble!
            int shakeX = (now - expressionStartTime < 1600) ? (((now / 45) % 2 == 0) ? 1 : -1) : 0;
            petDrawRoundEye(baseLx + shakeX, baseY, 3.8f, 3.8f, pupDx * 0.7f, pupDy * 0.7f, 1.35f, RED_CORE, RED_EDGE, 1, 0, false);
            petDrawRoundEye(baseRx + shakeX, baseY, 3.8f, 3.8f, pupDx * 0.7f, pupDy * 0.7f, 1.35f, RED_CORE, RED_EDGE, 1, 0, true);
            // Angry frown 'n' mouth
            petDrawCell(mouthX - 2 + shakeX, mouthY + 1, RED_EDGE);
            petDrawCell(mouthX - 1 + shakeX, mouthY,     RED_CORE);
            petDrawCell(mouthX + shakeX,     mouthY,     RED_CORE);
            petDrawCell(mouthX + 1 + shakeX, mouthY,     RED_CORE);
            petDrawCell(mouthX + 2 + shakeX, mouthY + 1, RED_EDGE);
            break;
        }

        case PET_SAD: {
            // Soft blue eyes with drooping outer lids + pupils down + sad frown
            petDrawRoundEye(baseLx, baseY + 0.5f, 3.7f, 3.8f, pupDx * 0.5f, 1.1f, 1.4f, BLUE_CORE, BLUE_EDGE, 2, 0, false);
            petDrawRoundEye(baseRx, baseY + 0.5f, 3.7f, 3.8f, pupDx * 0.5f, 1.1f, 1.4f, BLUE_CORE, BLUE_EDGE, 2, 0, true);
            petDrawCell(mouthX - 2, mouthY + 1, BLUE_EDGE);
            petDrawCell(mouthX - 1, mouthY,     BLUE_CORE);
            petDrawCell(mouthX,     mouthY,     BLUE_CORE);
            petDrawCell(mouthX + 1, mouthY,     BLUE_CORE);
            petDrawCell(mouthX + 2, mouthY + 1, BLUE_EDGE);
            break;
        }

        case PET_BORED: {
            // Half-lidded flat-top mint eyes lazily looking side-to-side + flat mouth
            float sighY = (sinf(now * 0.0014f) > 0.6f) ? 0.8f : 0.0f;
            float lidCut = baseY - 0.6f + sighY;
            petDrawRoundEye(baseLx, baseY + sighY, 3.8f, 3.8f, pupDx, pupDy * 0.6f, 1.4f, MINT_CORE, MINT_EDGE, 3, lidCut, false);
            petDrawRoundEye(baseRx, baseY + sighY, 3.8f, 3.8f, pupDx, pupDy * 0.6f, 1.4f, MINT_CORE, MINT_EDGE, 3, lidCut, true);
            // Flat bored mouth ----
            for (int dx = -2; dx <= 2; dx++) {
                petDrawCell(mouthX + dx, mouthY + (int)roundf(sighY), MINT_EDGE);
            }
            break;
        }

        case PET_SLEEPY: {
            // Heavy drooping mint-teal lids + sleepy head-nod + slow yawn!
            uint32_t cyc = now % 3400;
            float nodY = (cyc < 2600) ? (cyc / 2600.0f) * 1.2f : (1.2f - ((cyc - 2600) / 800.0f) * 1.2f);
            float lidCut = baseY + 0.7f + nodY * 0.5f;
            petDrawRoundEye(baseLx, baseY + nodY, 3.8f, 3.6f, 0, 0.5f, 1.2f, MINT_EDGE, MINT_DIM, 3, lidCut, false);
            petDrawRoundEye(baseRx, baseY + nodY, 3.8f, 3.6f, 0, 0.5f, 1.2f, MINT_EDGE, MINT_DIM, 3, lidCut, true);
            // Periodic slow yawn mouth
            bool yawning = ((now / 1600) % 3 == 0);
            int my = mouthY + (int)roundf(nodY);
            if (yawning) {
                petDrawCell(mouthX, my - 1, MINT_EDGE);
                petDrawCell(mouthX - 1, my, MINT_EDGE); petDrawCell(mouthX + 1, my, MINT_EDGE);
                petDrawCell(mouthX, my + 1, MINT_EDGE);
            } else {
                petDrawCell(mouthX - 1, my, MINT_DIM); petDrawCell(mouthX, my, MINT_DIM); petDrawCell(mouthX + 1, my, MINT_DIM);
            }
            break;
        }

        case PET_SLEEPING: {
            // Calm dim teal closed eyes + peaceful mouth + floating pixel z Z!
            int by = 9 + (int)roundf(breath);
            petDrawSleepingEye(7,  by, MINT_EDGE, MINT_DIM);
            petDrawSleepingEye(18, by, MINT_EDGE, MINT_DIM);
            // Peaceful tiny sleeping mouth
            petDrawCell(12, by + 4, MINT_DIM);
            petDrawCell(13, by + 4, MINT_DIM);
            // Animated rising pixel z and Z in top-right!
            int p1 = (int)(((now % 2600) / 2600.0f) * 4.0f);
            int p2 = (int)((((now + 1300) % 2600) / 2600.0f) * 4.0f);
            petDrawGlyphZ(17, 4 - p1, false, MINT_DIM);
            petDrawGlyphZ(21, 3 - p2, true,  MINT_EDGE);
            break;
        }

        case PET_WAKING_GENTLE: {
            // Cozy eyes slowly opening from sleep + warm smile + rosy cheeks!
            uint32_t age = now - expressionStartTime;
            float openFrac = constrain(age / 1000.0f, 0.0f, 1.0f);
            float lidCut = baseY + 2.5f - openFrac * 5.5f;
            petDrawRoundEye(baseLx, baseY, 3.8f, 3.8f, 0, 0, 1.4f, MINT_CORE, MINT_EDGE, 3, lidCut, false);
            petDrawRoundEye(baseRx, baseY, 3.8f, 3.8f, 0, 0, 1.4f, MINT_CORE, MINT_EDGE, 3, lidCut, true);
            petDrawCell(3, 12, CHEEK_COL); petDrawCell(4, 12, CHEEK_COL);
            petDrawCell(21, 12, CHEEK_COL); petDrawCell(22, 12, CHEEK_COL);
            petDrawCell(mouthX - 2, mouthY - 1, MINT_EDGE);
            petDrawCell(mouthX - 1, mouthY,     MINT_CORE);
            petDrawCell(mouthX,     mouthY,     MINT_CORE);
            petDrawCell(mouthX + 1, mouthY,     MINT_CORE);
            petDrawCell(mouthX + 2, mouthY - 1, MINT_EDGE);
            break;
        }

        case PET_DIZZY: {
            // Spinning violet pixel rings orbiting in opposite directions + wavy ~ mouth!
            float ang = (now % 850) * (2.0f * 3.14159f / 850.0f);
            int ox = (int)roundf(cosf(ang) * 1.4f);
            int oy = (int)roundf(sinf(ang) * 1.4f);
            int phase = (now / 90) & 3;
            petDrawDizzyEye(7 + ox,  7 + oy, phase,     PURP_CORE, PURP_EDGE);
            petDrawDizzyEye(18 - ox, 7 - oy, 3 - phase, PURP_CORE, PURP_EDGE);
            // Wavy dizzy mouth ~ ~
            int wy = ((now / 150) % 2 == 0) ? 0 : 1;
            petDrawCell(10, 13 + wy,     PURP_CORE);
            petDrawCell(11, 14 - wy,     PURP_CORE);
            petDrawCell(12, 13 + wy,     PURP_CORE);
            petDrawCell(13, 14 - wy,     PURP_CORE);
            petDrawCell(14, 13 + wy,     PURP_CORE);
            break;
        }

        case PET_DANCING: {
            // Random + Genre-Smart music dance routines (switches organically every 4.5-6.5 seconds!)
            if (nextDanceSwitchMs == 0 || (int32_t)(now - nextDanceSwitchMs) >= 0) {
                currentDanceMode = pickRandomDanceMode(currentMusicGenre, currentDanceMode);
                nextDanceSwitchMs = now + 4500 + (esp_random() % 2200);
            }
            int danceMode = currentDanceMode;
            float beat = now * 0.0085f;
            int dx = (int)roundf(sinf(beat) * 1.6f);
            int dy = (int)roundf(-fabsf(sinf(beat * 2.0f)) * 1.4f);
            bool altBeat = ((now / 460) % 2) == 0;

            if (danceMode == 0) {
                // MODE 0: Classic Groove (bouncing happy eyes + floating pixel music notes)
                lv_color_t eyeCore = altBeat ? MINT_CORE : GOLD_CORE;
                lv_color_t eyeEdge = altBeat ? MINT_EDGE : PURP_CORE;
                petDrawHappyArc(7 + dx,  8 + dy, eyeCore, eyeEdge);
                petDrawHappyArc(18 + dx, 8 + dy, eyeCore, eyeEdge);
                petDrawCell(3 + dx, 11 + dy, CHEEK_COL); petDrawCell(4 + dx, 11 + dy, CHEEK_COL);
                petDrawCell(21 + dx, 11 + dy, CHEEK_COL); petDrawCell(22 + dx, 11 + dy, CHEEK_COL);

                int mx = 12 + dx, my = 13 + dy;
                if (altBeat) {
                    petDrawCell(mx - 1, my - 1, MINT_CORE); petDrawCell(mx, my - 1, MINT_CORE); petDrawCell(mx + 1, my - 1, MINT_CORE);
                    petDrawCell(mx - 1, my,     MINT_EDGE); petDrawCell(mx + 1, my, MINT_EDGE);
                    petDrawCell(mx,     my + 1, CHEEK_COL);
                } else {
                    petDrawCell(mx - 2, my - 1, GOLD_CORE);
                    petDrawCell(mx - 1, my,     MINT_CORE); petDrawCell(mx, my, MINT_CORE); petDrawCell(mx + 1, my, MINT_CORE);
                    petDrawCell(mx + 2, my - 1, GOLD_CORE);
                }
                int n1 = (int)(((now % 1400) / 1400.0f) * 6.0f);
                int n2 = (int)((((now + 700) % 1400) / 1400.0f) * 6.0f);
                auto drawNote = [](int x, int y, lv_color_t col) {
                    petDrawCell(x, y, col); petDrawCell(x + 1, y, col);
                    petDrawCell(x + 1, y - 1, col); petDrawCell(x + 1, y - 2, col); petDrawCell(x + 2, y - 2, col);
                };
                drawNote(1,  6 - n1, GOLD_CORE);
                drawNote(22, 6 - n2, PURP_CORE);

            } else if (danceMode == 1) {
                // MODE 1: Karaoke Singing with Pixel Microphone!
                int sx = (int)roundf(sinf(beat * 0.9f) * 1.0f);
                int sy = (int)roundf(-fabsf(sinf(beat * 1.8f)) * 1.0f);
                petDrawHappyArc(5 + sx,  7 + sy, MINT_CORE, MINT_EDGE);
                petDrawHappyArc(13 + sx, 7 + sy, MINT_CORE, MINT_EDGE);
                petDrawCell(2 + sx, 10 + sy, CHEEK_COL); petDrawCell(15 + sx, 10 + sy, CHEEK_COL);

                // Animated singing mouth ('O' on vocal beat, 'o' off beat)
                int mx = 9 + sx, my = 12 + sy;
                if (altBeat) {
                    petDrawCell(mx - 1, my - 1, PINK_CORE); petDrawCell(mx, my - 1, PINK_CORE); petDrawCell(mx + 1, my - 1, PINK_CORE);
                    petDrawCell(mx - 1, my,     PINK_CORE); petDrawCell(mx + 1, my, PINK_CORE);
                    petDrawCell(mx - 1, my + 1, PINK_CORE); petDrawCell(mx, my + 1, PINK_CORE); petDrawCell(mx + 1, my + 1, PINK_CORE);
                } else {
                    petDrawCell(mx, my - 1, PINK_CORE);
                    petDrawCell(mx - 1, my, PINK_CORE); petDrawCell(mx + 1, my, PINK_CORE);
                    petDrawCell(mx, my + 1, PINK_CORE);
                }

                // Glowing pixel microphone on the right (bobbing with singing!)
                int mcy = (altBeat ? 0 : 1);
                // Round mesh head (x=19..22, y=6..9)
                petDrawCell(20, 5 + mcy, WHITE_HI); petDrawCell(21, 5 + mcy, WHITE_HI);
                petDrawCell(19, 6 + mcy, BLUE_CORE); petDrawCell(20, 6 + mcy, WHITE_HI); petDrawCell(21, 6 + mcy, BLUE_CORE); petDrawCell(22, 6 + mcy, WHITE_HI);
                petDrawCell(19, 7 + mcy, WHITE_HI); petDrawCell(20, 7 + mcy, BLUE_CORE); petDrawCell(21, 7 + mcy, WHITE_HI); petDrawCell(22, 7 + mcy, BLUE_CORE);
                petDrawCell(20, 8 + mcy, GOLD_CORE); petDrawCell(21, 8 + mcy, GOLD_CORE); // gold ring collar
                // Mic handle
                petDrawCell(20, 9 + mcy,  PURP_CORE); petDrawCell(21, 9 + mcy,  PURP_EDGE);
                petDrawCell(20, 10 + mcy, PURP_CORE); petDrawCell(21, 10 + mcy, PURP_EDGE);
                petDrawCell(19, 11 + mcy, PURP_CORE); petDrawCell(20, 11 + mcy, PURP_EDGE);
                petDrawCell(19, 12 + mcy, PURP_CORE); petDrawCell(20, 12 + mcy, PURP_EDGE);
                petDrawCell(18, 13 + mcy, PURP_EDGE); petDrawCell(19, 13 + mcy, PURP_EDGE);
                // Sound waves / music sparkle floating above mic
                if (altBeat) {
                    petDrawCell(17, 4, GOLD_CORE); petDrawCell(24, 4, GOLD_CORE);
                    petDrawCell(23, 2, PINK_CORE); petDrawCell(24, 2, PINK_CORE); petDrawCell(24, 1, PINK_CORE);
                } else {
                    petDrawCell(18, 3, MINT_CORE); petDrawCell(23, 3, GOLD_CORE);
                }

            } else if (danceMode == 2) {
                // MODE 2: Rock & Roll Headbang + Pixel Rock-On Hand (Horns)!
                int headY = (int)roundf(sinf(now * 0.021f) * 1.6f);
                int handY = (int)roundf(-fabsf(sinf(now * 0.015f)) * 2.0f);
                lv_color_t rockEye = altBeat ? ORANGE_HI : RED_CORE;
                // Fierce rocking angled eyes (shifted slightly left for rock hand on right)
                petDrawRoundEye(5.0f,  7.5f + headY, 2.8f, 2.6f, 0.4f, 0.0f, 1.0f, rockEye, GOLD_CORE, 1, 0, false);
                petDrawRoundEye(12.0f, 7.5f + headY, 2.8f, 2.6f, 0.4f, 0.0f, 1.0f, rockEye, GOLD_CORE, 1, 0, true);
                // Wide rock-shout mouth!
                int my = 12 + headY;
                petDrawCell(6, my, GOLD_CORE); petDrawCell(7, my, WHITE_HI); petDrawCell(8, my, WHITE_HI); petDrawCell(9, my, WHITE_HI); petDrawCell(10, my, GOLD_CORE);
                petDrawCell(6, my + 1, RED_CORE); petDrawCell(7, my + 1, RED_CORE); petDrawCell(8, my + 1, CHEEK_COL); petDrawCell(9, my + 1, RED_CORE); petDrawCell(10, my + 1, RED_CORE);
                petDrawCell(7, my + 2, RED_EDGE); petDrawCell(8, my + 2, RED_EDGE); petDrawCell(9, my + 2, RED_EDGE);

                // Pixel Rock-On Hand (Horns) pumping on right (x=17..23)
                int hy = 6 + handY;
                // Index finger (up)
                petDrawCell(18, hy - 3, GOLD_CORE); petDrawCell(18, hy - 2, GOLD_CORE); petDrawCell(18, hy - 1, ORANGE_HI); petDrawCell(18, hy, ORANGE_HI);
                // Pinky finger (up)
                petDrawCell(22, hy - 3, GOLD_CORE); petDrawCell(22, hy - 2, GOLD_CORE); petDrawCell(22, hy - 1, ORANGE_HI); petDrawCell(22, hy, ORANGE_HI);
                // Curled middle + ring fingers
                petDrawCell(19, hy, RED_CORE); petDrawCell(20, hy, RED_CORE); petDrawCell(21, hy, RED_CORE);
                // Thumb out left + palm
                petDrawCell(17, hy + 1, GOLD_CORE);
                petDrawCell(18, hy + 1, ORANGE_HI); petDrawCell(19, hy + 1, ORANGE_HI); petDrawCell(20, hy + 1, ORANGE_HI); petDrawCell(21, hy + 1, ORANGE_HI); petDrawCell(22, hy + 1, ORANGE_HI);
                petDrawCell(18, hy + 2, ORANGE_HI); petDrawCell(19, hy + 2, ORANGE_HI); petDrawCell(20, hy + 2, ORANGE_HI); petDrawCell(21, hy + 2, ORANGE_HI); petDrawCell(22, hy + 2, ORANGE_HI);
                petDrawCell(19, hy + 3, RED_EDGE);  petDrawCell(20, hy + 3, RED_EDGE);  petDrawCell(21, hy + 3, RED_EDGE);
                petDrawCell(19, hy + 4, RED_EDGE);  petDrawCell(20, hy + 4, RED_EDGE);  petDrawCell(21, hy + 4, RED_EDGE);
                // Rock lightning sparks
                if (altBeat) {
                    petDrawCell(16, 2, GOLD_CORE); petDrawCell(24, 2, WHITE_HI);
                    petDrawCell(20, 1, RED_CORE);
                } else {
                    petDrawCell(17, 1, WHITE_HI); petDrawCell(23, 1, GOLD_CORE);
                }

            } else if (danceMode == 3) {
                // MODE 3: DJ Headphones + Animated Equalizer Sunglasses Visor!
                int nod = altBeat ? 0 : 1;
                // Headphones headband across top
                for (int x = 4; x <= 21; x++) {
                    petDrawCell(x, 1 + (x < 6 || x > 19 ? 1 : 0), PURP_CORE);
                }
                // Bass-pulsing earcups on left & right
                lv_color_t cupCol = altBeat ? MINT_CORE : PURP_CORE;
                for (int y = 4; y <= 10; y++) {
                    petDrawCell(1, y, PURP_EDGE); petDrawCell(2, y, cupCol);
                    petDrawCell(23, y, cupCol);   petDrawCell(24, y, PURP_EDGE);
                }
                // Cool visor frame (x=4..21, y=5..10)
                for (int x = 4; x <= 21; x++) {
                    petDrawCell(x, 5 + nod, BLUE_EDGE);
                    petDrawCell(x, 10 + nod, BLUE_EDGE);
                }
                // 6 bouncing EQ spectrum bars inside the sunglasses!
                lv_color_t barCols[6] = { MINT_CORE, BLUE_CORE, PURP_CORE, PINK_CORE, GOLD_CORE, WA_GREEN };
                for (int b = 0; b < 6; b++) {
                    int h = 1 + (int)((sinf(now * 0.014f + b * 1.35f) * 0.5f + 0.5f) * 3.9f);
                    int bx = 5 + b * 3;
                    for (int k = 0; k < h; k++) {
                        petDrawCell(bx,     9 + nod - k, barCols[b]);
                        petDrawCell(bx + 1, 9 + nod - k, barCols[b]);
                    }
                }
                // Cool DJ smile
                petDrawCell(10, 13 + nod, MINT_EDGE);
                petDrawCell(11, 14 + nod, MINT_CORE); petDrawCell(12, 14 + nod, MINT_CORE); petDrawCell(13, 14 + nod, MINT_CORE);
                petDrawCell(14, 13 + nod, MINT_CORE); petDrawCell(15, 13 + nod, GOLD_CORE);

            } else {
                // MODE 4: Disco Star Party (flashing star eyes + corner disco sparkles!)
                int jy = (int)roundf(-fabsf(sinf(now * 0.016f)) * 1.5f);
                lv_color_t s1 = altBeat ? GOLD_CORE : PINK_CORE;
                lv_color_t s2 = altBeat ? MINT_CORE : GOLD_CORE;
                auto drawStar = [&](int cx, int cy, lv_color_t core, lv_color_t tip) {
                    petDrawCell(cx, cy, WHITE_HI);
                    petDrawCell(cx - 1, cy, core); petDrawCell(cx + 1, cy, core);
                    petDrawCell(cx, cy - 1, core); petDrawCell(cx, cy + 1, core);
                    petDrawCell(cx - 2, cy, tip);  petDrawCell(cx + 2, cy, tip);
                    petDrawCell(cx, cy - 2, tip);  petDrawCell(cx, cy + 2, tip);
                    petDrawCell(cx - 1, cy - 1, tip); petDrawCell(cx + 1, cy - 1, tip);
                    petDrawCell(cx - 1, cy + 1, tip); petDrawCell(cx + 1, cy + 1, tip);
                };
                drawStar(7,  8 + jy, s1, PURP_CORE);
                drawStar(18, 8 + jy, s2, BLUE_CORE);
                // Big party grin
                petDrawCell(9,  13 + jy, PINK_CORE); petDrawCell(10, 14 + jy, MINT_CORE);
                petDrawCell(11, 14 + jy, MINT_CORE); petDrawCell(12, 14 + jy, MINT_CORE);
                petDrawCell(13, 14 + jy, MINT_CORE); petDrawCell(14, 14 + jy, MINT_CORE);
                petDrawCell(15, 13 + jy, PINK_CORE);
                // Corner disco sparkles
                int sp = (now / 220) % 4;
                petDrawCell(1, 2, (sp == 0) ? GOLD_CORE : PURP_EDGE);
                petDrawCell(24, 2, (sp == 1) ? PINK_CORE : MINT_EDGE);
                petDrawCell(1, 15, (sp == 2) ? MINT_CORE : GOLD_CORE);
                petDrawCell(24, 15, (sp == 3) ? GOLD_CORE : PINK_CORE);
            }
            break;
        }

        case PET_MAIL_ALERT: {
            // Excited attention-grabbing face on the left looking right at a BOUNCING PIXEL ENVELOPE!
            int bounce = ((now / 260) % 2 == 0) ? 0 : 1;
            bool blinkBang = ((now / 320) % 2 == 0);
            lv_color_t envBorder = alertIsWhatsApp ? WA_GREEN : GOLD_CORE;
            lv_color_t envFlap   = alertIsWhatsApp ? WHITE_HI : MINT_CORE;
            lv_color_t eyeCol    = alertIsWhatsApp ? WA_GREEN : MINT_CORE;

            // Eager eyes shifted left, looking right toward the envelope!
            petDrawRoundEye(4.8f,  9.5f, 2.7f, 3.0f, 1.0f, -0.2f, 1.0f, eyeCol, MINT_EDGE, 0, 0, false);
            petDrawRoundEye(11.2f, 9.5f, 2.7f, 3.0f, 1.0f, -0.2f, 1.0f, eyeCol, MINT_EDGE, 0, 0, true);
            // Cute excited 'o' / smile mouth
            petDrawCell(7, 14, eyeCol); petDrawCell(8, 15, eyeCol); petDrawCell(9, 14, eyeCol);

            // Big crisp 9x6 pixel envelope (x=15..23, y=7..12 + bounce)
            int ex = 15;
            int ey = 7 + bounce;
            for (int x = ex; x <= ex + 8; x++) {
                petDrawCell(x, ey,     envBorder);
                petDrawCell(x, ey + 5, envBorder);
            }
            for (int y = ey + 1; y <= ey + 4; y++) {
                petDrawCell(ex,     y, envBorder);
                petDrawCell(ex + 8, y, envBorder);
            }
            // Envelope V-flap inside
            petDrawCell(ex + 1, ey + 1, envFlap); petDrawCell(ex + 7, ey + 1, envFlap);
            petDrawCell(ex + 2, ey + 2, envFlap); petDrawCell(ex + 6, ey + 2, envFlap);
            petDrawCell(ex + 3, ey + 3, envFlap); petDrawCell(ex + 5, ey + 3, envFlap);
            petDrawCell(ex + 4, ey + 3, WHITE_HI);

            // Blinking exclamation mark '!' above envelope to grab attention!
            if (blinkBang) {
                petDrawCell(ex + 4, ey - 4, GOLD_CORE);
                petDrawCell(ex + 4, ey - 3, GOLD_CORE);
                petDrawCell(ex + 4, ey - 1, WHITE_HI);
            }
            break;
        }

        case PET_CALL_RINGING: {
            // Wide-eyed alert face + FAST-SHAKING PIXEL TELEPHONE HANDSET + pulsing ring waves!
            int shakeX = ((now / 85) % 2 == 0) ? 0 : 1;
            int ringStep = (now / 220) % 3;

            // Alert wide eyes looking at the ringing phone
            petDrawRoundEye(4.8f,  9.5f, 2.8f, 3.1f, 0.9f, 0.0f, 0.9f, WA_GREEN, MINT_CORE, 0, 0, false);
            petDrawRoundEye(11.2f, 9.5f, 2.8f, 3.1f, 0.9f, 0.0f, 0.9f, WA_GREEN, MINT_CORE, 0, 0, true);
            // Pulsing alert mouth
            if (ringStep == 0) {
                petDrawCell(7, 14, GOLD_CORE); petDrawCell(8, 14, GOLD_CORE); petDrawCell(9, 14, GOLD_CORE);
            } else {
                petDrawCell(8, 13, GOLD_CORE);
                petDrawCell(7, 14, GOLD_CORE); petDrawCell(9, 14, GOLD_CORE);
                petDrawCell(8, 15, GOLD_CORE);
            }

            // Shaking classic Pixel Telephone Handset on right (x=15..24, y=7..14)
            int px = 16 + shakeX;
            int py = 8;
            // Top earpiece
            petDrawCell(px,     py,     WA_GREEN); petDrawCell(px + 1, py,     WHITE_HI); petDrawCell(px + 2, py,     WA_GREEN);
            petDrawCell(px,     py + 1, WA_DARK);  petDrawCell(px + 1, py + 1, WA_GREEN);
            // Diagonal handset handle
            petDrawCell(px + 2, py + 1, WA_GREEN);
            petDrawCell(px + 2, py + 2, WA_GREEN); petDrawCell(px + 3, py + 2, WA_DARK);
            petDrawCell(px + 3, py + 3, WA_GREEN); petDrawCell(px + 4, py + 3, WA_GREEN);
            // Bottom mouthpiece
            petDrawCell(px + 4, py + 4, WA_GREEN); petDrawCell(px + 5, py + 4, WHITE_HI); petDrawCell(px + 6, py + 4, WA_GREEN);
            petDrawCell(px + 5, py + 5, WA_GREEN); petDrawCell(px + 6, py + 5, WA_DARK);

            // Animated ringing sound waves above the handset!
            if (ringStep >= 1) {
                petDrawCell(18, 6, GOLD_CORE); petDrawCell(19, 5, GOLD_CORE); petDrawCell(20, 5, GOLD_CORE); petDrawCell(21, 6, GOLD_CORE);
            }
            if (ringStep == 2) {
                petDrawCell(17, 5, ORANGE_HI); petDrawCell(18, 4, ORANGE_HI); petDrawCell(19, 3, ORANGE_HI);
                petDrawCell(20, 3, ORANGE_HI); petDrawCell(21, 4, ORANGE_HI); petDrawCell(22, 5, ORANGE_HI);
            }
            break;
        }
    }

    lv_obj_invalidate(pet_canvas);
}

void CompanionUI::buildDeskPetTab(lv_obj_t *parent) {
    lv_obj_set_style_bg_color(parent, lv_color_hex(0x020508), 0);
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);

    // Pure deep OLED black glass frame (interactive: tap, rapid poke, rub/tickle, shake)
    pet_chassis = lv_obj_create(parent);
    lv_obj_set_size(pet_chassis, 224, 256);
    lv_obj_align(pet_chassis, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(pet_chassis, lv_color_hex(0x020508), 0);
    lv_obj_set_style_border_color(pet_chassis, lv_color_hex(0x0E2428), 0);
    lv_obj_set_style_border_width(pet_chassis, 2, 0);
    lv_obj_set_style_radius(pet_chassis, 26, 0);
    lv_obj_set_style_pad_all(pet_chassis, 0, 0);
    lv_obj_clear_flag(pet_chassis, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(pet_chassis, pet_touch_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(pet_chassis, pet_touch_cb, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(pet_chassis, pet_touch_cb, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(pet_chassis, pet_touch_cb, LV_EVENT_PRESS_LOST, NULL);

    // Use statically allocated shared 208x144 pixel canvas buffer (never fails on heap fragmentation)
    if (!pet_canvas_buf) {
        size_t bytes = PET_CANVAS_W * PET_CANVAS_H * sizeof(lv_color_t);
        pet_canvas_buf = (lv_color_t *)ps_malloc(bytes);
        if (!pet_canvas_buf) {
            pet_canvas_buf = (lv_color_t *)malloc(bytes);
        }
    }
    if (pet_canvas_buf) {
        pet_canvas = lv_canvas_create(pet_chassis);
        lv_canvas_set_buffer(pet_canvas, pet_canvas_buf, PET_CANVAS_W, PET_CANVAS_H, LV_IMG_CF_TRUE_COLOR);
        lv_obj_align(pet_canvas, LV_ALIGN_CENTER, 0, 0);
        lv_obj_clear_flag(pet_canvas, LV_OBJ_FLAG_CLICKABLE);
    }

    // Initialize life timers and apply initial Normal state
    lastInteractionTime = millis();
    nextLookTime = millis() + 2000;
    setPetExpression(PET_NORMAL);
}

static void renderClawdPixelCharacter(uint32_t now);
static void renderCodexPixelCharacter(uint32_t now);

void CompanionUI::setPetExpression(PetExpression expr) {
    uint32_t now = millis();
    if (expr == PET_SLEEPING && currentExpression != PET_SLEEPING) {
        sleepStartTime = now;
    }
    currentExpression = expr;
    expressionStartTime = now;
    // Trigger Clawd & Codex special reactions
    if (expr == PET_HAPPY) {
        clawdDanceUntil = now + 2400;
        codexSuccessUntil = now + 2400;
    } else if (expr == PET_CURIOUS) {
        clawdWaveUntil = now + 1600;
        codexCodingUntil = now + 1800;
    }
    // Render whichever character tab is currently active into the shared pixel buffer
    uint16_t actTab = tabview ? lv_tabview_get_tab_act(tabview) : 2;
    if (actTab == 3) {
        renderClawdPixelCharacter(now);
    } else if (actTab == 4) {
        renderCodexPixelCharacter(now);
    } else {
        renderPetPixelFace(now);
    }
}

// ==========================================
// 7. CLAWD TAB (Claude Code Terracotta Pixel Mascot)
// ==========================================
static inline void clawdClear(uint16_t bg565) {
    if (!clawd_canvas_buf) return;
    int total = PET_CANVAS_W * PET_CANVAS_H;
    for (int i = 0; i < total; i++) {
        clawd_canvas_buf[i].full = bg565;
    }
}

static inline void clawdDrawCell(int col, int row, lv_color_t col565) {
    if (!clawd_canvas_buf || col < 0 || col >= PET_GRID_W || row < 0 || row >= PET_GRID_H) return;
    int x0 = col * PET_CELL + 1;
    int y0 = row * PET_CELL + 1;
    uint16_t raw = col565.full;
    for (int y = y0; y < y0 + (PET_CELL - 2); y++) {
        lv_color_t *line = &clawd_canvas_buf[y * PET_CANVAS_W + x0];
        for (int x = 0; x < (PET_CELL - 2); x++) {
            line[x].full = raw;
        }
    }
}

static void clawdDrawGlyphZ(int x, int y, bool big, lv_color_t col) {
    if (big) {
        for (int i = 0; i < 4; i++) {
            clawdDrawCell(x + i, y, col);
            clawdDrawCell(x + i, y + 4, col);
        }
        clawdDrawCell(x + 2, y + 1, col);
        clawdDrawCell(x + 1, y + 2, col);
        clawdDrawCell(x + 1, y + 3, col);
    } else {
        clawdDrawCell(x, y, col); clawdDrawCell(x + 1, y, col); clawdDrawCell(x + 2, y, col);
        clawdDrawCell(x + 1, y + 1, col);
        clawdDrawCell(x, y + 2, col); clawdDrawCell(x + 1, y + 2, col); clawdDrawCell(x + 2, y + 2, col);
    }
}

static void clawdDrawSparkle(int cx, int cy, int frame, lv_color_t col, lv_color_t dimCol) {
    // Claude's signature rotating ✳ / ✻ thinking sparkle!
    clawdDrawCell(cx, cy, col);
    if ((frame & 1) == 0) {
        // + orientation
        clawdDrawCell(cx - 1, cy, col); clawdDrawCell(cx + 1, cy, col);
        clawdDrawCell(cx, cy - 1, col); clawdDrawCell(cx, cy + 1, col);
        clawdDrawCell(cx - 2, cy, dimCol); clawdDrawCell(cx + 2, cy, dimCol);
    } else {
        // x orientation
        clawdDrawCell(cx - 1, cy - 1, col); clawdDrawCell(cx + 1, cy - 1, col);
        clawdDrawCell(cx - 1, cy + 1, col); clawdDrawCell(cx + 1, cy + 1, col);
    }
}

static void clawdDrawMiniHeart(int cx, int cy, lv_color_t col) {
    clawdDrawCell(cx - 1, cy - 1, col); clawdDrawCell(cx + 1, cy - 1, col);
    clawdDrawCell(cx - 2, cy, col); clawdDrawCell(cx - 1, cy, col); clawdDrawCell(cx, cy, col);
    clawdDrawCell(cx + 1, cy, col); clawdDrawCell(cx + 2, cy, col);
    clawdDrawCell(cx - 1, cy + 1, col); clawdDrawCell(cx, cy + 1, col); clawdDrawCell(cx + 1, cy + 1, col);
    clawdDrawCell(cx, cy + 2, col);
}

static void renderClawdPixelCharacter(uint32_t now) {
    if (!clawd_canvas || !clawd_canvas_buf) return;

    const lv_color_t BG_COL      = lv_color_hex(0x090807);
    const lv_color_t TERRA_MAIN  = lv_color_hex(0xD97757); // Iconic Claude Terracotta Orange
    const lv_color_t TERRA_LIGHT = lv_color_hex(0xF09B7E); // Warm top highlight
    const lv_color_t TERRA_DARK  = lv_color_hex(0xA64E33); // Bottom / leg shade
    const lv_color_t TERRA_DIM   = lv_color_hex(0x7C3E2A); // Calm dim terracotta for sleep
    const lv_color_t EYE_DARK    = lv_color_hex(0x140E0C); // Deep dark retro pixel eyes
    const lv_color_t SPARK_GOLD  = lv_color_hex(0xFBBF24); // Claude Thinking Sparkle gold
    const lv_color_t SPARK_DIM   = lv_color_hex(0x92400E);
    const lv_color_t ALERT_RED   = lv_color_hex(0xFF4D6D);
    const lv_color_t LOVE_PINK   = lv_color_hex(0xF472B6);
    const lv_color_t CHEEK_ROSY  = lv_color_hex(0xFB7185);
    const lv_color_t DIZZY_PURP  = lv_color_hex(0xC084FC);
    const lv_color_t SHADOW_COL  = lv_color_hex(0x1F1612);

    clawdClear(BG_COL.full);

    bool isThinking = (currentExpression == PET_NORMAL && now < clawdThinkingUntil);
    bool isDancing  = ((currentExpression == PET_HAPPY || currentExpression == PET_TICKLED) || (now < clawdDanceUntil && currentExpression == PET_NORMAL));
    bool isWaving   = (currentExpression == PET_CURIOUS || now < clawdWaveUntil);
    bool isWalking  = (currentExpression == PET_NORMAL && fabsf(clawdWalkTargetX - clawdWalkX) > 0.35f);

    // Compute body origin (bx = center col ~12, by = top row of body ~6)
    int bx = 12 + (int)roundf(clawdWalkX);
    int by = 6;
    int shakeX = 0;

    if (currentExpression == PET_SLEEPING) {
        by = 9; // Settled down low on the floor
    } else if (currentExpression == PET_SLEEPY) {
        uint32_t cyc = now % 3200;
        by = 7 + ((cyc < 2400) ? (int)(cyc * 2 / 2400) : 0);
    } else if (currentExpression == PET_BORED) {
        by = 8; // Slouched down
    } else if (currentExpression == PET_TICKLED) {
        shakeX = (int)roundf(sinf(now * 0.030f) * 1.0f);
        by = 5 + ((now / 110) % 2);
    } else if (isDancing) {
        by = 5 + ((now / 160) % 2);
    } else if (currentExpression == PET_SURPRISED) {
        by = (now - expressionStartTime < 300) ? 4 : 6;
    } else if (currentExpression == PET_GRUMPY) {
        if (now - expressionStartTime < 1600) {
            shakeX = ((now / 45) % 2 == 0) ? 1 : -1;
        }
    } else if (currentExpression == PET_DIZZY) {
        float ang = (now % 800) * (2.0f * 3.14159f / 800.0f);
        shakeX = (int)roundf(cosf(ang) * 1.5f);
        by = 6 + (int)roundf(sinf(ang) * 1.0f);
    } else if (isWalking) {
        by = 6 - ((now / 140) % 2);
    } else {
        // Gentle idle breathing bob
        by = 6 + ((sinf(now * 0.0028f) > 0.3f) ? 1 : 0);
    }

    bx = constrain(bx + shakeX, 6, 19);

    lv_color_t bodyCol  = (currentExpression == PET_SLEEPING) ? TERRA_DIM : TERRA_MAIN;
    lv_color_t topCol   = (currentExpression == PET_SLEEPING) ? TERRA_DARK : TERRA_LIGHT;
    lv_color_t shadeCol = TERRA_DARK;

    // 1. Subtle floor shadow
    int floorRow = 15;
    for (int dx = -5; dx <= 5; dx++) {
        clawdDrawCell(bx + dx, floorRow, SHADOW_COL);
    }

    // 2. Iconic Clawd Blocky Body (10 wide x 6 tall: bx-4 .. bx+5, by .. by+5)
    for (int r = 0; r < 6; r++) {
        for (int c = -4; c <= 5; c++) {
            lv_color_t col = (r == 0) ? topCol : ((r == 5) ? shadeCol : bodyCol);
            clawdDrawCell(bx + c, by + r, col);
        }
    }

    // 3. Cute Side Arms (left at bx-6..bx-5, right at bx+6..bx+7)
    int armLY = by + 2;
    int armRY = by + 2;
    if (isDancing || currentExpression == PET_TICKLED) {
        bool up = ((now / 160) % 2 == 0);
        armLY = by + (up ? 0 : 2);
        armRY = by + (up ? 2 : 0);
    } else if (currentExpression == PET_SURPRISED) {
        armLY = by; armRY = by;
    } else if (isWaving) {
        armRY = by + (((now / 180) % 2 == 0) ? 0 : 1);
    } else if (currentExpression == PET_SLEEPING || currentExpression == PET_BORED || currentExpression == PET_SAD) {
        armLY = by + 3; armRY = by + 3;
    }
    // Draw left arm (2x2) & right arm (2x2)
    clawdDrawCell(bx - 6, armLY,     bodyCol); clawdDrawCell(bx - 5, armLY,     bodyCol);
    clawdDrawCell(bx - 6, armLY + 1, shadeCol); clawdDrawCell(bx - 5, armLY + 1, bodyCol);
    clawdDrawCell(bx + 6, armRY,     bodyCol); clawdDrawCell(bx + 7, armRY,     bodyCol);
    clawdDrawCell(bx + 6, armRY + 1, bodyCol); clawdDrawCell(bx + 7, armRY + 1, shadeCol);

    // 4. Iconic 4 Little Legs (cols: bx-4, bx-2, bx+3, bx+5)
    int legBaseY = by + 6;
    if (currentExpression != PET_SLEEPING) {
        int step = (isWalking || isDancing || currentExpression == PET_TICKLED) ? ((now / 150) & 1) : 0;
        static const int8_t legCols[4] = {-4, -2, 3, 5};
        for (int i = 0; i < 4; i++) {
            int lift = ((i & 1) == step && (isWalking || isDancing || currentExpression == PET_TICKLED)) ? 1 : 0;
            int len = 2 - lift;
            for (int l = 0; l < len; l++) {
                clawdDrawCell(bx + legCols[i], legBaseY + l, shadeCol);
            }
        }
    } else {
        // Tucked legs when sleeping
        clawdDrawCell(bx - 4, legBaseY, TERRA_DIM);
        clawdDrawCell(bx - 2, legBaseY, TERRA_DIM);
        clawdDrawCell(bx + 3, legBaseY, TERRA_DIM);
        clawdDrawCell(bx + 5, legBaseY, TERRA_DIM);
    }

    // 5. Expressive Eyes on Clawd's Face!
    int gazeDx = constrain((int)roundf(petSmoothX / 12.0f), -1, 1);
    int gazeDy = constrain((int)roundf(petSmoothY / 12.0f), -1, 1);
    int eLx = bx - 2 + gazeDx;
    int eRx = bx + 3 + gazeDx;
    int eY  = by + 2 + (isThinking ? -1 : gazeDy);

    bool blinkNow = isBlinking &&
        (currentExpression == PET_NORMAL || currentExpression == PET_CURIOUS ||
         currentExpression == PET_GRUMPY || currentExpression == PET_SAD ||
         currentExpression == PET_BORED  || currentExpression == PET_SLEEPY);

    if (blinkNow || currentExpression == PET_SLEEPING) {
        // Closed horizontal eyes
        clawdDrawCell(eLx - 1, by + 3, EYE_DARK); clawdDrawCell(eLx, by + 3, EYE_DARK);
        clawdDrawCell(eRx,     by + 3, EYE_DARK); clawdDrawCell(eRx + 1, by + 3, EYE_DARK);
    } else if (currentExpression == PET_HAPPY || currentExpression == PET_TICKLED) {
        // Happy ^ ^ eyes + rosy cheeks!
        clawdDrawCell(eLx - 1, by + 3, EYE_DARK); clawdDrawCell(eLx, by + 2, EYE_DARK); clawdDrawCell(eLx + 1, by + 3, EYE_DARK);
        clawdDrawCell(eRx - 1, by + 3, EYE_DARK); clawdDrawCell(eRx, by + 2, EYE_DARK); clawdDrawCell(eRx + 1, by + 3, EYE_DARK);
        clawdDrawCell(bx - 4, by + 4, CHEEK_ROSY); clawdDrawCell(bx + 5, by + 4, CHEEK_ROSY);
    } else if (currentExpression == PET_LOVE) {
        // Glowing pink eyes + blush cheeks + floating heart above head!
        clawdDrawCell(eLx, by + 2, LOVE_PINK); clawdDrawCell(eLx, by + 3, LOVE_PINK);
        clawdDrawCell(eRx, by + 2, LOVE_PINK); clawdDrawCell(eRx, by + 3, LOVE_PINK);
        clawdDrawCell(bx - 4, by + 4, CHEEK_ROSY); clawdDrawCell(bx + 5, by + 4, CHEEK_ROSY);
        int hy = 2 + (((now / 350) % 2 == 0) ? 0 : -1);
        clawdDrawMiniHeart(bx, hy, LOVE_PINK);
    } else if (currentExpression == PET_GRUMPY) {
        // Angry slanted eyes + red ! alert above head!
        clawdDrawCell(eLx - 1, by + 1, EYE_DARK); clawdDrawCell(eLx, by + 2, EYE_DARK); clawdDrawCell(eLx, by + 3, EYE_DARK);
        clawdDrawCell(eRx + 1, by + 1, EYE_DARK); clawdDrawCell(eRx, by + 2, EYE_DARK); clawdDrawCell(eRx, by + 3, EYE_DARK);
        // Red exclamation mark '!' above head
        clawdDrawCell(bx + 1, 1, ALERT_RED); clawdDrawCell(bx + 1, 2, ALERT_RED);
        clawdDrawCell(bx + 1, 4, ALERT_RED);
    } else if (currentExpression == PET_SURPRISED) {
        // Wide eyes + golden '!' above head
        clawdDrawCell(eLx, by + 1, EYE_DARK); clawdDrawCell(eLx, by + 2, EYE_DARK); clawdDrawCell(eLx, by + 3, EYE_DARK);
        clawdDrawCell(eRx, by + 1, EYE_DARK); clawdDrawCell(eRx, by + 2, EYE_DARK); clawdDrawCell(eRx, by + 3, EYE_DARK);
        clawdDrawCell(bx + 1, 1, SPARK_GOLD); clawdDrawCell(bx + 1, 2, SPARK_GOLD);
        clawdDrawCell(bx + 1, 4, SPARK_GOLD);
    } else if (currentExpression == PET_DIZZY) {
        // Spinning purple/dark dizzy eyes
        int p = (now / 120) & 1;
        clawdDrawCell(eLx, by + 2 + p, DIZZY_PURP); clawdDrawCell(eLx, by + 3 - p, EYE_DARK);
        clawdDrawCell(eRx, by + 3 - p, DIZZY_PURP); clawdDrawCell(eRx, by + 2 + p, EYE_DARK);
    } else if (currentExpression == PET_BORED || currentExpression == PET_SLEEPY) {
        // Half-closed sleepy/bored eyes
        clawdDrawCell(eLx - 1, by + 3, EYE_DARK); clawdDrawCell(eLx, by + 3, EYE_DARK);
        clawdDrawCell(eRx,     by + 3, EYE_DARK); clawdDrawCell(eRx + 1, by + 3, EYE_DARK);
    } else if (currentExpression == PET_SAD) {
        clawdDrawCell(eLx, by + 3, EYE_DARK); clawdDrawCell(eLx, by + 4, EYE_DARK);
        clawdDrawCell(eRx, by + 3, EYE_DARK); clawdDrawCell(eRx, by + 4, EYE_DARK);
    } else {
        // Classic iconic Clawd 1x2 dark pixel eyes!
        int eyClamped = constrain(eY, by + 1, by + 3);
        clawdDrawCell(eLx, eyClamped, EYE_DARK); clawdDrawCell(eLx, eyClamped + 1, EYE_DARK);
        clawdDrawCell(eRx, eyClamped, EYE_DARK); clawdDrawCell(eRx, eyClamped + 1, EYE_DARK);
    }

    // 6. Extra Floating Effects above Clawd!
    if (isThinking) {
        // Claude's iconic rotating ✳ thinking sparkle!
        int spFrame = (now / 200) & 3;
        clawdDrawSparkle(bx + 5, 2, spFrame, SPARK_GOLD, SPARK_DIM);
    } else if (isDancing) {
        // Celebratory sparkles popping on both sides!
        int sp = (now / 180) & 1;
        clawdDrawCell(bx - 7, 3 + sp, SPARK_GOLD);
        clawdDrawCell(bx + 8, 4 - sp, SPARK_GOLD);
        clawdDrawCell(bx + 1, 2 + sp, TERRA_LIGHT);
    } else if (currentExpression == PET_SLEEPING) {
        // Floating warm-peach z Z
        int p1 = (int)(((now % 2600) / 2600.0f) * 4.0f);
        int p2 = (int)((((now + 1300) % 2600) / 2600.0f) * 4.0f);
        clawdDrawGlyphZ(bx + 5, 5 - p1, false, TERRA_DARK);
        clawdDrawGlyphZ(bx + 8, 4 - p2, true,  TERRA_LIGHT);
    }

    lv_obj_invalidate(clawd_canvas);
}

void CompanionUI::buildClawdTab(lv_obj_t *parent) {
    lv_obj_set_style_bg_color(parent, lv_color_hex(0x090807), 0);
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);

    // Warm dark Claude-style OLED frame (shares full interactive touch engine!)
    clawd_chassis = lv_obj_create(parent);
    lv_obj_set_size(clawd_chassis, 224, 256);
    lv_obj_align(clawd_chassis, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(clawd_chassis, lv_color_hex(0x090807), 0);
    lv_obj_set_style_border_color(clawd_chassis, lv_color_hex(0x3B231A), 0);
    lv_obj_set_style_border_width(clawd_chassis, 2, 0);
    lv_obj_set_style_radius(clawd_chassis, 26, 0);
    lv_obj_set_style_pad_all(clawd_chassis, 0, 0);
    lv_obj_clear_flag(clawd_chassis, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(clawd_chassis, pet_touch_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(clawd_chassis, pet_touch_cb, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(clawd_chassis, pet_touch_cb, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(clawd_chassis, pet_touch_cb, LV_EVENT_PRESS_LOST, NULL);

    // Reuse the shared 208x144 pixel canvas buffer (saves 60KB internal RAM!)
    clawd_canvas_buf = pet_canvas_buf;

    if (clawd_canvas_buf) {
        clawd_canvas = lv_canvas_create(clawd_chassis);
        lv_canvas_set_buffer(clawd_canvas, clawd_canvas_buf, PET_CANVAS_W, PET_CANVAS_H, LV_IMG_CF_TRUE_COLOR);
        lv_obj_align(clawd_canvas, LV_ALIGN_CENTER, 0, 0);
        lv_obj_clear_flag(clawd_canvas, LV_OBJ_FLAG_CLICKABLE);
    }

    clawdNextActionMs = millis() + 4500;
}

// ==========================================
// 8. CODEX TAB (OpenAI Codex Cyber-Terminal Hover Bot)
// ==========================================
static inline void codexClear(uint16_t bg565) {
    if (!codex_canvas_buf) return;
    int total = PET_CANVAS_W * PET_CANVAS_H;
    for (int i = 0; i < total; i++) {
        codex_canvas_buf[i].full = bg565;
    }
}

static inline void codexDrawCell(int col, int row, lv_color_t col565) {
    if (!codex_canvas_buf || col < 0 || col >= PET_GRID_W || row < 0 || row >= PET_GRID_H) return;
    int x0 = col * PET_CELL + 1;
    int y0 = row * PET_CELL + 1;
    uint16_t raw = col565.full;
    for (int y = y0; y < y0 + (PET_CELL - 2); y++) {
        lv_color_t *line = &codex_canvas_buf[y * PET_CANVAS_W + x0];
        for (int x = 0; x < (PET_CELL - 2); x++) {
            line[x].full = raw;
        }
    }
}

static void renderCodexPixelCharacter(uint32_t now) {
    if (!codex_canvas || !codex_canvas_buf) return;

    const lv_color_t BG_COL       = lv_color_hex(0x06070B);
    const lv_color_t SHELL_INDIGO = lv_color_hex(0x6366F1); // Codex Electric Indigo
    const lv_color_t SHELL_LIGHT  = lv_color_hex(0xA5B4FC); // Crisp top rim highlight
    const lv_color_t SHELL_DARK   = lv_color_hex(0x3730A3); // Deep indigo shade
    const lv_color_t SHELL_DIM    = lv_color_hex(0x27235C); // Calm sleep shell
    const lv_color_t VISOR_BG     = lv_color_hex(0x0A0D18); // Dark terminal visor screen
    const lv_color_t EMERALD      = lv_color_hex(0x10B981); // OpenAI Signature Emerald
    const lv_color_t EMERALD_HI   = lv_color_hex(0x6EE7B7); // Bright terminal green-cyan
    const lv_color_t ICE_WHITE    = lv_color_hex(0xF8FAFC);
    const lv_color_t ALERT_RED    = lv_color_hex(0xFF4D6D);
    const lv_color_t LOVE_PINK    = lv_color_hex(0xF472B6);
    const lv_color_t CHEEK_PINK   = lv_color_hex(0xFB7185);
    const lv_color_t PURP_GLITCH  = lv_color_hex(0xC084FC);
    const lv_color_t THRUST_CYAN  = lv_color_hex(0x38BDF8);

    codexClear(BG_COL.full);

    bool isCoding  = (currentExpression == PET_NORMAL && now < codexCodingUntil);
    bool isSuccess = ((currentExpression == PET_HAPPY) || (currentExpression == PET_NORMAL && now < codexSuccessUntil));

    // Smooth anti-gravity hover motion!
    int cx = 12;
    int by = 4;
    int shakeX = 0;

    if (currentExpression == PET_SLEEPING) {
        by = 7; // Powered down, resting low
    } else if (currentExpression == PET_SLEEPY) {
        uint32_t cyc = now % 3200;
        by = 5 + ((cyc < 2400) ? (int)(cyc * 2 / 2400) : 0);
    } else if (currentExpression == PET_BORED) {
        by = 6;
    } else if (currentExpression == PET_TICKLED) {
        shakeX = (int)roundf(sinf(now * 0.030f) * 1.0f);
        by = 3 + ((now / 110) % 2);
    } else if (isSuccess) {
        by = 3 + ((now / 160) % 2);
    } else if (currentExpression == PET_SURPRISED) {
        by = (now - expressionStartTime < 300) ? 2 : 4;
    } else if (currentExpression == PET_GRUMPY) {
        if (now - expressionStartTime < 1600) {
            shakeX = ((now / 45) % 2 == 0) ? 1 : -1;
        }
    } else if (currentExpression == PET_DIZZY) {
        float ang = (now % 800) * (2.0f * 3.14159f / 800.0f);
        shakeX = (int)roundf(cosf(ang) * 1.6f);
        by = 4 + (int)roundf(sinf(ang) * 1.2f);
    } else {
        // Smooth anti-gravity hover bob
        by = 4 + (int)roundf(sinf(now * 0.0032f) * 1.0f);
    }

    cx = constrain(cx + shakeX, 7, 18);

    lv_color_t frameCol = (currentExpression == PET_SLEEPING) ? SHELL_DIM :
                          (currentExpression == PET_GRUMPY)   ? ALERT_RED :
                          (isSuccess)                         ? EMERALD   : SHELL_INDIGO;
    lv_color_t topCol   = (currentExpression == PET_SLEEPING) ? SHELL_DIM :
                          (currentExpression == PET_GRUMPY)   ? ALERT_RED :
                          (isSuccess)                         ? EMERALD_HI : SHELL_LIGHT;
    lv_color_t shadeCol = (currentExpression == PET_SLEEPING) ? SHELL_DIM : SHELL_DARK;

    // 1. Cyber-Bot Rounded Head Frame (14 wide x 9 tall: cx-6..cx+7, by..by+8)
    for (int r = 0; r < 9; r++) {
        for (int c = -6; c <= 7; c++) {
            // Chamfered cyber corners
            if ((r == 0 || r == 8) && (c == -6 || c == 7)) continue;
            bool isBorder = (r == 0 || r == 8 || c == -6 || c == 7 ||
                             (r == 1 && (c == -5 || c == 6)) || (r == 7 && (c == -5 || c == 6)));
            if (isBorder) {
                lv_color_t col = (r == 0) ? topCol : ((r == 8) ? shadeCol : frameCol);
                codexDrawCell(cx + c, by + r, col);
            } else {
                codexDrawCell(cx + c, by + r, VISOR_BG);
            }
        }
    }

    // 2. Floating Side Cyber-Ear Pods (cx-8 and cx+9)
    int podY = by + 3;
    if (isSuccess || currentExpression == PET_TICKLED) {
        podY = by + 1 + ((now / 150) % 2);
    } else if (currentExpression == PET_SLEEPING || currentExpression == PET_SAD) {
        podY = by + 5;
    }
    lv_color_t podCol = (currentExpression == PET_SLEEPING) ? SHELL_DIM :
                        (currentExpression == PET_GRUMPY)   ? ALERT_RED : EMERALD;
    codexDrawCell(cx - 8, podY,     podCol);
    codexDrawCell(cx - 8, podY + 1, shadeCol);
    codexDrawCell(cx + 9, podY,     podCol);
    codexDrawCell(cx + 9, podY + 1, shadeCol);

    // 3. Anti-Gravity Hover Thruster Glow underneath (powered off during deep sleep)
    if (currentExpression != PET_SLEEPING) {
        int pulse = (now / 130) & 1;
        lv_color_t tCol = (currentExpression == PET_GRUMPY) ? ALERT_RED :
                          (isSuccess) ? EMERALD_HI : THRUST_CYAN;
        codexDrawCell(cx - 2, by + 10, tCol);
        codexDrawCell(cx + 3, by + 10, tCol);
        if (pulse == 0) {
            codexDrawCell(cx - 1, by + 11, SHELL_INDIGO);
            codexDrawCell(cx + 2, by + 11, SHELL_INDIGO);
        } else {
            codexDrawCell(cx,     by + 11, tCol);
            codexDrawCell(cx + 1, by + 11, tCol);
        }
    }

    // 4. Expressive Terminal Visor Face inside (cx-4..cx+5, by+2..by+6)
    int gazeDx = constrain((int)roundf(petSmoothX / 11.0f), -1, 1);
    int gazeDy = constrain((int)roundf(petSmoothY / 12.0f), -1, 1);
    int eLx = cx - 2 + gazeDx;
    int eRx = cx + 3 + gazeDx;
    int eY  = by + 3 + gazeDy;

    bool blinkNow = isBlinking &&
        (currentExpression == PET_NORMAL || currentExpression == PET_CURIOUS ||
         currentExpression == PET_GRUMPY || currentExpression == PET_SAD ||
         currentExpression == PET_BORED  || currentExpression == PET_SLEEPY);

    if (isCoding && !blinkNow) {
        // Signature Codex '>_ ' terminal coding prompt + animated code stream!
        // '>' prompt on left
        codexDrawCell(cx - 4, by + 2, EMERALD_HI);
        codexDrawCell(cx - 3, by + 3, EMERALD_HI);
        codexDrawCell(cx - 4, by + 4, EMERALD_HI);
        // Blinking '_' cursor
        if ((now / 260) % 2 == 0) {
            codexDrawCell(cx - 1, by + 4, ICE_WHITE);
            codexDrawCell(cx,     by + 4, ICE_WHITE);
        }
        // Animated streaming code bits on right side of visor
        int tickBit = (now / 150);
        for (int row = 0; row < 3; row++) {
            int len = 1 + ((tickBit + row * 2) % 3);
            for (int k = 0; k < len; k++) {
                codexDrawCell(cx + 2 + k, by + 2 + row, (row == 1) ? EMERALD_HI : SHELL_LIGHT);
            }
        }
        // Orbiting neural node above head!
        int orbX = cx + (int)roundf(cosf(now * 0.008f) * 5.0f);
        codexDrawCell(orbX, max(0, by - 2), EMERALD_HI);
    } else if (blinkNow || currentExpression == PET_SLEEPING) {
        lv_color_t bCol = (currentExpression == PET_SLEEPING) ? SHELL_LIGHT : EMERALD_HI;
        codexDrawCell(eLx - 1, by + 4, bCol); codexDrawCell(eLx, by + 4, bCol);
        codexDrawCell(eRx,     by + 4, bCol); codexDrawCell(eRx + 1, by + 4, bCol);
    } else if (currentExpression == PET_HAPPY || currentExpression == PET_TICKLED) {
        // Joyful ^ ^ emerald visor arcs + rosy pixel cheeks + tiny smile
        codexDrawCell(eLx - 1, by + 4, EMERALD_HI); codexDrawCell(eLx, by + 3, EMERALD_HI); codexDrawCell(eLx + 1, by + 4, EMERALD_HI);
        codexDrawCell(eRx - 1, by + 4, EMERALD_HI); codexDrawCell(eRx, by + 3, EMERALD_HI); codexDrawCell(eRx + 1, by + 4, EMERALD_HI);
        codexDrawCell(cx - 4, by + 5, CHEEK_PINK); codexDrawCell(cx + 5, by + 5, CHEEK_PINK);
        codexDrawCell(cx, by + 6, ICE_WHITE); codexDrawCell(cx + 1, by + 6, ICE_WHITE);
    } else if (currentExpression == PET_LOVE) {
        // Glowing pink heart visor eyes + floating heart
        codexDrawCell(cx - 3, by + 3, LOVE_PINK); codexDrawCell(cx - 1, by + 3, LOVE_PINK);
        codexDrawCell(cx - 3, by + 4, LOVE_PINK); codexDrawCell(cx - 2, by + 4, LOVE_PINK); codexDrawCell(cx - 1, by + 4, LOVE_PINK);
        codexDrawCell(cx - 2, by + 5, LOVE_PINK);
        codexDrawCell(cx + 2, by + 3, LOVE_PINK); codexDrawCell(cx + 4, by + 3, LOVE_PINK);
        codexDrawCell(cx + 2, by + 4, LOVE_PINK); codexDrawCell(cx + 3, by + 4, LOVE_PINK); codexDrawCell(cx + 4, by + 4, LOVE_PINK);
        codexDrawCell(cx + 3, by + 5, LOVE_PINK);
        int hy = max(0, by - 2 - (((now / 350) % 2 == 0) ? 0 : 1));
        codexDrawCell(cx, hy, LOVE_PINK); codexDrawCell(cx + 1, hy, LOVE_PINK);
    } else if (currentExpression == PET_GRUMPY) {
        // Red syntax-error visor eyes (> <) + red '!' alert above!
        codexDrawCell(cx - 3, by + 2, ALERT_RED); codexDrawCell(cx - 2, by + 3, ALERT_RED); codexDrawCell(cx - 3, by + 4, ALERT_RED);
        codexDrawCell(cx + 4, by + 2, ALERT_RED); codexDrawCell(cx + 3, by + 3, ALERT_RED); codexDrawCell(cx + 4, by + 4, ALERT_RED);
        codexDrawCell(cx - 1, by + 6, ALERT_RED); codexDrawCell(cx, by + 5, ALERT_RED); codexDrawCell(cx + 1, by + 5, ALERT_RED); codexDrawCell(cx + 2, by + 6, ALERT_RED);
        codexDrawCell(cx, max(0, by - 3), ALERT_RED); codexDrawCell(cx, max(0, by - 2), ALERT_RED);
    } else if (currentExpression == PET_SURPRISED) {
        // Wide ice-white visor O O + open mouth
        codexDrawCell(eLx, by + 2, ICE_WHITE); codexDrawCell(eLx, by + 3, ICE_WHITE); codexDrawCell(eLx, by + 4, ICE_WHITE);
        codexDrawCell(eRx, by + 2, ICE_WHITE); codexDrawCell(eRx, by + 3, ICE_WHITE); codexDrawCell(eRx, by + 4, ICE_WHITE);
        codexDrawCell(cx, by + 6, EMERALD_HI); codexDrawCell(cx + 1, by + 6, EMERALD_HI);
    } else if (currentExpression == PET_DIZZY) {
        // Glitching purple visor eyes
        int p = (now / 110) & 1;
        codexDrawCell(eLx - p, by + 3, PURP_GLITCH); codexDrawCell(eLx + p, by + 4, ICE_WHITE);
        codexDrawCell(eRx + p, by + 3, PURP_GLITCH); codexDrawCell(eRx - p, by + 4, ICE_WHITE);
        codexDrawCell(cx - 1, by + 6, PURP_GLITCH); codexDrawCell(cx + 1, by + 6, PURP_GLITCH);
    } else if (currentExpression == PET_BORED || currentExpression == PET_SLEEPY) {
        // Half-lidded cool indigo visor
        codexDrawCell(eLx - 1, by + 4, SHELL_LIGHT); codexDrawCell(eLx, by + 4, SHELL_LIGHT);
        codexDrawCell(eRx,     by + 4, SHELL_LIGHT); codexDrawCell(eRx + 1, by + 4, SHELL_LIGHT);
        codexDrawCell(cx, by + 6, SHELL_INDIGO); codexDrawCell(cx + 1, by + 6, SHELL_INDIGO);
    } else if (currentExpression == PET_SAD) {
        codexDrawCell(eLx, by + 4, THRUST_CYAN); codexDrawCell(eLx, by + 5, THRUST_CYAN);
        codexDrawCell(eRx, by + 4, THRUST_CYAN); codexDrawCell(eRx, by + 5, THRUST_CYAN);
    } else {
        // Normal / Curious: Crisp glowing emerald-white eyes + blinking terminal '_' mouth!
        int ey = constrain(eY, by + 2, by + 4);
        codexDrawCell(eLx, ey, ICE_WHITE); codexDrawCell(eLx, ey + 1, EMERALD_HI);
        codexDrawCell(eRx, ey, ICE_WHITE); codexDrawCell(eRx, ey + 1, EMERALD_HI);
        if (currentExpression == PET_CURIOUS) {
            // Make one eye taller when curious
            codexDrawCell(eLx, max(by + 2, ey - 1), ICE_WHITE);
        }
        // Subtle blinking terminal prompt cursor '_' as mouth!
        if ((now / 550) % 2 == 0) {
            codexDrawCell(cx, by + 6, EMERALD);
            codexDrawCell(cx + 1, by + 6, EMERALD);
        }
    }

    // 5. Floating Sleep z Z or Success Checkmark Sparkle
    if (currentExpression == PET_SLEEPING) {
        int p1 = (int)(((now % 2600) / 2600.0f) * 3.0f);
        int p2 = (int)((((now + 1300) % 2600) / 2600.0f) * 3.0f);
        clawdDrawGlyphZ(cx + 6, 4 - p1, false, SHELL_INDIGO);
        clawdDrawGlyphZ(cx + 9, 3 - p2, true,  SHELL_LIGHT);
    } else if (isSuccess) {
        int sp = (now / 180) & 1;
        codexDrawCell(cx - 7, 1 + sp, EMERALD_HI);
        codexDrawCell(cx + 8, 2 - sp, EMERALD_HI);
    }

    lv_obj_invalidate(codex_canvas);
}

void CompanionUI::buildCodexTab(lv_obj_t *parent) {
    lv_obj_set_style_bg_color(parent, lv_color_hex(0x06070B), 0);
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);

    // Sleek OpenAI Codex obsidian-indigo frame (shares full interactive touch engine!)
    codex_chassis = lv_obj_create(parent);
    lv_obj_set_size(codex_chassis, 224, 256);
    lv_obj_align(codex_chassis, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(codex_chassis, lv_color_hex(0x06070B), 0);
    lv_obj_set_style_border_color(codex_chassis, lv_color_hex(0x23265A), 0);
    lv_obj_set_style_border_width(codex_chassis, 2, 0);
    lv_obj_set_style_radius(codex_chassis, 26, 0);
    lv_obj_set_style_pad_all(codex_chassis, 0, 0);
    lv_obj_clear_flag(codex_chassis, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(codex_chassis, pet_touch_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(codex_chassis, pet_touch_cb, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(codex_chassis, pet_touch_cb, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(codex_chassis, pet_touch_cb, LV_EVENT_PRESS_LOST, NULL);

    // Reuse the shared 208x144 pixel canvas buffer (0 extra RAM!)
    codex_canvas_buf = pet_canvas_buf;

    if (codex_canvas_buf) {
        codex_canvas = lv_canvas_create(codex_chassis);
        lv_canvas_set_buffer(codex_canvas, codex_canvas_buf, PET_CANVAS_W, PET_CANVAS_H, LV_IMG_CF_TRUE_COLOR);
        lv_obj_align(codex_canvas, LV_ALIGN_CENTER, 0, 0);
        lv_obj_clear_flag(codex_canvas, LV_OBJ_FLAG_CLICKABLE);
    }

    codexNextActionMs = millis() + 4000;
}

void CompanionUI::init() {
    tabview = lv_tabview_create(lv_scr_act(), LV_DIR_TOP, 0);
    lv_obj_set_style_bg_color(tabview, lv_color_hex(0x080B12), 0);

    // Tab 0: Airplane Radar (left of watch)
    // Tab 1: Watch Face (center)
    // Tab 2: Desk Pet (right of watch)
    // Tab 3: Clawd - Claude Code Mascot
    // Tab 4: Codex - OpenAI Codex Cyber-Terminal Bot
    lv_obj_t *tab_radar = lv_tabview_add_tab(tabview, "Radar");
    lv_obj_t *tab_watch = lv_tabview_add_tab(tabview, "Watch");
    lv_obj_t *tab_pet   = lv_tabview_add_tab(tabview, "DeskPet");
    lv_obj_t *tab_clawd = lv_tabview_add_tab(tabview, "Clawd");
    lv_obj_t *tab_codex = lv_tabview_add_tab(tabview, "Codex");

    buildRadarTab(tab_radar);
    buildWatchTab(tab_watch);
    buildDeskPetTab(tab_pet);
    buildClawdTab(tab_clawd);
    buildCodexTab(tab_codex);

    updateRadar(NetworkManager::getRadarFlights(), NetworkManager::getRadarFlightCount());

    // Disable touch finger-swipe scrolling between tabs (screens are switched via physical buttons)
    lv_obj_t *tv_content = lv_tabview_get_content(tabview);
    if (tv_content) {
        lv_obj_clear_flag(tv_content, LV_OBJ_FLAG_SCROLLABLE);
    }

    // Default to the Watch face in the center (Tab 1)
    lv_tabview_set_act(tabview, 1, LV_ANIM_OFF);

    // ==========================================
    // CHARGING PLUG-IN POPUP OVERLAY (3-second auto-dismiss on lv_layer_top)
    // ==========================================
    charge_popup_card = lv_obj_create(lv_layer_top());
    lv_obj_set_size(charge_popup_card, 166, 148);
    lv_obj_align(charge_popup_card, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(charge_popup_card, lv_color_hex(0x09111B), 0);
    lv_obj_set_style_bg_opa(charge_popup_card, LV_OPA_90, 0);
    lv_obj_set_style_border_color(charge_popup_card, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_border_width(charge_popup_card, 2, 0);
    lv_obj_set_style_radius(charge_popup_card, 20, 0);
    lv_obj_set_style_pad_all(charge_popup_card, 0, 0);
    lv_obj_clear_flag(charge_popup_card, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(charge_popup_card, LV_OBJ_FLAG_HIDDEN);

    // Battery body outline (86 x 44)
    lv_obj_t *pop_bat_body = lv_obj_create(charge_popup_card);
    lv_obj_set_size(pop_bat_body, 86, 44);
    lv_obj_align(pop_bat_body, LV_ALIGN_TOP_MID, -4, 24);
    lv_obj_set_style_bg_color(pop_bat_body, lv_color_hex(0x0F172A), 0);
    lv_obj_set_style_border_color(pop_bat_body, lv_color_hex(0x34D399), 0);
    lv_obj_set_style_border_width(pop_bat_body, 3, 0);
    lv_obj_set_style_radius(pop_bat_body, 8, 0);
    lv_obj_set_style_pad_all(pop_bat_body, 3, 0);
    lv_obj_clear_flag(pop_bat_body, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    // Positive battery terminal nub on right
    lv_obj_t *pop_bat_tip = lv_obj_create(charge_popup_card);
    lv_obj_set_size(pop_bat_tip, 7, 18);
    lv_obj_align_to(pop_bat_tip, pop_bat_body, LV_ALIGN_OUT_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(pop_bat_tip, lv_color_hex(0x34D399), 0);
    lv_obj_set_style_border_width(pop_bat_tip, 0, 0);
    lv_obj_set_style_radius(pop_bat_tip, 3, 0);
    lv_obj_clear_flag(pop_bat_tip, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    // Animated inner emerald charge bar (max width = 74, height = 32)
    charge_popup_fill = lv_obj_create(pop_bat_body);
    lv_obj_set_size(charge_popup_fill, 40, 32);
    lv_obj_align(charge_popup_fill, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_bg_color(charge_popup_fill, lv_color_hex(0x10B981), 0);
    lv_obj_set_style_border_width(charge_popup_fill, 0, 0);
    lv_obj_set_style_radius(charge_popup_fill, 4, 0);
    lv_obj_clear_flag(charge_popup_fill, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    // Yellow lightning bolt centered over the battery
    lv_obj_t *pop_bolt = lv_label_create(pop_bat_body);
    lv_label_set_text(pop_bolt, LV_SYMBOL_CHARGE);
    lv_obj_set_style_text_font(pop_bolt, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(pop_bolt, lv_color_hex(0xFACC15), 0);
    lv_obj_align(pop_bolt, LV_ALIGN_CENTER, 0, 0);

    // Percentage readout
    charge_popup_pct = lv_label_create(charge_popup_card);
    lv_label_set_text(charge_popup_pct, "100%");
    lv_obj_set_style_text_font(charge_popup_pct, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(charge_popup_pct, lv_color_hex(0xF8FAFC), 0);
    lv_obj_align(charge_popup_pct, LV_ALIGN_TOP_MID, 0, 78);

    // "CHARGING" caption
    lv_obj_t *pop_lbl = lv_label_create(charge_popup_card);
    lv_label_set_text(pop_lbl, "CHARGING");
    lv_obj_set_style_text_font(pop_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(pop_lbl, lv_color_hex(0x34D399), 0);
    lv_obj_align(pop_lbl, LV_ALIGN_BOTTOM_MID, 0, -14);

    // ==========================================
    // MESSAGE / NOTIFICATION TOAST OVERLAY (compact top card so face stays visible!)
    // ==========================================
    msg_popup_card = lv_obj_create(lv_layer_top());
    lv_obj_set_size(msg_popup_card, 218, 62);
    lv_obj_align(msg_popup_card, LV_ALIGN_TOP_MID, 0, 8);
    lv_obj_set_style_bg_color(msg_popup_card, lv_color_hex(0x07101C), 0);
    lv_obj_set_style_bg_opa(msg_popup_card, LV_OPA_90, 0);
    lv_obj_set_style_border_color(msg_popup_card, lv_color_hex(0x00F0FF), 0);
    lv_obj_set_style_border_width(msg_popup_card, 2, 0);
    lv_obj_set_style_radius(msg_popup_card, 14, 0);
    lv_obj_set_style_pad_hor(msg_popup_card, 10, 0);
    lv_obj_set_style_pad_ver(msg_popup_card, 6, 0);
    lv_obj_clear_flag(msg_popup_card, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(msg_popup_card, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(msg_popup_card, [](lv_event_t *e) {
        if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
            dismissPersistentBannerIfAny();
        }
    }, LV_EVENT_CLICKED, nullptr);

    msg_popup_title = lv_label_create(msg_popup_card);
    lv_label_set_text(msg_popup_title, "IPHONE");
    lv_obj_set_style_text_font(msg_popup_title, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(msg_popup_title, lv_color_hex(0x38BDF8), 0);
    lv_obj_align(msg_popup_title, LV_ALIGN_TOP_LEFT, 2, 0);

    msg_popup_body = lv_label_create(msg_popup_card);
    lv_label_set_text(msg_popup_body, "");
    lv_label_set_long_mode(msg_popup_body, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_width(msg_popup_body, 194);
    lv_obj_set_style_text_font(msg_popup_body, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(msg_popup_body, lv_color_hex(0xF8FAFC), 0);
    lv_obj_align(msg_popup_body, LV_ALIGN_BOTTOM_LEFT, 2, -2);

    // ==========================================
    // MUSIC NOW-PLAYING PILL (bottom overlay while iPhone music plays)
    // ==========================================
    music_pill_card = lv_obj_create(lv_layer_top());
    lv_obj_set_size(music_pill_card, 212, 30);
    lv_obj_align(music_pill_card, LV_ALIGN_BOTTOM_MID, 0, -10);
    lv_obj_set_style_bg_color(music_pill_card, lv_color_hex(0x0A1322), 0);
    lv_obj_set_style_bg_opa(music_pill_card, LV_OPA_90, 0);
    lv_obj_set_style_border_color(music_pill_card, lv_color_hex(0xA855F7), 0);
    lv_obj_set_style_border_width(music_pill_card, 1, 0);
    lv_obj_set_style_radius(music_pill_card, 14, 0);
    lv_obj_set_style_pad_hor(music_pill_card, 10, 0);
    lv_obj_set_style_pad_ver(music_pill_card, 4, 0);
    lv_obj_clear_flag(music_pill_card, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(music_pill_card, LV_OBJ_FLAG_HIDDEN);

    music_pill_lbl = lv_label_create(music_pill_card);
    lv_label_set_text(music_pill_lbl, LV_SYMBOL_AUDIO " MUSIC PLAYING");
    lv_label_set_long_mode(music_pill_lbl, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_width(music_pill_lbl, 190);
    lv_obj_set_style_text_font(music_pill_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(music_pill_lbl, lv_color_hex(0xE9D5FF), 0);
    lv_obj_align(music_pill_lbl, LV_ALIGN_CENTER, 0, 0);
}

static void savePreAlertStateIfNeeded() {
    if (!hasSavedAlertState && !isCallRinging) {
        if (currentExpression != PET_MAIL_ALERT && currentExpression != PET_CALL_RINGING) {
            prevExprBeforeAlert = isMusicDancing ? PET_DANCING : currentExpression;
        } else {
            prevExprBeforeAlert = isMusicDancing ? PET_DANCING : PET_NORMAL;
        }
        prevTabBeforeAlert = CompanionUI::getCurrentTab();
        hasSavedAlertState = true;
    }
}

static void restorePostAlertState() {
    PetExpression target = isMusicDancing ? PET_DANCING : prevExprBeforeAlert;
    if (target == PET_MAIL_ALERT || target == PET_CALL_RINGING) {
        target = PET_NORMAL;
    }
    uint16_t restoreTab = prevTabBeforeAlert;
    hasSavedAlertState = false;
    alertRestoreAtMs = 0;
    CompanionUI::setPetExpression(target);
    if (restoreTab != 2 && !isMusicDancing) {
        CompanionUI::setTab(restoreTab);
    }
}

void CompanionUI::showMessagePopup(const char* title, const char* body) {
    if (!msg_popup_card || !body) return;
    if (isCallRinging) return; // Don't override active incoming call ringing!

    savePreAlertStateIfNeeded();
    alertIsWhatsApp = false;
    msgPopupPersistent = false;
    lv_obj_clear_flag(msg_popup_card, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_set_style_border_color(msg_popup_card, lv_color_hex(0xFACC15), 0);
    if (msg_popup_title) {
        lv_obj_set_style_text_color(msg_popup_title, lv_color_hex(0xFACC15), 0);
        lv_label_set_text(msg_popup_title, (title && title[0]) ? title : "MESSAGE");
    }
    if (msg_popup_body) {
        lv_label_set_text(msg_popup_body, body);
    }

    uint32_t now = millis();
    msgPopupUntil = now + 10000;     // Exact 10 seconds!
    alertRestoreAtMs = now + 10000;
    lv_obj_clear_flag(msg_popup_card, LV_OBJ_FLAG_HIDDEN);
    lastInteractionTime = now;
    if (getCurrentTab() != 2) setTab(2);
    setPetExpression(PET_MAIL_ALERT);
}

void CompanionUI::showAppleNotification(const char* appTag, const char* title, const char* body) {
    if (!msg_popup_card || !appTag) return;
    uint32_t now = millis();

    // 1. Incoming Call ended (answered OR hung up before Missed Call arrives)
    if (strcmp(appTag, "CALL_END") == 0) {
        isCallRinging = false;
        if (!msgPopupPersistent) {
            msgPopupUntil = 0;
            lv_obj_add_flag(msg_popup_card, LV_OBJ_FLAG_HIDDEN);
        }
        restorePostAlertState();
        return;
    }

    // 2. Missed Call -> Leave persistent text alert on screen until user taps!
    if (strcmp(appTag, "MISSED_CALL") == 0) {
        isCallRinging = false;
        alertRestoreAtMs = 0;
        msgPopupPersistent = true;
        msgPopupUntil = 0; // Stays until dismissed!
        lv_obj_add_flag(msg_popup_card, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_border_color(msg_popup_card, lv_color_hex(0xF43F5E), 0);
        if (msg_popup_title) {
            lv_obj_set_style_text_color(msg_popup_title, lv_color_hex(0xFB7185), 0);
            lv_label_set_text(msg_popup_title, "MISSED CALL (TAP)");
        }
        if (msg_popup_body) {
            char line[80];
            if (title && title[0] && strcasecmp(title, "Missed Call") != 0) {
                snprintf(line, sizeof(line), "%s - Unanswered", title);
            } else {
                snprintf(line, sizeof(line), "%s", (body && body[0]) ? body : "Call was not answered");
            }
            lv_label_set_text(msg_popup_body, line);
        }
        lv_obj_clear_flag(msg_popup_card, LV_OBJ_FLAG_HIDDEN);
        if (hasSavedAlertState) {
            hasSavedAlertState = false;
        }
        setPetExpression(isMusicDancing ? PET_DANCING : PET_SAD);
        return;
    }

    // 3. Incoming Call Ringing -> Shaking phone handset face for entire ring duration!
    if (strcmp(appTag, "CALL") == 0) {
        savePreAlertStateIfNeeded();
        isCallRinging = true;
        msgPopupPersistent = false;
        alertRestoreAtMs = 0;
        lv_obj_clear_flag(msg_popup_card, LV_OBJ_FLAG_CLICKABLE);

        lv_obj_set_style_border_color(msg_popup_card, lv_color_hex(0x10B981), 0);
        if (msg_popup_title) {
            lv_obj_set_style_text_color(msg_popup_title, lv_color_hex(0x4ADE80), 0);
            lv_label_set_text(msg_popup_title, "INCOMING CALL");
        }
        if (msg_popup_body) {
            const char* caller = (title && title[0] && strcasecmp(title, "Incoming Call") != 0) ? title : "Ringing on iPhone...";
            lv_label_set_text(msg_popup_body, caller);
        }
        msgPopupUntil = now + 90000; // Safety cap only; cleared immediately by CALL_END or MISSED_CALL
        lv_obj_clear_flag(msg_popup_card, LV_OBJ_FLAG_HIDDEN);
        lastInteractionTime = now;
        if (getCurrentTab() != 2) setTab(2);
        setPetExpression(PET_CALL_RINGING);
        return;
    }

    // 4. Message / WhatsApp / SMS / Telegram / Instagram -> Envelope face for EXACT 10 seconds!
    if (isCallRinging) return; // Active call has priority
    savePreAlertStateIfNeeded();
    msgPopupPersistent = false;
    lv_obj_clear_flag(msg_popup_card, LV_OBJ_FLAG_CLICKABLE);
    alertIsWhatsApp = (strcmp(appTag, "WHATSAPP") == 0);

    uint32_t borderHex = 0xFACC15;
    uint32_t titleHex  = 0xFACC15;
    if (alertIsWhatsApp) {
        borderHex = 0x25D366;
        titleHex  = 0x4ADE80;
    } else if (strcmp(appTag, "SMS") == 0 || strcmp(appTag, "TELEGRAM") == 0) {
        borderHex = 0x38BDF8;
        titleHex  = 0x7DD3FC;
    } else if (strcmp(appTag, "INSTAGRAM") == 0) {
        borderHex = 0xEC4899;
        titleHex  = 0xF472B6;
    }

    lv_obj_set_style_border_color(msg_popup_card, lv_color_hex(borderHex), 0);
    if (msg_popup_title) {
        lv_obj_set_style_text_color(msg_popup_title, lv_color_hex(titleHex), 0);
        char hdr[56];
        if (title && title[0] && strcasecmp(title, appTag) != 0) {
            snprintf(hdr, sizeof(hdr), "%s // %s", appTag, title);
        } else {
            snprintf(hdr, sizeof(hdr), "%s", appTag);
        }
        lv_label_set_text(msg_popup_title, hdr);
    }
    if (msg_popup_body) {
        lv_label_set_text(msg_popup_body, (body && body[0]) ? body : "New message!");
    }

    msgPopupUntil = now + 10000;     // Exact 10 seconds!
    alertRestoreAtMs = now + 10000;
    lv_obj_clear_flag(msg_popup_card, LV_OBJ_FLAG_HIDDEN);
    lastInteractionTime = now;
    petMood = constrain(petMood + 5, 0, 100);
    if (getCurrentTab() != 2) setTab(2);
    setPetExpression(PET_MAIL_ALERT);
}

void CompanionUI::setMusicState(bool playing, const char* track, const char* artist) {
    bool wasPlaying = isMusicDancing;
    isMusicDancing = playing;
    uint32_t now = millis();
    lastInteractionTime = now;

    if (playing) {
        strncpy(currentMusicTrack, track ? track : "", sizeof(currentMusicTrack) - 1);
        currentMusicTrack[sizeof(currentMusicTrack) - 1] = '\0';
        strncpy(currentMusicArtist, artist ? artist : "", sizeof(currentMusicArtist) - 1);
        currentMusicArtist[sizeof(currentMusicArtist) - 1] = '\0';

        if (!wasPlaying) {
            currentDanceMode = pickRandomDanceMode(currentMusicGenre, -1);
            nextDanceSwitchMs = now + 4500 + (esp_random() % 2200);
        }
        if (music_pill_card && music_pill_lbl) {
            refreshMusicPillLabel();
            lv_obj_clear_flag(music_pill_card, LV_OBJ_FLAG_HIDDEN);
        }
        clawdDanceUntil = now + 2000;
        codexSuccessUntil = now + 2000;
        if (!isCallRinging && currentExpression != PET_MAIL_ALERT) {
            if (getCurrentTab() == 1) setTab(2); // Switch from Watch to DeskPet to show the dance!
            setPetExpression(PET_DANCING);
        }
    } else {
        currentMusicGenre = GENRE_UNKNOWN;
        currentGenreLabel[0] = '\0';
        currentMusicTrack[0] = '\0';
        currentMusicArtist[0] = '\0';
        nextDanceSwitchMs = 0;
        if (music_pill_card) {
            lv_obj_add_flag(music_pill_card, LV_OBJ_FLAG_HIDDEN);
        }
        if (currentExpression == PET_DANCING) {
            setPetExpression(PET_HAPPY);
        }
    }
}

void CompanionUI::setMusicGenre(MusicGenre genre, const char* genreLabel) {
    currentMusicGenre = genre;
    strncpy(currentGenreLabel, (genreLabel && genreLabel[0]) ? genreLabel : "", sizeof(currentGenreLabel) - 1);
    currentGenreLabel[sizeof(currentGenreLabel) - 1] = '\0';

    if (isMusicDancing) {
        // Immediately jump into the signature move for the newly detected genre!
        if (genre == GENRE_ROCK) currentDanceMode = 2;       // Rock & Roll Horns!
        else if (genre == GENRE_DANCE) currentDanceMode = 3; // DJ Headphones + EQ!
        else if (genre == GENRE_POP) currentDanceMode = (esp_random() % 2 == 0) ? 1 : 4; // Mic or Disco!
        else if (genre == GENRE_HIPHOP) currentDanceMode = 3;
        else if (genre == GENRE_CHILL) currentDanceMode = 0;
        else currentDanceMode = pickRandomDanceMode(GENRE_UNKNOWN, currentDanceMode);

        nextDanceSwitchMs = millis() + 5500;
        refreshMusicPillLabel();
    }
}

bool CompanionUI::isMusicPlaying() {
    return isMusicDancing;
}

void CompanionUI::showChargingPopup(int percentage) {
    if (!charge_popup_card) return;
    chargePopupBasePct = constrain(percentage, 0, 100);
    chargePopupUntil = millis() + 3000;
    if (charge_popup_pct) {
        char buf[12];
        snprintf(buf, sizeof(buf), "%d%%", chargePopupBasePct);
        lv_label_set_text(charge_popup_pct, buf);
    }
    lv_obj_clear_flag(charge_popup_card, LV_OBJ_FLAG_HIDDEN);
}

void CompanionUI::showShutdownPopup() {
    // Hide charging popup if currently visible
    if (charge_popup_card) lv_obj_add_flag(charge_popup_card, LV_OBJ_FLAG_HIDDEN);

    // Dark dimmed backdrop over current screen
    lv_obj_t *backdrop = lv_obj_create(lv_layer_top());
    lv_obj_set_size(backdrop, 240, 280);
    lv_obj_align(backdrop, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(backdrop, lv_color_hex(0x02050A), 0);
    lv_obj_set_style_bg_opa(backdrop, LV_OPA_80, 0);
    lv_obj_set_style_border_width(backdrop, 0, 0);
    lv_obj_set_style_radius(backdrop, 0, 0);
    lv_obj_clear_flag(backdrop, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    // Cute DeskPet-themed Goodnight / Shutdown card
    lv_obj_t *card = lv_obj_create(backdrop);
    lv_obj_set_size(card, 184, 158);
    lv_obj_align(card, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(card, lv_color_hex(0x080F1A), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(card, lv_color_hex(0x4AF6E4), 0); // SmallFrand mint-cyan glow
    lv_obj_set_style_border_width(card, 2, 0);
    lv_obj_set_style_radius(card, 22, 0);
    lv_obj_set_style_pad_all(card, 0, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    // Glowing coral power badge circle at top
    lv_obj_t *pwr_ring = lv_obj_create(card);
    lv_obj_set_size(pwr_ring, 46, 46);
    lv_obj_align(pwr_ring, LV_ALIGN_TOP_MID, 0, 16);
    lv_obj_set_style_radius(pwr_ring, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(pwr_ring, lv_color_hex(0x2A0F18), 0);
    lv_obj_set_style_border_color(pwr_ring, lv_color_hex(0xF43F5E), 0);
    lv_obj_set_style_border_width(pwr_ring, 2, 0);
    lv_obj_set_style_pad_all(pwr_ring, 0, 0);
    lv_obj_clear_flag(pwr_ring, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *pwr_ico = lv_label_create(pwr_ring);
    lv_label_set_text(pwr_ico, LV_SYMBOL_POWER);
    lv_obj_set_style_text_font(pwr_ico, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(pwr_ico, lv_color_hex(0xFB7185), 0);
    lv_obj_align(pwr_ico, LV_ALIGN_CENTER, 0, 0);

    // Cute sleepy SmallFrand closed eyes "-  -" + floating zZ
    lv_obj_t *eye_l = lv_obj_create(card);
    lv_obj_set_size(eye_l, 16, 4);
    lv_obj_align(eye_l, LV_ALIGN_CENTER, -18, 8);
    lv_obj_set_style_bg_color(eye_l, lv_color_hex(0x4AF6E4), 0);
    lv_obj_set_style_border_width(eye_l, 0, 0);
    lv_obj_set_style_radius(eye_l, 2, 0);

    lv_obj_t *eye_r = lv_obj_create(card);
    lv_obj_set_size(eye_r, 16, 4);
    lv_obj_align(eye_r, LV_ALIGN_CENTER, 18, 8);
    lv_obj_set_style_bg_color(eye_r, lv_color_hex(0x4AF6E4), 0);
    lv_obj_set_style_border_width(eye_r, 0, 0);
    lv_obj_set_style_radius(eye_r, 2, 0);

    lv_obj_t *lbl_zz = lv_label_create(card);
    lv_label_set_text(lbl_zz, "zZ");
    lv_obj_set_style_text_font(lbl_zz, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_zz, lv_color_hex(0x38BDF8), 0);
    lv_obj_align(lbl_zz, LV_ALIGN_CENTER, 46, -4);

    // "GOODNIGHT..." title
    lv_obj_t *lbl_title = lv_label_create(card);
    lv_label_set_text(lbl_title, "GOODNIGHT...");
    lv_obj_set_style_text_font(lbl_title, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lbl_title, lv_color_hex(0xF8FAFC), 0);
    lv_obj_align(lbl_title, LV_ALIGN_BOTTOM_MID, 0, -32);

    // "POWERING OFF" caption
    lv_obj_t *lbl_sub = lv_label_create(card);
    lv_label_set_text(lbl_sub, "POWERING OFF");
    lv_obj_set_style_text_font(lbl_sub, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_sub, lv_color_hex(0x94A3B8), 0);
    lv_obj_align(lbl_sub, LV_ALIGN_BOTTOM_MID, 0, -13);
}

PetExpression CompanionUI::getPetExpression() {
    return currentExpression;
}

const char* CompanionUI::getExpressionName(PetExpression expr) {
    switch (expr) {
        case PET_NORMAL:        return "normal";
        case PET_HAPPY:         return "happy";
        case PET_TICKLED:       return "tickled";
        case PET_LOVE:          return "love";
        case PET_CURIOUS:       return "curious";
        case PET_SURPRISED:     return "surprised";
        case PET_GRUMPY:        return "grumpy";
        case PET_SAD:           return "sad";
        case PET_BORED:         return "bored";
        case PET_SLEEPY:        return "sleepy";
        case PET_SLEEPING:      return "sleeping";
        case PET_DIZZY:         return "dizzy";
        case PET_WAKING_GENTLE: return "waking";
        case PET_DANCING:       return "dancing";
        case PET_MAIL_ALERT:    return "mail";
        case PET_CALL_RINGING:  return "call";
        default:                return "normal";
    }
}

PetExpression CompanionUI::parseExpressionName(const char* name) {
    if (!name) return PET_NORMAL;
    if (strcasecmp(name, "happy") == 0)     return PET_HAPPY;
    if (strcasecmp(name, "tickled") == 0)   return PET_TICKLED;
    if (strcasecmp(name, "love") == 0)      return PET_LOVE;
    if (strcasecmp(name, "curious") == 0)   return PET_CURIOUS;
    if (strcasecmp(name, "surprised") == 0) return PET_SURPRISED;
    if (strcasecmp(name, "grumpy") == 0)    return PET_GRUMPY;
    if (strcasecmp(name, "sad") == 0)       return PET_SAD;
    if (strcasecmp(name, "bored") == 0)     return PET_BORED;
    if (strcasecmp(name, "sleepy") == 0)    return PET_SLEEPY;
    if (strcasecmp(name, "sleeping") == 0)  return PET_SLEEPING;
    if (strcasecmp(name, "dizzy") == 0)     return PET_DIZZY;
    if (strcasecmp(name, "waking") == 0)    return PET_WAKING_GENTLE;
    if (strcasecmp(name, "dancing") == 0)   return PET_DANCING;
    if (strcasecmp(name, "mail") == 0)      return PET_MAIL_ALERT;
    if (strcasecmp(name, "call") == 0)      return PET_CALL_RINGING;
    return PET_NORMAL;
}

int CompanionUI::getPetMood() {
    return petMood;
}

void CompanionUI::triggerRemoteAction(const char* action) {
    if (!action) return;
    uint32_t now = millis();
    lastInteractionTime = now;
    isShaken = false;
    wokeByShake = false;

    if (strcasecmp(action, "pet") == 0) {
        petMood = constrain(petMood + 12, 0, 100);
        setPetExpression(PET_TICKLED);
    } else if (strcasecmp(action, "love") == 0) {
        petMood = constrain(petMood + 18, 0, 100);
        setPetExpression(PET_LOVE);
    } else if (strcasecmp(action, "boop") == 0) {
        petMood = constrain(petMood + 4, 0, 100);
        setPetExpression(PET_SURPRISED);
    } else if (strcasecmp(action, "wake") == 0) {
        petMood = constrain(petMood + 6, 0, 100);
        setPetExpression(PET_WAKING_GENTLE);
    } else if (strcasecmp(action, "sleep") == 0) {
        setPetExpression(PET_SLEEPING);
    } else if (strcasecmp(action, "dance") == 0) {
        petMood = constrain(petMood + 15, 0, 100);
        clawdDanceUntil = now + 3200;
        codexSuccessUntil = now + 3200;
        setPetExpression(PET_DANCING);
    }
}

void CompanionUI::setTab(uint16_t idx) {
    if (!tabview) return;
    const uint16_t TAB_COUNT = 5;
    if (idx >= TAB_COUNT) idx = idx % TAB_COUNT;
    lv_tabview_set_act(tabview, idx, LV_ANIM_ON);
}

uint16_t CompanionUI::getCurrentTab() {
    if (!tabview) return 1;
    return lv_tabview_get_tab_act(tabview);
}

void CompanionUI::nextTab() {
    dismissPersistentBannerIfAny();
    if (!tabview) return;
    const uint16_t TAB_COUNT = 5;
    uint16_t cur = lv_tabview_get_tab_act(tabview);
    uint16_t nxt = (cur + 1) % TAB_COUNT;
    lv_tabview_set_act(tabview, nxt, LV_ANIM_ON);
    BLEManager::sendEvent("tab", petMood, getExpressionName(currentExpression), (int)nxt);
}

void CompanionUI::prevTab() {
    dismissPersistentBannerIfAny();
    if (!tabview) return;
    const uint16_t TAB_COUNT = 5;
    uint16_t cur = lv_tabview_get_tab_act(tabview);
    uint16_t prv = (cur + TAB_COUNT - 1) % TAB_COUNT;
    lv_tabview_set_act(tabview, prv, LV_ANIM_ON);
    BLEManager::sendEvent("tab", petMood, getExpressionName(currentExpression), (int)prv);
}

void CompanionUI::updateClock(const char* timeStr, const char* dateStr) {
    if (!timeStr) return;

    int h = 0, m = 0, s = 0;
    if (sscanf(timeStr, "%d:%d:%d", &h, &m, &s) >= 2) {
        currentHour = h;
        hasValidClock = true;
        // Direct 24-hour military/European format (00:00 - 23:59)
        if (lbl_clock) {
            char buf[16];
            snprintf(buf, sizeof(buf), "%02d:%02d", h, m);
            lv_label_set_text(lbl_clock, buf);
        }

        if (lbl_clock_sec) {
            char buf[8];
            snprintf(buf, sizeof(buf), "%02d", s);
            lv_label_set_text(lbl_clock_sec, buf);
        }
    }

    if (dateStr) {
        int yr = 2026, mo = 11, dy = 20;
        char dow[8] = "THU";
        if (sscanf(dateStr, "%d.%d.%d // %3s", &yr, &mo, &dy, dow) >= 3) {
            const char* months[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
            const char* mStr = (mo >= 1 && mo <= 12) ? months[mo - 1] : "NOV";

            if (lbl_date_month) {
                char buf[16];
                snprintf(buf, sizeof(buf), "%s %02d", mStr, dy);
                lv_label_set_text(lbl_date_month, buf);
            }

            if (lbl_day_badge) {
                lv_label_set_text(lbl_day_badge, dow);
            }

            int phase = calculateMoonPhase(yr, mo, dy);
            if (moon_shadow) {
                int shadowX = 18 + phase * 3;
                lv_obj_set_pos(moon_shadow, shadowX, 6);
            }
        }
    }
}

void CompanionUI::updateEnvironment(const EnvironmentalData& env) {
    lastEnv = env;

    if (lbl_ticker && !NetworkManager::hasPhoneGps()) {
        char buf[48];
        snprintf(buf, sizeof(buf), "ENV: %s // %s", NetworkManager::getCityName(), env.condition);
        lv_label_set_text(lbl_ticker, buf);
    }

    if (lbl_env_temp) {
        char buf[16];
        snprintf(buf, sizeof(buf), "%.0f°", env.temp);
        lv_label_set_text(lbl_env_temp, buf);
    }

    if (lbl_env_cond) {
        char buf[24];
        snprintf(buf, sizeof(buf), "COND: %s", env.condition);
        lv_label_set_text(lbl_env_cond, buf);
    }

    if (lbl_env_rise) {
        char buf[20];
        snprintf(buf, sizeof(buf), "RISE: %s", env.sunrise);
        lv_label_set_text(lbl_env_rise, buf);
    }

    if (lbl_env_set) {
        char buf[20];
        snprintf(buf, sizeof(buf), "SET:  %s", env.sunset);
        lv_label_set_text(lbl_env_set, buf);
    }

    if (lbl_env_wind) {
        char buf[20];
        snprintf(buf, sizeof(buf), "WIND: %.0f km/h", env.windSpeed);
        lv_label_set_text(lbl_env_wind, buf);
    }

    if (lbl_env_hum) {
        char buf[20];
        snprintf(buf, sizeof(buf), "HUM:  %d%%", env.humidity);
        lv_label_set_text(lbl_env_hum, buf);
    }

    if (lbl_env_pres) {
        char buf[24];
        snprintf(buf, sizeof(buf), "PRES: %.0fhPa", env.pressure);
        lv_label_set_text(lbl_env_pres, buf);
    }

    updateCelestialOrb();
}

void CompanionUI::updateNetwork(bool connected, const char* ssid, int rssi) {
    if (lbl_cityname) {
        const char* c = NetworkManager::getCityName();
        if (c && strlen(c) > 0) {
            char buf[16];
            if (strcasecmp(c, "Tel Aviv") == 0 || strcasecmp(c, "Tel Aviv-Yafo") == 0) {
                strncpy(buf, "TLV", sizeof(buf));
            } else {
                snprintf(buf, sizeof(buf), "%.12s", c);
                for (int k = 0; buf[k]; k++) buf[k] = toupper((unsigned char)buf[k]);
            }
            lv_label_set_text(lbl_cityname, buf);
        }
    }

    if (connected) {
        if (lbl_wifi_ssid && ssid) lv_label_set_text(lbl_wifi_ssid, ssid);
        if (lbl_wifi_state) lv_label_set_text(lbl_wifi_state, "ONLINE");
        if (btn_wifi) lv_obj_set_style_border_color(btn_wifi, lv_color_hex(0x10B981), 0);

        // Update bars based on RSSI
        int activeBars = (rssi > -60) ? 4 : ((rssi > -70) ? 3 : ((rssi > -80) ? 2 : 1));
        for (int i = 0; i < 4; i++) {
            if (wifi_bars[i]) {
                lv_obj_set_style_bg_color(wifi_bars[i], lv_color_hex((i < activeBars) ? 0x10B981 : 0x334155), 0);
            }
        }
    } else {
        if (lbl_wifi_ssid) lv_label_set_text(lbl_wifi_ssid, "WIFI");
        if (lbl_wifi_state) lv_label_set_text(lbl_wifi_state, "OFFLINE");
        if (btn_wifi) lv_obj_set_style_border_color(btn_wifi, lv_color_hex(0xEF4444), 0);
        for (int i = 0; i < 4; i++) {
            if (wifi_bars[i]) lv_obj_set_style_bg_color(wifi_bars[i], lv_color_hex(0xEF4444), 0);
        }
    }
}

void CompanionUI::updateBattery(int percentage, bool isCharging) {
    if (lbl_bat_pct) {
        char buf[12];
        snprintf(buf, sizeof(buf), "%d%%", percentage);
        lv_label_set_text(lbl_bat_pct, buf);
    }
    if (bat_fill) {
        int w = (percentage * 32) / 100;
        if (w < 2) w = 2;
        if (w > 32) w = 32;
        lv_obj_set_size(bat_fill, w, 12);
        uint32_t c = isCharging ? 0x059669 : ((percentage > 45) ? 0x10B981 : ((percentage > 20) ? 0xF59E0B : 0xEF4444));
        lv_obj_set_style_bg_color(bat_fill, lv_color_hex(c), 0);
    }
    if (lbl_bat_bolt) {
        if (isCharging) {
            lv_obj_clear_flag(lbl_bat_bolt, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(lbl_bat_bolt, LV_OBJ_FLAG_HIDDEN);
        }
    }

    // Trigger 3-second charging popup on cable plug-in (false -> true transition)
    if (!prevChargingInit) {
        prevChargingInit = true;
        prevChargingState = isCharging;
    } else {
        if (!prevChargingState && isCharging) {
            showChargingPopup(percentage);
            BLEManager::sendEvent("charging", petMood, getExpressionName(currentExpression), 1);
        } else if (prevChargingState && !isCharging) {
            if (chargePopupUntil > 0) {
                chargePopupUntil = 0;
                if (charge_popup_card) lv_obj_add_flag(charge_popup_card, LV_OBJ_FLAG_HIDDEN);
            }
            BLEManager::sendEvent("charging", petMood, getExpressionName(currentExpression), 0);
        }
        prevChargingState = isCharging;
    }

    if (chargePopupUntil > 0 && charge_popup_pct) {
        chargePopupBasePct = constrain(percentage, 0, 100);
        char buf[12];
        snprintf(buf, sizeof(buf), "%d%%", chargePopupBasePct);
        lv_label_set_text(charge_popup_pct, buf);
    }
}

void CompanionUI::updatePhoneTelemetry(bool bleConnected, bool hasGps, float speedKmh, int phoneBat) {
    if (lbl_ticker) {
        if (hasGps) {
            float lat = NetworkManager::getLatitude();
            float lon = NetworkManager::getLongitude();
            char buf[48];
            snprintf(buf, sizeof(buf), "GPS: %s // %.2f, %.2f", NetworkManager::getCityName(), lat, lon);
            lv_label_set_text(lbl_ticker, buf);
            lv_obj_set_style_text_color(lbl_ticker, lv_color_hex(0x10B981), 0);
        } else if (bleConnected) {
            lv_label_set_text(lbl_ticker, "IPHONE: BLE CONNECTED");
            lv_obj_set_style_text_color(lbl_ticker, lv_color_hex(0x00F0FF), 0);
        }
    }

    if (lbl_loctitle && lbl_cityname) {
        if (hasGps) {
            lv_label_set_text(lbl_loctitle, NetworkManager::getCityName());
            lv_obj_set_style_text_color(lbl_loctitle, lv_color_hex(0x10B981), 0);
            if (speedKmh > 1.5f) {
                char buf[12];
                snprintf(buf, sizeof(buf), "%.0f KMH", speedKmh);
                lv_label_set_text(lbl_cityname, buf);
                lv_obj_set_style_text_color(lbl_cityname, lv_color_hex(0xF59E0B), 0);
            } else {
                lv_label_set_text(lbl_cityname, "FIX");
                lv_obj_set_style_text_color(lbl_cityname, lv_color_hex(0x10B981), 0);
            }
        } else if (bleConnected) {
            lv_label_set_text(lbl_loctitle, "BLE");
            lv_obj_set_style_text_color(lbl_loctitle, lv_color_hex(0x00F0FF), 0);
            const char* c = NetworkManager::getCityName();
            lv_label_set_text(lbl_cityname, (c && strlen(c) > 0) ? c : "TLV");
            lv_obj_set_style_text_color(lbl_cityname, lv_color_hex(0x00F0FF), 0);
        } else {
            lv_label_set_text(lbl_loctitle, "LOC");
            lv_obj_set_style_text_color(lbl_loctitle, lv_color_hex(0x94A3B8), 0);
            const char* c = NetworkManager::getCityName();
            char buf[16] = "TLV";
            if (c && strlen(c) > 0) {
                if (strcasecmp(c, "Tel Aviv") == 0 || strcasecmp(c, "Tel Aviv-Yafo") == 0) {
                    strncpy(buf, "TLV", sizeof(buf));
                } else {
                    snprintf(buf, sizeof(buf), "%.12s", c);
                    for (int k = 0; buf[k]; k++) buf[k] = toupper((unsigned char)buf[k]);
                }
            }
            lv_label_set_text(lbl_cityname, buf);
            lv_obj_set_style_text_color(lbl_cityname, lv_color_hex(0x38BDF8), 0);
        }
    }

    if (lbl_radar_hdr) {
        if (hasGps) {
            lv_obj_set_style_text_color(lbl_radar_hdr, lv_color_hex(0xF59E0B), 0);
        } else {
            lv_obj_set_style_text_color(lbl_radar_hdr, lv_color_hex(0x00F0FF), 0);
        }
    }

    if (badge_adsb) {
        if (hasGps) {
            lv_label_set_text(badge_adsb, "[ IPH GPS ]");
            lv_obj_set_style_text_color(badge_adsb, lv_color_hex(0xF59E0B), 0);
        } else {
            lv_label_set_text(badge_adsb, "[ ADS-B ]");
            lv_obj_set_style_text_color(badge_adsb, lv_color_hex(0x10B981), 0);
        }
    }
}

static int filterAndProjectGeoCoords(const GeoCoord* coords, int count, lv_point_t* outPts, int maxPts,
                                     float centerLat, float centerLon, float rangeKm,
                                     int scopeCenterX, int scopeCenterY, float radiusPx) {
    float cosLat = cosf(centerLat * 0.01745329f);
    float maxDistAllowed = rangeKm * 1.15f;

    bool anyInRange = false;
    for (int i = 0; i < count; i++) {
        float dLat = (coords[i].lat - centerLat) * 111.0f;
        float dLon = (coords[i].lon - centerLon) * (111.0f * cosLat);
        float d = sqrtf(dLat * dLat + dLon * dLon);
        if (d <= maxDistAllowed) {
            anyInRange = true;
            break;
        }
    }
    if (!anyInRange) return 0;

    int outCount = 0;
    for (int i = 0; i < count && outCount < maxPts; i++) {
        float dLat = (coords[i].lat - centerLat) * 111.0f;
        float dLon = (coords[i].lon - centerLon) * (111.0f * cosLat);
        float d = sqrtf(dLat * dLat + dLon * dLon);

        if (d <= maxDistAllowed * 1.12f) {
            int px = scopeCenterX + (int)((dLon / rangeKm) * radiusPx);
            int py = scopeCenterY - (int)((dLat / rangeKm) * radiusPx);
            outPts[outCount].x = (lv_coord_t)constrain(px, -30, 236);
            outPts[outCount].y = (lv_coord_t)constrain(py, -30, 236);
            outCount++;
        }
    }
    return outCount;
}

void CompanionUI::updateRadar(const RadarFlight* flights, int count) {
    if (!flights || count <= 0) return;
    currentRadarFlightCount = count < MAX_RADAR_FLIGHTS ? count : MAX_RADAR_FLIGHTS;
    for (int i = 0; i < currentRadarFlightCount; i++) {
        currentFlights[i] = flights[i];
    }
    if (selectedFlightIdx >= currentRadarFlightCount) {
        selectedFlightIdx = -1;
    }
    updateRadarDisplay();
}

void CompanionUI::updateRadarDisplay() {
    float maxRangeKm = radarRangePresets[radarRangeIdx];
    const int scopeCenterX = 103;
    const int scopeCenterY = 103;
    const float radiusPx = 99.0f;

    // Update Top Header Range Display: RNG: XX KM
    if (lbl_radar_hdr) {
        char rngBuf[24];
        snprintf(rngBuf, sizeof(rngBuf), "RNG: %.0fKM", maxRangeKm);
        lv_label_set_text(lbl_radar_hdr, rngBuf);
    }

    float centerLat = NetworkManager::getLatitude();
    float centerLon = NetworkManager::getLongitude();

    // 1. Geographic Coastlines & Continental Contours (Filtered by Zoom Level)
    if (line_levant) {
        int n = filterAndProjectGeoCoords(levant_coast, levant_coast_count, levant_pts, levant_coast_count, centerLat, centerLon, maxRangeKm, scopeCenterX, scopeCenterY, radiusPx);
        if (n >= 2) {
            lv_line_set_points(line_levant, levant_pts, n);
            lv_obj_clear_flag(line_levant, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(line_levant, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (line_cyprus) {
        int n = filterAndProjectGeoCoords(cyprus_outline, cyprus_count, cyprus_pts, cyprus_count, centerLat, centerLon, maxRangeKm, scopeCenterX, scopeCenterY, radiusPx);
        if (n >= 2 && maxRangeKm >= 150.0f) {
            lv_line_set_points(line_cyprus, cyprus_pts, n);
            lv_obj_clear_flag(line_cyprus, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(line_cyprus, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (line_deadsea) {
        int n = filterAndProjectGeoCoords(dead_sea, dead_sea_count, deadsea_pts, dead_sea_count, centerLat, centerLon, maxRangeKm, scopeCenterX, scopeCenterY, radiusPx);
        if (n >= 2 && maxRangeKm >= 50.0f) {
            lv_line_set_points(line_deadsea, deadsea_pts, n);
            lv_obj_clear_flag(line_deadsea, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(line_deadsea, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (line_kinneret) {
        int n = filterAndProjectGeoCoords(kinneret, kinneret_count, kinneret_pts, kinneret_count, centerLat, centerLon, maxRangeKm, scopeCenterX, scopeCenterY, radiusPx);
        if (n >= 2 && maxRangeKm >= 100.0f) {
            lv_line_set_points(line_kinneret, kinneret_pts, n);
            lv_obj_clear_flag(line_kinneret, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(line_kinneret, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (line_redsea) {
        int n = filterAndProjectGeoCoords(red_sea, red_sea_count, redsea_pts, red_sea_count, centerLat, centerLon, maxRangeKm, scopeCenterX, scopeCenterY, radiusPx);
        if (n >= 2 && maxRangeKm >= 200.0f) {
            lv_line_set_points(line_redsea, redsea_pts, n);
            lv_obj_clear_flag(line_redsea, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(line_redsea, LV_OBJ_FLAG_HIDDEN);
        }
    }

    // 2. Aircraft Contacts Calculation & Rendering
    int inRangeCount = 0;
    for (int i = 0; i < MAX_RADAR_FLIGHTS; i++) {
        if (i < currentRadarFlightCount) {
            const RadarFlight& f = currentFlights[i];
            float dLat = (f.lat - centerLat) * 111.0f;
            float dLon = (f.lon - centerLon) * (111.0f * cosf(centerLat * 0.0174533f));
            float distKm = sqrtf(dLat * dLat + dLon * dLon);
            currentFlights[i].distKm = distKm; // Ensure real-time distance sync from latest GPS center

            // Check if contact is within current range (with slight outer rim margin 1.05)
            if (distKm <= maxRangeKm * 1.05f) {
                inRangeCount++;
                int pX = scopeCenterX + (int)((dLon / maxRangeKm) * radiusPx);
                int pY = scopeCenterY - (int)((dLat / maxRangeKm) * radiusPx);

                pX = constrain(pX, 8, 198);
                pY = constrain(pY, 8, 198);

                // Rotate commercial airplane silhouette
                float hdgRad = f.heading * 0.01745329f;
                float fwdX = sinf(hdgRad);
                float fwdY = -cosf(hdgRad);
                float rgtX = cosf(hdgRad);
                float rgtY = sinf(hdgRad);

                for (int p = 0; p < 19; p++) {
                    float mx = plane_model_x[p];
                    float my = plane_model_y[p];
                    radar_plane_pts[i][p].x = pX + (lv_coord_t)(mx * rgtX - my * fwdX);
                    radar_plane_pts[i][p].y = pY + (lv_coord_t)(mx * rgtY - my * fwdY);
                }

                bool isSel = (i == selectedFlightIdx);
                if (radar_blips[i]) {
                    lv_line_set_points(radar_blips[i], radar_plane_pts[i], 19);
                    lv_obj_clear_flag(radar_blips[i], LV_OBJ_FLAG_HIDDEN);
                    lv_obj_set_style_line_width(radar_blips[i], isSel ? 3 : 2, 0);
                    lv_obj_set_style_line_color(radar_blips[i], lv_color_hex(isSel ? 0xF59E0B : 0x00F0FF), 0);
                }

                // Callout label
                if (radar_blip_labels[i]) {
                    lv_obj_clear_flag(radar_blip_labels[i], LV_OBJ_FLAG_HIDDEN);
                    lv_label_set_text(radar_blip_labels[i], f.callsign);

                    int lblX = (pX > scopeCenterX) ? (pX - 44) : (pX + 8);
                    int lblY = pY - 8;
                    lblX = constrain(lblX, 4, 160);
                    lblY = constrain(lblY, 4, 192);
                    lv_obj_set_pos(radar_blip_labels[i], lblX, lblY);

                    if (isSel) {
                        lv_obj_set_style_text_color(radar_blip_labels[i], lv_color_hex(0xF59E0B), 0);
                        lv_obj_set_style_text_font(radar_blip_labels[i], &lv_font_montserrat_12, 0);
                    } else {
                        lv_obj_set_style_text_color(radar_blip_labels[i], lv_color_hex(0x38BDF8), 0);
                        lv_obj_set_style_text_font(radar_blip_labels[i], &lv_font_montserrat_10, 0);
                    }
                }
            } else {
                // Out of range for current zoom level
                if (radar_blips[i]) lv_obj_add_flag(radar_blips[i], LV_OBJ_FLAG_HIDDEN);
                if (radar_blip_labels[i]) lv_obj_add_flag(radar_blip_labels[i], LV_OBJ_FLAG_HIDDEN);
            }
        } else {
            if (radar_blips[i]) lv_obj_add_flag(radar_blips[i], LV_OBJ_FLAG_HIDDEN);
            if (radar_blip_labels[i]) lv_obj_add_flag(radar_blip_labels[i], LV_OBJ_FLAG_HIDDEN);
        }
    }

    if (lbl_radar_target_cnt) {
        char buf[20];
        snprintf(buf, sizeof(buf), "TGT: %d", inRangeCount);
        lv_label_set_text(lbl_radar_target_cnt, buf);
    }

    // 3. Dynamic Selected Flight Bottom Card
    if (selectedFlightIdx >= 0 && selectedFlightIdx < currentRadarFlightCount) {
        const RadarFlight& sel = currentFlights[selectedFlightIdx];
        if (card_flight) lv_obj_clear_flag(card_flight, LV_OBJ_FLAG_HIDDEN);

        if (lbl_flight_cs) lv_label_set_text(lbl_flight_cs, sel.callsign);

        if (lbl_flight_alt) {
            char buf[24];
            snprintf(buf, sizeof(buf), "ALT: %.0f m", sel.altM);
            lv_label_set_text(lbl_flight_alt, buf);
        }

        if (lbl_flight_spd) {
            char buf[24];
            snprintf(buf, sizeof(buf), "SPD: %.0f km/h", sel.speedKmh);
            lv_label_set_text(lbl_flight_spd, buf);
        }

        if (lbl_flight_dist) {
            char buf[24];
            snprintf(buf, sizeof(buf), "DIST: %.0f km", sel.distKm);
            lv_label_set_text(lbl_flight_dist, buf);
        }

        if (lbl_flight_hdg) {
            char buf[24];
            snprintf(buf, sizeof(buf), "HDG: %.0f deg", sel.heading);
            lv_label_set_text(lbl_flight_hdg, buf);
        }
    } else {
        // No flight selected: Hide flight card for clean radar view
        if (card_flight) lv_obj_add_flag(card_flight, LV_OBJ_FLAG_HIDDEN);
    }
}

void CompanionUI::updateSensors(float ax, float ay, float az) {
    uint32_t now = millis();
    float mag = sqrtf(ax*ax + ay*ay + az*az);
    static float prevMag = 1.0f;
    float jerk = fabsf(mag - prevMag);
    prevMag = mag;

    // Live environmental tilt angle (Measured upright on hardware: ax ≈ +0.94g, ay ≈ 0, az ≈ 0)
    currentTiltDeg = (-ay) * 45.0f;
    if (lbl_env_tilt) {
        static uint32_t lastTiltTime = 0;
        if (now - lastTiltTime > 250) {
            lastTiltTime = now;
            char buf[20];
            snprintf(buf, sizeof(buf), "TILT: %+d deg", (int)currentTiltDeg);
            lv_label_set_text(lbl_env_tilt, buf);
        }
    }

    // Gaze tracking for Watch mini pet
    if (watch_pet_pupil_l && watch_pet_pupil_r) {
        int pX = constrain((int)(-ay * 4.0f), -3, 3);
        int pY = constrain((int)((fabsf(ax) - 0.85f) * 6.0f), -3, 3);
        lv_obj_align(watch_pet_pupil_l, LV_ALIGN_CENTER, pX, pY);
        lv_obj_align(watch_pet_pupil_r, LV_ALIGN_CENTER, pX, pY);
    }

    // Subtle IMU tilt influence for Desk Pet gaze (blended in tick())
    imuTiltX = constrain(-ay * 9.0f, -9.0f, 9.0f);
    imuTiltY = constrain((fabsf(ax) - 0.85f) * 7.0f, -6.0f, 6.0f);

    // Lay-Down Orientation Detection (side or back -> falls asleep after 5s!)
    // Measured upright on feet: |ax| >= 0.70g (ax ≈ +0.94g, ay ≈ 0, az ≈ 0).
    // Laid on side (|ay| >= 0.78g) OR laid flat on back/face (|az| >= 0.78g) with |ax| < 0.50g.
    if (mag > 0.75f && mag < 1.35f) {
        bool laidNow = (fabsf(ax) < 0.50f) && (fabsf(ay) >= 0.78f || fabsf(az) >= 0.78f);
        bool uprightNow = (fabsf(ax) >= 0.70f && fabsf(ay) < 0.55f && fabsf(az) < 0.60f);

        if (!isLyingDown && laidNow) {
            isLyingDown = true;
            lyingDownStartMs = now;
            BLEManager::sendEvent("lay_down", petMood, getExpressionName(currentExpression), 1);
        } else if (isLyingDown && uprightNow) {
            isLyingDown = false;
            BLEManager::sendEvent("pick_up", petMood, getExpressionName(currentExpression), 1);
            if (sleepingFromLayDown && isPetAsleepOrDrowsy()) {
                sleepingFromLayDown = false;
                isBlinking = false;
                lastInteractionTime = now;
                setPetExpression(PET_WAKING_GENTLE);
            }
        }
    }

    // Desk Pet Shake Detection (distinguishes awake shake vs startled sleep wake-up!)
    if (mag > 2.15f || jerk > 1.35f) {
        if (!isShaken || (now - lastShakeTime > 1200)) {
            bool wasSleeping = isPetAsleepOrDrowsy();
            isShaken = true;
            wokeByShake = wasSleeping;
            lastShakeTime = now;
            lastInteractionTime = now;
            isRubbing = false;
            isBlinking = false;
            petMood = constrain(petMood - 22, 0, 100);

            if (wasSleeping) {
                // Startled wake-up! Wide eyes shock -> Dizzy -> Grumpy
                setPetExpression(PET_SURPRISED);
            } else {
                // Awake shake -> Dizzy -> Grumpy
                setPetExpression(PET_DIZZY);
            }
            BLEManager::sendEvent("shake", petMood, getExpressionName(currentExpression), wasSleeping ? 1 : 0);
        }
    }
}

void CompanionUI::tick() {
    uint32_t now = millis();

    // 0.1 Message Toast Auto-Dismiss & 10-second Mail Alert State Restore
    if (!msgPopupPersistent && msgPopupUntil > 0 && msg_popup_card) {
        if ((int32_t)(now - msgPopupUntil) >= 0) {
            msgPopupUntil = 0;
            lv_obj_add_flag(msg_popup_card, LV_OBJ_FLAG_HIDDEN);
            if (isCallRinging) {
                isCallRinging = false;
                restorePostAlertState();
            }
        }
    }
    if (alertRestoreAtMs > 0 && (int32_t)(now - alertRestoreAtMs) >= 0) {
        if (currentExpression == PET_MAIL_ALERT) {
            restorePostAlertState();
        } else {
            alertRestoreAtMs = 0;
            hasSavedAlertState = false;
        }
    }

    // 0. Charging Plug-In Popup Animation & 3-second Auto-Dismiss
    if (chargePopupUntil > 0 && charge_popup_card) {
        if ((int32_t)(now - chargePopupUntil) >= 0) {
            chargePopupUntil = 0;
            lv_obj_add_flag(charge_popup_card, LV_OBJ_FLAG_HIDDEN);
        } else if (charge_popup_fill) {
            // Smooth animated fill sweep from current % up to 100%
            float phase = (now % 1100) / 1100.0f;
            float baseFrac = chargePopupBasePct / 100.0f;
            if (baseFrac > 0.85f) baseFrac = 0.55f; // Ensure visible charging sweep even near full
            float animFrac = baseFrac + (1.0f - baseFrac) * phase;
            int w = constrain((int)(animFrac * 74.0f), 8, 74);
            lv_obj_set_size(charge_popup_fill, w, 32);
        }
    }

    // 1. Rotating Radar Sweep Line (~40 FPS)
    static uint32_t lastSweepTime = 0;
    if (now - lastSweepTime > 25) {
        lastSweepTime = now;
        sweepAngle = (sweepAngle + 3) % 360;
        if (radar_sweep_line) {
            float rad = sweepAngle * 0.0174533f;
            sweep_points[0].x = 103;
            sweep_points[0].y = 103;
            sweep_points[1].x = 103 + (lv_coord_t)(cosf(rad) * 98.0f);
            sweep_points[1].y = 103 + (lv_coord_t)(sinf(rad) * 98.0f);
            lv_line_set_points(radar_sweep_line, sweep_points, 2);
        }
    }

    // 2. Shake State Progression (Startled Sleep Wake-up vs Awake Shake)
    if (isShaken) {
        uint32_t elapsed = now - lastShakeTime;
        if (wokeByShake) {
            if (elapsed > 650 && elapsed <= 2600 && currentExpression == PET_SURPRISED) {
                setPetExpression(PET_DIZZY);
            } else if (elapsed > 2600 && elapsed <= 5400 && currentExpression == PET_DIZZY) {
                setPetExpression(PET_GRUMPY);
            } else if (elapsed > 5400) {
                isShaken = false;
                wokeByShake = false;
                setPetExpression(petMood < 25 ? PET_SAD : PET_NORMAL);
            }
        } else {
            if (elapsed > 2200 && elapsed <= 4700 && currentExpression == PET_DIZZY) {
                setPetExpression(PET_GRUMPY);
            } else if (elapsed > 4700) {
                isShaken = false;
                setPetExpression(petMood < 25 ? PET_SAD : PET_NORMAL);
            }
        }
    } else if (!isRubbing) {
        // 3. Gentle Wake-up & Temporary Reaction Transitions
        uint32_t exprAge = now - expressionStartTime;

        if (currentExpression == PET_WAKING_GENTLE && exprAge > 1050) {
            setPetExpression(PET_HAPPY);
        } else if (currentExpression == PET_CURIOUS && exprAge > 2200) {
            setPetExpression(PET_NORMAL);
        } else if (currentExpression == PET_SURPRISED && exprAge > 1500) {
            setPetExpression(PET_NORMAL);
        } else if (currentExpression == PET_TICKLED && exprAge > 2000) {
            setPetExpression(PET_HAPPY);
        } else if (currentExpression == PET_LOVE && exprAge > 3000) {
            setPetExpression(PET_HAPPY);
        } else if (currentExpression == PET_HAPPY && exprAge > 2600) {
            setPetExpression(PET_NORMAL);
        } else if (currentExpression == PET_GRUMPY && exprAge > 3200) {
            setPetExpression(petMood < 25 ? PET_SAD : PET_NORMAL);
        } else if (currentExpression == PET_SAD && exprAge > 5000) {
            petMood = constrain(petMood + 15, 0, 100);
            setPetExpression(PET_NORMAL);
        } else if (currentExpression == PET_DANCING && !isMusicDancing && exprAge > 4000) {
            setPetExpression(PET_HAPPY);
        }

        // Keep grooving smoothly while iPhone music is playing!
        if (isMusicDancing) {
            lastInteractionTime = now;
            clawdDanceUntil = now + 600;
            codexSuccessUntil = now + 600;
            if (currentExpression == PET_NORMAL || currentExpression == PET_BORED ||
                currentExpression == PET_SLEEPY || currentExpression == PET_SLEEPING) {
                setPetExpression(PET_DANCING);
            }
        }

        // 4. Lay-Down Sleep (side/back -> drowsy at 5s, deep sleep at 9s) & Circadian Day/Night Lifecycle
        bool nightNow = isNightBedtime();
        uint32_t idleMs = now - lastInteractionTime;

        // Morning auto-wake at 08:00 (night -> day transition while sleeping)
        if (wasNightOnLastTick && !nightNow && currentExpression == PET_SLEEPING && !isLyingDown) {
            isBlinking = false;
            sleepingFromLayDown = false;
            lastInteractionTime = now;
            setPetExpression(PET_WAKING_GENTLE);
        }
        wasNightOnLastTick = nightNow;

        if (isLyingDown) {
            uint32_t quietBase = (lyingDownStartMs > lastInteractionTime) ? lyingDownStartMs : lastInteractionTime;
            uint32_t layQuietMs = now - quietBase;
            if (currentExpression == PET_NORMAL || currentExpression == PET_BORED || currentExpression == PET_SLEEPY) {
                if (layQuietMs >= PET_LAYDOWN_SLEEP_MS && currentExpression != PET_SLEEPING) {
                    isBlinking = false;
                    sleepingFromLayDown = true;
                    setPetExpression(PET_SLEEPING);
                } else if (layQuietMs >= PET_LAYDOWN_SLEEPY_MS && layQuietMs < PET_LAYDOWN_SLEEP_MS && currentExpression != PET_SLEEPY) {
                    isBlinking = false;
                    sleepingFromLayDown = true;
                    setPetExpression(PET_SLEEPY);
                }
            }
        } else if (nightNow) {
            // Nighttime bedtime schedule: 45s sleepy -> 60s deep sleep until 08:00
            if (currentExpression == PET_NORMAL || currentExpression == PET_BORED || currentExpression == PET_SLEEPY) {
                if (idleMs >= PET_NIGHT_SLEEPING_MS && currentExpression != PET_SLEEPING) {
                    isBlinking = false;
                    sleepingFromLayDown = false;
                    setPetExpression(PET_SLEEPING);
                } else if (idleMs >= PET_NIGHT_SLEEPY_MS && idleMs < PET_NIGHT_SLEEPING_MS && currentExpression != PET_SLEEPY) {
                    isBlinking = false;
                    setPetExpression(PET_SLEEPY);
                }
            }
        } else {
            // Daytime schedule: 30s bored -> 38m sleepy -> 40m nap -> 15m auto-wake!
            if (currentExpression == PET_SLEEPING) {
                if (now - sleepStartTime >= PET_DAY_NAP_WAKE_MS) {
                    isBlinking = false;
                    sleepingFromLayDown = false;
                    lastInteractionTime = now;
                    setPetExpression(PET_WAKING_GENTLE);
                }
            } else if (currentExpression == PET_NORMAL || currentExpression == PET_BORED || currentExpression == PET_SLEEPY) {
                if (idleMs >= PET_DAY_SLEEPING_MS && currentExpression != PET_SLEEPING) {
                    isBlinking = false;
                    sleepingFromLayDown = false;
                    setPetExpression(PET_SLEEPING);
                } else if (idleMs >= PET_DAY_SLEEPY_MS && idleMs < PET_DAY_SLEEPING_MS && currentExpression != PET_SLEEPY) {
                    isBlinking = false;
                    setPetExpression(PET_SLEEPY);
                } else if (idleMs >= PET_DAY_BORED_MS && idleMs < PET_DAY_SLEEPY_MS && currentExpression == PET_NORMAL) {
                    isBlinking = false;
                    petMood = constrain(petMood - 5, 25, 100);
                    setPetExpression(PET_BORED);
                }
            }
        }
    }

    // 5. Autonomous Eye Saccades (Looking Around Naturally!)
    if (gazeLockedToTouch && now > gazeLockUntil) {
        gazeLockedToTouch = false;
    }

    if (!gazeLockedToTouch && now >= nextLookTime) {
        if (currentExpression == PET_NORMAL) {
            int r = random(0, 100);
            if (r < 28) {
                autoLookX = 0.0f; autoLookY = 0.0f;
            } else {
                static const float lookTargets[][2] = {
                    {-18.0f,  0.0f}, { 18.0f,  0.0f},
                    {-14.0f, -9.0f}, { 14.0f, -9.0f},
                    {-13.0f,  8.0f}, { 13.0f,  8.0f},
                    {  0.0f,-11.0f}, {  0.0f,  9.0f}
                };
                int idx = random(0, 8);
                autoLookX = lookTargets[idx][0];
                autoLookY = lookTargets[idx][1];

                if (random(0, 100) < 14 && (now - lastInteractionTime < PET_DAY_BORED_MS - 3000)) {
                    setPetExpression(PET_CURIOUS);
                }
            }
            nextLookTime = now + 1500 + random(0, 2600);
        } else if (currentExpression == PET_BORED) {
            static const float boredTargets[][2] = {
                {-19.0f, -2.0f}, { 19.0f, -2.0f},
                {  0.0f,-13.0f}, {-15.0f,  6.0f},
                { 15.0f,  6.0f}, {  0.0f,  2.0f}
            };
            int idx = random(0, 6);
            autoLookX = boredTargets[idx][0];
            autoLookY = boredTargets[idx][1];
            nextLookTime = now + 2000 + random(0, 2000);
        } else if (currentExpression == PET_SAD) {
            autoLookX = (float)random(-8, 9);
            autoLookY = 10.0f;
            nextLookTime = now + 2400 + random(0, 2000);
        } else {
            autoLookX = 0.0f;
            autoLookY = (currentExpression == PET_SLEEPING || currentExpression == PET_SLEEPY) ? 4.0f : 0.0f;
            nextLookTime = now + 2000;
        }
    }

    // 6. Live Pixel-Matrix Face Animation Engine (~25 FPS)
    static uint32_t lastPetAnimTime = 0;
    if (now - lastPetAnimTime >= 40) {
        lastPetAnimTime = now;

        float targetX = autoLookX;
        float targetY = autoLookY;
        if (currentExpression == PET_SLEEPING || currentExpression == PET_WAKING_GENTLE) {
            targetX = 0.0f;
            targetY = 0.0f;
        } else if (!gazeLockedToTouch) {
            targetX = constrain(autoLookX + imuTiltX * 0.55f, -20.0f, 20.0f);
            targetY = constrain(autoLookY + imuTiltY * 0.55f, -13.0f, 13.0f);
        }

        float lerpRate = (currentExpression == PET_BORED || currentExpression == PET_SLEEPY) ? 0.14f : 0.26f;
        petSmoothX += (targetX - petSmoothX) * lerpRate;
        petSmoothY += (targetY - petSmoothY) * lerpRate;

        // Clawd autonomous desk behaviors (wandering walk, Claude ✳ thinking sparkle, celebration dance)
        if (currentExpression == PET_NORMAL && now >= clawdNextActionMs) {
            int act = random(0, 100);
            if (act < 40) {
                // Wander to a new spot on the desk!
                clawdWalkTargetX = (float)random(-4, 5);
            } else if (act < 75) {
                // Spontaneous Claude Thinking sparkle (✳)!
                clawdThinkingUntil = now + 3200;
            } else {
                // Brief happy celebration dance!
                clawdDanceUntil = now + 2200;
            }
            clawdNextActionMs = now + 4500 + random(0, 4500);
        }
        if (currentExpression == PET_NORMAL) {
            clawdWalkX += (clawdWalkTargetX - clawdWalkX) * 0.12f;
        } else {
            clawdWalkTargetX = 0.0f;
            clawdWalkX += (0.0f - clawdWalkX) * 0.18f;
        }

        // Codex autonomous cyber-terminal behaviors (>_ live coding stream & green build success!)
        if (currentExpression == PET_NORMAL && now >= codexNextActionMs) {
            int act = random(0, 100);
            if (act < 60) {
                codexCodingUntil = now + 3200;
            } else {
                codexSuccessUntil = now + 2200;
            }
            codexNextActionMs = now + 5000 + random(0, 4500);
        }

        // Render active character canvas (Tab 2 = SmallFrand, Tab 3 = Clawd, Tab 4 = Codex)
        uint16_t actTab = tabview ? lv_tabview_get_tab_act(tabview) : 2;
        if (actTab == 2) {
            renderPetPixelFace(now);
        } else if (actTab == 3) {
            renderClawdPixelCharacter(now);
        } else if (actTab == 4) {
            renderCodexPixelCharacter(now);
        }
    }

    // 7. Natural Blinking + Occasional Double-Blink
    uint32_t blinkDur = (currentExpression == PET_SLEEPY) ? 280 : 140;

    if (!isBlinking && (now - lastBlinkTime > nextBlinkDelay)) {
        lastBlinkTime = now;
        isBlinking = true;

        if (watch_pet_eye_l && watch_pet_eye_r) {
            lv_obj_set_size(watch_pet_eye_l, 14, 2);
            lv_obj_set_size(watch_pet_eye_r, 14, 2);
        }
    } else if (isBlinking && (now - lastBlinkTime > blinkDur)) {
        isBlinking = false;

        if (watch_pet_eye_l && watch_pet_eye_r) {
            lv_obj_set_size(watch_pet_eye_l, 14, 12);
            lv_obj_set_size(watch_pet_eye_r, 14, 12);
        }

        // 22% chance of a lively double-blink when awake
        if (!pendingDoubleBlink && currentExpression == PET_NORMAL && random(0, 100) < 22) {
            pendingDoubleBlink = true;
            nextBlinkDelay = 190;
        } else {
            pendingDoubleBlink = false;
            nextBlinkDelay = (currentExpression == PET_SLEEPY)
                ? (1800 + random(0, 1500))
                : (2600 + random(0, 3200));
        }
    }
}
