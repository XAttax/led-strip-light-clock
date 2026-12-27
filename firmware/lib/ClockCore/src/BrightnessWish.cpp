#include "BrightnessWish.h"

#include <cmath>

void BrightnessWish::settle(const Settings& before, Settings& next, bool wished, const Room& room, uint32_t now) {
    if (wished && room.night) {
        next.room.night = next.brightness;
        next.brightness = before.brightness;  // the one of the day stays as it was
    } else if (wished && next.autoBrightness) {
        const bool same = m_trying && now - m_at < kSameTryMs && std::fabs(room.reading - m_reading) < kSameLight &&
                          next.room == m_result;
        if (!same) {
            m_start = next.room;
            m_reading = room.reading;
        }
        m_trying = true;
        m_at = now;
        m_result = next.room = m_start.tuned(room.reading, next.brightness);
    }
    // Turning the automatic mode off freezes what is on the wall.
    if (before.autoBrightness && !next.autoBrightness && (!wished || room.night)) {
        next.brightness = static_cast<uint8_t>(std::lround(before.shownBrightness({room.reading, false})));
    }
}
