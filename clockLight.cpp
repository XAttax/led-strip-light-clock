#include "clocklight.h"

const uint8_t ClockLight::NB_LEDS_PER_SEGMENT = 9;
const uint8_t ClockLight::NB_LEDS_PER_NUMBER = 9*7;

ClockLight::ClockLight(uint16_t count, uint16_t pin) : StripLight(count, pin) {
    m_leadingZero = true;
    m_mode = ClockLightMode::CLOCK; // Default mode

    for(uint8_t i = 0; i < 4; i++) {
        m_numbers[i].enabled = true;
        m_numbers[i].color = i > 1 ? Memory::getUInt("COLOR_CLOCK_HOUR", COLOR_CLOCK_HOUR) : Memory::getUInt("COLOR_CLOCK_MINUTE", COLOR_CLOCK_MINUTE);
        m_numbers[i].value = 0;
    }

    setBrightness(30);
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

    uint8_t minuteSecondDigit = timeinfo.tm_min % 10;
    uint8_t minuteFirstDigit = floor(timeinfo.tm_min / 10);
    uint8_t hourSecondDigit = timeinfo.tm_hour % 10;
    uint8_t hourFirstDigit = floor(timeinfo.tm_hour / 10);

    m_numbers[0].value = minuteSecondDigit;
    m_numbers[1].value = minuteFirstDigit;
    m_numbers[2].value = hourSecondDigit;
    m_numbers[3].value = hourFirstDigit;

    clear();
    displayDigit(0);
    displayDigit(1);
    displayDigit(2);
    displayDigit(3);
    show();
}

void ClockLight::displayDigit(uint8_t position) {
    if(m_numbers[position].enabled == false)
        return;
    
    uint8_t firstLed = position*NB_LEDS_PER_NUMBER;
    uint32_t color = m_numbers[position].color;
    
    switch(m_numbers[position].value) {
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
