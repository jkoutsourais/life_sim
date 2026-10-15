#include <gtest/gtest.h>

#include "simulation.h"

namespace {

void run(Simulation& sim, int ticks) {
    for (int t = 0; t < ticks; ++t) sim.tick_once();
}

}

// Invariant #1 / step-1 Phase E1: same seed -> bit-identical state.
TEST(Determinism, SameSeedSameState) {
    Simulation a(100, 42);
    Simulation b(100, 42);
    run(a, 600);
    run(b, 600);

    ASSERT_EQ(a.state.x.size(), b.state.x.size());
    for (size_t i = 0; i < a.state.x.size(); ++i) {
        ASSERT_EQ(a.state.cell_id[i], b.state.cell_id[i]);
        ASSERT_EQ(a.state.x[i], b.state.x[i]);
        ASSERT_EQ(a.state.y[i], b.state.y[i]);
        ASSERT_EQ(a.state.energy[i], b.state.energy[i]);
        ASSERT_EQ(a.state.expr[i], b.state.expr[i]);
    }
}

TEST(Determinism, DifferentSeedDifferentState) {
    Simulation a(50, 1);
    Simulation b(50, 2);
    run(a, 10);
    run(b, 10);
    EXPECT_NE(a.state.x, b.state.x);
}

TEST(Determinism, StepMatchesTickOnce) {
    Simulation a(100, 5);
    Simulation b(100, 5);
    float acc = 0.f;
    for (int frame = 0; frame < 120; ++frame) a.step(acc);
    run(b, static_cast<int>(a.tick));
    EXPECT_EQ(a.state.x, b.state.x);
}

TEST(Determinism, StepCallsAfterTickOncePerTick) {
    Simulation sim(10, 5);
    sim.time_scale = 3.f;
    float acc = 0.f;
    int calls = 0;
    for (int frame = 0; frame < 10; ++frame) sim.step(acc, [&] { ++calls; });
    EXPECT_EQ(static_cast<uint64_t>(calls), sim.tick);
    EXPECT_GE(calls, 29) << "3 ticks per frame, minus float rounding at most";
}

// Deaths reorder cells (swap-and-pop), but the same history must reorder them the same way.
TEST(Determinism, SameSeedSameStateWithDeaths) {
    Simulation a(100, 11);
    Simulation b(100, 11);
    a.upkeep_rate = b.upkeep_rate = 0.005f;   // starve the 0.5..1 energy range within ~200 ticks
    run(a, 150);
    run(b, 150);
    ASSERT_GT(a.state.x.size(), 0u);
    ASSERT_LT(a.state.x.size(), 100u) << "expected some deaths";
    EXPECT_EQ(a.state.cell_id, b.state.cell_id);
    EXPECT_EQ(a.state.x, b.state.x);
    EXPECT_EQ(a.state.energy, b.state.energy);
}
