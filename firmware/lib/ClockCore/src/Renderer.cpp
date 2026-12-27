#include "Renderer.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "Glyphs.h"

namespace {

using namespace geometry;

constexpr float kSceneFadeSeconds = 0.35f;
constexpr float kColorFadeSeconds = 0.08f;  // under a finger: just enough to hide the steps
constexpr float kPowerFadeSeconds = 0.6f;
constexpr float kLevelSeconds = 0.5f;
constexpr float kSpotFadeSeconds = 0.9f;
constexpr uint32_t kEditMs = 5000;
constexpr uint32_t kRippleMs = 70;             // when several digits change, from right to left
constexpr float kTimerPace = 0.45f;            // digits that change every second must stay readable
constexpr float kNoticeLevel = 40 / 255.0f;   // a notice must be readable, even at night
constexpr float kBoxBoost = 50 / 255.0f;      // single LEDs in deep boxes need more light than the digits
const Rgb kNoticeColor{1.0f, 0.62f, 0.3f};    // warm white
const Rgb kNightColor{1.0f, 0.36f, 0.06f};    // amber
const Rgb kSparkColor{1.0f, 0.86f, 0.66f};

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

Renderer::Renderer() {
    m_spot.fill(1);
    apply(Settings{});
}

void Renderer::apply(const Settings& settings) {
    m_replay = m_replay || (m_started && settings.transition != m_settings.transition);
    const BoxLight &before = m_settings.boxLight, &after = settings.boxLight;
    if (m_started && !(before.followScene == after.followScene && before.own == after.own && before.effects == after.effects)) {
        m_edited = true;
        m_editedAt = m_lastMs;
    }
    if (m_started && settings.boxLight.wave && !m_settings.boxLight.wave) {  // the user has just chosen it: show it
        m_waving = true;
        m_waveAt = m_lastMs;
    }
    const Layer& boxes = settings.boxLight.followScene ? settings.scene.boxes : settings.boxLight.own;
    if (!m_started || !(m_settings.scene.digits == settings.scene.digits) || !(m_boxLayer == boxes)) {
        m_previousLook = m_look;  // whatever is shown now, even in the middle of another fade
        m_sceneFade = m_started ? 0 : 1;
        const bool otherScene = *settings.scene.id && std::strcmp(settings.scene.id, m_settings.scene.id) != 0;
        const bool otherEffect =
            settings.scene.digits.effect != m_settings.scene.digits.effect || boxes.effect != m_boxLayer.effect;
        m_sceneFadeSeconds = otherScene || otherEffect ? kSceneFadeSeconds : kColorFadeSeconds;
        m_digitPainter.setLayer(settings.scene.digits);
        m_boxPainter.setLayer(boxes);
        m_boxLayer = boxes;
    }
    m_settings = settings;
}

void Renderer::paint(const Moment& moment, float seconds) {
    m_digitPainter.advance(seconds);
    m_boxPainter.advance(seconds);
    m_sceneFade = approach(m_sceneFade, 1, seconds, m_sceneFadeSeconds);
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

void Renderer::lightCases(const Moment& moment, float seconds) {
    const BoxLight& settings = m_settings.boxLight;
    cases::Cells on{};
    for (int cell = 0; cell < kBoxes; cell++) {
        const Rgb& color = m_look[kDigitLeds + cell];
        on[cell] = color.r + color.g + color.b > 0;
        m_cases[cell] = settings.followScene ? color : cases::at(settings.effects[cell], color, cell, moment.ms);
    }

    m_edited = m_edited && moment.ms - m_editedAt < kEditMs;
    const int spotlit = settings.spotlight && !m_edited ? cases::spotlit(on, settings.spotlight * 1000, moment.ms) : -1;
    for (int cell = 0; cell < kBoxes; cell++) {
        m_spot[cell] = approach(m_spot[cell], spotlit < 0 || spotlit == cell ? 1 : 0, seconds,
                                m_edited ? kSceneFadeSeconds : kSpotFadeSeconds);
    }

    const int minute = moment.minuteOfDay;
    if (minute != m_lastMinute) {
        const bool passed = m_lastMinute >= 0 && minute == (m_lastMinute + 1) % (24 * 60);  // and not just set
        if (passed && minute % 60 == 0 && settings.wave) {
            m_waving = true;
            m_waveAt = moment.ms;
        }
        m_lastMinute = minute;
    }
    m_waving = m_waving && moment.ms - m_waveAt < cases::kWaveMs;

    for (int cell = 0; cell < kBoxes; cell++) {
        const float usual = cases::kInTheShade + (1 - cases::kInTheShade) * ease(m_spot[cell]);
        if (!m_waving) {
            m_cases[cell] = m_cases[cell] * usual;
            continue;
        }
        const cases::Wave wave = cases::wave(cell, moment.ms - m_waveAt);
        const float light = usual + (wave.light - usual) * wave.hold;
        m_cases[cell] = mix(m_cases[cell] * light, cases::kCrestColor, wave.crest);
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
    } else if (moment.timer.state != Countdown::State::Idle) {
        const uint32_t seconds = (moment.timer.leftMs + 999) / 1000;
        const uint32_t pairs = seconds < 100 * 60 ? seconds : (seconds + 59) / 60;  // mm:ss, or hh:mm
        number(pairs % 60, 0, 2);
        number(pairs / 60, 2, 2);
        // No leading zeros, except at the end: 0000 is easier to notice than a lonely 0.
        for (int d = kDigits - 1; d > 0 && seconds > 0 && shapes[d] == glyphs::digit(0); d--) shapes[d] = glyphs::kBlank;
    } else if (moment.minuteOfDay >= 0) {
        number(moment.minuteOfDay % 60, 0, 2);
        number(moment.minuteOfDay / 60, 2, 2);
    } else if (moment.setup) {
        shapes = {glyphs::kN, glyphs::kN, glyphs::kO, glyphs::kC};
    }
    const bool notice = moment.notice.kind != Notice::None;
    const bool counting = moment.timer.state != Countdown::State::Idle;
    if (m_replay && !notice && m_shapes == shapes) {
        m_replay = false;
        choose(moment, notice, counting);
        for (int d = 0; d < kDigits; d++) {
            for (int v = 0; v < 10; v++) {
                if (glyphs::digit(v) == shapes[d]) turn(d, glyphs::digit((v + 9) % 10), moment.ms, d);
            }
        }
        return;
    }
    int changes = 0;
    for (int d = 0; d < kDigits; d++) {
        if (shapes[d] == m_shapes[d]) {
            // Over: forget the old shape, or it would come back when the milliseconds wrap around.
            const int32_t elapsed = moment.ms - m_changedAt[d];
            if (elapsed >= static_cast<int32_t>(m_transitionMs)) m_previousShapes[d] = m_shapes[d];
            continue;
        }
        if (changes == 0) choose(moment, notice, counting);
        const uint8_t from = m_shapes[d];
        m_shapes[d] = shapes[d];
        turn(d, from, moment.ms, changes++);
    }
}

// Which transition the digits that are about to change will play.
void Renderer::choose(const Moment& moment, bool notice, bool counting) {
    const uint32_t random = (moment.ms ^ moment.ms >> 7) * 2654435761u >> 16;
    m_seed = random & 255;
    Transition next = m_settings.transition;
    if (notice) {
        next = Transition::None;  // it would only slow down the reading
    } else if (counting) {        // every second: nothing that flickers
        if (next == Transition::Surprise) next = Transition::Roll;
        if (next == Transition::Neon) next = Transition::Fade;
    } else if (next == Transition::Surprise) {
        next = transitions::pick(random, m_transition);
    }
    m_transition = next;
    m_transitionMs = static_cast<uint32_t>(transitions::durationMs(next) * (counting ? kTimerPace : 1));
}

void Renderer::turn(int digit, uint8_t from, uint32_t ms, int rank) {
    m_previousShapes[digit] = from;
    m_changedAt[digit] = ms + (m_transition == Transition::None ? 0 : rank * kRippleMs);
}

transitions::Light Renderer::lit(int led, uint32_t ms) const {
    constexpr int kLeds = kSegments * kLedsPerSegment;
    const int digit = led / kLeds;
    const uint8_t before = m_previousShapes[digit], after = m_shapes[digit];
    const float elapsed = static_cast<float>(static_cast<int32_t>(ms - m_changedAt[digit]));
    const float t = before == after || m_transitionMs == 0 ? 1 : elapsed / m_transitionMs;
    return transitions::at(m_transition, before, after, led % kLeds, t, m_seed + digit * 13);
}

// The rhythm of a countdown: it breathes while paused, beats for the last ten seconds, then calls.
float Renderer::beat(const Moment& moment, float x) const {
    const auto wave = [](float turns) { return 0.5f + 0.5f * std::cos(turns * 6.2831853f); };
    const Countdown::View& timer = moment.timer;
    switch (timer.state) {
        case Countdown::State::Paused: return 0.3f + 0.7f * wave(moment.ms % 2600 / 2600.0f);
        case Countdown::State::Running:
            return timer.leftMs == 0 || timer.leftMs > 10'000 ? 1 : 0.45f + 0.55f * ((timer.leftMs - 1) % 1000 / 999.0f);
        case Countdown::State::Done: return 0.08f + 0.92f * wave(moment.ms % 1000 / 1000.0f - x * 0.05f);
        default: return 1;
    }
}

void Renderer::drawDigits(const Moment& moment, Frame& out) const {
    const bool notice = moment.notice.kind == Notice::Code || moment.notice.kind == Notice::Update;
    const bool counting = !notice && moment.timer.state != Countdown::State::Idle;
    const bool waiting = !notice && !counting && moment.minuteOfDay < 0;
    const Rgb spark = mix(kSparkColor, kNightColor, m_warmth);
    const auto& positions = ledPositions();
    for (int i = 0; i < kDigitLeds; i++) {
        const transitions::Light light = lit(i, moment.ms);
        if (light.amount <= 0 && light.spark <= 0) {
            out.digits[i] = {};
            continue;
        }
        Rgb color = notice ? kNoticeColor : m_look[i];
        if (!notice && m_warmth > 0) color = mix(color, kNightColor, m_warmth);
        color = mix(color * light.amount, spark, light.spark);
        if (waiting) color = color * sweep(positions[i].x, moment.ms);
        if (counting) color = color * beat(moment, positions[i].x);
        out.digits[i] = color;
    }
}

void Renderer::drawBoxes(const Moment& moment, Frame& out) const {
    for (int cell = 0; cell < kBoxes; cell++) {
        const int column = cell % kColumns;
        Rgb color = m_cases[cell];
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
    const bool counting = moment.timer.state != Countdown::State::Idle;
    const bool calling = moment.timer.state == Countdown::State::Done;
    const float digitTarget = notice || calling ? std::max(moment.level, kNoticeLevel) : moment.level;
    const float taste = m_settings.boxBrightness / 100.0f;
    // At night the boxes would light up the whole room: they go out.
    const float boxTarget = notice         ? std::max(moment.level, kNoticeLevel)
                            : moment.night ? 0
                                           : std::min(1.0f, moment.level + kBoxBoost) * taste * taste;
    const float pull = m_started && !notice ? 1 - std::exp(-seconds / kLevelSeconds) : 1;
    m_digitLevel += (digitTarget - m_digitLevel) * pull;
    m_boxLevel += (boxTarget - m_boxLevel) * pull;
    // A countdown shows up even when the clock is off, but it leaves the boxes alone.
    const float powerSeconds = notice ? 1 : seconds;
    m_digitPower = approach(m_digitPower, m_settings.on || notice || counting ? 1 : 0, powerSeconds, kPowerFadeSeconds);
    m_boxPower = approach(m_boxPower, m_settings.on || notice ? 1 : 0, powerSeconds, kPowerFadeSeconds);

    paint(moment, seconds);
    lightCases(moment, seconds);
    chooseShapes(moment);
    if (!m_started) m_previousShapes = m_shapes;
    m_started = true;
    drawDigits(moment, out);
    drawBoxes(moment, out);

    out.digitLevel = m_digitLevel * ease(m_digitPower);
    out.boxLevel = m_boxLevel * ease(m_boxPower);
    out.soloBox = moment.notice.kind == Notice::Calibration ? moment.notice.value : -1;
}
