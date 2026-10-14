#include <gtest/gtest.h>

#include "test_helpers.h"

namespace {
const float dt = 1.f / 60.f;
}

TEST(Physics, BalancedMotilityMeansNoMovement) {
    SimState s;
    add_test_cell(s, 100.f, 100.f, make_blank_genome());
    s.expr[0][MOTILITY_X] = 0.6f;
    s.expr[0][MOTILITY_X_NEG] = 0.6f;

    update_physics(s, dt, ForceParams{});
    EXPECT_FLOAT_EQ(s.x[0], 100.f);
    EXPECT_FLOAT_EQ(s.y[0], 100.f);
}

TEST(Physics, VelocityIsThrustOverDrag) {
    ForceParams f;
    SimState s;
    add_test_cell(s, 100.f, 100.f, make_blank_genome(), 1.f, 10.f);
    s.expr[0][MOTILITY_X] = 1.f;
    s.expr[0][MOTILITY_Y_NEG] = 0.5f;

    update_physics(s, dt, f);

    const float drag = f.drag_coefficient * 10.f;
    EXPECT_FLOAT_EQ(s.vx[0], f.thrust_scale / drag);
    EXPECT_FLOAT_EQ(s.vy[0], -0.5f * f.thrust_scale / drag);
    EXPECT_FLOAT_EQ(s.x[0], 100.f + s.vx[0] * dt);
}

TEST(Physics, BiggerCellsAreSlowerForTheSameThrust) {
    SimState s;
    add_test_cell(s, 100.f, 100.f, make_blank_genome(), 1.f, 5.f);
    add_test_cell(s, 100.f, 100.f, make_blank_genome(), 1.f, 20.f);
    s.expr[0][MOTILITY_X] = 1.f;
    s.expr[1][MOTILITY_X] = 1.f;
    update_physics(s, dt, ForceParams{});
    EXPECT_GT(s.vx[0], s.vx[1]);
}

// Overdamped: no momentum carried between ticks.
TEST(Physics, StopsAsSoonAsThrustStops) {
    SimState s;
    add_test_cell(s, 100.f, 100.f, make_blank_genome());
    s.expr[0][MOTILITY_X] = 1.f;
    update_physics(s, dt, ForceParams{});
    ASSERT_GT(s.vx[0], 0.f);

    s.expr[0][MOTILITY_X] = 0.f;
    const float x_before = s.x[0];
    update_physics(s, dt, ForceParams{});
    EXPECT_FLOAT_EQ(s.vx[0], 0.f);
    EXPECT_FLOAT_EQ(s.x[0], x_before);
}

TEST(Physics, SpeedIsBoundedUnderConstantThrust) {
    ForceParams f;
    SimState s;
    add_test_cell(s, 0.f, 0.f, make_blank_genome(), 1.f, 10.f);
    s.expr[0][MOTILITY_X] = 1.f;
    for (int t = 0; t < 1000; ++t) update_physics(s, dt, f);
    EXPECT_FLOAT_EQ(s.vx[0], f.thrust_scale / (f.drag_coefficient * 10.f));
}

TEST(WorldBounds, ClampsInsideWallsAndZeroesInwardVelocity) {
    SimState s;
    add_test_cell(s, -5.f, 800.f, make_blank_genome(), 1.f, 10.f);
    s.vx[0] = -50.f;
    s.vy[0] = 50.f;

    resolve_world_bounds(s, 720.f, 1280.f);
    EXPECT_FLOAT_EQ(s.x[0], 10.f);
    EXPECT_FLOAT_EQ(s.y[0], 710.f);
    EXPECT_FLOAT_EQ(s.vx[0], 0.f);
    EXPECT_FLOAT_EQ(s.vy[0], 0.f);
}

TEST(Light, BrighterNearTheSurface) {
    EXPECT_FLOAT_EQ(depth_light_at_y(0.f, 720.f, 0.2f), 1.f);
    EXPECT_FLOAT_EQ(depth_light_at_y(720.f, 720.f, 0.2f), 0.2f);
    EXPECT_GT(depth_light_at_y(100.f, 720.f, 0.2f), depth_light_at_y(600.f, 720.f, 0.2f));
}
