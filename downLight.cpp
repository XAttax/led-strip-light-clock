#include "downLight.h"

DownLight::DownLight(uint16_t count, uint16_t pin) : StripLight(count, pin) {
    for(uint8_t i = 0; i < 14; i++) {
        m_colors[i] = COLOR_LEDS;
    }

    setBrightness(100);

    display();
}

DownLight::~DownLight() {

}

void DownLight::display() {
    clear();
    m_light->fill(COLOR_LEDS, 0, m_count);
    show();
}

void DownLight::set(uint8_t index, bool enabled) {
    if(index < 0 || index > 13)
        return;

    m_colors[index] = enabled ? COLOR_LEDS : 0x000000;
}
