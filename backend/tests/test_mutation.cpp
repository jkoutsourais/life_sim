#include <gtest/gtest.h>
#include <cmath>
#include <random>
#include <set>

#include "mutation.h"
#include "test_helpers.h"

namespace {

const float dt = 1.f / 60.f;

Genome random_genome(uint32_t seed) {
    std::mt19937 gen(seed);
    return make_genome(gen, dt, GenomeParams{});
}

int active_connections(const Genome& g) {
    int n = 0;
    for (int to = 0; to < max_genome_size; ++to) {
        for (int from = 0; from < max_genome_size; ++from) {
            n += g.conn_active[conn_index(to, from)] && g.node_active[to] && g.node_active[from];
        }
    }
    return n;
}

int active_internal(const Genome& g) {
    int n = 0;
    for (int j = INTERNAL_START; j < max_genome_size; ++j) n += g.node_active[j];
    return n;
}

}

TEST(Mutation, NudgesAreSmallAndCentred) {
    const MutationParams p;
    double sum = 0.0, sum2 = 0.0;
    int n = 0;
    uint64_t next_id = max_genome_size;
    for (uint64_t trial = 0; trial < 300; ++trial) {
        const Genome before = random_genome(1);
        Genome after = before;
        CellRng rng(1, trial, 0, RNG_OP_MUTATE);
        mutate_genome(after, rng, p, dt, next_id);
        for (int to = 0; to < max_genome_size; ++to) {
            for (int from = 0; from < max_genome_size; ++from) {
                if (!before.conn_active[conn_index(to, from)] || !before.node_active[to] || !before.node_active[from]) continue;
                const double d = after.W(to, from) - before.W(to, from);
                sum += d;
                sum2 += d * d;
                ++n;
            }
        }
    }
    const double mean = sum / n;
    EXPECT_NEAR(mean, 0.0, 0.01);
    EXPECT_NEAR(std::sqrt(sum2 / n - mean * mean), p.weight_sigma, 0.01);
}

TEST(Mutation, StructuralRatesMatch) {
    const MutationParams p;
    const int trials = 20000;
    int added = 0, removed = 0, toggled = 0;
    uint64_t next_id = max_genome_size;
    for (int t = 0; t < trials; ++t) {
        const Genome before = random_genome(2);
        Genome after = before;
        CellRng rng(2, static_cast<uint64_t>(t), 0, RNG_OP_MUTATE);
        mutate_genome(after, rng, p, dt, next_id);
        for (int to = 0; to < max_genome_size; ++to) {
            for (int from = 0; from < max_genome_size; ++from) {
                const int k = conn_index(to, from);
                added += !before.conn_active[k] && after.conn_active[k];
                removed += before.conn_active[k] && !after.conn_active[k];
            }
        }
        toggled += active_internal(before) != active_internal(after);
    }
    EXPECT_NEAR(added / double(trials), p.p_add_connection, 0.006);
    EXPECT_NEAR(removed / double(trials), p.p_remove_connection, 0.006);
    EXPECT_NEAR(toggled / double(trials), p.p_toggle_internal, 0.004);
}

TEST(Mutation, NewGeneGetsFreshId) {
    MutationParams p;
    p.p_toggle_internal = 1.f;   // force a toggle every time
    std::set<uint32_t> seen;
    uint64_t next_id = max_genome_size;
    Genome g = random_genome(3);
    for (int j = 0; j < max_genome_size; ++j) seen.insert(g.gene_id[j]);

    for (uint64_t t = 0; t < 200; ++t) {
        const Genome before = g;
        CellRng rng(3, t, 0, RNG_OP_MUTATE);
        mutate_genome(g, rng, p, dt, next_id);
        for (int j = INTERNAL_START; j < max_genome_size; ++j) {
            if (!before.node_active[j] && g.node_active[j]) {
                EXPECT_TRUE(seen.insert(g.gene_id[j]).second) << "gene id " << g.gene_id[j] << " reused";
            }
        }
    }
    EXPECT_GT(next_id, static_cast<uint64_t>(max_genome_size)) << "some genes should have been activated";
}

TEST(Mutation, ReservedSlotsUntouched) {
    MutationParams p;
    p.p_add_connection = p.p_remove_connection = p.p_toggle_internal = 1.f;
    uint64_t next_id = max_genome_size;
    for (uint64_t t = 0; t < 500; ++t) {
        Genome g = random_genome(4);
        const Genome before = g;
        CellRng rng(4, t, 0, RNG_OP_MUTATE);
        mutate_genome(g, rng, p, dt, next_id);
        for (int j = 0; j < INTERNAL_START; ++j) {
            ASSERT_EQ(g.node_active[j], before.node_active[j]) << "reserved slot " << j << " toggled";
        }
        for (int to = 0; to < OUTPUT_START; ++to) {
            for (int from = 0; from < max_genome_size; ++from) {
                ASSERT_FALSE(g.conn_active[conn_index(to, from)] && !before.conn_active[conn_index(to, from)])
                    << "connection wired into input " << to;
            }
        }
    }
}

TEST(Mutation, StaysInBounds) {
    MutationParams p;
    p.tau_log_sigma = 2.f;      // exaggerate so the bounds get exercised
    p.capacity_sigma = 1.f;
    uint64_t next_id = max_genome_size;
    Genome g = random_genome(5);
    for (uint64_t t = 0; t < 300; ++t) {
        CellRng rng(5, t, 0, RNG_OP_MUTATE);
        mutate_genome(g, rng, p, dt, next_id);
        for (float tau : g.tau) ASSERT_GE(tau, dt);
        ASSERT_GE(g.photo_capacity, 0.f);
        ASSERT_LE(g.photo_capacity, 1.f);
    }
}

TEST(Mutation, KeepsFanInScaleCurrent) {
    MutationParams p;
    p.p_add_connection = 1.f;
    uint64_t next_id = max_genome_size;
    Genome g = random_genome(6);
    CellRng rng(6, 0, 0, RNG_OP_MUTATE);
    mutate_genome(g, rng, p, dt, next_id);
    Genome rebuilt = g;
    rebuild_derived(rebuilt);
    EXPECT_EQ(g.inv_sqrt_fan_in, rebuilt.inv_sqrt_fan_in) << "mutate_genome must leave derived data rebuilt";
    EXPECT_EQ(active_connections(g) > 0, true);
}
