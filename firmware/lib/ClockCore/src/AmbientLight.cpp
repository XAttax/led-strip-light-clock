#include "AmbientLight.h"

#include <algorithm>
#include <cmath>

void AmbientLight::addSample(uint16_t raw) {
    constexpr float kSmoothing = 0.08f;  // settles in about 3 s
    m_reading = m_reading < 0 ? raw : m_reading + (raw - m_reading) * kSmoothing;
}

void AmbientLight::updateNight(bool sleeping) {
    if (!sleeping) {
        m_night = false;
    } else if (m_reading > kNightEnter) {
        m_night = true;
    } else if (m_reading < kNightLeave) {
        m_night = false;
    }
}

float AmbientLight::level(uint8_t taste) const {
    // Firmware 1.x was centred on 2048 with a slope of 0.003, a bit dark in the living room: on a
    // December day the sensor read 3250 then 3870, which gave 9 then 6/255. This curve gives 33 then 13.
    const float room = (kBrightest - kDarkest) / (1 + std::exp(0.0022f * (m_reading - 2600))) + kDarkest;
    const float preference = std::pow(4.0f, (taste - 50) / 50.0f);  // from a quarter to four times
    return std::min(1.0f, (m_night ? kNightLevel : room) * preference);
}

float AmbientLight::fixedLevel(uint8_t brightness) {  // even steps for the eye
    return std::max(kNightLevel, std::pow(brightness / 100.0f, 2.2f));
}
