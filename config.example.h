#ifndef CONFIG_H
#define CONFIG_H

#include <stdint.h>

// ---------------------------------------------------------------------------
// Copy this file to "config.h" and fill in your own values.
// config.h is gitignored so your secrets (Wi-Fi, OTA password) never leave
// your machine.
// ---------------------------------------------------------------------------

const char* const VERSION = "1.0.0";

// LED strips ----------------------------------------------------------------
const uint8_t LEDCLOCK_COUNT = 252; // 4 digits x 7 segments x 9 LEDs
const uint8_t LEDDOWN_COUNT = 14;   // ambient "down" strip

const uint8_t LEDCLOCK_PIN = 26;
const uint8_t LEDDOWN_PIN = 27;

const uint8_t PHOTORESISTOR_PIN = 34;

// Colors (0xRRGGBB) ---------------------------------------------------------
const uint32_t COLOR_CLOCK_MINUTE = 0x2196f3;
const uint32_t COLOR_CLOCK_HOUR = 0xe02914;
const uint32_t COLOR_LEDS = 0x0089C5;

// Ambient light sensor ------------------------------------------------------
const uint16_t PHOTORESISTOR_MIN_VALUE = 0;    // Light
const uint16_t PHOTORESISTOR_MAX_VALUE = 4096; // Dark

const uint8_t BRIGHTNESS_MIN = 5;
const uint8_t BRIGHTNESS_MAX = 150;

const float BRIGHTNESS_PID_P = 1.0f;
const float BRIGHTNESS_PID_I = 0.1f;
const float BRIGHTNESS_PID_D = 0.1f;

// Over-the-air updates ------------------------------------------------------
// MD5 hash of your OTA password. Generate with: echo -n "yourpassword" | md5sum
const char* const UPDATE_OTA_PASSWORD = "PUT_YOUR_OTA_PASSWORD_MD5_HASH_HERE";

// Time ----------------------------------------------------------------------
const char* const NTP_SERVER = "pool.ntp.org";
const long GMT_OFFSET = 3600;     // seconds
const int DAYLIGHT_OFFSET = 3600; // seconds

// Network -------------------------------------------------------------------
const char* const WIFI_SSID = "YOUR_WIFI_SSID";
const char* const WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
const uint8_t IPADDRESS[4] = {192, 168, 1, 24};
const uint8_t GATEWAY[4] = {192, 168, 1, 1};
const uint8_t SUBNET[4] = {255, 255, 255, 0};
const uint8_t DNS[4] = {8, 8, 8, 8};

#endif
