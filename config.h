#ifndef CONFIG_H
#define CONFIG_H

#include <stdint.h>

const uint8_t LEDCLOCK_COUNT = 252;
const uint8_t LEDDOWN_COUNT = 14;

const uint8_t LEDCLOCK_PIN = 26;
const uint8_t LEDDOWN_PIN = 27;

const uint8_t PHOTORESISTOR_PIN = 25;

const uint32_t COLOR_CLOCK_MINUTE = 0x2196f3;
const uint32_t COLOR_CLOCK_HOUR = 0xf7b731;
const uint32_t COLOR_LEDS = 0x0089C5;

const uint16_t PHOTORESISTOR_MIN_VALUE = 0; // Light
const uint16_t PHOTORESISTOR_MAX_VALUE = 4096; // Dark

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
