#include "AmbientLight.h"

#include <cmath>

void AmbientLight::addSample(uint16_t raw) {
    constexpr float kSmoothing = 0.08f;  // settles in about 3 s
    m_reading = m_reading < 0 ? raw : m_reading + (raw - m_reading) * kSmoothing;
}

void AmbientLight::updateNight(int hour) {
    const bool sleepingHours = hour >= 0 && hour < 8;
    if (!sleepingHours) {
        m_night = false;
    } else if (m_reading > kNightEnter) {
        m_night = true;
    } else if (m_reading < kNightLeave) {
        m_night = false;
    }
}

float AmbientLight::targetBrightness() const {
    return (kMax - kMin) / (1 + std::exp(0.003f * (m_reading - 2048))) + kMin;
}
