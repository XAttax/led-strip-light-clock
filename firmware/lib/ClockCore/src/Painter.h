#pragma once

#include "Color.h"
#include "Geometry.h"
#include "Scene.h"

// Computes the colour of any point of the clock for one layer of a scene.
class Painter {
public:
    void setLayer(const Layer& layer);
    void advance(float seconds);

    // `element`: which digit (from the left) or which cell. `seed`: different for every light.
    Rgb at(const geometry::Point& point, int element, int elements, int seed) const;

private:
    Rgb palette(float position) const;  // 0..1

    Effect m_effect = Effect::Paint;
    int m_count = 1;
    std::array<Rgb, Layer::kMaxColors> m_colors{};
    float m_pace = 1;
    float m_directionX = 1, m_directionY = 0, m_start = 0, m_length = 1;

    double m_phase = 0;   // seconds at the pace of the layer
    float m_drift[4] = {};  // refreshed once per frame
};
