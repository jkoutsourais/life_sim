#pragma once
#include <vector>
#include <cstdint>

struct SimState {
    std::vector<float> x, y, vx, vy, ax, ay, mass, radius, view_distance;
    std::vector<uint8_t> r, g, b;
};