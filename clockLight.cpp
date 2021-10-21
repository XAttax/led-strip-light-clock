#include "clocklight.h"

ClockLight::ClockLight(uint16_t count, uint16_t pin) : StripLight(count, pin) {
    m_leadingZero = true;
    m_mode = ClockLightMode::CLOCK; // Default mode

    for(uint8_t i = 0; i < 4; i++) {
        m_numbers[i].color = i > 1 ? COLOR_CLOCK_HOUR : COLOR_CLOCK_MINUTE;
        m_numbers[i].value = 0;
    }
}

ClockLight::~ClockLight() {

}

void ClockLight::update() {
    StripLight::update();
    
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

    clear();
    displayDigit(secondsTMP, 0, m_numbers[0].color);
    displayDigit(secondsTMP, 1, m_numbers[1].color);
    displayDigit(secondsTMP, 2, m_numbers[2].color);
    displayDigit(secondsTMP, 3, m_numbers[3].color);
    show();

    /*displayDigit(minuteSecondDigit, 0, COLOR_CLOCK_MINUTE);
    displayDigit(minuteFirstDigit, 1, COLOR_CLOCK_MINUTE);
    displayDigit(hourSecondDigit, 2, COLOR_CLOCK_HOUR);
    displayDigit(hourFirstDigit, 3, COLOR_CLOCK_HOUR);*/
}

void ClockLight::displayDigit(uint8_t digit, uint8_t position, uint32_t color) {
    uint8_t firstLed = position*NB_LEDS_PER_NUMBER;

    m_numbers[position].color = color;
    m_numbers[position].value = digit;
    
    switch(digit) {
        case 0:
            m_light->fill(color, firstLed, 3*NB_LEDS_PER_SEGMENT);
            m_light->fill(color, firstLed + 4*NB_LEDS_PER_SEGMENT, 3*NB_LEDS_PER_SEGMENT);
            break;
        case 1:
            m_light->fill(color, firstLed, NB_LEDS_PER_SEGMENT);
            m_light->fill(color, firstLed + 4*NB_LEDS_PER_SEGMENT, NB_LEDS_PER_SEGMENT);
            break;
        case 2:
            m_light->fill(color, firstLed, 2*NB_LEDS_PER_SEGMENT);
            m_light->fill(color, firstLed + 3*NB_LEDS_PER_SEGMENT, NB_LEDS_PER_SEGMENT);
            m_light->fill(color, firstLed + 5*NB_LEDS_PER_SEGMENT, 2*NB_LEDS_PER_SEGMENT);
            break;
        case 3:
            m_light->fill(color, firstLed, 2*NB_LEDS_PER_SEGMENT);
            m_light->fill(color, firstLed + 3*NB_LEDS_PER_SEGMENT, 3*NB_LEDS_PER_SEGMENT);
            break;
        case 4:
            m_light->fill(color, firstLed, NB_LEDS_PER_SEGMENT);
            m_light->fill(color, firstLed + 2*NB_LEDS_PER_SEGMENT, 3*NB_LEDS_PER_SEGMENT);
            break;
        case 5:
            m_light->fill(color, firstLed + NB_LEDS_PER_SEGMENT, 5*NB_LEDS_PER_SEGMENT);
            break;
        case 6:
            m_light->fill(color, firstLed + NB_LEDS_PER_SEGMENT, 6*NB_LEDS_PER_SEGMENT);
            break;
        case 7:
            m_light->fill(color, firstLed, 2*NB_LEDS_PER_SEGMENT);
            m_light->fill(color, firstLed + 4*NB_LEDS_PER_SEGMENT, NB_LEDS_PER_SEGMENT);
            break;
        case 8:
            m_light->fill(color, firstLed, 7*NB_LEDS_PER_SEGMENT);
            break;
        case 9:
            m_light->fill(color, firstLed, 6*NB_LEDS_PER_SEGMENT);
            break;
    }
}
