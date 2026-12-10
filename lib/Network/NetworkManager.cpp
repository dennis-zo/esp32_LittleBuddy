#include "NetworkManager.h"
#include <WiFiClientSecure.h>
#include <time.h>
#include <ArduinoJson.h>

static WiFiClient espClient;
static PubSubClient mqttClient(espClient);
static NotificationCallback notifCallback = nullptr;

static WebServer server(80);
static DNSServer dnsServer;
static Preferences prefs;

static bool portalRunning = false;
static bool wasConnected = false;
static SavedNetwork savedNetworks[MAX_SAVED_NETWORKS];
static int savedCount = 0;
static String currentConnectedSSID = "";
static int currentRSSIVal = -100;
static char weatherBuffer[48] = "17°C // Clear";

static EnvironmentalData envData;
static RadarFlight radarFlights[MAX_RADAR_FLIGHTS];
static int radarFlightCount = 4;

static float currentLat = 32.08f;
static float currentLon = 34.78f;
static char currentCityName[32] = "TLV";
static bool geoLocated = false;
static bool hasSavedGpsLocation = false;
static float lastSavedLat = 0.0f;
static float lastSavedLon = 0.0f;
static char lastSavedCity[32] = "";

static void loadSavedGpsLocation() {
    Preferences gpsPrefs;
    gpsPrefs.begin("gps_loc", true);
    if (gpsPrefs.getBool("valid", false)) {
        currentLat = gpsPrefs.getFloat("lat", 32.08f);
        currentLon = gpsPrefs.getFloat("lon", 34.78f);
        String city = gpsPrefs.getString("city", "TLV");
        strncpy(currentCityName, city.c_str(), sizeof(currentCityName) - 1);
        currentCityName[sizeof(currentCityName) - 1] = '\0';
        hasSavedGpsLocation = true;
        geoLocated = true;
        lastSavedLat = currentLat;
        lastSavedLon = currentLon;
        strncpy(lastSavedCity, currentCityName, sizeof(lastSavedCity) - 1);
        Serial.printf("[GPS NVS] Restored saved location: %s (%.4f, %.4f)\n",
                      currentCityName, currentLat, currentLon);
    }
    gpsPrefs.end();
}

static void saveGpsLocationIfChanged(float lat, float lon, const char* city) {
    if (!hasSavedGpsLocation ||
        strcmp(city, lastSavedCity) != 0 ||
        fabsf(lat - lastSavedLat) > 0.01f ||
        fabsf(lon - lastSavedLon) > 0.01f) {
        Preferences gpsPrefs;
        gpsPrefs.begin("gps_loc", false);
        gpsPrefs.putBool("valid", true);
        gpsPrefs.putFloat("lat", lat);
        gpsPrefs.putFloat("lon", lon);
        gpsPrefs.putString("city", city);
        gpsPrefs.end();

        hasSavedGpsLocation = true;
        lastSavedLat = lat;
        lastSavedLon = lon;
        strncpy(lastSavedCity, city, sizeof(lastSavedCity) - 1);
        lastSavedCity[sizeof(lastSavedCity) - 1] = '\0';
        Serial.printf("[GPS NVS] Saved location to flash: %s (%.4f, %.4f)\n",
                      lastSavedCity, lastSavedLat, lastSavedLon);
    }
}

static SemaphoreHandle_t netDataMutex = NULL;
static TaskHandle_t netTaskHandle = NULL;

// Async Music Genre Lookup (iTunes Search API on Core 0)
static char pendingGenreQuery[96] = "";
static char lastQueriedSong[96] = "";
static bool genreQueryPending = false;
static uint32_t genreQueryDueMs = 0;
static MusicGenre detectedGenre = GENRE_UNKNOWN;
static char detectedGenreName[20] = "";
static uint32_t genreVersionCounter = 0;

static MusicGenre classifyGenreText(const char* rawText, char* labelOut, size_t labelSize) {
    if (!rawText || !rawText[0]) {
        if (labelOut && labelSize) labelOut[0] = '\0';
        return GENRE_UNKNOWN;
    }
    String s(rawText);
    s.toLowerCase();

    if (s.indexOf("rock") >= 0 || s.indexOf("metal") >= 0 || s.indexOf("punk") >= 0 ||
        s.indexOf("alternative") >= 0 || s.indexOf("grunge") >= 0 || s.indexOf("indie") >= 0) {
        strncpy(labelOut, "ROCK", labelSize - 1);
        return GENRE_ROCK;
    }
    if (s.indexOf("dance") >= 0 || s.indexOf("electronic") >= 0 || s.indexOf("house") >= 0 ||
        s.indexOf("trance") >= 0 || s.indexOf("techno") >= 0 || s.indexOf("edm") >= 0 ||
        s.indexOf("dubstep") >= 0 || s.indexOf("club") >= 0) {
        strncpy(labelOut, "DANCE", labelSize - 1);
        return GENRE_DANCE;
    }
    if (s.indexOf("hip-hop") >= 0 || s.indexOf("hip hop") >= 0 || s.indexOf("rap") >= 0) {
        strncpy(labelOut, "HIP-HOP", labelSize - 1);
        return GENRE_HIPHOP;
    }
    if (s.indexOf("pop") >= 0 || s.indexOf("latin") >= 0 || s.indexOf("disco") >= 0 ||
        s.indexOf("funk") >= 0 || s.indexOf("mizrahi") >= 0 || s.indexOf("israeli") >= 0 ||
        s.indexOf("middle eastern") >= 0 || s.indexOf("world") >= 0) {
        strncpy(labelOut, "POP", labelSize - 1);
        return GENRE_POP;
    }
    if (s.indexOf("classical") >= 0 || s.indexOf("jazz") >= 0 || s.indexOf("acoustic") >= 0 ||
        s.indexOf("ambient") >= 0 || s.indexOf("blues") >= 0 || s.indexOf("soul") >= 0 ||
        s.indexOf("r&b") >= 0 || s.indexOf("singer") >= 0 || s.indexOf("chill") >= 0) {
        strncpy(labelOut, "CHILL", labelSize - 1);
        return GENRE_CHILL;
    }
    labelOut[0] = '\0';
    return GENRE_UNKNOWN;
}

