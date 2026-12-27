#include "CaseEffects.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numeric>

#include "Noise.h"

namespace {

constexpr const char* kNames[] = {"steady", "candle", "water", "storm", "rainbow"};
static_assert(sizeof kNames / sizeof *kNames == static_cast<size_t>(CaseEffect::Count), "names");

float smooth(float from, float to, float v) {
    const float t = std::clamp((v - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

// Goes up by 1 every `step` milliseconds. The noise repeats every 256: nothing jumps, even after weeks.
float pace(uint32_t ms, uint32_t step) { return ms % (step * 256) / static_cast<float>(step); }

// Each candle has its own flame. It gets redder as it weakens.
Rgb candle(const Rgb& color, int cell, uint32_t ms) {
    const float breath = noise::at(pace(ms, 380), cell * 7.3f + 3);
    const float flicker = noise::at(pace(ms, 90), cell * 5.1f + 50);
    const float draught = smooth(0.62f, 0.85f, noise::at(pace(ms, 1300), cell * 3.7f + 120));
    const float flame = 0.35f + 0.65f * smooth(0.2f, 0.75f, breath * 0.5f + flicker * 0.5f);
    const float light = flame * (1 - 0.6f * draught * (1 - flicker));
    return Rgb{color.r, color.g * (0.7f + 0.3f * light), color.b * (0.4f + 0.6f * light)} * light;
}

// The bright lines that the sun draws under water. They go from a case to the next.
Rgb water(const Rgb& color, int cell, uint32_t ms) {
    const float x = cell % geometry::kColumns, y = cell / geometry::kColumns;
    const float a = noise::at(pace(ms, 640) + x * 0.7f, y * 0.8f + 10);
    const float b = noise::at(pace(ms, 910) - x * 0.9f + 60, y * 0.7f + 30);
    const float line = smooth(0.5f, 0.98f, 1 - std::fabs(a - b) * 1.6f);
    return mix(color * (0.22f + 0.78f * line), Rgb{0.8f, 1, 1}, 0.4f * line * line * line);
}

// Heavy clouds, and the same lightning for every case under the storm.
Rgb storm(const Rgb& color, int cell, uint32_t ms) {
    constexpr uint32_t kEachMs = 4600;
    const float cloud = 0.08f + 0.14f * noise::at(pace(ms, 1100) + cell % geometry::kColumns * 0.5f, 80);
    const int strike = ms / kEachMs & 255;
    float flash = 0;
    if (noise::lattice(strike, 17) > 0.2f) {
        const float since = ms % kEachMs - 3000 * noise::lattice(strike, 18);
        const float again = 130 + 120 * noise::lattice(strike, 19);
        const auto burst = [&](float start, float power) {
            if (since >= start) flash = std::max(flash, power * std::exp((start - since) / 110));
        };
        burst(0, 0.7f);
        burst(again, 1);
        if (noise::lattice(strike, 20) > 0.5f) burst(again + 330, 0.6f);
        flash *= 0.5f + 0.5f * noise::lattice(strike, 30 + cell);
    }
    return mix(color * cloud, Rgb{0.8f, 0.9f, 1}, flash);
}

// Every hue in turn, sliding over the clock.
Rgb rainbow(int cell, uint32_t ms) {
    constexpr uint32_t kRoundMs = 24'000;
    const float x = cell % geometry::kColumns, y = cell / geometry::kColumns;
    const float turn = 1 + ms % kRoundMs / static_cast<float>(kRoundMs) - x * 0.08f - y * 0.04f;
    const float hue = (turn - std::floor(turn)) * 6;
    const auto channel = [&](float shift) {
        const float distance = std::fabs(std::fmod(hue + shift, 6.0f) - 3);
        return static_cast<uint8_t>(std::lround(255 * std::clamp(distance - 1, 0.0f, 1.0f)));
    };
    return toLinear({channel(0), channel(4), channel(2)});
}

}  // namespace

const char* caseEffectName(CaseEffect effect) { return kNames[static_cast<int>(effect)]; }

bool caseEffectFromName(const char* name, CaseEffect& out) {
    for (int i = 0; name && i < static_cast<int>(CaseEffect::Count); i++) {
        if (std::strcmp(name, kNames[i]) == 0) {
            out = static_cast<CaseEffect>(i);
            return true;
        }
    }
    return false;
}

namespace cases {

Rgb at(CaseEffect effect, const Rgb& color, int cell, uint32_t ms) {
    if (color.r + color.g + color.b <= 0) return {};
    switch (effect) {
        case CaseEffect::Candle: return candle(color, cell, ms);
        case CaseEffect::Water: return water(color, cell, ms);
        case CaseEffect::Storm: return storm(color, cell, ms);
        case CaseEffect::Rainbow: return rainbow(cell, ms);
        default: return color;
    }
}

int spotlit(const Cells& on, uint32_t eachMs, uint32_t ms) {
    std::array<int, geometry::kBoxes> list{};
    uint32_t count = 0;
    for (int cell = 0; cell < geometry::kBoxes; cell++) {
        if (on[cell]) list[count++] = cell;
    }
    if (count == 0) return -1;
    // Far enough from the previous one to surprise, and each case has its turn before any comes back.
    uint32_t stride = 1;
    for (uint32_t s : {5u, 3u, 2u}) {
        if (s < count && std::gcd(s, count) == 1) {
            stride = s;
            break;
        }
    }
    return list[ms / eachMs * stride % count];
}

Wave wave(int cell, uint32_t ms) {
    constexpr float kFrom = -2, kTo = geometry::kColumns + 2, kCrossingMs = 2200;
    const float x = cell % geometry::kColumns + 0.5f + cell / geometry::kColumns * 0.4f;  // slightly leaning
    const bool back = ms > kWaveMs / 2;
    const float way = std::clamp((back ? ms - kWaveMs / 2 : ms) / kCrossingMs, 0.0f, 1.0f);
    const float top = back ? kTo + (kFrom - kTo) * way : kFrom + (kTo - kFrom) * way;
    const float crest = std::exp(-(x - top) * (x - top) * 0.9f);
    // The light goes down ahead of the first crest, and comes back behind the second one.
    const float hold = back ? 1 - smooth(0, 1.6f, x - top) : smooth(0, 350, ms);
    return {hold, std::max(kInTheShade, crest), crest * 0.5f};
}

}  // namespace cases
