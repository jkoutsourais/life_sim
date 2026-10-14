#include <algorithm>
#include <random>
#include <iostream>
#include <Eigen/Dense>
#include <cmath>

#include "sim_state.h"
#include "systems.h"


// --------------------------------------------------------------------- //
// ---------------------------STATE MANAGEMENT-------------------------- //
// --------------------------------------------------------------------- //

void init_cells(SimState& state, std::mt19937& generator, int num_cells, float world_height, float world_width, float radius_max, float dt, const GenomeParams& genome_params) {
    std::uniform_real_distribution<float> distribution_x(0, world_width-radius_max);
    std::uniform_real_distribution<float> distribution_y(0, world_height-radius_max);
    std::uniform_real_distribution<float> distribution_energy(.5, 1);
    std::uniform_real_distribution<float> distribution_radius(radius_max/10, radius_max);
    std::uniform_real_distribution<float> distribution_view_distance(0, 100);
    std::uniform_int_distribution<int> distribution_r(0, 255);
    std::uniform_int_distribution<int> distribution_g(0, 255);
    std::uniform_int_distribution<int> distribution_b(0, 255);


    for (int c = 0; c < num_cells; c++) {
        const size_t i = add_cell(state);
        state.x[i] = distribution_x(generator);
        state.y[i] = distribution_y(generator);
        state.energy[i] = distribution_energy(generator);
        state.radius[i] = distribution_radius(generator);
        state.view_distance[i] = distribution_view_distance(generator);
        state.r[i] = static_cast<uint8_t>(distribution_r(generator));
        state.g[i] = static_cast<uint8_t>(distribution_g(generator));
        state.b[i] = static_cast<uint8_t>(distribution_b(generator));
        state.genome[i] = make_genome(generator, dt, genome_params);
    }
}


// Appends one cell with every field default-initialized (zeros; expression born fresh).
size_t add_cell(SimState& state) {
    for_each_field(state, [](auto& field) { field.emplace_back(); });
    const size_t i = state.x.size() - 1;
    state.alive[i] = 1;
    state.cell_id[i] = state.next_cell_id++;
    return i;
}


void print_cells(SimState& state) {
    for (size_t i = 0; i < state.x.size(); i++) {
        std::cout << "Cell " << state.cell_id[i] << std::endl;
        std::cout << "Position " << i << ": (" << state.x[i] << ", " << state.y[i] << ")" << std::endl;
        std::cout << "Velocity " << i << ": (" << state.vx[i] << ", " << state.vy[i] << ")" << std::endl;
        std::cout << "Radius " << i << ": " << state.radius[i] << std::endl;
        std::cout << "View Distance " << i << ": " << state.view_distance[i] << std::endl;
        std::cout << "Color " << i << ": (" << +state.r[i] << ", " << +state.g[i] << ", " << +state.b[i] << ")" << std::endl;
        std::cout << "Energy " << i << ": " << state.energy[i] << std::endl;
    }
}


// Swap-and-pop one cell: the last cell moves into the gap. O(1), changes index order.
// Systems mark alive = 0 instead of calling this mid-tick; remove_dead_cells does it.
void remove_cell(SimState& state, size_t index_to_remove) {
    const size_t last_index = state.x.size() - 1;
    for_each_field(state, [&](auto& field) {
        field[index_to_remove] = std::move(field[last_index]);
        field.pop_back();
    });
}


// End-of-tick removal, O(deaths). Walks backwards so the cell swapped into a gap
// came from further back and was already checked (it's alive).
void remove_dead_cells(SimState& state) {
    for (size_t i = state.x.size(); i > 0;) {
        --i;
        if (!state.alive[i]) {
            remove_cell(state, i);
        }
    }
}



// --------------------------------------------------------------------- //
// ---------------------- PHYSICS & GENOME UPDATES --------------------- //
// --------------------------------------------------------------------- //

// Overdamped (low Reynolds number) motion: a cell in water has no meaningful
// momentum, so velocity is force / drag each tick and stops when thrust stops.
void update_physics(SimState& state, float dt, const ForceParams& forces) {
    EigenMapState m(state);
    if (m.n == 0) return;

    // (1) forces -> velocity
    accumulate_forces(state, forces);

    // (2) drift to the new position
    m.x.array() += m.vx.array() * dt;
    m.y.array() += m.vy.array() * dt;
}


