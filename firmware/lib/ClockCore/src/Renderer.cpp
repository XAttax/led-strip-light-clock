#include "Renderer.h"

#include <algorithm>
#include <cmath>

#include "Glyphs.h"

namespace {

using namespace geometry;

constexpr float kSceneFadeSeconds = 0.35f;
constexpr float kPowerFadeSeconds = 0.6f;
constexpr float kLevelSeconds = 0.5f;
constexpr uint32_t kFadeMs = 700;
constexpr uint32_t kWipeMs = 900;
constexpr float kNoticeLevel = 40 / 255.0f;   // a notice must be readable, even at night
constexpr float kBoxBoost = 50 / 255.0f;      // single LEDs in deep boxes need more light than the digits
const Rgb kNoticeColor{1.0f, 0.62f, 0.3f};    // warm white
const Rgb kNightColor{1.0f, 0.36f, 0.06f};    // amber

const std::array<Point, kDigitLeds>& ledPositions() {
    static const auto table = [] {
        std::array<Point, kDigitLeds> t{};
        for (int i = 0; i < kDigitLeds; i++) t[i] = digitLed(i);
        return t;
    }();
    return table;
}

float ease(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

float approach(float from, float to, float seconds, float duration) {
    const float step = seconds / duration;
    return from < to ? std::min(to, from + step) : std::max(to, from - step);
}

// A glow that travels from left to right, for as long as the clock is waiting for something.
float sweep(float x, uint32_t ms) {
    const float centre = ms % 2000 / 2000.0f * 11 - 2;
    return 0.12f + 0.88f * std::exp(-(x - centre) * (x - centre) * 0.6f);
}

}  // namespace

Renderer::Renderer() { apply(Settings{}); }

void Renderer::apply(const Settings& settings) {
    const Layer& boxes = settings.boxLight.followScene ? settings.scene.boxes : settings.boxLight.own;
    if (!m_started || !(m_settings.scene.digits == settings.scene.digits) || !(m_boxLayer == boxes)) {
        m_previousLook = m_look;  // whatever is shown now, even in the middle of another fade
        m_sceneFade = m_started ? 0 : 1;
        m_digitPainter.setLayer(settings.scene.digits);
        m_boxPainter.setLayer(boxes);
        m_boxLayer = boxes;
    }
    m_settings = settings;
    m_colon = toLinear(settings.scene.colon);
}

void Renderer::paint(const Moment& moment, float seconds) {
    m_digitPainter.advance(seconds);
    m_boxPainter.advance(seconds);
    m_sceneFade = approach(m_sceneFade, 1, seconds, kSceneFadeSeconds);
    m_warmth = approach(m_warmth, moment.night && m_settings.night.warm ? 1 : 0, seconds, 3);

    const auto& positions = ledPositions();
    for (size_t i = 0; i < m_look.size(); i++) {
        const bool isDigit = i < static_cast<size_t>(kDigitLeds);
        const int cell = static_cast<int>(i) - kDigitLeds;
        Rgb color = isDigit ? m_digitPainter.at(positions[i], kDigits - 1 - static_cast<int>(i) / (kSegments * kLedsPerSegment),
                                                kDigits, static_cast<int>(i))
                            : m_boxPainter.at(box(cell), cell, kBoxes, static_cast<int>(i));
        m_look[i] = m_sceneFade < 1 ? mix(m_previousLook[i], color, m_sceneFade) : color;
    }
}

void Renderer::chooseShapes(const Moment& moment) {
    std::array<uint8_t, kDigits> shapes{glyphs::kDash, glyphs::kDash, glyphs::kDash, glyphs::kDash};
    const auto number = [&](int value, int first, int count) {
        for (int i = 0; i < count; i++, value /= 10) shapes[first + i] = glyphs::digit(value % 10);
    };
    if (moment.notice.kind == Notice::Code) {
        number(moment.notice.value, 0, 4);
    } else if (moment.notice.kind == Notice::Update) {
        shapes = {0, 0, glyphs::kP, glyphs::kU};
        number(std::min(moment.notice.value, 99), 0, 2);
    } else if (moment.minuteOfDay >= 0) {
        number(moment.minuteOfDay % 60, 0, 2);
        number(moment.minuteOfDay / 60, 2, 2);
    } else if (moment.setup) {
        shapes = {glyphs::kN, glyphs::kN, glyphs::kO, glyphs::kC};
    }
    for (int d = 0; d < kDigits; d++) {
        if (shapes[d] == m_shapes[d]) continue;
        m_previousShapes[d] = m_shapes[d];
        m_shapes[d] = shapes[d];
        m_changedAt[d] = moment.ms;
    }
    // Notices appear at once: a transition would only slow down the reading.
    m_transition = moment.notice.kind != Notice::None ? Transition::None : m_settings.transition;
}

float Renderer::lit(int led, uint32_t ms) const {
    const int digit = led / (kSegments * kLedsPerSegment);
    const uint8_t segment = 1 << (led / kLedsPerSegment % kSegments);
    const bool now = m_shapes[digit] & segment, before = m_previousShapes[digit] & segment;
    if (now == before || m_transition == Transition::None) return now;

    const uint32_t elapsed = ms - m_changedAt[digit];
    float progress;
    if (m_transition == Transition::Wipe) {  // a line of light goes down the digit
        const float front = elapsed / static_cast<float>(kWipeMs) * 1.4f;
        progress = ease((front - ledPositions()[led].y / kRows) / 0.4f);
    } else {
        progress = ease(elapsed / static_cast<float>(kFadeMs));
    }
    return now ? progress : 1 - progress;
}

void Renderer::drawDigits(const Moment& moment, Frame& out) const {
    const bool notice = moment.notice.kind == Notice::Code || moment.notice.kind == Notice::Update;
    const bool waiting = !notice && moment.minuteOfDay < 0;
    const auto& positions = ledPositions();
    for (int i = 0; i < kDigitLeds; i++) {
        const float amount = lit(i, moment.ms);
        if (amount <= 0) {
            out.digits[i] = {};
            continue;
        }
        Rgb color = notice ? kNoticeColor : m_look[i];
        if (!notice && m_warmth > 0) color = mix(color, kNightColor, m_warmth);
        out.digits[i] = color * (waiting ? amount * sweep(positions[i].x, moment.ms) : amount);
    }
}

void Renderer::drawBoxes(const Moment& moment, Frame& out) const {
    const bool showColon = m_settings.colon != Colon::Off && moment.boxesMapped && moment.minuteOfDay >= 0;
    // One slow beat every two seconds, in step with the seconds of the clock. Boxes that light an object
    // keep their colour and only breathe a little; in a scene, the colon stands out more.
    const bool own = !m_settings.boxLight.followScene;
    const float depth = m_settings.colon == Colon::Pulse ? (own ? 0.45f : 0.7f) : 0;
    const float beat = 1 - depth * (0.5f - 0.5f * std::cos(std::fmod(moment.second, 2.0f) * 3.14159265f));
    for (int cell = 0; cell < kBoxes; cell++) {
        const int column = cell % kColumns;
        Rgb color = m_look[kDigitLeds + cell];
        if (showColon && column == kColonColumn) color = (own ? color : m_colon) * beat;
        if (moment.notice.kind == Notice::Code) {  // the time left drains to the left
            const float edge = moment.notice.progress * kColumns - column;
            color = kNoticeColor * (moment.boxesMapped ? std::clamp(edge, 0.03f, 1.0f) : 0.3f);
        } else if (moment.minuteOfDay < 0) {
            color = color * (moment.boxesMapped ? sweep(column + 0.5f, moment.ms) : 0.4f);
        }
        out.boxes[cell] = color;
    }
}

void Renderer::render(const Moment& moment, Frame& out) {
    const float seconds = m_started ? std::min((moment.ms - m_lastMs) / 1000.0f, 0.25f) : 0;
    m_lastMs = moment.ms;

    const bool notice = moment.notice.kind != Notice::None;
    const float digitTarget = notice ? std::max(moment.level, kNoticeLevel) : moment.level;
    const float taste = m_settings.boxBrightness / 100.0f;
    // At night the boxes would light up the whole room: they go out.
    const float boxTarget = notice         ? std::max(moment.level, kNoticeLevel)
                            : moment.night ? 0
                                           : std::min(1.0f, moment.level + kBoxBoost) * taste * taste;
    const float pull = m_started && !notice ? 1 - std::exp(-seconds / kLevelSeconds) : 1;
    m_digitLevel += (digitTarget - m_digitLevel) * pull;
    m_boxLevel += (boxTarget - m_boxLevel) * pull;
    m_power = approach(m_power, m_settings.on || notice ? 1 : 0, notice ? 1 : seconds, kPowerFadeSeconds);

    paint(moment, seconds);
    chooseShapes(moment);
    if (!m_started) m_previousShapes = m_shapes;
    m_started = true;
    drawDigits(moment, out);
    drawBoxes(moment, out);

    const float power = ease(m_power);
    out.digitLevel = m_digitLevel * power;
    out.boxLevel = m_boxLevel * power;
    out.soloBox = moment.notice.kind == Notice::Calibration ? moment.notice.value : -1;
}
