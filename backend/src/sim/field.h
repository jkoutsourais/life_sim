#pragma once
#include <cstdint>
#include <vector>

// --------- SCALAR FIELD (roadmap step 6) --------- //
// A quantity spread over the world on a grid: receives deposits, diffuses, decays toward
// a baseline. Grid point (i, j) stands for the square centred at ((i+.5)h, (j+.5)h).
// Walls are closed (zero flux). Deposits land in a pending buffer and only join at
// step(), so nothing in a tick reads what it's writing (invariant #4).
// The substrate for gases (step 7) and chemical signals (step 10).
struct ScalarField {
    int width = 0, height = 0;
    float cell = 1.f;          // world units per grid square
    float diffusion = 0.f;     // world units^2 / s
    float decay = 0.f;         // 1 / s, toward baseline
    float baseline = 0.f;
    float floor = -1e30f;      // values never go below this (0 for gases)
    std::vector<float> values, next, pending;

    uint64_t points_updated = 0;   // work counter (tests: cost depends on the grid, not cells)
    int last_substeps = 0;

    void init(float world_w, float world_h, float cell_size, float diffusion_rate, float decay_rate, float base);

    float& at(int i, int j) { return values[static_cast<size_t>(j) * width + i]; }
    float at(int i, int j) const { return values[static_cast<size_t>(j) * width + i]; }

    void deposit(float x, float y, float amount);   // bilinear split, clamped to the world
    float sample(float x, float y) const;           // bilinear, clamped to the world
    void step(float dt);                            // diffuse, add deposits, decay, swap
};
