#include "Color.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace {

const std::array<float, 256>& linearTable() {
    static const auto table = [] {
        std::array<float, 256> t{};
        for (int i = 0; i < 256; i++) {
            const float v = i / 255.0f;
            t[i] = v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f);
        }
        return t;
    }();
    return table;
}

constexpr int kSteps = 4096;  // fine enough for the darkest colours to stay within one sRGB step

const std::array<uint8_t, kSteps>& srgbTable() {
    static const auto table = [] {
        std::array<uint8_t, kSteps> t{};
        for (int i = 0; i < kSteps; i++) {
            const float v = static_cast<float>(i) / (kSteps - 1);
            const float s = v <= 0.0031308f ? v * 12.92f : 1.055f * std::pow(v, 1 / 2.4f) - 0.055f;
            t[i] = static_cast<uint8_t>(std::lround(s * 255));
        }
        return t;
    }();
    return table;
}

uint8_t encode(float v) {
    return srgbTable()[static_cast<int>(std::clamp(v, 0.0f, 1.0f) * (kSteps - 1) + 0.5f)];
}

}  // namespace

Rgb toLinear(Rgb8 c) {
    const auto& table = linearTable();
    return {table[c.r], table[c.g], table[c.b]};
}

Rgb8 toSrgb(const Rgb& c) { return {encode(c.r), encode(c.g), encode(c.b)}; }
