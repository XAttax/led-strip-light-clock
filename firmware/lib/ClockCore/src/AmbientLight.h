#pragma once

#include <cstdint>

// Turns the raw photoresistor reading (0 = bright room, 4095 = dark room) into LED brightness.
class AmbientLight {
public:
    static constexpr float kMin = 5;
    static constexpr float kMax = 150;
    // Two thresholds, so that the night mode does not flicker around a single one.
    static constexpr float kNightEnter = 3500;
    static constexpr float kNightLeave = 3300;

    // Feed at a steady pace, about ten times per second.
    void addSample(uint16_t raw);

    // `hour` is the local hour, or -1 while the time is unknown.
    void updateNight(int hour);

    float reading() const { return m_reading; }
    bool night() const { return m_night; }
    float targetBrightness() const;

private:
    float m_reading = -1;
    bool m_night = false;
};
