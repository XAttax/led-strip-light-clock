#include "clocklight.h"

ClockLight::ClockLight() : StripLight() {
    FastLED.addLeds<WS2812B, LEDCLOCK_PIN, GRB>(m_leds, LEDCLOCK_COUNT);
}

ClockLight::~ClockLight() {

}

void ClockLight::update() {
    struct tm timeinfo;
    if(!getLocalTime(&timeinfo)){
        Serial.println("Failed to obtain time");
        delay(300);
        return;
    }

    Serial.println(&timeinfo, "%A, %B %d %Y %H:%M:%S");

    uint8_t minuteSecondDigit = timeinfo.tm_min % 10;
    uint8_t minuteFirstDigit = floor(timeinfo.tm_min / 10);
    uint8_t hourSecondDigit = timeinfo.tm_hour % 10;
    uint8_t hourFirstDigit = floor(timeinfo.tm_hour / 10);

    uint8_t secondsTMP = timeinfo.tm_sec%10;

    Serial.println(secondsTMP);

    StripLight::displayDigit(secondsTMP, 0, COLOR_CLOCK_MINUTE);

    /*StripLight::displayDigit(minuteSecondDigit, 0, COLOR_CLOCK_MINUTE);
    StripLight::displayDigit(minuteFirstDigit, 1, COLOR_CLOCK_MINUTE);
    StripLight::displayDigit(hourSecondDigit, 2, COLOR_CLOCK_HOUR);
    StripLight::displayDigit(hourFirstDigit, 3, COLOR_CLOCK_HOUR);*/
}
