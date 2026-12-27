#pragma once

#include <array>
#include <cstdint>

#include "Color.h"
#include "Countdown.h"
#include "Geometry.h"
#include "Painter.h"
#include "Settings.h"

// What to show instead of the time, if anything.
struct Notice {
    enum Kind : uint8_t { None, Code, Update, Calibration } kind = None;
    int value = 0;       // Code: the 4 digits. Update: percentage. Calibration: LED number along the wire
    float progress = 0;  // Code: time left, 1..0
    bool operator==(const Notice& o) const { return kind == o.kind && value == o.value; }
};

struct Moment {
    uint32_t ms = 0;     // since startup
    int minuteOfDay = -1;  // -1: the time is not known yet
    float level = 0.1f;    // brightness wanted for this instant
    bool night = false;
    bool setup = false;    // waiting for Wi-Fi credentials
    bool boxesMapped = false;  // the wiring order of the boxes is known
    Countdown::View timer;  // takes the place of the time
    Notice notice;
};

// One image. Colours are independent of the brightness, so that the app can show them at night.
struct Frame {
    std::array<Rgb, geometry::kDigitLeds> digits{};  // along the strip
    std::array<Rgb, geometry::kBoxes> boxes{};       // cells, row by row from the top left
    float digitLevel = 0;
    float boxLevel = 0;
    int soloBox = -1;  // calibration: the only LED of the box strip to light
};

class Renderer {
public:
    Renderer();
    void apply(const Settings& settings);
    void render(const Moment& moment, Frame& out);

private:
    using Look = std::array<Rgb, geometry::kDigitLeds + geometry::kBoxes>;  // before the shapes of the digits

    void paint(const Moment& moment, float seconds);
    void chooseShapes(const Moment& moment);
    void drawDigits(const Moment& moment, Frame& out) const;
    void drawBoxes(const Moment& moment, Frame& out) const;
    void lightCases(const Moment& moment, float seconds);
    void choose(const Moment& moment, bool notice, bool counting);
    void turn(int digit, uint8_t from, uint32_t ms, int rank);
    transitions::Light lit(int led, uint32_t ms) const;
    float beat(const Moment& moment, float x) const;

    Settings m_settings;
    Painter m_digitPainter, m_boxPainter;
    Layer m_boxLayer;  // the one that m_boxPainter paints
    Look m_look{}, m_previousLook{};
    std::array<Rgb, geometry::kBoxes> m_cases{};  // the boxes, with everything that they do on their own
    std::array<float, geometry::kBoxes> m_spot;   // 1: full light, 0: in the shade while another one has it
    uint32_t m_editedAt = 0;
    bool m_edited = false;  // the user is changing the boxes: the museum waits, for all of them to be seen
    bool m_waving = false;
    uint32_t m_waveAt = 0;
    int m_lastMinute = -1;
    float m_sceneFade = 1;  // from m_previousLook to the current scene
    float m_sceneFadeSeconds = 1;
    float m_digitPower = 1, m_boxPower = 1;  // fade when the clock is turned on or off
    float m_digitLevel = 0;
    float m_boxLevel = 0;
    float m_warmth = 0;
    std::array<uint8_t, geometry::kDigits> m_shapes{}, m_previousShapes{};
    std::array<uint32_t, geometry::kDigits> m_changedAt{};
    Transition m_transition = Transition::Fade;  // the one being played
    uint32_t m_transitionMs = 0;
    int m_seed = 0;
    bool m_replay = false;  // the user has just chosen a transition: show it
    uint32_t m_lastMs = 0;
    bool m_started = false;
};
