#pragma once
#include <random>

#include "sim_state.h"

void init_cells(SimState& state, std::mt19937& generator, int num_cells, float world_height, float world_width, float radius_max);
void print_cells(SimState& state);
void update_physics(SimState& state, float dt);
void resolve_world_bounds(SimState& state, float world_height, float world_width, float restitution = 1.f);