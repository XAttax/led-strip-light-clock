#pragma once

#include <cstdint>

// Turns the raw photoresistor reading (0 = bright room, 4095 = dark room) into LED brightness.
// Levels are duty cycles: 0 = off, 1 = as bright as the LEDs can be.
class AmbientLight {
public:
    static constexpr float kDarkest = 5 / 255.0f;
    static constexpr float kBrightest = 150 / 255.0f;
    static constexpr float kNightLevel = 1.2f / 255;
    // Two thresholds, so that the night mode does not flicker around a single one.
    static constexpr float kNightEnter = 3500;
    static constexpr float kNightLeave = 3300;

    // Feed at a steady pace, about ten times per second.
    void addSample(uint16_t raw);

    // `sleeping`: within the hours when a dark room means that nobody is reading the clock.
    void updateNight(bool sleeping);

    float reading() const { return m_reading; }
    bool night() const { return m_night; }

    // `taste`: 0..100, how bright the user likes it. 50 leaves the curve untouched.
    float level(uint8_t taste) const;
    static float fixedLevel(uint8_t brightness);  // ignores the room

private:
    float m_reading = -1;
    bool m_night = false;
};
