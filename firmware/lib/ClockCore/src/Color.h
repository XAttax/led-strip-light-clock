#pragma once

#include <cstdint>

// Colours are chosen in sRGB, like on a phone, and mixed in linear light, like on the LEDs.

struct Rgb8 {  // sRGB
    uint8_t r = 0, g = 0, b = 0;
    bool operator==(const Rgb8& o) const { return r == o.r && g == o.g && b == o.b; }
};

struct Rgb {  // linear light, 0..1: also the duty cycle of a LED at full brightness
    float r = 0, g = 0, b = 0;
    float luminance() const { return 0.2126f * r + 0.7152f * g + 0.0722f * b; }
};

inline Rgb operator+(const Rgb& a, const Rgb& b) { return {a.r + b.r, a.g + b.g, a.b + b.b}; }
inline Rgb operator*(const Rgb& c, float k) { return {c.r * k, c.g * k, c.b * k}; }
inline Rgb mix(const Rgb& a, const Rgb& b, float t) { return a * (1 - t) + b * t; }

constexpr Rgb8 rgb8(uint32_t hex) {
    return {static_cast<uint8_t>(hex >> 16), static_cast<uint8_t>(hex >> 8), static_cast<uint8_t>(hex)};
}

Rgb toLinear(Rgb8 color);
Rgb8 toSrgb(const Rgb& color);
