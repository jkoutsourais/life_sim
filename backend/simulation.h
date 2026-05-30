#pragma once

#include <random>

#include "sim_state.h"


class Simulation{
    public: 
        SimState state;
        float dt = 1.0f / 60.f;
        std::mt19937 rng;
        float world_width = 720.f;
        float world_height = 1280.f;
        float wall_restitution = 1.f;
        float cell_radius_max = 1.f;

        explicit Simulation(int cell_count, uint32_t seed);

        void step();
};
