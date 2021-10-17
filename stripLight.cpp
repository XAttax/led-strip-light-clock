#include "stripLight.h"

const uint8_t StripLight::NB_LEDS_PER_SEGMENT = 9;
const uint8_t StripLight::NB_LEDS_PER_NUMBER = 9*7;

StripLight::StripLight() {
    
}

StripLight::~StripLight() {
    
}

void StripLight::clear(uint8_t start, uint8_t count) {
    for(uint8_t i = start; i < count; i++) {
        m_leds[i] = CRGB::Black;
    }
}

void StripLight::setBrightness(uint8_t value) {
    FastLED.setBrightness(value);
}

void StripLight::displayDigit(uint8_t digit, uint8_t position, uint32_t color) {
    uint8_t firstLed = position*NB_LEDS_PER_NUMBER;

    clear(firstLed, NB_LEDS_PER_NUMBER);

    CRGB colorRGB = CRGB(color);
    
    switch(digit) {
        case 0:
            for(uint8_t i = 0; i < 3*NB_LEDS_PER_SEGMENT; i++) {
                m_leds[firstLed+i] = colorRGB;
                m_leds[firstLed+4*NB_LEDS_PER_SEGMENT+i] = colorRGB;
            }
            break;
        case 1:
            for(uint8_t i = 0; i < NB_LEDS_PER_SEGMENT; i++) {
                m_leds[firstLed+i] = colorRGB;
                m_leds[firstLed+4*NB_LEDS_PER_SEGMENT+i] = colorRGB;
            }
            break;
        case 2:
            for(uint8_t i = 0; i < 2*NB_LEDS_PER_SEGMENT; i++) {
                m_leds[firstLed+i] = colorRGB;
            }

            for(uint8_t i = 0; i < NB_LEDS_PER_SEGMENT; i++) {
                m_leds[firstLed+3*NB_LEDS_PER_SEGMENT+i] = colorRGB;
            }

            for(uint8_t i = 0; i < 2*NB_LEDS_PER_SEGMENT; i++) {
                m_leds[firstLed+5*NB_LEDS_PER_SEGMENT+i] = colorRGB;
            }
            break;
        case 3:
            for(uint8_t i = 0; i < 2*NB_LEDS_PER_SEGMENT; i++) {
                m_leds[firstLed+i] = colorRGB;
            }

            for(uint8_t i = 0; i < 3*NB_LEDS_PER_SEGMENT; i++) {
                m_leds[firstLed+3*NB_LEDS_PER_SEGMENT+i] = colorRGB;
            }
            break;
        case 4:
            for(uint8_t i = 0; i < NB_LEDS_PER_SEGMENT; i++) {
                m_leds[firstLed+i] = colorRGB;
            }

            for(uint8_t i = 0; i < 3*NB_LEDS_PER_SEGMENT; i++) {
                m_leds[firstLed+2*NB_LEDS_PER_SEGMENT+i] = colorRGB;
            }
            break;
        case 5:
            for(uint8_t i = 0; i < 5*NB_LEDS_PER_SEGMENT; i++) {
                m_leds[firstLed+1*NB_LEDS_PER_SEGMENT+i] = colorRGB;
            }
            break;
        case 6:
            for(uint8_t i = 0; i < 6*NB_LEDS_PER_SEGMENT; i++) {
                m_leds[firstLed+1*NB_LEDS_PER_SEGMENT+i] = colorRGB;
            }
            break;
        case 7:
            for(uint8_t i = 0; i < 2*NB_LEDS_PER_SEGMENT; i++) {
                m_leds[firstLed+i] = colorRGB;
            }

            for(uint8_t i = 0; i < NB_LEDS_PER_SEGMENT; i++) {
                m_leds[firstLed+4*NB_LEDS_PER_SEGMENT+i] = colorRGB;
            }
            break;
        case 8:
            for(uint8_t i = 0; i < 7*NB_LEDS_PER_SEGMENT; i++) {
                m_leds[firstLed+i] = colorRGB;
            }
            break;
        case 9:
            for(uint8_t i = 0; i < 6*NB_LEDS_PER_SEGMENT; i++) {
                m_leds[firstLed+i] = colorRGB;
            }
            break;
    }

    FastLED.show();
}
