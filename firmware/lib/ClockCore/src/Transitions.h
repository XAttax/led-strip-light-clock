#pragma once

#include <cstdint>

// How a digit turns into the next one.
enum class Transition : uint8_t {
    None,
    Fade,
    Wipe,     // a line of light goes down
    Morph,    // the segments that leave flow into the others, and the new ones grow out of them
    Roll,     // like a mechanical counter
    Comet,    // a light runs through the digit and leaves the new one behind
    Sparkle,  // the LEDs change one by one, in a flash
    Neon,     // an old tube that hesitates before it lights up
    Surprise  // another one each time
};

namespace transitions {

struct Light {
    float amount = 0;  // 0..1, of the colour of the scene
    float spark = 0;   // 0..1, how white the LED glows on top of that
};

uint32_t durationMs(Transition transition);

// One LED of a digit (0 to 62 along the strip) while the digit goes from a shape to another. `t` runs from
// 0 to 1: it starts exactly with the old shape and ends exactly with the new one. `seed`: for the ones that
// draw lots.
Light at(Transition transition, uint8_t before, uint8_t after, int led, float t, int seed);

// The one that Surprise plays, never the same twice in a row.
Transition pick(uint32_t random, Transition last);

}  // namespace transitions