void resolve_world_bounds(SimState& state, float world_height, float world_width) {
    const size_t n = state.x.size();
    if (n == 0) return;

    for (size_t i = 0; i < n; ++i) {
        const float r = state.radius[i];
        const float x_min = r, x_max = world_width - r;
        const float y_min = r, y_max = world_height - r;

        if (state.x[i] < x_min) { state.x[i] = x_min; state.vx[i] = 0.f; }
        else if (state.x[i] > x_max) { state.x[i] = x_max; state.vx[i] = 0.f; }

        if (state.y[i] < y_min) { state.y[i] = y_min; state.vy[i] = 0.f; }
        else if (state.y[i] > y_max) { state.y[i] = y_max; state.vy[i] = 0.f; }
    }
}


float depth_light_at_y(float y, float world_height, float min_depth_light) {
    const float t = (world_height - y) / world_height;
    return min_depth_light + (1.f - min_depth_light) * t;
}

void update_cell_light(SimState& state, float sun_intensity, float world_height, float min_depth_light) {
    const size_t n = state.x.size();
    if (n == 0) return;

    for (size_t i = 0; i < n; ++i) {
        state.current_sun_intensity[i] =
            sun_intensity * depth_light_at_y(state.y[i], world_height, min_depth_light);
    }
}



// Marks starved cells dead; remove_dead_cells removes them at the end of the tick.
void apply_energy_upkeep(SimState& state, float upkeep_rate) {
    const size_t n = state.energy.size();
    if (n == 0) return;

    Eigen::Map<Eigen::VectorXf>(state.energy.data(), n).array() -= upkeep_rate;

    for (size_t i = 0; i < n; ++i) {
        if (state.energy[i] < 0) {
            state.alive[i] = 0;
        }
    }
}

void update_grn(SimState& state, float world_height, float dt) {
    const size_t n = state.x.size();
    if (n == 0) return;

    using Vec = Eigen::Matrix<float, max_genome_size, 1>;

    for (size_t i = 0; i < n; ++i) {
        // Current input sense state, normalized to ~0..1
        state.expr[i][LIGHT] = state.current_sun_intensity[i];
        state.expr[i][ENERGY] = std::clamp(state.energy[i], 0.f, 1.f);
        state.expr[i][DEPTH] = state.y[i] / world_height;

        // Calculate biased, weighted sum over active connections only
        const Genome& g = state.genome[i];
        Eigen::Map<const Vec> expr_vec(state.expr[i].data());
        Eigen::Map<const Vec> bias_vec(g.bias.data());
        Vec total = g.W_active * expr_vec + bias_vec;

        // starting with non input genes, squash weighted sum to [0,1], add leakage
        for (int g_idx = OUTPUT_START; g_idx < max_genome_size; ++g_idx) {
            if (!g.node_active[g_idx]) {
                state.expr_next[i][g_idx] = 0.f;
                continue;
            }

            //sigmoid
            float target = 1.0f / (1.0f + std::exp(-total[g_idx] * g.inv_sqrt_fan_in[g_idx]));

            // leak
            float leak = dt / g.tau[g_idx];

            // next calc
            state.expr_next[i][g_idx] = state.expr[i][g_idx] + leak * (target - state.expr[i][g_idx]);
        }

        // copy clamped inputs straight across so they survive the swap
        for (int g_idx = INPUT_START; g_idx < INPUT_START + INPUT_COUNT; ++g_idx) {
            state.expr_next[i][g_idx] = state.expr[i][g_idx];
        }

        // swap
        state.expr[i] = state.expr_next[i];

    }

}

void accumulate_forces(SimState& state, const ForceParams& forces) {
    const size_t n = state.x.size();
    for (size_t i = 0; i < n; ++i) {
        float fx = 0.f;
        float fy = 0.f;

        fx += (state.expr[i][MOTILITY_X] - state.expr[i][MOTILITY_X_NEG]) * forces.thrust_scale;
        fy += (state.expr[i][MOTILITY_Y] - state.expr[i][MOTILITY_Y_NEG]) * forces.thrust_scale;

        // (future) soft repulsion, bond springs add their terms here

        const float drag = forces.drag_coefficient * state.radius[i];
        state.vx[i] = fx / drag;
        state.vy[i] = fy / drag;
    }
}
