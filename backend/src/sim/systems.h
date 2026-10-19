#pragma once
#include <random>

#include "mutation.h"
#include "profile.h"
#include "sim_state.h"
#include "spatial_hash.h"
#include "field.h"

struct ForceParams {
    float thrust_scale = 300.f;
    float drag_coefficient = 0.5f;   // Stokes-like: drag = drag_coefficient * radius
    float repulsion_stiffness = 15.f;   // force per unit of overlap (two overlapped cells part in ~0.5 s)
    float motility_cost_rate = 1.25e-4f;   // energy per unit of commanded thrust per second (full thrust ~5x upkeep)
};

struct MetabolismParams {
    float photo_rate = 0.1264f;   // energy/s at output 1, capacity 1, full light, radius = size_ref (tuned 2026-10-18)
    float photo_upkeep = 0.01f;   // energy/s for keeping photosynthesis switched on, per unit output
    float energy_max = 1.f;       // stores are full here
    float size_ref = 10.08f;      // photosynthesis x (r / ref) [width]; base upkeep x (r / ref)^2 [area]
    float gas_half_saturation = 0.5f;  // K in f(gas) = gas(1+K)/(gas+K): f(background 1) = 1, f(0) = 0
    float gas_per_energy = 0.6f;       // gas drawn/released per unit of energy gained or saved
    float respiration_saving = 0.5f;   // fraction of base upkeep respiration can save, with O2 at background
    float cost_per_internal_gene = 1e-4f;   // energy/s per active free-internal gene ("brain size" cost)
    float cost_per_connection = 2e-5f;      // energy/s per active connection
    float feed_rate = 0.05379f;      // energy/s drained from each touching prey at phagocytosis output 1 (tuned)
    float feed_efficiency = 0.5976f;  // fraction of the drained energy the eater keeps
    float feed_upkeep = 0.01f;       // energy/s for keeping phagocytosis switched on, per unit output
    // size advantage: drain x clamp((r_eater/r_prey - start) / (full - start), 0, 1);
    // start == full is a hard step (default: prey must be < 0.9x the eater's radius)
    float feed_ratio_start = 1.241f;   // tuned: no drain below 1.24x the prey's radius,
    float feed_ratio_full = 1.607f;    //        full drain from 1.61x
    float feed_reach = 1.f;          // contact slack: cells resting just touching can still feed
};

struct ReproductionParams {
    float divide_energy_min = 0.6f;   // can't divide below this
    float division_cost = 0.05f;      // paid before the split: (energy - cost) / 2 each
    size_t population_cap = 250000;   // safety cap only (RAM); space and light limit the population
    float hue_drift_sigma = 0.015f;   // lineage colour drift per division (fraction of the colour wheel)
    float mate_energy_min = 0.4447f;  // both parents need at least this (below division's: sex gets a chance)
    float mating_cost = 0.05f;        // each parent pays this first
    float mating_share = 0.3215f;     // then gives this fraction of what's left to the offspring
    float defer_division_for_mate = 1.f;   // 1: a cell whose mate > divide output waits while a partner touches
    float radius_log_sigma = 0.0578f;   // size drift per birth: radius *= exp(sigma * N)
    float radius_min = 2.f;
    float radius_max = 20.f;          // must not exceed the spatial-hash bucket radius (cell_radius_max)
};

void init_cells(SimState& state, std::mt19937& generator, int num_cells, float world_height, float world_width, float radius_max, float dt, const GenomeParams& genome_params);
size_t add_cell(SimState& state, uint64_t tick);
void set_genome(SimState& state, size_t index, const Genome& genome);
void set_primary_parent(SimState& state, size_t child_index, uint64_t parent_id);   // birth registry   // keeps genome + compiled grn in sync
void print_cells(SimState& state);
void accumulate_forces(SimState& state, const ForceParams& forces, float dt, const SpatialHash* hash = nullptr);
void update_physics(SimState& state, float dt, const ForceParams& forces, const SpatialHash* hash = nullptr);
void resolve_world_bounds(SimState& state, float world_height, float world_width);
void remove_cell(SimState& state, size_t index_to_remove);
void remove_dead_cells(SimState& state);
// With gas fields: respiration saves upkeep using local O2 (consumes O2, releases CO2).
void apply_energy_upkeep(SimState& state, float upkeep_rate, const MetabolismParams& metabolism, float dt,
                         ScalarField* co2 = nullptr, ScalarField* o2 = nullptr);
void apply_mating(SimState& state, const SpatialHash& hash, const ReproductionParams& repro, const MutationParams& mutation, uint64_t seed, uint64_t tick, float dt);
void apply_division(SimState& state, const ReproductionParams& repro, const MutationParams& mutation, uint64_t seed, uint64_t tick, float dt,
                    const SpatialHash* hash = nullptr);   // hash: needed for defer_division_for_mate
float size_advantage(float eater_radius, float prey_radius, const MetabolismParams& metabolism);
float depth_light_at_y(float y, float world_height, float min_depth_light);
// hash + shade_strength > 0: cells above (same grid column) dim the light reaching cells below.
void update_cell_light(SimState& state, float sun_intensity, float world_height, float min_depth_light,
                       const SpatialHash* hash = nullptr, float shade_strength = 0.f);
void compute_crowding(SimState& state, const SpatialHash& hash);
// Every cell deposits `presence_rate * dt` into the presence field, then the field steps.
void update_fields(const SimState& state, ScalarField& presence, float presence_rate, float dt);
void step_gases(ScalarField& co2, ScalarField& o2, float dt);
// With gas fields: gain is limited by local CO2 and draws CO2 / releases O2.
void apply_photosynthesis(SimState& state, const MetabolismParams& metabolism, float dt,
                          ScalarField* co2 = nullptr, ScalarField* o2 = nullptr);
float gas_limit(float level, float half_saturation);
// Phagocytosis (roadmap step 8): each cell drains energy from touching, smaller cells in
// proportion to its phagocytosis output; drains are computed from start-of-pass energies
// and scaled down per prey so several eaters can never take more than a prey has.
void apply_feeding(SimState& state, const SpatialHash& hash, const MetabolismParams& metabolism, float dt);   // saturating 0..~1+, exactly 1 at level 1
void update_grn(SimState& state, float world_height, float dt, TickProfile* prof = nullptr);   // prof: optional sub-part timings
