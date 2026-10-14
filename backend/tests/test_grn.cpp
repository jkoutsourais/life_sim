#include <gtest/gtest.h>
#include <cmath>
#include <random>

#include "simulation.h"
#include "test_helpers.h"

namespace {
const float dt = 1.f / 60.f;
const float world_h = 720.f;

float sigmoid(float v) { return 1.f / (1.f + std::exp(-v)); }
}

// --------- INPUTS --------- //

TEST(Grn, InputsAreClampedFromTheWorldAndSurviveTheSwap) {
    SimState s;
    add_test_cell(s, 100.f, 180.f, make_blank_genome(), 0.4f);
    s.current_sun_intensity[0] = 0.7f;

    update_grn(s, world_h, dt);

    // regression: inputs used to be zeroed by the expr_next -> expr copy
    EXPECT_FLOAT_EQ(s.expr[0][LIGHT], 0.7f);
    EXPECT_FLOAT_EQ(s.expr[0][ENERGY], 0.4f);
    EXPECT_FLOAT_EQ(s.expr[0][DEPTH], 180.f / world_h);
}

TEST(Grn, EnergyInputIsClampedToUnitRange) {
    SimState s;
    add_test_cell(s, 0.f, 0.f, make_blank_genome(), 5.f);
    update_grn(s, world_h, dt);
    EXPECT_FLOAT_EQ(s.expr[0][ENERGY], 1.f);
}

TEST(Grn, ReservedInputsStayZero) {
    SimState s;
    add_test_cell(s, 50.f, 50.f, make_blank_genome());
    s.current_sun_intensity[0] = 1.f;
    for (int t = 0; t < 10; ++t) update_grn(s, world_h, dt);
    for (int j = DEPTH + 1; j < INPUT_START + INPUT_COUNT; ++j) {
        EXPECT_FLOAT_EQ(s.expr[0][j], 0.f) << "reserved input " << j;
    }
}

// --------- DYNAMICS --------- //

TEST(Grn, TauEqualToDtJumpsStraightToTarget) {
    Genome g = make_blank_genome(dt);
    connect(g, MOTILITY_X, LIGHT, 2.f);
    rebuild_derived(g);

    SimState s;
    add_test_cell(s, 0.f, 0.f, g);
    s.current_sun_intensity[0] = 1.f;
    update_grn(s, world_h, dt);

    // fan-in 1 -> no scaling; target = sigmoid(2 * 1)
    EXPECT_NEAR(s.expr[0][MOTILITY_X], sigmoid(2.f), 1e-6f);
}

TEST(Grn, LargeTauMovesSlowly) {
    Genome g = make_blank_genome(10.f);
    connect(g, MOTILITY_X, LIGHT, 4.f);
    rebuild_derived(g);

    SimState s;
    add_test_cell(s, 0.f, 0.f, g);
    s.current_sun_intensity[0] = 1.f;
    update_grn(s, world_h, dt);

    // one step covers dt/tau of the gap from 0 toward the target
    EXPECT_NEAR(s.expr[0][MOTILITY_X], (dt / 10.f) * sigmoid(4.f), 1e-6f);
}

TEST(Grn, InactiveGenesStayAtZero) {
    Genome g = make_blank_genome(dt);
    g.bias.fill(3.f);   // would push any active gene high
    rebuild_derived(g);

    SimState s;
    add_test_cell(s, 0.f, 0.f, g);
    for (int t = 0; t < 10; ++t) update_grn(s, world_h, dt);
    for (int j = OUTPUT_START; j < max_genome_size; ++j) {
        EXPECT_FLOAT_EQ(s.expr[0][j], 0.f) << "inactive gene " << j;
    }
}

TEST(Grn, InactiveConnectionsContributeNothing) {
    Genome g = make_blank_genome(dt);
    connect(g, MOTILITY_X, LIGHT, 5.f);
    g.conn_active.reset(conn_index(MOTILITY_X, LIGHT));   // node on, wire off
    rebuild_derived(g);

    SimState s;
    add_test_cell(s, 0.f, 0.f, g);
    s.current_sun_intensity[0] = 1.f;
    update_grn(s, world_h, dt);
    EXPECT_NEAR(s.expr[0][MOTILITY_X], sigmoid(0.f), 1e-6f);
}

// Step 1 gate: same genome, different surroundings -> different output.
TEST(Grn, SameGenomeDifferentLightGivesDifferentOutput) {
    Genome g = make_blank_genome(dt);
    connect(g, MOTILITY_Y_NEG, LIGHT, -4.f);   // swim up (−y) harder in the dark
    rebuild_derived(g);

    SimState s;
    add_test_cell(s, 0.f, 0.f, g);
    add_test_cell(s, 0.f, 0.f, g);
    s.current_sun_intensity[0] = 1.f;
    s.current_sun_intensity[1] = 0.f;
    update_grn(s, world_h, dt);

    EXPECT_LT(s.expr[0][MOTILITY_Y_NEG], s.expr[1][MOTILITY_Y_NEG]);
}

TEST(Grn, RandomGenomesStayBoundedAndFinite) {
    Simulation sim(100, 99);
    for (int t = 0; t < 300; ++t) sim.tick_once();
    for (const auto& e : sim.state.expr) {
        for (float v : e) {
            ASSERT_TRUE(std::isfinite(v));
            ASSERT_GE(v, 0.f);
            ASSERT_LE(v, 1.f);
        }
    }
}
