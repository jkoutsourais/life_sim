#pragma once
#include <cmath>
#include <cstdint>

// --------- COLOUR (a label, never read by the sim) --------- //
// Each cell carries a lineage hue in [0, 1). Daughters inherit it with a small drift,
// so lineages read as colour families. Saturation and brightness are fixed so the
// colour-by lenses can use brightness for other things.

struct Rgb {
    uint8_t r, g, b;
};

const float lineage_saturation = 0.65f;
const float lineage_value = 0.95f;

inline float wrap_hue(float h) {
    h -= std::floor(h);
    return h >= 1.f ? 0.f : h;   // guard the float edge case floor() can leave at 1
}

inline Rgb hsv_to_rgb(float h, float s, float v) {
    h = wrap_hue(h) * 6.f;
    const int sector = static_cast<int>(h) % 6;
    const float f = h - std::floor(h);
    const float p = v * (1.f - s);
    const float q = v * (1.f - s * f);
    const float t = v * (1.f - s * (1.f - f));
    float r = v, g = t, b = p;
    switch (sector) {
        case 0: r = v; g = t; b = p; break;
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        default: r = v; g = p; b = q; break;
    }
    auto to_byte = [](float c) { return static_cast<uint8_t>(std::lround(c * 255.f)); };
    return { to_byte(r), to_byte(g), to_byte(b) };
}

// Blend of two hues the short way round the colour wheel (0.95 and 0.05 -> ~0.0).
inline float hue_blend(float a, float b) {
    const float tau = 6.28318530718f;
    const float x = std::cos(a * tau) + std::cos(b * tau);
    const float y = std::sin(a * tau) + std::sin(b * tau);
    return wrap_hue(std::atan2(y, x) / tau);
}

inline Rgb lineage_colour(float hue) {
    return hsv_to_rgb(hue, lineage_saturation, lineage_value);
}
