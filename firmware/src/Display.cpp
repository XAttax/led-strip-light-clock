#include "Display.h"

#include <Arduino.h>
#include <esp_task_wdt.h>
#include <sys/time.h>

#include <algorithm>
#include <cmath>
#include <ctime>

#include "FlashGuard.h"

static_assert(board::kDigitLeds == geometry::kDigitLeds && board::kBoxLeds == geometry::kBoxes, "wiring");

namespace {

constexpr uint32_t kFrameMs = 16;
constexpr uint32_t kSampleMs = 100;
constexpr uint32_t kLiveMs = 60;  // one image out of four
constexpr uint32_t kRefreshMs = 1000;  // hides a glitch on the data line within a second
constexpr time_t kClockSet = 1'700'000'000;  // anything earlier means that NTP has not answered yet

}  // namespace

void Display::begin(Overlay overlay) {
    m_overlay = std::move(overlay);
    analogReadResolution(12);
    m_ambient.addSample(analogRead(board::kSensorPin));
    m_digits.begin();
    m_boxes.begin();
    // Same core as the main loop, but a higher priority: the network has the other core.
    xTaskCreatePinnedToCore([](void* self) { static_cast<Display*>(self)->run(); }, "display", 6144, this, 3, nullptr, 1);
}

void Display::run() {
    esp_task_wdt_add(nullptr);  // a frozen display restarts the clock, like a frozen main loop
    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        draw(millis());
        esp_task_wdt_reset();
        if (xTaskGetTickCount() - wake > pdMS_TO_TICKS(kFrameMs)) {  // late: skip images, do not catch up
            wake = xTaskGetTickCount();
            vTaskDelay(1);  // always leave some time to the main loop
        } else {
            vTaskDelayUntil(&wake, pdMS_TO_TICKS(kFrameMs));
        }
    }
}

void Display::readSensor(int minuteOfDay) {
    if (millis() - m_lastSample < kSampleMs) return;
    m_lastSample = millis();
    m_ambient.addSample(analogRead(board::kSensorPin));
    m_ambient.updateNight(m_settings.night.includes(minuteOfDay));
}

float Display::chooseBrightness(uint32_t now) {
    const Room room = m_ambient.room();
    const float brightness = m_settings.shownBrightness(room);
    std::lock_guard<std::mutex> lock(m_lock);
    m_room = room;
    if (m_lightWatch.changed(brightness, room, now)) m_lightRevision++;
    return brightness;
}

void Display::draw(uint32_t now) {
    const uint32_t started = micros();
    if (const uint32_t revision = m_model.revision(); revision != m_revision) {
        m_revision = revision;
        m_settings = m_model.settings();
        m_boxOrder = m_model.boxOrder();
        m_renderer.apply(m_settings);
    }

    Moment moment;
    moment.ms = now;
    timeval clock{};
    gettimeofday(&clock, nullptr);
    if (clock.tv_sec > kClockSet) {
        tm local{};
        localtime_r(&clock.tv_sec, &local);
        moment.minuteOfDay = local.tm_hour * 60 + local.tm_min;
        moment.second = local.tm_sec + clock.tv_usec / 1e6f;
    }
    readSensor(moment.minuteOfDay);
    moment.night = m_ambient.room().night;
    moment.level = ledLevel(chooseBrightness(now), moment.night);
    moment.setup = m_setupMode;
    moment.boxesMapped = m_model.boxesMapped();
    m_overlay(moment);

    m_renderer.render(moment, m_frame);
    m_output.encode(m_frame, m_boxOrder);
    if (m_liveWanted) captureLive(now);

    const bool refresh = now - m_lastRefresh >= kRefreshMs;
    if (refresh) m_lastRefresh = now;
    send(refresh);
    m_lastImageAt = millis();

    const float ms = (micros() - started) / 1000.0f;
    std::lock_guard<std::mutex> lock(m_lock);
    m_status.sensor = lroundf(m_room.reading);
    m_status.level = m_frame.digitLevel;
    m_status.digitAmps = m_output.digitAmps;
    m_status.limited = m_output.limited;
    m_status.averageMs += (ms - m_status.averageMs) * 0.02f;
    m_status.worstMs = std::max(m_status.worstMs, ms);
    m_status.images++;
    if (refresh) m_status.freeStack = uxTaskGetStackHighWaterMark(nullptr);
}

void Display::send(bool refresh) {
    const auto differs = [](Adafruit_NeoPixel& strip, const uint8_t* bytes, size_t size) {
        return memcmp(strip.getPixels(), bytes, size) != 0;
    };
    const bool digits = refresh || differs(m_digits, m_output.digits.data(), m_output.digits.size());
    const bool boxes = refresh || differs(m_boxes, m_output.boxes.data(), m_output.boxes.size());
    if (!digits && !boxes) return;
    FlashGuard guard(pdMS_TO_TICKS(200));
    if (!guard) return;  // a long write is going on: the next image will do
    if (digits) {
        memcpy(m_digits.getPixels(), m_output.digits.data(), m_output.digits.size());
        m_digits.show();
    }
    if (boxes) {
        memcpy(m_boxes.getPixels(), m_output.boxes.data(), m_output.boxes.size());
        m_boxes.show();
    }
}

void Display::captureLive(uint32_t now) {
    if (now - m_lastLive < kLiveMs) return;
    m_lastLive = now;
    const auto eye = [](float level) { return static_cast<uint8_t>(lroundf(std::pow(level, 1 / 2.2f) * 255)); };
    std::lock_guard<std::mutex> lock(m_lock);
    uint8_t* out = m_live.data();
    *out++ = 1;  // format
    *out++ = m_frame.soloBox >= 0 ? 1 + m_frame.soloBox : 0;
    *out++ = eye(m_frame.digitLevel);
    *out++ = eye(m_frame.boxLevel);
    const auto add = [&](const Rgb& color) {
        const Rgb8 c = toSrgb(color);
        *out++ = c.r;
        *out++ = c.g;
        *out++ = c.b;
    };
    for (const Rgb& c : m_frame.digits) add(c);
    for (const Rgb& c : m_frame.boxes) add(c);
    m_liveCount++;
}

void Display::copyLive(Live& out) {
    std::lock_guard<std::mutex> lock(m_lock);
    out = m_live;
}

Room Display::room() {
    std::lock_guard<std::mutex> lock(m_lock);
    return m_room;
}

const char* Display::roomName() {
    std::lock_guard<std::mutex> lock(m_lock);
    return m_lightWatch.roomName();
}

Display::Status Display::status() {
    std::lock_guard<std::mutex> lock(m_lock);
    const Status status = m_status;
    m_status.worstMs = 0;
    return status;
}