static String urlEncodeUtf8(const char* str) {
    String out;
    out.reserve(strlen(str) * 2);
    const char* hex = "0123456789ABCDEF";
    for (const uint8_t* p = (const uint8_t*)str; *p; p++) {
        uint8_t c = *p;
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') {
            out += (char)c;
        } else if (c == ' ') {
            out += '+';
        } else {
            out += '%';
            out += hex[(c >> 4) & 0x0F];
            out += hex[c & 0x0F];
        }
    }
    return out;
}

static MusicGenre guessGenreOffline(const char* query, char* labelOut, size_t labelSize) {
    if (!query || !query[0]) return GENRE_UNKNOWN;
    String s(query);
    s.toLowerCase();

    if (s.indexOf("rock") >= 0 || s.indexOf("metal") >= 0 || s.indexOf("punk") >= 0 ||
        s.indexOf("metallica") >= 0 || s.indexOf("nirvana") >= 0 || s.indexOf("ac/dc") >= 0 ||
        s.indexOf("acdc") >= 0 || s.indexOf("queen") >= 0 || s.indexOf("linkin park") >= 0 ||
        s.indexOf("guns n") >= 0 || s.indexOf("iron maiden") >= 0 || s.indexOf("bon jovi") >= 0 ||
        s.indexOf("pink floyd") >= 0 || s.indexOf("led zeppelin") >= 0 || s.indexOf("red hot") >= 0 ||
        s.indexOf("foo fighters") >= 0 || s.indexOf("green day") >= 0 || s.indexOf("rammstein") >= 0 ||
        strstr(query, "היהודים") != nullptr || strstr(query, "משינה") != nullptr) {
        strncpy(labelOut, "ROCK", labelSize - 1);
        return GENRE_ROCK;
    }
    if (s.indexOf("dance") >= 0 || s.indexOf("edm") >= 0 || s.indexOf("trance") >= 0 ||
        s.indexOf("techno") >= 0 || s.indexOf("house") >= 0 || s.indexOf("remix") >= 0 ||
        s.indexOf("club") >= 0 || s.indexOf("guetta") >= 0 || s.indexOf("tiesto") >= 0 ||
        s.indexOf("avicii") >= 0 || s.indexOf("armin") >= 0 || s.indexOf("skrillex") >= 0 ||
        s.indexOf("infected") >= 0 || s.indexOf("vini vici") >= 0 || s.indexOf("calvin harris") >= 0 ||
        s.indexOf("martin garrix") >= 0 || s.indexOf("marshmello") >= 0 || s.indexOf("dj ") >= 0) {
        strncpy(labelOut, "DANCE", labelSize - 1);
        return GENRE_DANCE;
    }
    if (s.indexOf("eminem") >= 0 || s.indexOf("drake") >= 0 || s.indexOf("kendrick") >= 0 ||
        s.indexOf("snoop") >= 0 || s.indexOf("tupac") >= 0 || s.indexOf("2pac") >= 0 ||
        s.indexOf("kanye") >= 0 || s.indexOf("travis scott") >= 0 || s.indexOf("rap") >= 0) {
        strncpy(labelOut, "HIP-HOP", labelSize - 1);
        return GENRE_HIPHOP;
    }
    return GENRE_UNKNOWN;
}

