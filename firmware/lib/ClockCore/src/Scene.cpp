#include "Scene.h"

#include <initializer_list>

namespace {

constexpr const char* kNames[] = {"paint", "gradient", "waves", "aurora", "embers", "candle", "twinkle"};
static_assert(sizeof kNames / sizeof *kNames == static_cast<size_t>(Effect::Count), "name every effect");

Layer layer(Effect effect, std::initializer_list<uint32_t> colors, uint8_t speed = 50, int16_t angle = 0) {
    Layer out;
    out.effect = effect;
    out.count = 0;
    for (uint32_t color : colors) out.colors[out.count++] = rgb8(color);
    out.speed = speed;
    out.angle = angle;
    return out;
}

Scene scene(const char* id, const char* name, Layer digits, Layer boxes, uint32_t colon) {
    Scene out;
    std::strncpy(out.id, id, sizeof out.id - 1);
    std::strncpy(out.name, name, sizeof out.name - 1);
    out.digits = digits;
    out.boxes = boxes;
    out.colon = rgb8(colon);
    return out;
}

}  // namespace

const char* effectName(Effect effect) { return kNames[static_cast<int>(effect)]; }

bool effectFromName(const char* name, Effect& out) {
    for (int i = 0; i < static_cast<int>(Effect::Count); i++) {
        if (name && std::strcmp(name, kNames[i]) == 0) {
            out = static_cast<Effect>(i);
            return true;
        }
    }
    return false;
}

namespace scenes {

const std::array<Scene, kBuiltInCount>& builtIn() {
    using E = Effect;
    static const std::array<Scene, kBuiltInCount> all = {
        // Exactly the light of firmware 1.x: these sRGB values give the LEDs the same duty cycles.
        scene("classic", "Classique", layer(E::Paint, {0xf1704f, 0x65cafa}), layer(E::Paint, {0x00c2e4}), 0xffd9b0),
        scene("sunset", "Coucher de soleil", layer(E::Gradient, {0x9a3fd0, 0xf0457a, 0xff7a3d, 0xffc15e}, 30, 80),
              layer(E::Gradient, {0x6a2fb0, 0xd83a78, 0xff7a3d}, 30, 80), 0xffd08a),
        scene("ocean", "Océan", layer(E::Waves, {0x1c5fd6, 0x1e9be8, 0x2fdccb, 0xb8f5ea}, 45),
              layer(E::Waves, {0x0b3fa8, 0x1273c4, 0x1cb8b0}, 35), 0xd2fff6),
        scene("aurora", "Aurore", layer(E::Aurora, {0x2ff0a5, 0x35d6ee, 0x8f6bff, 0xf070d0}, 45),
              layer(E::Aurora, {0x14a878, 0x2a7fd0, 0x6a45d8}, 40), 0xd8ffe9),
        scene("embers", "Braises", layer(E::Embers, {0xff2a0a, 0xff5f1a, 0xffb040}, 50),
              layer(E::Embers, {0x8a1202, 0xf03a0c, 0xff8a2c}, 45), 0xffc070),
        scene("forest", "Forêt", layer(E::Waves, {0x2f9a4a, 0x74cc48, 0xd4ea70}, 25),
              layer(E::Waves, {0x176a38, 0x2f9560, 0xc8b858}, 20), 0xf2f0b0),
        scene("christmas", "Noël", layer(E::Twinkle, {0xf02a35, 0x25b858, 0xffe3a3}, 50),
              layer(E::Twinkle, {0x1c9a48, 0xe02530, 0xffdf9a}, 50), 0xffe9c0),
        scene("candle", "Bougie", layer(E::Candle, {0xff8a2a, 0xffc873}, 50), layer(E::Candle, {0xe06a18, 0xffa648}, 50),
              0xffc880),
    };
    return all;
}

const Scene* findBuiltIn(const char* id) {
    for (const Scene& s : builtIn()) {
        if (std::strcmp(s.id, id) == 0) return &s;
    }
    return nullptr;
}

}  // namespace scenes
