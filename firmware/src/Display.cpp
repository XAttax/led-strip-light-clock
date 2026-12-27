#include "Display.h"

#include <Arduino.h>
#include <Glyphs.h>

#include <algorithm>
#include <cmath>
#include <ctime>

namespace {

constexpr uint32_t kHourColor = 0xe02914;
constexpr uint32_t kMinuteColor = 0x2196f3;
constexpr uint32_t kBoxColor = 0x0089c5;

constexpr uint32_t kSampleMs = 100;
constexpr uint32_t kFrameMs = 40;
constexpr uint32_t kRefreshMs = 1000;  // hides a glitch on the data line within a second
constexpr float kFadePerFrame = 2;
constexpr time_t kClockSet = 1'700'000'000;  // anything earlier means that NTP has not answered yet

}  // namespace

void Display::begin() {
    analogReadResolution(12);
    m_digits.begin();
    m_boxes.begin();
    m_digits.show();
    m_boxes.show();
    m_ambient.addSample(analogRead(board::kSensorPin));
}

void Display::readSensor(int hour) {
    if (millis() - m_lastSample < kSampleMs) return;
    m_lastSample = millis();
    m_ambient.addSample(analogRead(board::kSensorPin));
    m_ambient.updateNight(hour);
}

void Display::loop() {
    const time_t seconds = time(nullptr);
    const bool known = seconds > kClockSet;
    struct tm now {};
    localtime_r(&seconds, &now);
    readSensor(known ? now.tm_hour : -1);

    const uint32_t ms = millis();
    if (ms - m_lastFrame < kFrameMs) return;
    m_lastFrame = ms;

    const float target = m_ambient.night() ? 1 : m_ambient.targetBrightness();
    m_brightness += std::clamp(target - m_brightness, -kFadePerFrame, kFadePerFrame);

    uint8_t level = lroundf(m_brightness);
    if (!known) {  // four breathing dashes until the time is known
        level = std::max(2L, lroundf(m_brightness * (0.55f + 0.45f * sinf(ms / 500.0f))));
    }
    const int minute = known ? now.tm_hour * 60 + now.tm_min : -1;
    if (level == m_shown && minute == m_lastMinute && ms - m_lastDraw < kRefreshMs) return;
    m_shown = level;
    m_lastMinute = minute;
    m_lastDraw = ms;
    draw(known ? &now : nullptr);
}

void Display::draw(const struct tm* now) {
    uint8_t shapes[board::kDigits] = {glyphs::kDash, glyphs::kDash, glyphs::kDash, glyphs::kDash};
    if (now) {
        shapes[0] = glyphs::digit(now->tm_min % 10);
        shapes[1] = glyphs::digit(now->tm_min / 10);
        shapes[2] = glyphs::digit(now->tm_hour % 10);
        shapes[3] = glyphs::digit(now->tm_hour / 10);
    }
    m_digits.setBrightness(m_shown);
    m_digits.clear();
    for (uint8_t i = 0; i < board::kDigits; i++) drawDigit(i, shapes[i], i < 2 ? kMinuteColor : kHourColor);
    m_digits.show();

    m_boxes.setBrightness(m_ambient.night() && m_shown <= 1 ? 0 : m_shown + 50);
    m_boxes.fill(m_ambient.night() && m_shown <= 1 ? 0 : kBoxColor);
    m_boxes.show();
}

void Display::drawDigit(uint8_t position, uint8_t segments, uint32_t color) {
    const uint16_t first = position * board::kSegmentsPerDigit * board::kLedsPerSegment;
    for (uint8_t s = 0; s < board::kSegmentsPerDigit; s++) {
        if (segments & (1 << s)) m_digits.fill(color, first + s * board::kLedsPerSegment, board::kLedsPerSegment);
    }
}
