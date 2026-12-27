#include "Painter.h"

#include <algorithm>
#include <cmath>

#include "Noise.h"

namespace {

constexpr float kPi = 3.14159265f;

float smooth(float from, float to, float v) {
    const float t = std::clamp((v - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

}  // namespace

void Painter::setLayer(const Layer& layer) {
    m_effect = layer.effect;
    m_count = std::clamp<int>(layer.count, 1, Layer::kMaxColors);
    for (int i = 0; i < m_count; i++) m_colors[i] = toLinear(layer.colors[i]);
    m_pace = std::pow(layer.speed / 50.0f, 1.5f);

    const float radians = layer.angle * kPi / 180;
    m_directionX = std::cos(radians);
    m_directionY = std::sin(radians);
    const float across = geometry::kColumns * m_directionX, down = geometry::kRows * m_directionY;
    m_start = std::min(across, 0.0f) + std::min(down, 0.0f);
    m_length = std::fabs(across) + std::fabs(down);
    advance(0);
}

void Painter::advance(float seconds) {
    m_phase += static_cast<double>(seconds) * m_pace;
    static constexpr double kSpeeds[][4] = {
        {0, 0, 0, 0},                 // paint
        {0.025, 0.11, 0.07, 0},       // gradient
        {0.22, 0.13, 0.31, 0.09},     // waves
        {0.16, 0.11, 0.07, 0.05},     // aurora
        {0.55, 0.9, 0.21, 0},         // embers
        {1.7, 4.3, 0.35, 0},          // candle
        {0.13, 0.05, 0, 0},           // twinkle
    };
    for (int i = 0; i < 4; i++) m_drift[i] = noise::drift(m_phase, kSpeeds[static_cast<int>(m_effect)][i]);
}

Rgb Painter::palette(float position) const {
    const float scaled = std::clamp(position, 0.0f, 1.0f) * (m_count - 1);
    const int index = std::min(static_cast<int>(scaled), m_count - 1);
    const int next = std::min(index + 1, m_count - 1);
    return mix(m_colors[index], m_colors[next], scaled - index);
}

Rgb Painter::at(const geometry::Point& p, int index, int elements, int seed) const {
    switch (m_effect) {
        case Effect::Gradient: {
            const float along = (p.x * m_directionX + p.y * m_directionY - m_start) / m_length;
            if (m_pace == 0) return palette(along);
            const float swell = (noise::at(p.x * 0.35f + m_drift[1], p.y * 0.35f + m_drift[2]) - 0.5f) * 0.5f;
            return palette(along + swell);
        }
        case Effect::Waves: {
            // Two swells crossing each other, and a crest of light where they meet.
            const float a = noise::at(p.x * 0.55f - m_drift[0], p.y * 0.5f + m_drift[1]);
            const float b = noise::at(p.x * 0.9f + m_drift[2] + 40, p.y * 0.8f - m_drift[3] + 90);
            const float height = smooth(0.18f, 0.82f, a * 0.62f + b * 0.38f);
            return palette(height) * (0.6f + 0.4f * height);
        }
        case Effect::Aurora: {
            const float hue = noise::at(p.x * 0.33f - m_drift[2], m_drift[3] + p.y * 0.25f + 30);
            const float curtain = noise::at(p.x * 0.85f + m_drift[0], m_drift[1] + p.y * 0.2f);
            const float glow = smooth(0.2f, 0.75f, curtain) * (1 - 0.18f * p.y);
            return palette(smooth(0.15f, 0.85f, hue)) * (0.38f + 0.62f * glow);
        }
        case Effect::Embers: {
            const float a = noise::at(p.x * 1.5f + m_drift[2], p.y * 1.2f + m_drift[0]);
            const float b = noise::at(p.x * 3.1f + 70, p.y * 2.3f + m_drift[1]);
            const float heat = smooth(0.15f, 0.9f, a * 0.6f + b * 0.25f + p.y * 0.12f);
            return palette(heat) * (0.42f + 0.58f * heat);
        }
        case Effect::Candle: {
            // One flame for the whole clock, that reaches each point with a hint of delay.
            const float breath = noise::at(m_drift[0] - p.x * 0.12f, p.y * 0.3f);
            const float flicker = noise::at(m_drift[1] - p.x * 0.2f, 50 + p.y * 0.3f);
            const float gust = smooth(0.72f, 0.95f, noise::at(m_drift[2], 120));
            const float flame = breath * 0.6f + flicker * (0.25f + 0.3f * gust);
            return palette(flame) * (0.62f + 0.38f * flame - 0.12f * gust * flicker);
        }
        case Effect::Twinkle: {
            const int bases = std::max(1, m_count - 1);
            const Rgb base = m_colors[index % bases];
            // Every light has its own rhythm. The narrow peak makes sparkles rare and brief.
            const float offset = noise::lattice(seed, 7) * 256;
            const float spark = smooth(0.86f, 0.98f, noise::at(m_drift[0] * 4 + offset, seed * 0.37f));
            const float shimmer = 0.72f + 0.28f * noise::at(p.x * 0.6f + m_drift[1] * 6, p.y + 20);
            return mix(base * shimmer, m_colors[m_count - 1], spark);
        }
        default: return m_colors[m_count >= elements ? index : index * m_count / elements];
    }
}
