#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "colour.h"
#include "sim_state.h"
#include "systems.h"

// --------- LOOK (graphics-free, tested) --------- //
// What colour things are; the renderer only draws what this decides.

// Colour-by lenses: same cells, different question. C cycles them.
enum class Lens { Lineage, Clade, Energy, Photosynthesis, Feeding, Size, Thrust, Age, InternalGenes, Count };

const char* lens_name(Lens lens);
const char* lens_legend(Lens lens);   // one-line explanation (combo tooltip)

// One word (or two) for each end of a lens's dark -> bright scale.
struct LensEnds {
    const char* low;
    const char* high;
};
LensEnds lens_ends(Lens lens);
bool lens_has_scale(Lens lens);   // false for categorical lenses (lineage, clade)
Lens next_lens(Lens lens);

// 0..1 for the non-lineage lenses (clamped).
float lens_value(Lens lens, const SimState& state, size_t i, uint64_t tick, const ForceParams& forces);

// Shared dark -> bright ramp for every non-lineage lens.
Rgb lens_gradient(float t);

Rgb cell_colour(Lens lens, const SimState& state, size_t i, uint64_t tick, const ForceParams& forces);

// One cell as a quad for the batched renderer: top-left corner + side, the lens colour,
// and energy packed into a byte (the shader reads it as alpha for the pulse).
struct CellQuad {
    float x, y, size;       // circle bounds: top-left corner + diameter
    Rgb colour;
    uint8_t energy_byte;    // energy 0..1 -> 0..255
    float angle_deg;        // thrust direction (screen degrees, y down); 0 when idle
    uint8_t tail_byte;      // thrust strength 0..255 -> tail length/opacity
};

// --------- TAILS (07c) --------- //
// With tails on, each quad is widened to tail_extent x the cell's diameter and rotated
// to the thrust; the cell shader draws the tail in the extra space behind the body.
// cell.fs reads the same number as a uniform.
const float tail_extent = 1.7f;

struct QuadRect {
    float cx, cy, w, h;     // centre + size, before rotation
};
QuadRect tail_quad_rect(const CellQuad& q);

// Energy and tail strength share the vertex alpha byte: high nibble = energy,
// low nibble = tail (16 levels each — plenty for a pulse and a tail length).
inline uint8_t pack_energy_tail(uint8_t energy_byte, uint8_t tail_byte) {
    return static_cast<uint8_t>((energy_byte >> 4) << 4 | (tail_byte >> 4));
}

// --------- WATER LIFE (07c) --------- //
// Light-ray envelope: sun above the horizon x falloff with depth (0 = surface, 1 = floor).
// rays.fs mirrors the depth term.
float light_ray_intensity(float depth01, float raw_sun);

const int particle_layers = 2;
const int particles_per_layer = 750;

struct Particle {
    float x, y, size, alpha;
};
// Deterministic drifting speck `index` in `layer` at time t (seconds); always inside
// the world (wraps at the edges). Layer 0 = far (small, faint, slow).
Particle particle_at(int index, int layer, float time, float world_w, float world_h);

// --------- SHADERS --------- //
const char* const shader_cell = "cell.fs";
const char* const shader_rays = "rays.fs";
const char* const shader_post = "post.fs";
const char* const all_shaders[] = { shader_cell, shader_rays, shader_post };

// Rebuilds `out` (replaces its contents) with one quad per cell.
// family (optional, index-aligned): cells with 0 are dimmed (family highlight).
// clade_colours (optional, index-aligned): the colours the clade lens uses.
void build_cell_quads(const SimState& state, Lens lens, uint64_t tick, const ForceParams& forces, std::vector<CellQuad>& out,
                      const std::vector<uint8_t>* family = nullptr, const std::vector<Rgb>* clade_colours = nullptr);

// Surface water colour from the raw sun curve (-1..1): deep blue night, warm at
// sunrise/sunset (raw ~ 0), blue at noon.
Rgb water_tint(float raw_sun);
