#include <random>
#include <iostream>
#include <Eigen/Dense>

#include "sim_state.h"


void init_cells(SimState& state, std::mt19937& generator, int num_cells) {
    std::uniform_real_distribution<float> distribution_x(0, 100);
    std::uniform_real_distribution<float> distribution_y(0, 100);
    std::uniform_real_distribution<float> distribution_vx(-10, 10);
    std::uniform_real_distribution<float> distribution_vy(-10, 10);
    std::uniform_real_distribution<float> distribution_mass(0, 100);
    std::uniform_real_distribution<float> distribution_radius(0, 10);
    std::uniform_real_distribution<float> distribution_view_distance(0, 100);
    std::uniform_int_distribution<int> distribution_r(0, 255);
    std::uniform_int_distribution<int> distribution_g(0, 255);
    std::uniform_int_distribution<int> distribution_b(0, 255);


    for (int i = 0; i < num_cells; i++) {
        state.x.push_back(distribution_x(generator));
        state.y.push_back(distribution_y(generator));
        state.vx.push_back(distribution_vx(generator));
        state.vy.push_back(distribution_vy(generator));
        state.ax.push_back(0.f);
        state.ay.push_back(0.f);
        state.mass.push_back(distribution_mass(generator));
        state.radius.push_back(distribution_radius(generator));
        state.view_distance.push_back(distribution_view_distance(generator));
        state.r.push_back(distribution_r(generator));
        state.g.push_back(distribution_g(generator));
        state.b.push_back(distribution_b(generator));
    }
}


void print_cells(SimState& state) {
    for (size_t i = 0; i < state.x.size(); i++) {
        std::cout << "Position " << i << ": (" << state.x[i] << ", " << state.y[i] << ")" << std::endl;
    }
}



void update_physics(SimState& state, float dt) {
    const size_t n = state.x.size();
    if (n == 0) return;

    Eigen::Map<Eigen::VectorXf> x(state.x.data(), n);
    Eigen::Map<Eigen::VectorXf> y(state.y.data(), n);
    Eigen::Map<Eigen::VectorXf> vx(state.vx.data(), n);
    Eigen::Map<Eigen::VectorXf> vy(state.vy.data(), n);
    Eigen::Map<Eigen::VectorXf> ax(state.ax.data(), n);
    Eigen::Map<Eigen::VectorXf> ay(state.ay.data(), n);
    
    const float half_dt = 0.5f * dt;

    // Velocity Verlet: v += 0.5*a*dt; x += v*dt; recompute a; v += 0.5*a*dt
    vx.array() += ax.array() * half_dt;
    vy.array() += ay.array() * half_dt;
    x.array() += vx.array() * dt;
    y.array() += vy.array() * dt;

    // accumulate_forces(state) will write ax/ay here later
    ax.setZero();
    ay.setZero();

    vx.array() += ax.array() * half_dt;
    vy.array() += ay.array() * half_dt;
}