#include "simulation.h"
#include "systems.h"

Simulation::Simulation(int cell_count, uint32_t seed) : rng(seed)
{
    init_cells(state, rng, cell_count, world_height, world_width, cell_radius_max);
}

void Simulation::step()
{   
    update_physics(state, dt);
    resolve_world_bounds(state, world_height, world_width, wall_restitution);
}