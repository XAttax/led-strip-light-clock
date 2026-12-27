#pragma once

#include <array>
#include <cstdint>

#include "Renderer.h"

// Turns a frame into the bytes that the LEDs expect, within what the wiring can carry.
struct Output {
    // The 28 segments are daisy-chained from a single 5 V entry: all their current goes through the
    // copper of the first one. 4 A is what firmware 1.x drew at 08:08, for years, without trouble.
    static constexpr float kMaxDigitAmps = 4.0f;
    static constexpr float kAmpsPerChannel = 0.020f;  // one colour of one LED, fully on
    static constexpr float kIdleAmps = 0.001f;        // one LED, even when it is off

    using BoxOrder = std::array<uint8_t, geometry::kBoxes>;  // which cell each LED of the strip lights

    std::array<uint8_t, geometry::kDigitLeds * 3> digits{};  // GRB, the order of WS2812 LEDs
    std::array<uint8_t, geometry::kBoxes * 3> boxes{};
    float digitAmps = 0;
    bool limited = false;

    void encode(const Frame& frame, const BoxOrder& order);
};
