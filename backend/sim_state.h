#pragma once
#include <vector>
#include <cstdint>
#include <Eigen/Dense>

struct SimState {
    std::vector<float> x, y, vx, vy, ax, ay, mass, radius, view_distance;
    std::vector<uint8_t> r, g, b;
};

struct EigenMapState {
    const size_t n;
    Eigen::Map<Eigen::VectorXf> x, y, vx, vy, ax, ay;

    EigenMapState(SimState& s)
        : n(s.x.size()),
          x(s.x.data(), n),
          y(s.y.data(), n),
          vx(s.vx.data(), n),
          vy(s.vy.data(), n),
          ax(s.ax.data(), n),
          ay(s.ay.data(), n)
    {}
};  