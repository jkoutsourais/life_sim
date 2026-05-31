#pragma once

#include <cstdint>
#include <random>

#include "sim_state.h"


class Simulation{
    public: 
        SimState state;
        float dt = 1.0f / 60.f;
        std::mt19937 rng;
        float world_width = 1280.f;
        float world_height = 720.f;
        float wall_restitution = 1.f;
        float cell_radius_max = 20.f;
        bool paused = false;
        float time_scale = 1.f;
        uint64_t tick = 0;
        

        explicit Simulation(int cell_count, uint32_t seed);

        void step(float& sim_accumulator);
};
