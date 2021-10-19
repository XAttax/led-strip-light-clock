#include "stripLight.h"

const uint8_t StripLight::NB_LEDS_PER_SEGMENT = 9;
const uint8_t StripLight::NB_LEDS_PER_NUMBER = 9*7;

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
