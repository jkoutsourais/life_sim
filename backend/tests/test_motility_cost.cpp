#include <gtest/gtest.h>
#include <cmath>

#include "simulation.h"
#include "test_helpers.h"

namespace {

const float dt = 1.f / 60.f;

// Energy spent by one physics step with the given motility expression.
float cost_of(float mx, float mx_neg, float my, float my_neg, float radius = 10.f, float step_dt = dt) {
    SimState s;
    add_test_cell(s, 500.f, 300.f, make_blank_genome(), 1.f, radius);
    s.expr[0][MOTILITY_X] = mx;
    s.expr[0][MOTILITY_X_NEG] = mx_neg;
    s.expr[0][MOTILITY_Y] = my;
    s.expr[0][MOTILITY_Y_NEG] = my_neg;
    update_physics(s, step_dt, ForceParams{});
    return 1.f - s.energy[0];
}

// A genome whose GRN drives MOTILITY_X to ~1 within one tick (tau = dt, big bias).
Genome restless_genome() {
    Genome g = make_blank_genome(dt);
    g.node_active.set(MOTILITY_X);
    g.bias[MOTILITY_X] = 10.f;
    rebuild_derived(g);
    return g;
}

}

TEST(MotilityCost, IdleCellPaysNothing) {
    EXPECT_FLOAT_EQ(cost_of(0.6f, 0.6f, 0.3f, 0.3f), 0.f);
}

TEST(MotilityCost, ProportionalToThrust) {
    const ForceParams f;
    const float half = cost_of(0.5f, 0.f, 0.f, 0.f);
    EXPECT_NEAR(half, f.motility_cost_rate * 0.5f * f.thrust_scale * dt, 1e-7f);
    EXPECT_NEAR(cost_of(1.f, 0.f, 0.f, 0.f), 2.f * half, 1e-7f);
}

TEST(MotilityCost, DiagonalCostsSameAsStraight) {
    const float d = 1.f / std::sqrt(2.f);
    EXPECT_NEAR(cost_of(d, 0.f, d, 0.f), cost_of(1.f, 0.f, 0.f, 0.f), 1e-7f);
}

TEST(MotilityCost, IndependentOfSize) {
    EXPECT_FLOAT_EQ(cost_of(1.f, 0.f, 0.f, 0.f, 5.f), cost_of(1.f, 0.f, 0.f, 0.f, 20.f));
}

TEST(MotilityCost, ScalesWithDt) {
    EXPECT_NEAR(cost_of(1.f, 0.f, 0.f, 0.f, 10.f, 2.f * dt), 2.f * cost_of(1.f, 0.f, 0.f, 0.f), 1e-7f);
}

TEST(MotilityCost, CanKillInTheSameTick) {
    Simulation sim(0, 1);
    // enough energy to survive upkeep for a tick, not enough to also pay full thrust
    const float energy = 2.f * sim.upkeep_rate;
    add_test_cell(sim.state, 500.f, 300.f, make_blank_genome(dt), energy);   // idle
    add_test_cell(sim.state, 500.f, 300.f, restless_genome(), energy);       // thrusting
    const uint64_t idle_id = sim.state.cell_id[0];

    sim.tick_once();
    ASSERT_EQ(sim.state.x.size(), 1u) << "the over-spender should be gone this tick";
    EXPECT_EQ(sim.state.cell_id[0], idle_id);
}

TEST(MotilityCost, RestlessDiesBeforeStill) {
    Simulation sim(0, 1);
    add_test_cell(sim.state, 500.f, 300.f, make_blank_genome(dt), 0.5f);
    add_test_cell(sim.state, 500.f, 300.f, restless_genome(), 0.5f);
    const uint64_t still_id = sim.state.cell_id[0];

    for (int t = 0; t < 1200 && sim.state.x.size() == 2; ++t) sim.tick_once();
    ASSERT_EQ(sim.state.x.size(), 1u) << "restless cell should have starved within 20 s";
    EXPECT_EQ(sim.state.cell_id[0], still_id);
}
