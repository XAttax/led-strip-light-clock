#pragma once

#include <cstdint>

// What the light sensor says of the room.
struct Room {
    float reading = 2600;  // 0 = bright, 4095 = dark
    bool night = false;    // dark, during the hours when nobody reads the clock
};

// How bright the user likes the digits in each kind of light, from 0 to 100 as the eye sees it: twice
// the number looks twice as bright. In automatic mode, the clock slides from one to the next.
struct RoomBrightness {
    // Measured in the living room, where the clock hangs: lamps off at night 4095, a dull afternoon of
    // December 3500 to 3900, lamps on in the evening 2600.
    static constexpr float kDark = 4000, kLit = 2600, kBright = 1000;

    float night = 9;
    float dark = 24;
    float lit = 58;
    float bright = 78;

    float at(float reading) const;

    // The same, except that `wish` is what this light gives. The kinds of light that are close to it
    // follow, and a brighter room never gets a dimmer clock.
    RoomBrightness tuned(float reading, float wish) const;

    // Until version 2.2, a single number made the whole curve brighter or dimmer.
    static RoomBrightness fromTaste(uint8_t taste);

    bool operator==(const RoomBrightness& o) const {
        return night == o.night && dark == o.dark && lit == o.lit && bright == o.bright;
    }
    bool operator!=(const RoomBrightness& o) const { return !(*this == o); }
};

// Tells when the brightness or the room has changed enough for the phones to hear about it. The sensor
// always trembles a little, and a number that flickers between 39 and 40 would be tiring: a small change
// has to last for a while first.
class LightWatch {
public:
    bool changed(float brightness, const Room& room, uint32_t now);  // in milliseconds
    const char* roomName() const;  // "night", "dark", "lit" or "bright"

private:
    enum class Kind : uint8_t { Night, Dark, Lit, Bright };
    float m_brightness = -1;
    uint32_t m_rightAt = 0;  // the last time that the phones had the right number
    Kind m_kind = Kind::Lit;
};

// From what the eye sees (0..100) to a duty cycle (0..1). Dim, but never lost: there is an off switch.
float ledLevel(float percent, bool night);
