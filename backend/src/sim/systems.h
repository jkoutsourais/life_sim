#pragma once
#include <random>

#include "mutation.h"
#include "profile.h"
#include "sim_state.h"

struct ForceParams {
    float thrust_scale = 300.f;
    float drag_coefficient = 0.5f;   // Stokes-like: drag = drag_coefficient * radius
    float motility_cost_rate = 1.25e-4f;   // energy per unit of commanded thrust per second (full thrust ~5x upkeep)
};

struct MetabolismParams {
    float photo_rate = 0.10f;     // energy/s at output 1, capacity 1, full light (~12x idle upkeep)
    float photo_upkeep = 0.01f;   // energy/s for keeping photosynthesis switched on, per unit output
    float energy_max = 1.f;       // stores are full here
    float cost_per_internal_gene = 1e-4f;   // energy/s per active free-internal gene ("brain size" cost)
    float cost_per_connection = 2e-5f;      // energy/s per active connection
};

struct ReproductionParams {
    float divide_energy_min = 0.6f;   // can't divide below this
    float division_cost = 0.05f;      // paid before the split: (energy - cost) / 2 each
    size_t population_cap = 20000;    // TEMPORARY until step 4 makes space limiting
    float hue_drift_sigma = 0.015f;   // lineage colour drift per division (fraction of the colour wheel)
};

void init_cells(SimState& state, std::mt19937& generator, int num_cells, float world_height, float world_width, float radius_max, float dt, const GenomeParams& genome_params);
size_t add_cell(SimState& state, uint64_t tick);
void set_genome(SimState& state, size_t index, const Genome& genome);   // keeps genome + compiled grn in sync
void print_cells(SimState& state);
void accumulate_forces(SimState& state, const ForceParams& forces, float dt);
void update_physics(SimState& state, float dt, const ForceParams& forces);
void resolve_world_bounds(SimState& state, float world_height, float world_width);
void remove_cell(SimState& state, size_t index_to_remove);
void remove_dead_cells(SimState& state);
void apply_energy_upkeep(SimState& state, float upkeep_rate, const MetabolismParams& metabolism, float dt);
void apply_division(SimState& state, const ReproductionParams& repro, const MutationParams& mutation, uint64_t seed, uint64_t tick, float dt);
float depth_light_at_y(float y, float world_height, float min_depth_light);
void update_cell_light(SimState& state, float sun_intensity, float world_height, float min_depth_light);
void apply_photosynthesis(SimState& state, const MetabolismParams& metabolism, float dt);
void update_grn(SimState& state, float world_height, float dt, TickProfile* prof = nullptr);   // prof: optional sub-part timings
