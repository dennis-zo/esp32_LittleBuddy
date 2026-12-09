#pragma once
#include <Arduino.h>

// ==========================================
// Hardware Pinout: Waveshare ESP32-S3-Touch-LCD-1.69
// ==========================================

// --- Display (ST7789V2 SPI) ---
#define PIN_LCD_DC      4
#define PIN_LCD_CS      5
#define PIN_LCD_SCK     6
#define PIN_LCD_MOSI    7
#define PIN_LCD_RST     8
#define PIN_LCD_BL      15

#define LCD_WIDTH       240
#define LCD_HEIGHT      280
#define LCD_ROTATION    0    // 0: Portrait (connector at bottom), 2: 180 deg

// --- Shared I2C Bus ---
#define PIN_I2C_SDA     11
#define PIN_I2C_SCL     10

// --- Touch Controller (CST816T) ---
#define PIN_TP_RST      13
#define PIN_TP_INT      14

// --- Sensors & RTC (On I2C bus) ---
#define I2C_ADDR_RTC    0x51 // PCF85063
#define I2C_ADDR_IMU    0x6B // QMI8658
#define I2C_ADDR_TOUCH  0x15 // CST816T

// --- Battery ADC & Power Latch ---
#define PIN_BAT_ADC     1
// Voltage divider: R_up = 200k, R_down = 100k -> factor = (200+100)/100 = 3.0
#define BAT_VOLTAGE_DIVIDER_RATIO 3.0f

#define PIN_SYS_EN      41   // Power hold latch (Active HIGH to keep power on battery)
#define PIN_SYS_EN_ALT  35   // Power hold latch on older PCB revisions
#define PIN_PWR_KEY     40   // Physical PWR button (Key2)
#define PIN_PWR_KEY_ALT 36   // Physical PWR button on older PCB revisions

// --- Buttons ---
#define PIN_BOOT_BTN    0

// ==========================================
// Network & Integration Settings (Customize)
// ==========================================
#define WIFI_SSID       "YOUR_WIFI_SSID"
#define WIFI_PASSWORD   "YOUR_WIFI_PASSWORD"

// NTP Time Server
#define NTP_SERVER      "pool.ntp.org"
#define GMT_OFFSET_SEC  7200    // +2 hours (Israel Standard Time)
#define DAYLIGHT_OFFSET 3600    // +1 hour daylight savings

// Home Assistant / MQTT settings
#define MQTT_BROKER     "192.168.1.100"
#define MQTT_PORT       1883
#define MQTT_USER       ""
#define MQTT_PASSWORD   ""
#define MQTT_TOPIC_NOTIF "ai_team/notifications"
#define MQTT_TOPIC_HA_CMD "homeassistant/command"
