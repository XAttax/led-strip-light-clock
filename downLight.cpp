#include "downLight.h"

DownLight::DownLight(uint16_t count, uint16_t pin) : StripLight(count, pin) {
    for(uint8_t i = 0; i < 14; i++) {
        m_colors[i] = COLOR_LEDS;
    }

    clear();
    m_light->fill(COLOR_LEDS, 0, count);
    show();
}

DownLight::~DownLight() {

}
