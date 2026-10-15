#pragma once
#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstdint>
#include <random>

#include <Eigen/Dense>


const int max_genome_size = 40;

// --------- SLOT DEFINITION --------- //
// Fixed blocks so new senses/channels claim a reserved slot instead of shifting
// every index after them (ROADMAP §2 "inputs grow additively").

// Inputs — clamped from the world each tick. Unused reserved slots stay at 0.
const int INPUT_START = 0, INPUT_COUNT = 8;
const int LIGHT = 0, ENERGY = 1, DEPTH = 2;

// Outputs — read as phenotype. Unused reserved slots are node-inactive.
const int OUTPUT_START = INPUT_START + INPUT_COUNT, OUTPUT_COUNT = 16;
const int MOTILITY_X = 8, MOTILITY_X_NEG = 9, MOTILITY_Y = 10, MOTILITY_Y_NEG = 11,
          PHOTOSYNTHESIS = 12, DIVIDE = 13, MATE = 14, RESPIRATION = 15, PHAGOCYTOSIS = 16;
const int OUTPUT_USED_END = PHAGOCYTOSIS + 1;

// Positional identity (ROADMAP §3.12) — reserved, dormant until step 11.
const int POS_ID_START = OUTPUT_START + OUTPUT_COUNT, POS_ID_COUNT = 4;

// Free internal pool — evolution switches these on/off.
const int INTERNAL_START = POS_ID_START + POS_ID_COUNT;
const int INTERNAL_COUNT = max_genome_size - INTERNAL_START;

static_assert(OUTPUT_USED_END <= OUTPUT_START + OUTPUT_COUNT, "used outputs overflow the output block");
static_assert(INTERNAL_COUNT > 0, "no free internal slots left");

inline int conn_index(int row, int col) { return row * max_genome_size + col; }

// --------- GENOME DEFINITION --------- //
struct Genome {
    // heritable
    Eigen::Matrix<float, max_genome_size, max_genome_size> W;   // W(i,j) = arrow from j into i
    std::array<float, max_genome_size> bias;
    std::array<float, max_genome_size> tau;
    std::bitset<max_genome_size * max_genome_size> conn_active;
    std::bitset<max_genome_size> node_active;
    std::array<uint32_t, max_genome_size> gene_id;
    float photo_capacity;   // structural channel: how good this lineage *can* be at photosynthesis (0..1)

    // derived — rebuilt by rebuild_derived() whenever the heritable part changes
    Eigen::Matrix<float, max_genome_size, max_genome_size> W_active;   // W with inactive conns/nodes zeroed
    std::array<float, max_genome_size> inv_sqrt_fan_in;
};

struct GenomeParams {
    float weight_init = 1.f;            // W ~ U(-weight_init, weight_init)
    float bias_init = 0.5f;             // bias ~ U(-bias_init, bias_init)
    float tau_max = 30.f;               // seconds; tau ~ log-uniform [dt, tau_max]
    int initial_internal_active = 2;    // free internal genes switched on at birth
    float initial_conn_prob = 0.25f;    // chance each eligible connection starts active
    float photo_capacity_min = 0.5f;    // photo_capacity ~ U(min, max) at init
    float photo_capacity_max = 1.f;
};

// --------- DERIVED DATA --------- //
inline void rebuild_derived(Genome& g) {
    for (int row = 0; row < max_genome_size; ++row) {
        int fan_in = 0;
        for (int col = 0; col < max_genome_size; ++col) {
            const bool on = g.conn_active[conn_index(row, col)] && g.node_active[row] && g.node_active[col];
            g.W_active(row, col) = on ? g.W(row, col) : 0.f;
            if (on) ++fan_in;
        }
        g.inv_sqrt_fan_in[row] = 1.f / std::sqrt(static_cast<float>(std::max(fan_in, 1)));
    }
}

// --------- GENOME INITIALIZATION --------- //
inline Genome make_genome(std::mt19937& generator, float dt, const GenomeParams& params) {
    std::uniform_real_distribution<float> dist_w(-params.weight_init, params.weight_init);
    std::uniform_real_distribution<float> dist_bias(-params.bias_init, params.bias_init);
    std::uniform_real_distribution<float> dist_log_tau(std::log(dt), std::log(std::max(params.tau_max, dt)));
    std::uniform_real_distribution<float> dist_unit(0.f, 1.f);

    Genome g;

    // nodes: used inputs + used outputs + a few free internal genes
    g.node_active.reset();
    for (int j = LIGHT; j <= DEPTH; ++j) g.node_active.set(j);
    for (int j = OUTPUT_START; j < OUTPUT_USED_END; ++j) g.node_active.set(j);
    for (int k = 0; k < std::min(params.initial_internal_active, INTERNAL_COUNT); ++k) {
        g.node_active.set(INTERNAL_START + k);
    }

    // weights everywhere (dormant ones become live if a connection is switched on later)
    for (int row = 0; row < max_genome_size; ++row) {
        for (int col = 0; col < max_genome_size; ++col) {
            g.W(row, col) = dist_w(generator);
        }
    }

    // sparse connections between active genes; never into inputs (they're clamped)
    g.conn_active.reset();
    for (int row = OUTPUT_START; row < max_genome_size; ++row) {
        if (!g.node_active[row]) continue;
        for (int col = 0; col < max_genome_size; ++col) {
            if (g.node_active[col] && dist_unit(generator) < params.initial_conn_prob) {
                g.conn_active.set(conn_index(row, col));
            }
        }
    }

    for (int j = 0; j < max_genome_size; ++j) {
        g.bias[j] = dist_bias(generator);
        g.tau[j] = std::max(std::exp(dist_log_tau(generator)), dt);
        g.gene_id[j] = static_cast<uint32_t>(j);
    }

    std::uniform_real_distribution<float> dist_capacity(params.photo_capacity_min, params.photo_capacity_max);
    g.photo_capacity = dist_capacity(generator);

    rebuild_derived(g);
    return g;
}
