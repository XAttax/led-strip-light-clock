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
