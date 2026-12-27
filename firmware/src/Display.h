#pragma once

#include <Adafruit_NeoPixel.h>
#include <Arduino.h>
#include <AmbientLight.h>
#include <Board.h>
#include <Output.h>
#include <Renderer.h>

#include <atomic>
#include <functional>
#include <mutex>

#include "Model.h"

// Draws 60 images per second in its own task, so that nothing else can make the animations stutter.
class Display {
public:
    explicit Display(const Model& model) : m_model(model) {}

    // Tells what takes the place of the time, if anything.
    using Overlay = std::function<void(Moment& moment)>;
    void begin(Overlay overlay);
    void setSetupMode(bool setup) { m_setupMode = setup; }

    struct Status {
        int sensor = 0;
        float level = 0;  // of the digits, 0..1
        float digitAmps = 0;
        bool limited = false;
        float averageMs = 0;  // to compute and send one image
        float worstMs = 0;    // since the previous call
        uint32_t images = 0;
        uint32_t freeStack = 0;
    };
    Status status();
    Room room();
    const char* roomName();
    uint32_t lightRevision() const { return m_lightRevision; }  // changes when the room does, or the brightness with it
    bool drawing() const { return millis() - m_lastImageAt < 1000; }  // false when it froze

    // What the clock shows, for the live view of the app: see docs/protocol.md.
    static constexpr size_t kLiveSize = 4 + (geometry::kDigitLeds + geometry::kBoxes) * 3;
    using Live = std::array<uint8_t, kLiveSize>;
    void setLiveWanted(bool wanted) { m_liveWanted = wanted; }
    uint32_t liveCount() const { return m_liveCount; }
    void copyLive(Live& out);

private:
    void run();
    void draw(uint32_t now);
    void readSensor(int minuteOfDay);
    float chooseBrightness(uint32_t now);
    void send(bool refresh);
    void captureLive(uint32_t now);

    const Model& m_model;
    Overlay m_overlay;
    std::atomic<bool> m_setupMode{false};
    std::atomic<uint32_t> m_lastImageAt{0};

    // Only used by the drawing task.
    Adafruit_NeoPixel m_digits{board::kDigitLeds, board::kDigitsPin, NEO_GRB + NEO_KHZ800};
    Adafruit_NeoPixel m_boxes{board::kBoxLeds, board::kBoxesPin, NEO_GRB + NEO_KHZ800};
    AmbientLight m_ambient;
    Renderer m_renderer;
    Settings m_settings;
    Output::BoxOrder m_boxOrder{};
    uint32_t m_revision = 0;
    Frame m_frame;
    Output m_output;
    uint32_t m_lastSample = 0, m_lastRefresh = 0, m_lastLive = 0;

    // Shared with the other tasks.
    std::mutex m_lock;
    Status m_status;
    Room m_room;
    LightWatch m_lightWatch;
    std::atomic<uint32_t> m_lightRevision{1};
    Live m_live{};
    std::atomic<bool> m_liveWanted{false};
    std::atomic<uint32_t> m_liveCount{0};
};
