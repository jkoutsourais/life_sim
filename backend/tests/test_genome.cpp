#include <gtest/gtest.h>
#include <random>

#include "genome.h"
#include "test_helpers.h"

// --------- SLOT LAYOUT --------- //

TEST(GenomeLayout, BlocksAreContiguousAndFillTheGenome) {
    EXPECT_EQ(INPUT_START, 0);
    EXPECT_EQ(OUTPUT_START, INPUT_START + INPUT_COUNT);
    EXPECT_EQ(POS_ID_START, OUTPUT_START + OUTPUT_COUNT);
    EXPECT_EQ(INTERNAL_START, POS_ID_START + POS_ID_COUNT);
    EXPECT_EQ(INTERNAL_START + INTERNAL_COUNT, max_genome_size);
}

TEST(GenomeLayout, NamedSlotsLiveInTheirBlocks) {
    for (int s : {LIGHT, ENERGY, DEPTH}) {
        EXPECT_GE(s, INPUT_START);
        EXPECT_LT(s, INPUT_START + INPUT_COUNT);
    }
    for (int s : {MOTILITY_X, MOTILITY_X_NEG, MOTILITY_Y, MOTILITY_Y_NEG, PHOTOSYNTHESIS, DIVIDE, MATE, RESPIRATION, PHAGOCYTOSIS}) {
        EXPECT_GE(s, OUTPUT_START);
        EXPECT_LT(s, OUTPUT_USED_END);
    }
}

// --------- make_genome --------- //

class MakeGenome : public ::testing::Test {
protected:
    std::mt19937 gen{123};
    float dt = 1.f / 60.f;
    GenomeParams params;
};

TEST_F(MakeGenome, ActivatesUsedIoAndRequestedInternalsOnly) {
    const Genome g = make_genome(gen, dt, params);

    for (int j = INPUT_START; j < INPUT_START + INPUT_COUNT; ++j) {
        EXPECT_EQ(g.node_active[j], j <= DEPTH) << "input slot " << j;
    }
    for (int j = OUTPUT_START; j < OUTPUT_START + OUTPUT_COUNT; ++j) {
        EXPECT_EQ(g.node_active[j], j < OUTPUT_USED_END) << "output slot " << j;
    }
    for (int j = POS_ID_START; j < POS_ID_START + POS_ID_COUNT; ++j) {
        EXPECT_FALSE(g.node_active[j]) << "POS_ID slot " << j << " should be dormant";
    }
    int internal_on = 0;
    for (int j = INTERNAL_START; j < max_genome_size; ++j) internal_on += g.node_active[j];
    EXPECT_EQ(internal_on, params.initial_internal_active);
}

TEST_F(MakeGenome, ConnectionsOnlyBetweenActiveNodesAndNeverIntoInputs) {
    for (int trial = 0; trial < 20; ++trial) {
        const Genome g = make_genome(gen, dt, params);
        for (int row = 0; row < max_genome_size; ++row) {
            for (int col = 0; col < max_genome_size; ++col) {
                if (!g.conn_active[conn_index(row, col)]) continue;
                EXPECT_GE(row, OUTPUT_START) << "connection into input " << row;
                EXPECT_TRUE(g.node_active[row]);
                EXPECT_TRUE(g.node_active[col]);
            }
        }
    }
}

TEST_F(MakeGenome, StartsSparse) {
    const Genome g = make_genome(gen, dt, params);
    // fully dense would be max_genome_size^2; sparse init should be well under a quarter of that
    EXPECT_LT(g.conn_active.count(), static_cast<size_t>(max_genome_size * max_genome_size / 4));
    EXPECT_GT(g.conn_active.count(), 0u);
}

TEST_F(MakeGenome, TauIsFlooredAtDtAndSpansFastToSlow) {
    float lo = 1e9f, hi = 0.f;
    for (int trial = 0; trial < 20; ++trial) {
        const Genome g = make_genome(gen, dt, params);
        for (float t : g.tau) {
            EXPECT_GE(t, dt);
            EXPECT_LE(t, params.tau_max * 1.0001f);
            lo = std::min(lo, t);
            hi = std::max(hi, t);
        }
    }
    EXPECT_LT(lo, 0.1f) << "no fast genes";
    EXPECT_GT(hi, 5.f) << "no slow (memory) genes";
}

// --------- rebuild_derived --------- //

TEST(RebuildDerived, WActiveMatchesMasks) {
    std::mt19937 gen{7};
    const Genome g = make_genome(gen, 1.f / 60.f, GenomeParams{});
    for (int row = 0; row < max_genome_size; ++row) {
        int fan_in = 0;
        for (int col = 0; col < max_genome_size; ++col) {
            const bool on = g.conn_active[conn_index(row, col)] && g.node_active[row] && g.node_active[col];
            EXPECT_FLOAT_EQ(g.W_active(row, col), on ? g.W(row, col) : 0.f);
            fan_in += on;
        }
        EXPECT_FLOAT_EQ(g.inv_sqrt_fan_in[row], 1.f / std::sqrt(static_cast<float>(std::max(fan_in, 1))));
    }
}

TEST(RebuildDerived, DeactivatingANodeSilencesItsConnections) {
    Genome g = make_blank_genome();
    connect(g, MOTILITY_X, INTERNAL_START, 2.f);
    rebuild_derived(g);
    EXPECT_FLOAT_EQ(g.W_active(MOTILITY_X, INTERNAL_START), 2.f);

    g.node_active.reset(INTERNAL_START);
    rebuild_derived(g);
    EXPECT_FLOAT_EQ(g.W_active(MOTILITY_X, INTERNAL_START), 0.f);
    EXPECT_FLOAT_EQ(g.W(MOTILITY_X, INTERNAL_START), 2.f) << "dormant weight should be kept";
}
