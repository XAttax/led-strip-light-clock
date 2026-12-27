#pragma once

#include <array>
#include <cstdint>

#include "Color.h"
#include "Geometry.h"

// The boxes are display cases, each one lit by a single LED. What they can do on their own: these are
// functions of the time only, so that the app can play them too (CaseEffects.kt).
enum class CaseEffect : uint8_t { Steady, Candle, Water, Storm, Rainbow, Count };

const char* caseEffectName(CaseEffect effect);
bool caseEffectFromName(const char* name, CaseEffect& out);

namespace cases {

// `color`: the one chosen for this case. Black turns it off, whatever the effect.
Rgb at(CaseEffect effect, const Rgb& color, int cell, uint32_t ms);

// Museum: the only case in full light, among the ones that are not off. -1: there is nothing to choose from.
using Cells = std::array<bool, geometry::kBoxes>;
int spotlit(const Cells& on, uint32_t eachMs, uint32_t ms);
constexpr float kInTheShade = 0.06f;  // what the other ones keep of their light

// On the hour, a crest of light goes from left to right and comes back.
constexpr uint32_t kWaveMs = 5000;
struct Wave {
    float hold;   // how much the wave decides of the light, instead of the usual one
    float light;  // what it wants then
    float crest;  // how much of its own colour it adds
};
Wave wave(int cell, uint32_t ms);  // since it started
const Rgb kCrestColor{1.0f, 0.86f, 0.66f};

}  // namespace cases
