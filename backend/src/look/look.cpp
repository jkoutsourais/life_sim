#include <algorithm>
#include <cmath>

#include "look.h"

namespace {

const float age_full_ticks = 7200.f;   // two simulated days = brightest on the age lens

Rgb lerp(Rgb a, Rgb b, float t) {
    t = std::clamp(t, 0.f, 1.f);
    auto mix = [t](uint8_t x, uint8_t y) { return static_cast<uint8_t>(std::lround(x + (y - x) * t)); };
    return { mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b) };
}

}


const char* lens_name(Lens lens) {
    switch (lens) {
        case Lens::Lineage:        return "lineage";
        case Lens::Energy:         return "energy";
        case Lens::Photosynthesis: return "photosynthesis";
        case Lens::Thrust:         return "thrust";
        case Lens::Age:            return "age";
        case Lens::InternalGenes:  return "internal genes";
        default:                   return "";
    }
}

const char* lens_legend(Lens lens) {
    switch (lens) {
        case Lens::Lineage:        return "colour families = related cells (hue drifts a little per division)";
        case Lens::Energy:         return "dark = empty, bright = full (1.0)";
        case Lens::Photosynthesis: return "dark = switched off, bright = photosynthesizing flat out";
        case Lens::Thrust:         return "dark = idle, bright = full thrust";
        case Lens::Age:            return "dark = newborn, bright = two days old or more";
        case Lens::InternalGenes:  return "dark = none active, bright = all 12 active";
        default:                   return "";
    }
}

Lens next_lens(Lens lens) {
    return static_cast<Lens>((static_cast<int>(lens) + 1) % static_cast<int>(Lens::Count));
}


float lens_value(Lens lens, const SimState& s, size_t i, uint64_t tick, const ForceParams& f) {
    float v = 0.f;
    switch (lens) {
        case Lens::Energy:
            v = s.energy[i];
            break;
        case Lens::Photosynthesis:
            v = s.expr[i][PHOTOSYNTHESIS];
            break;
        case Lens::Thrust: {
            const float fx = s.expr[i][MOTILITY_X] - s.expr[i][MOTILITY_X_NEG];
            const float fy = s.expr[i][MOTILITY_Y] - s.expr[i][MOTILITY_Y_NEG];
            v = std::sqrt(fx * fx + fy * fy) / std::sqrt(2.f);
            (void)f;
            break;
        }
        case Lens::Age:
            v = static_cast<float>(tick - s.birth_tick[i]) / age_full_ticks;
            break;
        case Lens::InternalGenes:
            v = static_cast<float>(s.grn[i].internal_count) / INTERNAL_COUNT;
            break;
        default:
            break;
    }
    return std::clamp(v, 0.f, 1.f);
}

// Perceptually ordered ramp: deep purple -> teal -> warm yellow.
Rgb lens_gradient(float t) {
    const Rgb low  = {  40,  20,  70 };
    const Rgb mid  = {  30, 150, 150 };
    const Rgb high = { 250, 230,  90 };
    t = std::clamp(t, 0.f, 1.f);
    return t < 0.5f ? lerp(low, mid, t * 2.f) : lerp(mid, high, (t - 0.5f) * 2.f);
}

Rgb cell_colour(Lens lens, const SimState& s, size_t i, uint64_t tick, const ForceParams& f) {
    if (lens == Lens::Lineage) return lineage_colour(s.hue[i]);
    return lens_gradient(lens_value(lens, s, i, tick, f));
}


void build_cell_quads(const SimState& s, Lens lens, uint64_t tick, const ForceParams& f, std::vector<CellQuad>& out) {
    out.resize(s.x.size());
    for (size_t i = 0; i < s.x.size(); ++i) {
        const float r = s.radius[i];
        const float energy = std::clamp(s.energy[i], 0.f, 1.f);
        out[i] = { s.x[i] - r, s.y[i] - r, 2.f * r, cell_colour(lens, s, i, tick, f),
                   static_cast<uint8_t>(std::lround(energy * 255.f)) };
    }
}


Rgb water_tint(float raw_sun) {
    const Rgb noon     = {  50, 130, 200 };
    const Rgb twilight = { 210, 120,  80 };
    const Rgb night    = {  10,  20,  55 };
    if (raw_sun >= 0.f) return lerp(twilight, noon, std::sqrt(std::min(raw_sun, 1.f)));
    return lerp(twilight, night, std::min(-raw_sun * 3.f, 1.f));   // dusk fades fast into night
}
