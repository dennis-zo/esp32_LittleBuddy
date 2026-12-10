#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiMulti.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <HTTPClient.h>
#include <ArduinoOTA.h>
#include <PubSubClient.h>
#include "config.h"

#define MAX_SAVED_NETWORKS 5

typedef void (*NotificationCallback)(const char* title, const char* message);

struct SavedNetwork {
    char ssid[33];
    char pass[65];
};

struct EnvironmentalData {
    float temp = 17.0f;
    int humidity = 55;
    int weatherCode = 0;
    char condition[20] = "Clear";
    bool isDay = false;
    float windSpeed = 8.0f;
    float pressure = 1018.0f;
    char sunrise[8] = "06:12";
    char sunset[8] = "16:44";
};

struct RadarFlight {
    char callsign[10];
    float lat;
    float lon;
    float altM;
    float speedKmh;
    float heading;
    float distKm;
    bool onGround;
};

#define MAX_RADAR_FLIGHTS 12

enum MusicGenre : uint8_t {
    GENRE_UNKNOWN = 0,
    GENRE_ROCK,
    GENRE_DANCE,
    GENRE_POP,
    GENRE_HIPHOP,
    GENRE_CHILL
};

class NetworkManager {
public:
    static void init(NotificationCallback cb = nullptr);
    static void loop();
    static void taskLoop();
    static bool isConnected();
    static bool isPortalActive();
    static void startConfigPortal();
    static void stopConfigPortal();
    static void getFormattedTime(char* buffer, size_t maxLen);
    static void getFormattedDate(char* buffer, size_t maxLen);
    static const char* getWeatherString();
    static float getTemperature();
    static const char* getWeatherCondition();
    static EnvironmentalData getEnvironment();
    static int getRadarFlightCount();
    static const RadarFlight* getRadarFlights();
    static void fetchRadarFlights();
    static void fetchWeather();
    static void fetchGeoLocation();
    static const char* getSSID();
    static int getRSSI();
    static String getIPAddress();
    static int getSavedCount();
    static void clearAllSaved();
    static float getLatitude();
    static float getLongitude();
    static const char* getCityName();
    static void setPhoneGps(float lat, float lon, float alt, float speedKmh, float heading);
    static bool hasPhoneGps();
    static float getPhoneGpsSpeed();
    static float getPhoneGpsAltitude();
    static float getPhoneGpsHeading();
    static void requestMusicGenreLookup(const char* rawQuery);
    static void clearMusicGenre();
    static MusicGenre getDetectedGenre();
    static const char* getDetectedGenreName();
    static uint32_t getGenreVersion();

private:
    static void loadCredentials();
    static void saveCredentials(const String& ssid, const String& pass);
    static void setupWiFi();
    static void setupOTA();
    static void setupMQTT();
    static void mqttCallback(char* topic, byte* payload, unsigned int length);
};