static void fetchMusicGenreOnCore0(const char* query) {
    if (!query || !query[0]) return;
    if (WiFi.status() != WL_CONNECTED) {
        Serial.printf("[MusicGenre] WiFi offline, keeping offline guess for '%s'\n", query);
        return;
    }

    String encoded = urlEncodeUtf8(query);
    String url = "https://itunes.apple.com/search?term=" + encoded + "&country=IL&media=music&limit=1";
    Serial.printf("[MusicGenre] Fetching iTunes genre for: '%s'\n", query);

    WiFiClientSecure secureClient;
    secureClient.setInsecure();
    secureClient.setTimeout(5);

    HTTPClient http;
    if (!http.begin(secureClient, url)) {
        Serial.println("[MusicGenre] HTTP begin failed!");
        return;
    }
    http.setTimeout(4500);
    int code = http.GET();
    Serial.printf("[MusicGenre] iTunes HTTP status: %d\n", code);

    if (code == 200) {
        String payload = http.getString();
        JsonDocument filter;
        filter["results"][0]["primaryGenreName"] = true;

        JsonDocument doc;
        DeserializationError err = deserializeJson(doc, payload, DeserializationOption::Filter(filter));
        if (!err && doc["results"].is<JsonArray>() && doc["results"].size() > 0) {
            const char* rawGenre = doc["results"][0]["primaryGenreName"] | "";
            char label[20] = "";
            MusicGenre g = classifyGenreText(rawGenre, label, sizeof(label));
            if (netDataMutex && xSemaphoreTake(netDataMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
                detectedGenre = g;
                strncpy(detectedGenreName, label, sizeof(detectedGenreName) - 1);
                detectedGenreName[sizeof(detectedGenreName) - 1] = '\0';
                genreVersionCounter++;
                xSemaphoreGive(netDataMutex);
            }
            Serial.printf("[MusicGenre] Match! iTunes='%s' -> Bucket=%s\n",
                          rawGenre, label[0] ? label : "RANDOM");
        } else {
            Serial.printf("[MusicGenre] No iTunes results for '%s' (err=%s)\n", query, err.c_str());
        }
    }
    http.end();
}

void NetworkManager::requestMusicGenreLookup(const char* rawQuery) {
    if (!rawQuery || !rawQuery[0]) return;
    if (netDataMutex && xSemaphoreTake(netDataMutex, pdMS_TO_TICKS(25)) == pdTRUE) {
        if (strcmp(rawQuery, lastQueriedSong) != 0) {
            // Apply instant offline guess immediately while Core 0 fetches exact iTunes genre!
            char quickLabel[20] = "";
            MusicGenre quickG = guessGenreOffline(rawQuery, quickLabel, sizeof(quickLabel));
            if (quickG != GENRE_UNKNOWN) {
                detectedGenre = quickG;
                strncpy(detectedGenreName, quickLabel, sizeof(detectedGenreName) - 1);
                detectedGenreName[sizeof(detectedGenreName) - 1] = '\0';
                genreVersionCounter++;
            }
            strncpy(pendingGenreQuery, rawQuery, sizeof(pendingGenreQuery) - 1);
            pendingGenreQuery[sizeof(pendingGenreQuery) - 1] = '\0';
            genreQueryPending = true;
            genreQueryDueMs = millis() + 600; // Wait 600ms so artist + track settle into 1 lookup
        }
        xSemaphoreGive(netDataMutex);
    }
}

void NetworkManager::clearMusicGenre() {
    if (netDataMutex && xSemaphoreTake(netDataMutex, pdMS_TO_TICKS(25)) == pdTRUE) {
        genreQueryPending = false;
        pendingGenreQuery[0] = '\0';
        lastQueriedSong[0] = '\0';
        detectedGenre = GENRE_UNKNOWN;
        detectedGenreName[0] = '\0';
        genreVersionCounter++;
        xSemaphoreGive(netDataMutex);
    }
}

MusicGenre NetworkManager::getDetectedGenre() {
    return detectedGenre;
}

const char* NetworkManager::getDetectedGenreName() {
    return detectedGenreName;
}

uint32_t NetworkManager::getGenreVersion() {
    return genreVersionCounter;
}

static void initFallbackRadar() {
    radarFlightCount = 8;
    // Local / Approaches
    strncpy(radarFlights[0].callsign, "ELY001", sizeof(radarFlights[0].callsign));
    radarFlights[0].lat = 32.12f; radarFlights[0].lon = 34.66f; radarFlights[0].altM = 2400.0f;
    radarFlights[0].speedKmh = 480.0f; radarFlights[0].heading = 110.0f; radarFlights[0].distKm = 18.0f; radarFlights[0].onGround = false;

    strncpy(radarFlights[1].callsign, "UAE123", sizeof(radarFlights[1].callsign));
    radarFlights[1].lat = 32.02f; radarFlights[1].lon = 34.98f; radarFlights[1].altM = 1850.0f;
    radarFlights[1].speedKmh = 410.0f; radarFlights[1].heading = 135.0f; radarFlights[1].distKm = 22.0f; radarFlights[1].onGround = false;

    // Mid-range flights
    strncpy(radarFlights[2].callsign, "AFR257", sizeof(radarFlights[2].callsign));
    radarFlights[2].lat = 31.75f; radarFlights[2].lon = 34.52f; radarFlights[2].altM = 3600.0f;
    radarFlights[2].speedKmh = 520.0f; radarFlights[2].heading = 45.0f; radarFlights[2].distKm = 36.0f; radarFlights[2].onGround = false;

    strncpy(radarFlights[3].callsign, "BAW165", sizeof(radarFlights[3].callsign));
    radarFlights[3].lat = 32.48f; radarFlights[3].lon = 34.78f; radarFlights[3].altM = 5800.0f;
    radarFlights[3].speedKmh = 640.0f; radarFlights[3].heading = 330.0f; radarFlights[3].distKm = 48.0f; radarFlights[3].onGround = false;

    strncpy(radarFlights[4].callsign, "DLH686", sizeof(radarFlights[4].callsign));
    radarFlights[4].lat = 32.30f; radarFlights[4].lon = 34.20f; radarFlights[4].altM = 9200.0f;
    radarFlights[4].speedKmh = 820.0f; radarFlights[4].heading = 295.0f; radarFlights[4].distKm = 72.0f; radarFlights[4].onGround = false;

    // Long-range / En-route
    strncpy(radarFlights[5].callsign, "THY782", sizeof(radarFlights[5].callsign));
    radarFlights[5].lat = 33.15f; radarFlights[5].lon = 34.90f; radarFlights[5].altM = 10400.0f;
    radarFlights[5].speedKmh = 860.0f; radarFlights[5].heading = 350.0f; radarFlights[5].distKm = 125.0f; radarFlights[5].onGround = false;

    strncpy(radarFlights[6].callsign, "RJA101", sizeof(radarFlights[6].callsign));
    radarFlights[6].lat = 31.70f; radarFlights[6].lon = 35.85f; radarFlights[6].altM = 7800.0f;
    radarFlights[6].speedKmh = 750.0f; radarFlights[6].heading = 85.0f; radarFlights[6].distKm = 110.0f; radarFlights[6].onGround = false;

    strncpy(radarFlights[7].callsign, "MSR042", sizeof(radarFlights[7].callsign));
    radarFlights[7].lat = 31.10f; radarFlights[7].lon = 33.70f; radarFlights[7].altM = 9600.0f;
    radarFlights[7].speedKmh = 810.0f; radarFlights[7].heading = 245.0f; radarFlights[7].distKm = 145.0f; radarFlights[7].onGround = false;
}

static bool phoneGpsActive = false;
static float phoneGpsAlt = 0.0f;
static float phoneGpsSpeed = 0.0f;
static float phoneGpsHeading = 0.0f;
static uint32_t lastPhoneGpsTime = 0;

void NetworkManager::setPhoneGps(float lat, float lon, float alt, float speedKmh, float heading) {
    if (netDataMutex && xSemaphoreTake(netDataMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        currentLat = lat;
        currentLon = lon;
        phoneGpsAlt = alt;
        phoneGpsSpeed = speedKmh;
        phoneGpsHeading = heading;
        phoneGpsActive = true;
        lastPhoneGpsTime = millis();

        // Dynamic city lookup based on coordinates
        if (lat >= 31.86f && lat <= 31.94f && lon >= 34.78f && lon <= 34.86f) strncpy(currentCityName, "REHOVOT", sizeof(currentCityName));
        else if (lat >= 31.94f && lat <= 32.03f && lon >= 34.74f && lon <= 34.84f) strncpy(currentCityName, "RISHON", sizeof(currentCityName));
        else if (lat >= 32.03f && lat <= 32.14f && lon >= 34.74f && lon <= 34.84f) strncpy(currentCityName, "TEL AVIV", sizeof(currentCityName));
        else if (lat >= 31.74f && lat <= 31.84f && lon >= 35.16f && lon <= 35.26f) strncpy(currentCityName, "JLM", sizeof(currentCityName));
        else if (lat >= 32.76f && lat <= 32.84f && lon >= 34.96f && lon <= 35.06f) strncpy(currentCityName, "HAIFA", sizeof(currentCityName));
        else if (lat >= 31.76f && lat <= 31.84f && lon >= 34.61f && lon <= 34.69f) strncpy(currentCityName, "ASHDOD", sizeof(currentCityName));
        else if (lat >= 31.64f && lat <= 31.70f && lon >= 34.54f && lon <= 34.60f) strncpy(currentCityName, "ASHKELON", sizeof(currentCityName));
        else if (lat >= 32.14f && lat <= 32.22f && lon >= 34.80f && lon <= 34.88f) strncpy(currentCityName, "HERZLIYA", sizeof(currentCityName));
        else if (lat >= 32.28f && lat <= 32.36f && lon >= 34.83f && lon <= 34.89f) strncpy(currentCityName, "NETANYA", sizeof(currentCityName));
        else if (lat >= 31.22f && lat <= 31.30f && lon >= 34.76f && lon <= 34.84f) strncpy(currentCityName, "BEER SHEVA", sizeof(currentCityName));
        else strncpy(currentCityName, "IPHONE", sizeof(currentCityName));

        char cityCopy[32];
        strncpy(cityCopy, currentCityName, sizeof(cityCopy) - 1);
        cityCopy[sizeof(cityCopy) - 1] = '\0';
        xSemaphoreGive(netDataMutex);

        saveGpsLocationIfChanged(lat, lon, cityCopy);
    }
}

bool NetworkManager::hasPhoneGps() {
    if (phoneGpsActive && (millis() - lastPhoneGpsTime < 15000)) {
        return true;
    }
    phoneGpsActive = false;
    return false;
}

float NetworkManager::getPhoneGpsSpeed() {
    return phoneGpsSpeed;
}

float NetworkManager::getPhoneGpsAltitude() {
    return phoneGpsAlt;
}

float NetworkManager::getPhoneGpsHeading() {
    return phoneGpsHeading;
}

int NetworkManager::getSavedCount() {
    return savedCount;
}

float NetworkManager::getLatitude() {
    return currentLat;
}

float NetworkManager::getLongitude() {
    return currentLon;
}

const char* NetworkManager::getCityName() {
    return currentCityName;
}

void NetworkManager::loadCredentials() {
    prefs.begin("wifi_multi", true);
    savedCount = prefs.getInt("count", 0);
    if (savedCount > MAX_SAVED_NETWORKS) savedCount = MAX_SAVED_NETWORKS;

    for (int i = 0; i < savedCount; i++) {
        char keyS[12], keyP[12];
        snprintf(keyS, sizeof(keyS), "s_%d", i);
        snprintf(keyP, sizeof(keyP), "p_%d", i);
        String s = prefs.getString(keyS, "");
        String p = prefs.getString(keyP, "");
        strncpy(savedNetworks[i].ssid, s.c_str(), sizeof(savedNetworks[i].ssid) - 1);
        savedNetworks[i].ssid[sizeof(savedNetworks[i].ssid) - 1] = '\0';
        strncpy(savedNetworks[i].pass, p.c_str(), sizeof(savedNetworks[i].pass) - 1);
        savedNetworks[i].pass[sizeof(savedNetworks[i].pass) - 1] = '\0';
    }
    prefs.end();

    // Fallback: check config.h default if nothing is saved
    if (savedCount == 0 && strcmp(WIFI_SSID, "YOUR_WIFI_SSID") != 0) {
        strncpy(savedNetworks[0].ssid, WIFI_SSID, sizeof(savedNetworks[0].ssid) - 1);
        strncpy(savedNetworks[0].pass, WIFI_PASSWORD, sizeof(savedNetworks[0].pass) - 1);
        savedCount = 1;
    }
}

void NetworkManager::saveCredentials(const String& ssid, const String& pass) {
    if (ssid.length() == 0) return;

    int existingIdx = -1;
    for (int i = 0; i < savedCount; i++) {
        if (strcmp(savedNetworks[i].ssid, ssid.c_str()) == 0) {
            existingIdx = i;
            break;
        }
    }

    if (existingIdx != -1) {
        strncpy(savedNetworks[existingIdx].pass, pass.c_str(), sizeof(savedNetworks[existingIdx].pass) - 1);
        savedNetworks[existingIdx].pass[sizeof(savedNetworks[existingIdx].pass) - 1] = '\0';
    } else {
        if (savedCount < MAX_SAVED_NETWORKS) {
            strncpy(savedNetworks[savedCount].ssid, ssid.c_str(), sizeof(savedNetworks[savedCount].ssid) - 1);
            savedNetworks[savedCount].ssid[sizeof(savedNetworks[savedCount].ssid) - 1] = '\0';
            strncpy(savedNetworks[savedCount].pass, pass.c_str(), sizeof(savedNetworks[savedCount].pass) - 1);
            savedNetworks[savedCount].pass[sizeof(savedNetworks[savedCount].pass) - 1] = '\0';
            savedCount++;
        } else {
            for (int i = 0; i < MAX_SAVED_NETWORKS - 1; i++) {
                savedNetworks[i] = savedNetworks[i + 1];
            }
            strncpy(savedNetworks[MAX_SAVED_NETWORKS - 1].ssid, ssid.c_str(), sizeof(savedNetworks[MAX_SAVED_NETWORKS - 1].ssid) - 1);
            savedNetworks[MAX_SAVED_NETWORKS - 1].ssid[sizeof(savedNetworks[MAX_SAVED_NETWORKS - 1].ssid) - 1] = '\0';
            strncpy(savedNetworks[MAX_SAVED_NETWORKS - 1].pass, pass.c_str(), sizeof(savedNetworks[MAX_SAVED_NETWORKS - 1].pass) - 1);
            savedNetworks[MAX_SAVED_NETWORKS - 1].pass[sizeof(savedNetworks[MAX_SAVED_NETWORKS - 1].pass) - 1] = '\0';
        }
    }

    prefs.begin("wifi_multi", false);
    prefs.putInt("count", savedCount);
    for (int i = 0; i < savedCount; i++) {
        char keyS[12], keyP[12];
        snprintf(keyS, sizeof(keyS), "s_%d", i);
        snprintf(keyP, sizeof(keyP), "p_%d", i);
        prefs.putString(keyS, savedNetworks[i].ssid);
        prefs.putString(keyP, savedNetworks[i].pass);
    }
    prefs.end();

    Serial.printf("[Multi-WiFi] Stored network %s (%d/%d)\n", ssid.c_str(), savedCount, MAX_SAVED_NETWORKS);
}

void NetworkManager::clearAllSaved() {
    prefs.begin("wifi_multi", false);
    prefs.clear();
    prefs.end();
    savedCount = 0;
    Serial.println("[Multi-WiFi] Cleared all saved networks.");
}

static const char PORTAL_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <title>SmallFrand Multi-WiFi</title>
    <style>
        body { background: #050811; color: #00F0FF; font-family: -apple-system, monospace; padding: 20px; text-align: center; }
        .card { background: #0B0F19; border: 1px solid #00F0FF; border-radius: 12px; padding: 24px; max-width: 380px; margin: auto; box-shadow: 0 0 15px rgba(0,240,255,0.2); }
        h2 { color: #FFB800; margin-top: 0; text-transform: uppercase; letter-spacing: 2px; }
        select, input { width: 100%; box-sizing: border-box; padding: 12px; margin: 10px 0; border: 1px solid #00F0FF; background: #050811; color: #FFF; border-radius: 6px; font-size: 16px; }
        button { width: 100%; padding: 14px; background: #00F0FF; color: #050811; font-weight: bold; border: none; border-radius: 6px; font-size: 16px; cursor: pointer; text-transform: uppercase; letter-spacing: 1px; margin-top: 15px; }
        button:hover { background: #FFB800; }
        .saved-box { background: #050811; border: 1px solid #1E293B; border-radius: 6px; padding: 12px; margin: 16px 0; text-align: left; font-size: 13px; line-height: 1.6; }
        .del-link { color: #EF4444; text-decoration: none; font-size: 11px; margin-top: 10px; display: inline-block; }
        .footer { font-size: 11px; color: #64748B; margin-top: 20px; }
    </style>
</head>
<body>
    <div class="card">
        <h2>SmallFrand HUD</h2>
        <p style="color:#94A3B8; font-size:13px;">[ MULTI-WIFI SETUP // UP TO 5 NETWORKS ]</p>
        <div class="saved-box">
            <div style="color:#FFB800; font-weight:bold; margin-bottom:6px;">KNOWN NETWORKS ({{SAVED_COUNT}}/5):</div>
            {{SAVED_LIST}}
        </div>
        <form action="/save" method="POST">
            <label style="display:block; text-align:left; font-size:12px; color:#38BDF8;">ADD / CONNECT NETWORK:</label>
            <select name="ssid" id="ssid_sel">{{SSID_OPTIONS}}</select>
            <label style="display:block; text-align:left; font-size:12px; color:#38BDF8; margin-top:10px;">PASSWORD:</label>
            <input type="password" name="pass" placeholder="Enter Password" required>
            <button type="submit">SAVE & AUTO-CONNECT</button>
        </form>
        <a href="/clear" class="del-link" onclick="return confirm('Clear all saved Wi-Fi networks?')">[ Reset All Saved Networks ]</a>
        <div class="footer">ESP32-S3 COMPANION // ONLINE SETUP</div>
    </div>
</body>
</html>
)rawliteral";

void NetworkManager::startConfigPortal() {
    if (portalRunning) return;
    portalRunning = true;

    Serial.println("[Network] Starting Wi-Fi AP Config Portal: SmallFrand-Setup");
    WiFi.persistent(false);
    WiFi.disconnect(true);
    WiFi.mode(WIFI_AP);
    WiFi.softAP("SmallFrand-Setup");

    dnsServer.start(53, "*", WiFi.softAPIP());

    server.on("/", HTTP_GET, []() {
        int n = WiFi.scanNetworks();
        String options = "";
        for (int i = 0; i < n; ++i) {
            options += "<option value='" + WiFi.SSID(i) + "'>" + WiFi.SSID(i) + " (" + String(WiFi.RSSI(i)) + " dBm)</option>";
        }
        if (n == 0) {
            options = "<option value=''>No networks found - retry</option>";
        }

        String savedList = "";
        if (savedCount == 0) {
            savedList = "<span style='color:#64748B;'>No saved networks yet.</span>";
        } else {
            for (int i = 0; i < savedCount; i++) {
                savedList += String(i + 1) + ". <b>" + String(savedNetworks[i].ssid) + "</b><br>";
            }
        }

        String page = FPSTR(PORTAL_HTML);
        page.replace("{{SAVED_COUNT}}", String(savedCount));
        page.replace("{{SAVED_LIST}}", savedList);
        page.replace("{{SSID_OPTIONS}}", options);
        server.send(200, "text/html", page);
    });

    server.on("/save", HTTP_POST, []() {
        String ssid = server.arg("ssid");
        String pass = server.arg("pass");
        if (ssid.length() > 0) {
            NetworkManager::saveCredentials(ssid, pass);
            String resp = "<!DOCTYPE html><html><body style='background:#050811; color:#00F0FF; text-align:center; font-family:monospace; padding:40px;'>"
                          "<h2>NETWORK STORED!</h2><p>Added <b>" + ssid + "</b> to saved list (" + String(savedCount) + "/5).</p>"
                          "<p>SmallFrand is scanning and auto-connecting...</p></body></html>";
            server.send(200, "text/html", resp);
            delay(1000);
            NetworkManager::stopConfigPortal();
            NetworkManager::setupWiFi();
        } else {
            server.send(400, "text/plain", "Invalid SSID");
        }
    });

    server.on("/clear", HTTP_GET, []() {
        NetworkManager::clearAllSaved();
        server.sendHeader("Location", "/", true);
        server.send(302, "text/plain", "");
    });

    server.onNotFound([]() {
        server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString(), true);
        server.send(302, "text/plain", "");
    });

    server.begin();
    Serial.printf("[Network] Config Portal running on IP: %s\n", WiFi.softAPIP().toString().c_str());
}

void NetworkManager::stopConfigPortal() {
    if (!portalRunning) return;
    dnsServer.stop();
    server.stop();
    WiFi.softAPdisconnect(true);
    portalRunning = false;
    Serial.println("[Network] Config Portal stopped.");
}

bool NetworkManager::isPortalActive() {
    return portalRunning;
}

static int currentAttemptIndex = 0;
static uint32_t lastConnectAttempt = 0;

void NetworkManager::setupWiFi() {
    loadCredentials();

    if (savedCount == 0) {
        Serial.println("[Multi-WiFi] No saved networks found. Launching Portal.");
        startConfigPortal();
        return;
    }

    WiFi.mode(WIFI_STA);
    currentAttemptIndex = 0;
    lastConnectAttempt = millis() - 10000;
    Serial.printf("[Multi-WiFi] Configured %d saved networks.\n", savedCount);
}

void NetworkManager::setupOTA() {
    ArduinoOTA.setHostname("SmallFrand-ESP32S3");
    ArduinoOTA.begin();
    Serial.println("[OTA] ArduinoOTA initialized!");
}

void NetworkManager::mqttCallback(char* topic, byte* payload, unsigned int length) {
    char msg[128];
    unsigned int copyLen = length < (sizeof(msg) - 1) ? length : (sizeof(msg) - 1);
    memcpy(msg, payload, copyLen);
    msg[copyLen] = '\0';

    if (notifCallback) {
        notifCallback("AI-Team", msg);
    }
}

void NetworkManager::setupMQTT() {
    mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
    mqttClient.setCallback(mqttCallback);
}

void NetworkManager::fetchGeoLocation() {
    if (hasSavedGpsLocation) {
        Serial.printf("[GeoLocation] Keeping saved iPhone GPS location: %s (%.4f, %.4f)\n",
                      currentCityName, currentLat, currentLon);
        return;
    }
    if (WiFi.status() != WL_CONNECTED) return;

    HTTPClient http;
    http.begin("http://ip-api.com/json");
    http.setTimeout(3500);
    int httpCode = http.GET();

    if (httpCode == 200) {
        String payload = http.getString();
        JsonDocument doc;
        DeserializationError err = deserializeJson(doc, payload);
        if (!err && doc["status"] == "success") {
            float lat = doc["lat"] | 32.08f;
            float lon = doc["lon"] | 34.78f;
            const char* city = doc["city"];

            if (xSemaphoreTake(netDataMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
                currentLat = lat;
                currentLon = lon;
                if (city && strlen(city) > 0) {
                    strncpy(currentCityName, city, sizeof(currentCityName) - 1);
                    currentCityName[sizeof(currentCityName) - 1] = '\0';
                }
                geoLocated = true;
                xSemaphoreGive(netDataMutex);
            }
            Serial.printf("[GeoLocation] Wi-Fi Location Found: %s (Lat: %.2f, Lon: %.2f)\n",
                          currentCityName, currentLat, currentLon);
        }
    }
    http.end();
}

void NetworkManager::fetchWeather() {
    if (WiFi.status() != WL_CONNECTED) return;

    char url[256];
    snprintf(url, sizeof(url),
             "http://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f&current=temperature_2m,relative_humidity_2m,is_day,weather_code,wind_speed_10m,surface_pressure&daily=sunrise,sunset&timezone=auto",
             currentLat, currentLon);

    HTTPClient http;
    http.begin(url);
    http.setTimeout(4000);
    int httpCode = http.GET();

    if (httpCode == 200) {
        String payload = http.getString();
        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, payload);
        if (!error && doc["current"].is<JsonObject>()) {
            EnvironmentalData tempEnv;
            tempEnv.temp = doc["current"]["temperature_2m"] | 17.0f;
            tempEnv.humidity = doc["current"]["relative_humidity_2m"] | 55;
            tempEnv.isDay = (doc["current"]["is_day"] | 0) == 1;
            int code = doc["current"]["weather_code"] | 0;
            tempEnv.weatherCode = code;
            tempEnv.windSpeed = doc["current"]["wind_speed_10m"] | 8.0f;
            tempEnv.pressure = doc["current"]["surface_pressure"] | 1018.0f;

            const char* cond = "Clear";
            if (code == 0) cond = "Clear";
            else if (code >= 1 && code <= 3) cond = "Cloudy";
            else if (code >= 45 && code <= 48) cond = "Fog";
            else if (code >= 51 && code <= 55) cond = "Drizzle";
            else if (code >= 61 && code <= 65) cond = "Rain";
            else if (code >= 71 && code <= 77) cond = "Sleet";
            else if (code >= 80 && code <= 82) cond = "Showers";
            else if (code >= 95) cond = "Storm";

            strncpy(tempEnv.condition, cond, sizeof(tempEnv.condition) - 1);
            tempEnv.condition[sizeof(tempEnv.condition) - 1] = '\0';

            if (doc["daily"]["sunrise"].is<JsonArray>() && doc["daily"]["sunrise"].size() > 0) {
                const char* sr = doc["daily"]["sunrise"][0];
                if (sr && strlen(sr) >= 16) {
                    strncpy(tempEnv.sunrise, sr + 11, 5);
                    tempEnv.sunrise[5] = '\0';
                }
            }
            if (doc["daily"]["sunset"].is<JsonArray>() && doc["daily"]["sunset"].size() > 0) {
                const char* ss = doc["daily"]["sunset"][0];
                if (ss && strlen(ss) >= 16) {
                    strncpy(tempEnv.sunset, ss + 11, 5);
                    tempEnv.sunset[5] = '\0';
                }
            }

            if (xSemaphoreTake(netDataMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
                envData = tempEnv;
                snprintf(weatherBuffer, sizeof(weatherBuffer), "%.0f°C // %s", envData.temp, envData.condition);
                xSemaphoreGive(netDataMutex);
            }

            Serial.printf("[Weather] Env updated for %s: %.1f C, Hum: %d%%, Cond: %s, Day: %d, Rise: %s, Set: %s\n",
                          currentCityName, tempEnv.temp, tempEnv.humidity, tempEnv.condition, tempEnv.isDay, tempEnv.sunrise, tempEnv.sunset);
        }
    }
    http.end();
}

void NetworkManager::fetchRadarFlights() {
    if (WiFi.status() != WL_CONNECTED) return;

    // Wide area scan (~160 km radius) covering Mediterranean approaches, central & northern Israel, Sinai & Jordan
    float lamin = currentLat - 1.40f;
    float lamax = currentLat + 1.40f;
    float lomin = currentLon - 1.60f;
    float lomax = currentLon + 1.60f;

    char url[256];
    snprintf(url, sizeof(url),
             "https://opensky-network.org/api/states/all?lamin=%.2f&lomin=%.2f&lamax=%.2f&lomax=%.2f",
             lamin, lomin, lamax, lomax);

    WiFiClientSecure radarClient;
    radarClient.setInsecure();
    radarClient.setTimeout(5);
    HTTPClient http;
    if (!http.begin(radarClient, url)) return;
    http.setTimeout(4500);
    int httpCode = http.GET();

    if (httpCode == 200) {
        String payload = http.getString();
        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, payload);
        if (!error && doc["states"].is<JsonArray>()) {
            JsonArray states = doc["states"].as<JsonArray>();
            RadarFlight tempFlights[MAX_RADAR_FLIGHTS];
            int count = 0;

            for (JsonVariant state : states) {
                if (count >= MAX_RADAR_FLIGHTS) break;
                if (!state.is<JsonArray>()) continue;
                JsonArray row = state.as<JsonArray>();

                if (row.size() < 11) continue;
                if (row[5].isNull() || row[6].isNull()) continue;

                float lon = row[5].as<float>();
                float lat = row[6].as<float>();
                if (lat == 0.0f && lon == 0.0f) continue;

                RadarFlight& f = tempFlights[count];
                const char* cs = row[1].as<const char*>();
                if (cs && strlen(cs) > 0) {
                    strncpy(f.callsign, cs, sizeof(f.callsign) - 1);
                    f.callsign[sizeof(f.callsign) - 1] = '\0';
                    int len = strlen(f.callsign);
                    while (len > 0 && f.callsign[len - 1] == ' ') {
                        f.callsign[len - 1] = '\0';
                        len--;
                    }
                } else {
                    const char* icao = row[0].as<const char*>();
                    snprintf(f.callsign, sizeof(f.callsign), "#%s", icao ? icao : "AC");
                }

                f.lat = lat;
                f.lon = lon;
                f.altM = row[7].isNull() ? 0.0f : row[7].as<float>();
                f.onGround = row[8].as<bool>();
                f.speedKmh = row[9].isNull() ? 0.0f : (row[9].as<float>() * 3.6f);
                f.heading = row[10].isNull() ? 0.0f : row[10].as<float>();

                float dLat = (lat - currentLat) * 111.0f;
                float dLon = (lon - currentLon) * (111.0f * cosf(currentLat * 0.0174533f));
                f.distKm = sqrtf(dLat * dLat + dLon * dLon);

                count++;
            }

            if (count > 0) {
                if (xSemaphoreTake(netDataMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
                    radarFlightCount = count;
                    for (int i = 0; i < count; i++) {
                        radarFlights[i] = tempFlights[i];
                    }
                    xSemaphoreGive(netDataMutex);
                }
                Serial.printf("[Radar] Live flight count updated: %d around %s\n", count, currentCityName);
            }
        }
    }
    http.end();
}

// Background FreeRTOS Worker on Core 0
static void networkWorkerTask(void *pvParameters) {
    Serial.println("[Core 0] Network Worker Task started.");
    for (;;) {
        NetworkManager::taskLoop();
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void NetworkManager::init(NotificationCallback cb) {
    notifCallback = cb;
    netDataMutex = xSemaphoreCreateMutex();
    loadSavedGpsLocation();
    initFallbackRadar();
    setupWiFi();
    setupMQTT();

    configTime(GMT_OFFSET_SEC, DAYLIGHT_OFFSET, NTP_SERVER);

    // Launch background task pinned to Core 0 (UI runs smoothly on Core 1; 10KB stack for TLS iTunes lookup)
    xTaskCreatePinnedToCore(networkWorkerTask, "NetWorker", 10240, NULL, 1, &netTaskHandle, 0);
}

void NetworkManager::taskLoop() {
    uint32_t now = millis();
    static uint32_t lastRadarCheck = 0;
    static uint32_t lastWeatherCheck = 0;

    if (portalRunning) {
        dnsServer.processNextRequest();
        server.handleClient();
        return;
    }

    if (savedCount > 0) {
        if (WiFi.status() == WL_CONNECTED) {
            if (!wasConnected) {
                wasConnected = true;
                currentConnectedSSID = WiFi.SSID();
                currentRSSIVal = WiFi.RSSI();
                Serial.printf("[Multi-WiFi] Connected to: %s (IP: %s)\n", currentConnectedSSID.c_str(), WiFi.localIP().toString().c_str());
                setupOTA();
                fetchGeoLocation();
                fetchWeather();
                fetchRadarFlights();
            }
            ArduinoOTA.handle();

            currentRSSIVal = WiFi.RSSI();

            // Async Music Genre lookup via iTunes Search API (non-blocking on Core 0)
            if (genreQueryPending && (int32_t)(now - genreQueryDueMs) >= 0) {
                char queryCopy[96] = "";
                if (netDataMutex && xSemaphoreTake(netDataMutex, pdMS_TO_TICKS(30)) == pdTRUE) {
                    if (genreQueryPending) {
                        strncpy(queryCopy, pendingGenreQuery, sizeof(queryCopy) - 1);
                        strncpy(lastQueriedSong, pendingGenreQuery, sizeof(lastQueriedSong) - 1);
                        genreQueryPending = false;
                    }
                    xSemaphoreGive(netDataMutex);
                }
                if (queryCopy[0] != '\0') {
                    fetchMusicGenreOnCore0(queryCopy);
                }
            }

            // Refresh radar flights every 20 seconds
            if (now - lastRadarCheck > 20 * 1000) {
                lastRadarCheck = now;
                fetchRadarFlights();
            }

            // Refresh weather every 10 minutes
            if (now - lastWeatherCheck > 10 * 60 * 1000) {
                lastWeatherCheck = now;
                fetchWeather();
            }

            // MQTT Handling
            if (!mqttClient.connected()) {
                static uint32_t lastMqttRetry = 0;
                if (now - lastMqttRetry > 15000) {
                    lastMqttRetry = now;
                    if (mqttClient.connect("SmallFrandClient", MQTT_USER, MQTT_PASSWORD)) {
                        mqttClient.subscribe(MQTT_TOPIC_NOTIF);
                    }
                }
            } else {
                mqttClient.loop();
            }
        } else {
            wasConnected = false;
            currentRSSIVal = -100;
            if (now - lastConnectAttempt >= 7000) {
                lastConnectAttempt = now;
                const char* s = savedNetworks[currentAttemptIndex].ssid;
                const char* p = savedNetworks[currentAttemptIndex].pass;
                Serial.printf("[Multi-WiFi] Connecting to network [%d/%d]: SSID='%s' PASS_LEN=%d\n",
                              currentAttemptIndex + 1, savedCount, s, strlen(p));
                WiFi.begin(s, p);
                currentAttemptIndex = (currentAttemptIndex + 1) % savedCount;
            }
        }
    } else {
        startConfigPortal();
    }
}

void NetworkManager::loop() {
    // Everything is handled asynchronously on Core 0!
}

bool NetworkManager::isConnected() {
    return (WiFi.status() == WL_CONNECTED);
}

const char* NetworkManager::getSSID() {
    if (WiFi.status() == WL_CONNECTED) {
        currentConnectedSSID = WiFi.SSID();
        return currentConnectedSSID.c_str();
    }
    return "OFFLINE";
}

String NetworkManager::getIPAddress() {
    if (WiFi.status() == WL_CONNECTED) {
        return WiFi.localIP().toString();
    }
    return "OFFLINE";
}

const char* NetworkManager::getWeatherString() {
    return weatherBuffer;
}

float NetworkManager::getTemperature() {
    return envData.temp;
}

const char* NetworkManager::getWeatherCondition() {
    return envData.condition;
}

EnvironmentalData NetworkManager::getEnvironment() {
    EnvironmentalData copy;
    if (netDataMutex && xSemaphoreTake(netDataMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
        copy = envData;
        xSemaphoreGive(netDataMutex);
    } else {
        copy = envData;
    }
    return copy;
}

int NetworkManager::getRSSI() {
    return currentRSSIVal;
}

int NetworkManager::getRadarFlightCount() {
    return radarFlightCount;
}

const RadarFlight* NetworkManager::getRadarFlights() {
    return radarFlights;
}

void NetworkManager::getFormattedTime(char* buffer, size_t maxLen) {
    struct tm timeinfo;
    if (!getLocalTime(&timeinfo, 10)) {
        uint32_t sec = millis() / 1000;
        snprintf(buffer, maxLen, "%02lu:%02lu:%02lu", (sec / 3600) % 24, (sec / 60) % 60, sec % 60);
        return;
    }
    strftime(buffer, maxLen, "%H:%M:%S", &timeinfo);
}

void NetworkManager::getFormattedDate(char* buffer, size_t maxLen) {
    struct tm timeinfo;
    if (!getLocalTime(&timeinfo, 10)) {
        snprintf(buffer, maxLen, "2026.11.19 // THU");
        return;
    }
    strftime(buffer, maxLen, "%Y.%m.%d // %a", &timeinfo);
}
