#pragma once
#include <cstdint>

#include "genome.h"
#include "rng.h"

// --------- MUTATION (roadmap §3.9) --------- //
// Applied to a daughter's copy of the parent genome at division.
struct MutationParams {
    // perturbation of existing values (every division)
    float weight_sigma = 0.1f;        // active connection weights
    float bias_sigma = 0.05f;         // active non-input genes
    float tau_log_sigma = 0.1f;       // tau *= exp(sigma * N), floored at dt
    float capacity_sigma = 0.02f;     // photo_capacity, clamped to 0..1

    // structural, each an independent chance per division (rarer: big jumps)
    float p_add_connection = 0.05f;
    float p_remove_connection = 0.05f;
    float p_toggle_internal = 0.02f;
};

// Mutates `g` in place and leaves its derived data rebuilt (call set_genome after, to
// refresh the compact form). A newly activated internal gene takes next_gene_id, which
// then advances — ids are never reused.
void mutate_genome(Genome& g, CellRng& rng, const MutationParams& p, float dt, uint64_t& next_gene_id);
