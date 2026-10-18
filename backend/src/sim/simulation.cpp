#include <algorithm>
#include <cmath>

#include "simulation.h"
#include "systems.h"



// Gases: same grid as presence; background 1.0, relax back at 0.05/s (exchange with the
// wider water), never negative.
static void init_gases(Simulation& sim) {
    sim.co2.init(sim.world_width, sim.world_height, 20.f, 300.f, 0.05f, 1.f);
    sim.o2.init(sim.world_width, sim.world_height, 20.f, 300.f, 0.05f, 1.f);
    sim.co2.floor = 0.f;
    sim.o2.floor = 0.f;
}

Simulation::Simulation(int cell_count, uint32_t seed) : seed(seed), rng(seed)
{
    presence.init(world_width, world_height, 20.f, 200.f, 0.1f, 0.f);
    init_gases(*this);
    init_cells(state, rng, cell_count, world_height, world_width, cell_radius_max, dt, genome_params);
}

Simulation::Simulation(int cell_count, uint32_t seed, float world_w, float world_h) : seed(seed), rng(seed)
{
    world_width = world_w;
    world_height = world_h;
    presence.init(world_width, world_height, 20.f, 200.f, 0.1f, 0.f);
    init_gases(*this);
    init_cells(state, rng, cell_count, world_height, world_width, cell_radius_max, dt, genome_params);
}

void Simulation::step(float& sim_accumulator, const std::function<void()>& after_tick)
{
    if (paused) return;

    sim_accumulator += dt * time_scale;
    while (sim_accumulator >= dt) {
        tick_once();
        if (after_tick) after_tick();
        sim_accumulator -= dt;
    }
}

void Simulation::tick_once()
{
    LIFE_SIM_ZONE("tick");
    const ProfileClock::time_point tick_start = ProfileClock::now();
    TickProfile* prof = profiling ? &profile : nullptr;
    if (prof) prof->begin_tick();

    float t = static_cast<float>(tick) * dt;

    raw_sun = std::sin((2.f * 3.14159265f * t) / day_period);
    sun_intensity = min_sun_intensity
        + (1.f - min_sun_intensity) * std::max(0.f, raw_sun);


    { PROFILE_SYSTEM(prof, SYS_HASH, "build_spatial_hash");
      build_spatial_hash(hash, state, world_width, world_height, 2.f * cell_radius_max); }
    { PROFILE_SYSTEM(prof, SYS_CROWDING, "compute_crowding");
      compute_crowding(state, hash); }
    { PROFILE_SYSTEM(prof, SYS_LIGHT, "update_cell_light");
      update_cell_light(state, sun_intensity, world_height, min_depth_light, &hash, shade_strength); }
    { PROFILE_SYSTEM(prof, SYS_GRN, "update_grn");
      update_grn(state, world_height, dt, prof); }
    { PROFILE_SYSTEM(prof, SYS_PHOTO, "apply_photosynthesis");
      apply_photosynthesis(state, metabolism, dt, &co2, &o2); }
    { PROFILE_SYSTEM(prof, SYS_FEED, "apply_feeding");   // contact from this tick's hash, before anything moves
      apply_feeding(state, hash, metabolism, dt); }
    { PROFILE_SYSTEM(prof, SYS_PHYSICS, "update_physics");   // includes movement cost
      update_physics(state, dt, force_params, &hash); }
    { PROFILE_SYSTEM(prof, SYS_FIELDS, "update_fields");
      update_fields(state, presence, presence_rate, dt);
      step_gases(co2, o2, dt); }
    { PROFILE_SYSTEM(prof, SYS_UPKEEP, "apply_energy_upkeep");   // after physics: one death check sees both costs
      apply_energy_upkeep(state, upkeep_rate, metabolism, dt, &co2, &o2); }
    { PROFILE_SYSTEM(prof, SYS_DIVIDE, "apply_division");   // after the death check: only the living divide
      apply_division(state, reproduction, mutation, seed, tick, dt, &hash); }
    { PROFILE_SYSTEM(prof, SYS_MATE, "apply_mating");   // after division: a cell reproduces at most once per tick
      apply_mating(state, hash, reproduction, mutation, seed, tick, dt); }
    { PROFILE_SYSTEM(prof, SYS_BOUNDS, "resolve_world_bounds");
      resolve_world_bounds(state, world_height, world_width); }
    { PROFILE_SYSTEM(prof, SYS_REMOVE_DEAD, "remove_dead_cells");
      remove_dead_cells(state); }

    if (prof) prof->end_tick(ms_since(tick_start), state.x.size());
    ++tick;
}
