#include "stripLight.h"

StripLight::StripLight(uint16_t count, uint16_t pin) {
    m_count = count;
    m_pin = pin;

    m_light = new Adafruit_NeoPixel(m_count, m_pin, NEO_GRB + NEO_KHZ800);

    m_light->begin();
    m_light->show();
    setBrightness(100);
}

StripLight::~StripLight() {
    m_light->clear();
    delete m_light;
}

void StripLight::displayDigit(uint8_t digit, uint8_t position, uint32_t color) {
    switch(digit) {
        case 0:
            m_light->fill(color, 0 + position*63, 27);
            m_light->fill(color, 36 + position*63, 27);
            break;
        case 1:
            m_light->fill(color, 0 + position*63, 9);
            m_light->fill(color, 36 + position*63, 9);
            break;
        case 2:
            m_light->fill(color, 0 + position*63, 18);
            m_light->fill(color, 27 + position*63, 9);
            m_light->fill(color, 45 + position*63, 18);
            break;
        case 3:
            m_light->fill(color, 0 + position*63, 18);
            m_light->fill(color, 27 + position*63, 27);
            break;
        case 4:
            m_light->fill(color, 0 + position*63, 9);
            m_light->fill(color, 18 + position*63, 27);
            break;
        case 5:
            m_light->fill(color, 9 + position*63, 45);
            break;
        case 6:
            m_light->fill(color, 9 + position*63, 54);
            break;
        case 7:
            m_light->fill(color, 0 + position*63, 18);
            m_light->fill(color, 36 + position*63, 9);
            break;
        case 8:
            m_light->fill(color, 0 + position*63, 63);
            break;
        case 9:
            m_light->fill(color, 0 + position*63, 45);
            break;
    }
}
