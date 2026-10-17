#include <gtest/gtest.h>
#include <cmath>
#include <numeric>

#include "field.h"
#include "simulation.h"
#include "test_helpers.h"

namespace {

const float dt = 1.f / 60.f;

double total(const ScalarField& f) {
    return std::accumulate(f.values.begin(), f.values.end(), 0.0);
}

ScalarField small_field(float diffusion, float decay, float baseline = 0.f) {
    ScalarField f;
    f.init(400.f, 200.f, 20.f, diffusion, decay, baseline);   // 20 x 10 grid
    return f;
}

}

TEST(Field, DiffusionConservesTotal) {
    ScalarField f = small_field(200.f, 0.f);
    f.deposit(100.f, 100.f, 50.f);
    f.step(dt);
    const double after_deposit = total(f);
    for (int t = 0; t < 600; ++t) f.step(dt);
    EXPECT_NEAR(total(f), after_deposit, 1e-3) << "closed walls: nothing leaks";
    EXPECT_NEAR(after_deposit, 50.0, 1e-3);
}

TEST(Field, SpreadsSymmetrically) {
    ScalarField f = small_field(200.f, 0.f);
    const int cx = 10, cy = 5;
    f.at(cx, cy) = 100.f;
    for (int t = 0; t < 30; ++t) f.step(dt);
    EXPECT_NEAR(f.at(cx + 2, cy), f.at(cx - 2, cy), 1e-4f);
    EXPECT_NEAR(f.at(cx, cy + 2), f.at(cx, cy - 2), 1e-4f);
    EXPECT_NEAR(f.at(cx + 2, cy), f.at(cx, cy + 2), 1e-4f);
    EXPECT_GT(f.at(cx + 2, cy), 0.f) << "it actually spread";
}

TEST(Field, DecaysTowardBaseline) {
    ScalarField f = small_field(0.f, 0.5f, 1.f);
    for (float& v : f.values) v = 5.f;
    for (int t = 0; t < 60; ++t) f.step(dt);   // one second at rate 0.5/s
    EXPECT_NEAR(f.at(3, 3), 1.f + 4.f * std::exp(-0.5f), 0.01f);
}

TEST(Field, StableAtHighDiffusion) {
    ScalarField f = small_field(1e6f, 0.f);   // D*dt/h^2 far beyond 0.25 without sub-steps
    f.at(10, 5) = 1000.f;
    for (int t = 0; t < 20; ++t) f.step(dt);
    for (float v : f.values) {
        ASSERT_TRUE(std::isfinite(v));
        ASSERT_GE(v, -1e-4f);
        ASSERT_LE(v, 1000.f);
    }
}

TEST(Field, DepositConservesAmount) {
    ScalarField f = small_field(0.f, 0.f);
    f.deposit(133.f, 47.f, 3.f);     // between grid points
    f.deposit(-50.f, 9999.f, 2.f);   // off the edge: clamped in, not lost
    f.step(dt);
    EXPECT_NEAR(total(f), 5.0, 1e-5);
}

TEST(Field, SampleIsDefinedAtEdges) {
    ScalarField f = small_field(0.f, 0.f);
    for (size_t k = 0; k < f.values.size(); ++k) f.values[k] = static_cast<float>(k % 7);
    for (float x : { -100.f, 0.f, 399.f, 400.f, 5000.f }) {
        for (float y : { -10.f, 0.f, 199.f, 200.f, 900.f }) {
            ASSERT_TRUE(std::isfinite(f.sample(x, y))) << x << "," << y;
        }
    }
    EXPECT_FLOAT_EQ(f.sample(f.cell * 3.5f, f.cell * 2.5f), f.at(3, 2)) << "a grid point's centre samples exactly";
}

TEST(Field, EmptyWorldStaysAtBaseline) {
    Simulation sim(0, 1);
    for (int t = 0; t < 300; ++t) sim.tick_once();
    for (float v : sim.presence.values) ASSERT_FLOAT_EQ(v, sim.presence.baseline);
}

TEST(Field, CellsLeaveAPresenceMap) {
    Simulation sim(0, 1);
    for (int k = 0; k < 20; ++k) add_test_cell(sim.state, 400.f + k, 300.f, make_blank_genome(dt), 1.f, 5.f);
    for (int t = 0; t < 120; ++t) sim.tick_once();
    EXPECT_GT(sim.presence.sample(410.f, 300.f), 10.f * sim.presence.sample(2000.f, 1200.f) + 1e-6f)
        << "the field should be much higher where the cells are";
}

TEST(Field, WorkScalesWithGridNotCells) {
    // stepping is per grid point: the same grid costs the same with 0 or 2000 deposits
    ScalarField a = small_field(100.f, 0.1f), b = small_field(100.f, 0.1f);
    for (int k = 0; k < 2000; ++k) b.deposit(static_cast<float>(k % 400), static_cast<float>(k % 200), 0.01f);
    a.step(dt);
    b.step(dt);
    EXPECT_EQ(a.points_updated, b.points_updated);
    EXPECT_EQ(a.points_updated, static_cast<uint64_t>(a.width * a.height) * a.last_substeps);
}
