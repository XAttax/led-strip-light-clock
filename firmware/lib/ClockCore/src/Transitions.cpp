#include "Transitions.h"

#include <algorithm>
#include <cmath>

#include "Geometry.h"
#include "Noise.h"

namespace {

using namespace geometry;
using transitions::Light;

constexpr int kLeds = kSegments * kLedsPerSegment;

float unit(float v) { return std::clamp(v, 0.0f, 1.0f); }

float ease(float t) {
    t = unit(t);
    return t * t * (3 - 2 * t);
}

bool has(uint8_t shape, int segment) { return shape >> segment & 1; }

// Corners of a digit: 0 1 at the top, 2 3 in the middle, 4 5 at the bottom. Segments along the strip.
constexpr uint8_t kFrom[kSegments] = {3, 1, 0, 2, 3, 5, 4};
constexpr uint8_t kTo[kSegments] = {1, 0, 2, 3, 5, 4, 2};

bool reaches(uint8_t shape, int corner) {
    for (int s = 0; s < kSegments; s++) {
        if (has(shape, s) && (kFrom[s] == corner || kTo[s] == corner)) return true;
    }
    return false;
}

Light morph(uint8_t before, uint8_t after, int segment, float along, float t) {
    const bool arriving = has(after, segment);
    if (arriving == has(before, segment)) return {arriving ? 1.0f : 0.0f};
    // The light comes from the neighbours that were lit, and leaves towards those that will be.
    const uint8_t others = arriving ? before : after;
    const bool from = reaches(others, kFrom[segment]), to = reaches(others, kTo[segment]);
    const float distance = from && to ? 2 * std::min(along, 1 - along)
                           : from     ? along
                           : to       ? 1 - along
                                      : 2 * std::fabs(along - 0.5f);
    constexpr float kEdge = 0.25f;
    const float reach = arriving ? ease(t) : 1 - ease(t);
    return {unit((reach * (1 + kEdge) - distance) / kEdge)};
}

// What a point sees of a shape that moves vertically. `y`: 0 to 2 inside the shape.
float passing(uint8_t shape, int segment, float y) {
    const bool horizontal = segment == 1 || segment == 3 || segment == 5;
    if (horizontal) {  // a g d, that go past
        const auto bar = [&](int s, float at) { return has(shape, s) ? unit(1 - std::fabs(y - at) / 0.3f) : 0; };
        return std::max({bar(1, 0), bar(3, 1), bar(5, 2)});
    }
    const bool right = segment == 0 || segment == 4;
    const auto edge = [](float inside) { return unit(inside * 10 + 0.5f); };
    const float upper = has(shape, right ? 0 : 2) ? edge(y) * edge(1 - y) : 0;
    const float lower = has(shape, right ? 4 : 6) ? edge(y - 1) * edge(2 - y) : 0;
    return std::min(1.0f, upper + lower);
}

Light roll(uint8_t before, uint8_t after, int led, float t) {
    constexpr float kPitch = 2.5f;  // from one figure to the next
    const float y = digitLed(led).y + ease(t) * kPitch;
    const int segment = led / kLedsPerSegment;
    return {std::max(passing(before, segment, y), passing(after, segment, y - kPitch))};
}

Light comet(bool before, bool after, int led, float t) {
    constexpr float kTail = 0.22f;
    const float gap = t * (1 + kTail + 0.01f) - (led + 0.5f) / kLeds;  // behind the head
    if (gap < 0) return {before ? 1.0f : 0.0f};
    const float glow = unit(1 - gap / kTail);
    return {std::max(after ? 1.0f : 0.0f, glow * glow), 0.75f * glow * glow * glow * glow};
}

Light sparkle(bool before, bool after, int led, float t, int seed) {
    constexpr float kFlash = 0.3f;
    const float u = (t - noise::lattice(led, seed) * (1 - kFlash)) / kFlash;
    if (u <= 0) return {before ? 1.0f : 0.0f};
    if (u >= 1 || !(before || after)) return {after ? 1.0f : 0.0f};
    const float flash = (1 - u) * (1 - u);
    if (before && after) return {1, 0.6f * flash};  // the rest of the digit joins in
    return {after ? 1 : 1 - u, 0.9f * flash};
}

Light neon(bool before, bool after, int segment, float t, int seed) {
    if (before == after) return {after ? 1.0f : 0.0f};
    if (!after) return {unit(1 - t * 8)};
    const float u = (t - 0.3f * noise::lattice(segment, seed)) / 0.65f;
    if (u <= 0) return {0};
    if (u >= 1) return {1};
    const bool caught = noise::lattice(segment * 31 + static_cast<int>(u * 9), seed + 77) < 0.25f + 0.75f * u;
    return {caught ? 0.55f + 0.45f * u : 0.07f};
}

}  // namespace

namespace transitions {

uint32_t durationMs(Transition transition) {
    switch (transition) {
        case Transition::None: return 0;
        case Transition::Fade: return 700;
        case Transition::Comet: return 1400;
        case Transition::Sparkle: return 1300;
        case Transition::Neon: return 1200;
        default: return 900;
    }
}

Light at(Transition transition, uint8_t before, uint8_t after, int led, float t, int seed) {
    const int segment = led / kLedsPerSegment;
    const bool was = has(before, segment), is = has(after, segment);
    if (before == after || t >= 1) return {is ? 1.0f : 0.0f};
    if (t <= 0) return {was ? 1.0f : 0.0f};
    switch (transition) {
        case Transition::Fade: return {is == was ? is : is ? ease(t) : 1 - ease(t)};
        case Transition::Wipe: {
            const float passed = ease((t * 1.4f - digitLed(led).y / kRows) / 0.4f);
            return {is == was ? is : is ? passed : 1 - passed};
        }
        case Transition::Morph:
            return morph(before, after, segment, (led % kLedsPerSegment + 0.5f) / kLedsPerSegment, t);
        case Transition::Roll: return roll(before, after, led, t);
        case Transition::Comet: return comet(was, is, led, t);
        case Transition::Sparkle: return sparkle(was, is, led, t, seed);
        case Transition::Neon: return neon(was, is, segment, t, seed);
        default: return {is ? 1.0f : 0.0f};
    }
}

Transition pick(uint32_t random, Transition last) {
    constexpr int kFirst = static_cast<int>(Transition::Wipe), kCount = static_cast<int>(Transition::Surprise) - kFirst;
    const int previous = static_cast<int>(last) - kFirst;
    if (previous < 0 || previous >= kCount) return static_cast<Transition>(kFirst + random % kCount);
    return static_cast<Transition>(kFirst + (previous + 1 + random % (kCount - 1)) % kCount);
}

}  // namespace transitions
