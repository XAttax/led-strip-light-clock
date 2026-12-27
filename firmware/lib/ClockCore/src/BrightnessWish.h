#pragma once

#include "Settings.h"

// `brightness` is what the user wants to see on the wall right now. This turns it into what to
// remember: the brightness itself when it is fixed, else the taste of the user for this light.
class BrightnessWish {
public:
    // `next`: the settings after a change. `wished`: this change says how bright. `now` in milliseconds.
    void settle(const Settings& before, Settings& next, bool wished, const Room& room, uint32_t now);

private:
    static constexpr uint32_t kSameTryMs = 60'000;
    static constexpr float kSameLight = 250;

    // A finger goes back and forth before it is happy. Each value starts again from what was there
    // before the first one, so that a detour through 100 % leaves no trace.
    bool m_trying = false;
    RoomBrightness m_start, m_result;
    float m_reading = 0;
    uint32_t m_at = 0;
};
