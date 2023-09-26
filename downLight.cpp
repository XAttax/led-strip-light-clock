#include "downLight.h"

DownLight::DownLight(uint16_t count, uint16_t pin) : StripLight(count, pin) {
    for(uint8_t i = 0; i < 14; i++) {
        m_colors[i] = Memory::getUInt("COLOR_LED_" + i, COLOR_LEDS);
    }

    setBrightness(100);

    display();
}

DownLight::~DownLight() {

}

void DownLight::display() {
    clear();
    for(uint8_t i = 0; i < 14; i++) {
        m_light->fill(m_colors[i], i, 1);
    }
    show();
}

void DownLight::set(uint8_t index, uint32_t color) {
    if(index < 0 || index > 13)
        return;

    m_colors[index] = color;
    Memory::put("COLOR_LED_" + index, color);
}
