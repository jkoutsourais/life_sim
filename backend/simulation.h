#pragma once

#include <random>

#include "sim_state.h"
#include "systems.h"


class Simulation{
    public: 
        SimState state;
        float dt = 1.0f;
        std::mt19937 rng;

        explicit Simulation(int cell_count, uint32_t seed);

        void step();
};
