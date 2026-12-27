#include "Output.h"

#include <algorithm>
#include <cmath>

using namespace geometry;

namespace {

// The diffuser blends the 9 LEDs of a segment. Rounding some up and others down, spread evenly,
// creates the shades between two steps of a LED: that is what keeps colours true when it is dark.
constexpr float kThresholds[kLedsPerSegment] = {1.5f / 9, 5.5f / 9, 3.5f / 9, 7.5f / 9, 0.5f / 9,
                                                8.5f / 9, 4.5f / 9, 6.5f / 9, 2.5f / 9};

void write(uint8_t* out, const Rgb& color, float scale, float threshold) {
    const float values[3] = {color.g, color.r, color.b};
    for (int i = 0; i < 3; i++) {
        const float v = std::clamp(values[i] * scale, 0.0f, 255.0f);
        const float whole = std::floor(v);
        out[i] = static_cast<uint8_t>(whole + (v - whole > threshold && whole < 255 ? 1 : 0));
    }
}

}  // namespace

void Output::encode(const Frame& frame, const BoxOrder& order) {
    float sum = 0;
    for (const Rgb& c : frame.digits) sum += c.r + c.g + c.b;
    const float wanted = sum * frame.digitLevel * kAmpsPerChannel;
    // The margin covers the rounding: at most one step out of 255 on every channel.
    constexpr float kAvailable = kMaxDigitAmps - kDigitLeds * (kIdleAmps + 3 * kAmpsPerChannel / 255 / 2);
    limited = wanted > kAvailable;
    const float level = limited ? frame.digitLevel * kAvailable / wanted : frame.digitLevel;

    int total = 0;
    for (int i = 0; i < kDigitLeds; i++) {
        write(&digits[i * 3], frame.digits[i], level * 255, kThresholds[i % kLedsPerSegment]);
        total += digits[i * 3] + digits[i * 3 + 1] + digits[i * 3 + 2];
    }
    digitAmps = total / 255.0f * kAmpsPerChannel + kDigitLeds * kIdleAmps;

    for (int led = 0; led < kBoxes; led++) {
        Rgb color = frame.boxes[order[led]];
        if (frame.soloBox >= 0) color = led == frame.soloBox ? Rgb{1, 1, 1} : Rgb{};
        write(&boxes[led * 3], color, frame.boxLevel * 255, 0.5f);
    }
}
