#include "RoomBrightness.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kEye = 2.2f;

float mix(float a, float b, float t) { return a + (b - a) * t; }

// Moves `low` and `high` as little as possible so that mixing them gives `wish`.
void tune(float& low, float& high, float t, float wish) {
    const float a = 1 - t, b = t;
    const float step = (wish - mix(low, high, t)) / (a * a + b * b);
    low += step * a;
    high += step * b;
    if (low > high) {
        low = high = wish;
    } else if (low < 0) {
        low = 0;
        if (b > 0.01f) high = wish / b;
    } else if (high > 100) {
        high = 100;
        if (a > 0.01f) low = (wish - 100 * b) / a;
    }
}

float tenths(float value) { return std::round(std::clamp(value, 0.0f, 100.0f) * 10) / 10; }

}  // namespace

float RoomBrightness::at(float reading) const {
    if (reading > kLit) return mix(lit, dark, std::min(1.0f, (reading - kLit) / (kDark - kLit)));
    return mix(lit, bright, std::min(1.0f, (kLit - reading) / (kLit - kBright)));
}

RoomBrightness RoomBrightness::tuned(float reading, float wish) const {
    RoomBrightness next = *this;
    if (reading > kLit) {
        tune(next.dark, next.lit, std::max(0.0f, (kDark - reading) / (kDark - kLit)), wish);
        next.bright = std::max(next.bright, next.lit);
    } else {
        tune(next.lit, next.bright, std::min(1.0f, (kLit - reading) / (kLit - kBright)), wish);
        next.dark = std::min(next.dark, next.lit);
    }
    next.dark = tenths(next.dark);
    next.lit = tenths(next.lit);
    next.bright = tenths(next.bright);
    return next;
}

RoomBrightness RoomBrightness::fromTaste(uint8_t taste) {
    const float preference = std::pow(4.0f, (taste - 50) / 50.0f);
    const auto old = [&](float reading) {
        const float level = 145 / (1 + std::exp(0.0022f * (reading - 2600))) + 5;
        return tenths(100 * std::pow(std::min(1.0f, level / 255 * preference), 1 / kEye));
    };
    RoomBrightness curve;
    curve.night = tenths(100 * std::pow(1.2f / 255 * preference, 1 / kEye));
    curve.dark = old(kDark);
    curve.lit = old(kLit);
    curve.bright = old(kBright);
    return curve;
}

bool LightWatch::changed(float brightness, const Room& room, uint32_t now) {
    constexpr float kMargin = 75;
    constexpr uint32_t kLastingMs = 2000;
    const float dark = (RoomBrightness::kDark + RoomBrightness::kLit) / 2 + (m_kind == Kind::Dark ? -kMargin : kMargin);
    const float bright = (RoomBrightness::kLit + RoomBrightness::kBright) / 2 + (m_kind == Kind::Bright ? kMargin : -kMargin);
    const Kind kind = room.night              ? Kind::Night
                      : room.reading > dark   ? Kind::Dark
                      : room.reading < bright ? Kind::Bright
                                              : Kind::Lit;
    if (std::lround(brightness) == std::lround(m_brightness)) m_rightAt = now;
    if (kind == m_kind && std::fabs(brightness - m_brightness) < 0.8f && now - m_rightAt < kLastingMs) return false;
    m_brightness = brightness;
    m_rightAt = now;
    m_kind = kind;
    return true;
}

const char* LightWatch::roomName() const {
    constexpr const char* kNames[] = {"night", "dark", "lit", "bright"};
    return kNames[static_cast<int>(m_kind)];
}

float ledLevel(float percent, bool night) {
    const float least = (night ? 0.3f : 1.2f) / 255;
    return std::clamp(std::pow(percent / 100, kEye), least, 1.0f);
}
