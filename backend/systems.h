#pragma once
#include <random>

#include "sim_state.h"


void init_cells(SimState& state, std::mt19937& generator, int num_cells);
void print_cells(SimState& state);
void update_physics(SimState& state, float dt);