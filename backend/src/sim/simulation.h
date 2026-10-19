#pragma once

#include <cstdint>
#include <functional>
#include <random>

#include "profile.h"
#include "sim_state.h"
#include "systems.h"


class Simulation{
    public:
        SimState state;
        float dt = 1.0f / 60.f;
        uint64_t seed;
        std::mt19937 rng;   // init / serial fallback only — per-cell randomness uses CellRng (rng.h)
        float world_width = 2560.f;
        float world_height = 1440.f;
        float cell_radius_max = 20.f;
        ForceParams force_params;
        GenomeParams genome_params;
        MetabolismParams metabolism;
        ReproductionParams reproduction;
        MutationParams mutation;
        bool paused = false;
        float time_scale = 1.f;
        uint64_t tick = 0;
        float day_period = 60.f;
        float upkeep_rate = 1.566e-4f;   // base energy per tick (tuned 2026-10-18; was dt / (2 * day_period))
        float sun_intensity = 0;
        float raw_sun = 0;   // sin of the day cycle, -1..1 (night < 0); the renderer's water tint reads it
        float min_depth_light = 0.2f;
        float min_sun_intensity = 0.5f;
        bool profiling = true;   // in-app timings; Tracy zones are controlled at build time
        TickProfile profile;     // written by tick_once, read by the panel — never by the sim
        SpatialHash hash;        // scratch: rebuilt at the start of every tick
        float shade_strength = 0.2654f; // how much each cell's width above dims the light below (tuned)
        ScalarField presence;           // demo field: where cells are (diffuses, fades over ~10 s)
        float presence_rate = 1.f;      // amount each cell deposits per second
        ScalarField co2, o2;            // gases: background 1.0, diffuse, relax back over ~20 s


        explicit Simulation(int cell_count, uint32_t seed);
        Simulation(int cell_count, uint32_t seed, float world_width, float world_height);

        // real-time: advances by dt * time_scale. after_tick (optional) runs after every tick —
        // observers like the inspector use it; it must only read state.
        void step(float& sim_accumulator, const std::function<void()>& after_tick = {});
        void tick_once();                    // exactly one tick, ignores paused/time_scale
};
