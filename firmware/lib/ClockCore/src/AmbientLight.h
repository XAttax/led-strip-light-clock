#pragma once

#include <cstdint>

#include "RoomBrightness.h"

// Smooths the raw photoresistor reading (0 = bright room, 4095 = dark room), and tells when it is night.
class AmbientLight {
public:
    // Two thresholds, so that the night mode does not flicker around a single one.
    static constexpr float kNightEnter = 3500;
    static constexpr float kNightLeave = 3300;

    // Feed at a steady pace, about ten times per second.
    void addSample(uint16_t raw);

    // `sleeping`: within the hours when a dark room means that nobody is reading the clock.
    void updateNight(bool sleeping);

    Room room() const { return {m_reading, m_night}; }

private:
    float m_reading = -1;
    bool m_night = false;
};
