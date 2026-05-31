#include <random>
#include <iostream>
#include <Eigen/Dense>

#include "sim_state.h"

void init_cells(SimState& state, std::mt19937& generator, int num_cells, float world_height, float world_width, float radius_max) {
    std::uniform_real_distribution<float> distribution_x(0, world_width-radius_max);
    std::uniform_real_distribution<float> distribution_y(0, world_height-radius_max);
    std::uniform_real_distribution<float> distribution_vx(-10, 10);
    std::uniform_real_distribution<float> distribution_vy(-10, 10);
    std::uniform_real_distribution<float> distribution_mass(0, 100);
    std::uniform_real_distribution<float> distribution_radius(radius_max/10, radius_max);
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
        std::cout << "Velocity " << i << ": (" << state.vx[i] << ", " << state.vy[i] << ")" << std::endl;
        std::cout << "Acceleration " << i << ": (" << state.ax[i] << ", " << state.ay[i] << ")" << std::endl;
        std::cout << "Mass " << i << ": " << state.mass[i] << std::endl;
        std::cout << "Radius " << i << ": " << state.radius[i] << std::endl;
        std::cout << "View Distance " << i << ": " << state.view_distance[i] << std::endl;
        std::cout << "Color " << i << ": (" << state.r[i] << ", " << state.g[i] << ", " << state.b[i] << ")" << std::endl;
    }
}



void update_physics(SimState& state, float dt) {
    EigenMapState m(state);
    if (m.n == 0) return;
    
    const float half_dt = 0.5f * dt;

    // Velocity Verlet
    m.vx.array() += m.ax.array() * half_dt;
    m.vy.array() += m.ay.array() * half_dt;
    m.x.array() += m.vx.array() * dt;
    m.y.array() += m.vy.array() * dt;

    // accumulate_forces(state) will write ax/ay here later
    m.ax.setZero();
    m.ay.setZero();

    m.vx.array() += m.ax.array() * half_dt;
    m.vy.array() += m.ay.array() * half_dt;
}


void resolve_world_bounds(SimState& state, float world_height, float world_width, float restitution) {
    EigenMapState m(state);
    if (m.n == 0) return;

    for (size_t i = 0; i < m.n; ++i) {
        const float r = state.radius[i];
        const float x_min = r, x_max = world_width - r;
        const float y_min = r, y_max = world_height - r;

        if (m.x[i] < x_min) { m.x[i] = x_min; m.vx[i] = -m.vx[i] * restitution; }
        else if (m.x[i] > x_max) { m.x[i] = x_max; m.vx[i] = -m.vx[i] * restitution; }

        if (m.y[i] < y_min) { m.y[i] = y_min; m.vy[i] = -m.vy[i] * restitution; }
        else if (m.y[i] > y_max) { m.y[i] = y_max; m.vy[i] = -m.vy[i] * restitution; }
    }
}