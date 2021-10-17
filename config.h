#ifndef CONFIG_H
#define CONFIG_H

#include <stdint.h>

#define LEDCLOCK_COUNT 252
#define LEDDOWN_COUNT 14

#define LEDCLOCK_PIN 26
#define LEDDOWN_PIN 5

#define PHOTORESISTOR_PIN 25

const uint32_t COLOR_CLOCK_MINUTE = 0x800000;
const uint32_t COLOR_CLOCK_HOUR = 0x008000;

const uint16_t PHOTORESISTOR_MIN_VALUE = 0; // Light
const uint16_t PHOTORESISTOR_MAX_VALUE = 4096; // Dark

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
