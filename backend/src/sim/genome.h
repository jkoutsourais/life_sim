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
const int LIGHT = 0, ENERGY = 1, DEPTH = 2, CROWDING = 3;
const int INPUT_USED_END = CROWDING + 1;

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
// Cold, heritable source of truth: dense so mutation/crossover stay simple and every
// dormant weight is remembered. Only read at birth, mutation and inspection — the
// per-tick systems read the CompactGrn compiled from it (below).
struct Genome {
    // heritable
    Eigen::Matrix<float, max_genome_size, max_genome_size> W;   // W(i,j) = arrow from j into i
    std::array<float, max_genome_size> bias;
    std::array<float, max_genome_size> tau;
    std::bitset<max_genome_size * max_genome_size> conn_active;
    std::bitset<max_genome_size> node_active;
    std::array<uint32_t, max_genome_size> gene_id;
    float photo_capacity;   // structural channel: how good this lineage *can* be at photosynthesis (0..1)
    uint8_t sex;            // structural channel: mating type, 0 or 1; only opposite sexes mate

    // derived — rebuilt by rebuild_derived() whenever the heritable part changes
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
            if (g.conn_active[conn_index(row, col)] && g.node_active[row] && g.node_active[col]) ++fan_in;
        }
        g.inv_sqrt_fan_in[row] = 1.f / std::sqrt(static_cast<float>(std::max(fan_in, 1)));
    }
}

// --------- COMPACT GRN (hot, per-tick) --------- //
// Everything a tick needs, small enough to stay in cache: the active connections as a
// short list plus per-gene constants. Compiled from the Genome by compile_grn whenever
// a cell gets a genome (set_genome). A genome with more than max_compact_edges active
// connections sets `overflow`, and that cell's GRN falls back to the dense genome.
const int max_compact_edges = 128;
static_assert(max_genome_size <= 64, "node_mask is a uint64_t");

struct CompactGrn {
    uint64_t node_mask;                          // bit g set = gene g active
    int edge_count;                              // edges stored below (<= max_compact_edges)
    int conn_count;                              // all active connections, even past the cap (brain cost)
    int internal_count;                          // active free-internal genes (brain cost)
    bool overflow;
    float photo_capacity;
    uint8_t sex;
    std::array<float, max_genome_size> bias;
    std::array<float, max_genome_size> rate;     // 1 / tau
    std::array<float, max_genome_size> inv_sqrt_fan_in;
    std::array<uint8_t, max_compact_edges> to, from;
    std::array<float, max_compact_edges> w;
};

inline CompactGrn compile_grn(const Genome& g) {
    CompactGrn c{};
    for (int j = 0; j < max_genome_size; ++j) {
        if (g.node_active[j]) c.node_mask |= 1ull << j;
        c.bias[j] = g.bias[j];
        c.rate[j] = 1.f / g.tau[j];
        c.inv_sqrt_fan_in[j] = g.inv_sqrt_fan_in[j];
    }
    c.photo_capacity = g.photo_capacity;
    c.sex = g.sex;
    for (int j = INTERNAL_START; j < max_genome_size; ++j) c.internal_count += g.node_active[j];

    // edges in (to, from) order — a fixed summation order keeps results deterministic
    for (int to = OUTPUT_START; to < max_genome_size; ++to) {
        if (!g.node_active[to]) continue;
        for (int from = 0; from < max_genome_size; ++from) {
            if (!g.conn_active[conn_index(to, from)] || !g.node_active[from]) continue;
            ++c.conn_count;
            if (c.edge_count == max_compact_edges) {
                c.overflow = true;   // keep counting conn_count, stop storing edges
                continue;
            }
            c.to[c.edge_count] = static_cast<uint8_t>(to);
            c.from[c.edge_count] = static_cast<uint8_t>(from);
            c.w[c.edge_count] = g.W(to, from);
            ++c.edge_count;
        }
    }
    return c;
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
    for (int j = INPUT_START; j < INPUT_USED_END; ++j) g.node_active.set(j);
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
    g.sex = static_cast<uint8_t>(dist_unit(generator) < 0.5f ? 0 : 1);

    rebuild_derived(g);
    return g;
}
