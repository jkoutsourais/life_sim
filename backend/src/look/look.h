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
enum class Lens { Lineage, Energy, Photosynthesis, Thrust, Age, InternalGenes, Count };

const char* lens_name(Lens lens);
const char* lens_legend(Lens lens);   // what dark / bright mean for this lens
Lens next_lens(Lens lens);

// 0..1 for the non-lineage lenses (clamped).
float lens_value(Lens lens, const SimState& state, size_t i, uint64_t tick, const ForceParams& forces);

// Shared dark -> bright ramp for every non-lineage lens.
Rgb lens_gradient(float t);

Rgb cell_colour(Lens lens, const SimState& state, size_t i, uint64_t tick, const ForceParams& forces);

// One cell as a quad for the batched renderer: top-left corner + side, the lens colour,
// and energy packed into a byte (the shader reads it as alpha for the pulse).
struct CellQuad {
    float x, y, size;
    Rgb colour;
    uint8_t energy_byte;
};

// Rebuilds `out` (replaces its contents) with one quad per cell.
void build_cell_quads(const SimState& state, Lens lens, uint64_t tick, const ForceParams& forces, std::vector<CellQuad>& out);

// Surface water colour from the raw sun curve (-1..1): deep blue night, warm at
// sunrise/sunset (raw ~ 0), blue at noon.
Rgb water_tint(float raw_sun);
