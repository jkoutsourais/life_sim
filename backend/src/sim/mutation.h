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
    float p_flip_sex = 0.02f;           // so a one-sex lineage can regain the other
};

// Sexual recombination (roadmap §3.11), aligned by gene ID: a slot whose gene is active
// in both parents with the same ID comes from a random parent (its bias, tau, incoming
// weights + connection bits); anything else (active in one only, or different IDs) comes
// from the fitter parent. photo_capacity from a random parent; sex 50/50.
// Returns a genome with derived data rebuilt; mutate it afterwards as usual.
Genome crossover(const Genome& a, const Genome& b, bool a_is_fitter, CellRng& rng);

// Mutates `g` in place and leaves its derived data rebuilt (call set_genome after, to
// refresh the compact form). A newly activated internal gene takes next_gene_id, which
// then advances — ids are never reused.
void mutate_genome(Genome& g, CellRng& rng, const MutationParams& p, float dt, uint64_t& next_gene_id);
