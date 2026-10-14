#include <algorithm>
#include <cmath>

#include "simulation.h"
#include "systems.h"



Simulation::Simulation(int cell_count, uint32_t seed) : seed(seed), rng(seed)
{
    init_cells(state, rng, cell_count, world_height, world_width, cell_radius_max, dt, genome_params);
}

void Simulation::step(float& sim_accumulator)
{
    if (paused) return;

    sim_accumulator += dt * time_scale;
    while (sim_accumulator >= dt) {
        tick_once();
        sim_accumulator -= dt;
    }
}

void Simulation::tick_once()
{
    float t = static_cast<float>(tick) * dt;

    const float raw_sun = std::sin((2.f * 3.14159265f * t) / day_period);
    sun_intensity = min_sun_intensity
        + (1.f - min_sun_intensity) * std::max(0.f, raw_sun);


    update_cell_light(state, sun_intensity, world_height, min_depth_light);
    update_grn(state, world_height, dt);
    apply_energy_upkeep(state, upkeep_rate);
    update_physics(state, dt, force_params);
    resolve_world_bounds(state, world_height, world_width);
    remove_dead_cells(state);

    ++tick;
}
