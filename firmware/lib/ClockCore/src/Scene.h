#pragma once

#include <array>
#include <cstdint>
#include <cstring>

#include "Color.h"
#include "Geometry.h"

enum class Effect : uint8_t { Paint, Gradient, Waves, Aurora, Embers, Candle, Twinkle, Count };

const char* effectName(Effect effect);
bool effectFromName(const char* name, Effect& out);

// One coat of light, on the digits or in the boxes.
struct Layer {
    static constexpr int kMaxColors = geometry::kBoxes;

    Effect effect = Effect::Paint;
    // Paint: spread over the elements, digits from left to right or cells row by row. So 1 colour is
    // uniform, 2 on the digits are hours and minutes, 4 are one per digit, 14 one per box.
    // Twinkle: the last colour is the sparkle. Other effects: a palette.
    uint8_t count = 1;
    std::array<Rgb8, kMaxColors> colors{};
    uint8_t speed = 50;  // 0..100, 50 is the natural pace
    int16_t angle = 0;   // Gradient only. 0: left to right, 90: top to bottom

    bool operator==(const Layer& o) const {
        if (effect != o.effect || count != o.count || speed != o.speed || angle != o.angle) return false;
        for (int i = 0; i < count; i++) {
            if (!(colors[i] == o.colors[i])) return false;
        }
        return true;
    }
};

struct Scene {
    char id[25] = "";    // empty: edited by hand, not saved
    char name[41] = "";  // UTF-8
    Layer digits;
    Layer boxes;
    Rgb8 colon{255, 217, 176};

    bool sameLook(const Scene& o) const { return digits == o.digits && boxes == o.boxes && colon == o.colon; }
    bool operator==(const Scene& o) const {
        return sameLook(o) && std::strcmp(id, o.id) == 0 && std::strcmp(name, o.name) == 0;
    }
};

namespace scenes {

constexpr int kBuiltInCount = 8;
const std::array<Scene, kBuiltInCount>& builtIn();  // the first one is the default
const Scene* findBuiltIn(const char* id);

}  // namespace scenes
