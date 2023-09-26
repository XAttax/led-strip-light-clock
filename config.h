#ifndef CONFIG_H
#define CONFIG_H

#include <stdint.h>

const char* const VERSION = "1.0.0";

const uint8_t LEDCLOCK_COUNT = 252;
const uint8_t LEDDOWN_COUNT = 14;

const uint8_t LEDCLOCK_PIN = 26;
const uint8_t LEDDOWN_PIN = 27;

const uint8_t PHOTORESISTOR_PIN = 34;

const uint32_t COLOR_CLOCK_MINUTE = 0x2196f3;
const uint32_t COLOR_CLOCK_HOUR = 0xe02914;
const uint32_t COLOR_LEDS = 0x0089C5;

const uint16_t PHOTORESISTOR_MIN_VALUE = 0; // Light
const uint16_t PHOTORESISTOR_MAX_VALUE = 4096; // Dark

const uint8_t BRIGHTNESS_MIN = 5;
const uint8_t BRIGHTNESS_MAX = 150;

const float BRIGHTNESS_PID_P = 1.0f;
const float BRIGHTNESS_PID_I = 0.1f;
const float BRIGHTNESS_PID_D = 0.1f;

const char* const UPDATE_OTA_PASSWORD = "PUT_YOUR_OTA_PASSWORD_MD5_HASH_HERE";
const char* const NTP_SERVER = "pool.ntp.org";
const long GMT_OFFSET = 3600; // seconds
const int DAYLIGHT_OFFSET = 3600; // seconds

const char* const WIFI_SSID = "YOUR_WIFI_SSID";
const char* const WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
const uint8_t IPADDRESS[4] = {192, 168, 1, 24};
const uint8_t GATEWAY[4] = {192, 168, 1, 1};
const uint8_t SUBNET[4] = {255, 255, 255, 0};
const uint8_t DNS[4] = {8, 8, 8, 8};

#endif
