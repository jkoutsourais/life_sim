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
        case Lens::Clade:          return "clade";
        case Lens::Energy:         return "energy";
        case Lens::Photosynthesis: return "photosynthesis";
        case Lens::Feeding:        return "feeding";
        case Lens::Size:           return "size";
        case Lens::Thrust:         return "thrust";
        case Lens::Age:            return "age";
        case Lens::InternalGenes:  return "internal genes";
        default:                   return "";
    }
}

const char* lens_legend(Lens lens) {
    switch (lens) {
        case Lens::Lineage:        return "colour families = related cells (hue drifts a little per division)";
        case Lens::Clade:          return "colour = clade: cells grouped by how similar their working genomes are (see the clade legend)";
        case Lens::Energy:         return "dark = empty, bright = full (1.0)";
        case Lens::Photosynthesis: return "dark = switched off, bright = photosynthesizing flat out";
        case Lens::Feeding:        return "dark = not eating, bright = feeding hard on smaller neighbours";
        case Lens::Size:           return "dark = smallest cells, bright = largest";
        case Lens::Thrust:         return "dark = idle, bright = full thrust";
        case Lens::Age:            return "dark = newborn, bright = two days old or more";
        case Lens::InternalGenes:  return "dark = none active, bright = all 12 active";
        default:                   return "";
    }
}

LensEnds lens_ends(Lens lens) {
    switch (lens) {
        case Lens::Energy:         return { "empty", "full" };
        case Lens::Photosynthesis: return { "off", "flat out" };
        case Lens::Feeding:        return { "off", "flat out" };
        case Lens::Size:           return { "small", "large" };
        case Lens::Thrust:         return { "idle", "full thrust" };
        case Lens::Age:            return { "newborn", "2+ days" };
        case Lens::InternalGenes:  return { "none", "all 12" };
        default:                   return { "", "" };
    }
}

bool lens_has_scale(Lens lens) {
    return lens != Lens::Lineage && lens != Lens::Clade;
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
        case Lens::Feeding:
            v = s.expr[i][PHAGOCYTOSIS];
            break;
        case Lens::Size:
            v = (s.radius[i] - 2.f) / 18.f;   // radius 2..20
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
    if (lens == Lens::Clade) return { 70, 70, 78 };   // no clade data passed: grey
    return lens_gradient(lens_value(lens, s, i, tick, f));
}


void build_cell_quads(const SimState& s, Lens lens, uint64_t tick, const ForceParams& f, std::vector<CellQuad>& out,
                      const std::vector<uint8_t>* family, const std::vector<Rgb>* clade_colours) {
    out.resize(s.x.size());
    for (size_t i = 0; i < s.x.size(); ++i) {
        const float r = s.radius[i];
        const float energy = std::clamp(s.energy[i], 0.f, 1.f);
        const float fx = s.expr[i][MOTILITY_X] - s.expr[i][MOTILITY_X_NEG];
        const float fy = s.expr[i][MOTILITY_Y] - s.expr[i][MOTILITY_Y_NEG];
        const float thrust = lens_value(Lens::Thrust, s, i, tick, f);
        const bool moving = fx != 0.f || fy != 0.f;
        const bool by_clade = lens == Lens::Clade && clade_colours && i < clade_colours->size();
        out[i] = { s.x[i] - r, s.y[i] - r, 2.f * r, by_clade ? (*clade_colours)[i] : cell_colour(lens, s, i, tick, f),
                   static_cast<uint8_t>(std::lround(energy * 255.f)),
                   moving ? std::atan2(fy, fx) * 57.2957795f : 0.f,
                   static_cast<uint8_t>(std::lround(thrust * 255.f)) };
        if (family && i < family->size() && !(*family)[i]) {   // not family: fade into the water
            Rgb& c = out[i].colour;
            c = { static_cast<uint8_t>(c.r / 4), static_cast<uint8_t>(c.g / 4), static_cast<uint8_t>(c.b / 4) };
        }
    }
}


QuadRect tail_quad_rect(const CellQuad& q) {
    const float r = 0.5f * q.size;
    return { q.x + r, q.y + r, q.size * tail_extent, q.size };
}


float light_ray_intensity(float depth01, float raw_sun) {
    const float shallow = 1.f - std::clamp(depth01, 0.f, 1.f);
    return std::max(raw_sun, 0.f) * shallow * shallow;
}


namespace {

// Small integer hash -> [0, 1). Particles use their own hashing, never the sim's RNG.
float hash01(uint32_t v) {
    v ^= v >> 16; v *= 0x7feb352dU;
    v ^= v >> 15; v *= 0x846ca68bU;
    v ^= v >> 16;
    return static_cast<float>(v >> 8) * (1.f / 16777216.f);
}

float wrap(float v, float extent) {
    v = std::fmod(v, extent);
    if (v < 0.f) v += extent;
    return v >= extent ? 0.f : v;
}

}

Particle particle_at(int index, int layer, float time, float world_w, float world_h) {
    const uint32_t key = static_cast<uint32_t>(index) * 4u + static_cast<uint32_t>(layer) * 7919u;
    const float near = static_cast<float>(layer) / std::max(particle_layers - 1, 1);   // 0 far .. 1 near
    const float speed = 2.f + 6.f * near;                                               // world units / s
    const float vx = (hash01(key + 1) - 0.5f) * speed;
    const float vy = (hash01(key + 2) - 0.3f) * speed * 0.5f;                            // slight sink
    const float bob = std::sin(time * (0.4f + hash01(key + 3)) + hash01(key + 4) * 6.28f) * (1.f + 2.f * near);
    return {
        wrap(hash01(key) * world_w + vx * time, world_w),
        wrap(hash01(key + 5) * world_h + vy * time + bob, world_h),
        0.8f + 1.2f * near,
        0.18f + 0.22f * near,
    };
}


Rgb water_tint(float raw_sun) {
    const Rgb noon     = {  50, 130, 200 };
    const Rgb twilight = { 210, 120,  80 };
    const Rgb night    = {  10,  20,  55 };
    if (raw_sun >= 0.f) return lerp(twilight, noon, std::sqrt(std::min(raw_sun, 1.f)));
    return lerp(twilight, night, std::min(-raw_sun * 3.f, 1.f));   // dusk fades fast into night
}
