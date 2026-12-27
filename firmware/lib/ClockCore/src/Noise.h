#pragma once

#include <cmath>
#include <cstdint>

// Smooth random landscape, 0..1. It repeats every 256 units, so that animations can run for months:
// `drift` turns an ever-growing phase into a small offset, without any visible jump.
namespace noise {

constexpr double kPeriod = 256;

inline float drift(double phase, double speed) { return static_cast<float>(std::fmod(phase * speed, kPeriod)); }

inline float lattice(int x, int y) {
    uint32_t h = static_cast<uint32_t>(x & 255) * 374761393u + static_cast<uint32_t>(y & 255) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return static_cast<float>((h ^ (h >> 16)) & 0xffff) / 65535.0f;
}

inline float at(float x, float y) {
    const float fx = std::floor(x), fy = std::floor(y);
    const int ix = static_cast<int>(fx), iy = static_cast<int>(fy);
    float tx = x - fx, ty = y - fy;
    tx = tx * tx * (3 - 2 * tx);
    ty = ty * ty * (3 - 2 * ty);
    const float top = lattice(ix, iy) + (lattice(ix + 1, iy) - lattice(ix, iy)) * tx;
    const float bottom = lattice(ix, iy + 1) + (lattice(ix + 1, iy + 1) - lattice(ix, iy + 1)) * tx;
    return top + (bottom - top) * ty;
}

}  // namespace noise
