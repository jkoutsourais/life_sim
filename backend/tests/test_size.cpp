#include <gtest/gtest.h>
#include <cmath>

#include "look.h"
#include "simulation.h"
#include "spatial_hash.h"
#include "test_helpers.h"

namespace {

const float dt = 1.f / 60.f;

float daughter_radius(float parent, uint64_t tick) {
    SimState s;
    add_test_cell(s, 500.f, 300.f, make_blank_genome(), 1.f, parent);
    s.expr[0][DIVIDE] = 1.f;
    apply_division(s, ReproductionParams{}, MutationParams{}, 42, tick, dt);
    return s.radius[1];
}

}

TEST(Size, DaughterCloseToParent) {
    const float sigma = ReproductionParams{}.radius_log_sigma;
    for (uint64_t t = 0; t < 500; ++t) {
        const float r = daughter_radius(8.f, t);
        ASSERT_LT(std::abs(std::log(r / 8.f)), 5.f * sigma);
    }
}

TEST(Size, DriftIsUnbiased) {
    const float sigma = ReproductionParams{}.radius_log_sigma;
    double sum = 0.0, sum2 = 0.0;
    const int n = 4000;
    for (uint64_t t = 0; t < n; ++t) {
        const double d = std::log(daughter_radius(8.f, t) / 8.f);
        sum += d;
        sum2 += d * d;
    }
    EXPECT_NEAR(sum / n, 0.0, 0.004);
    EXPECT_NEAR(std::sqrt(sum2 / n), sigma, 0.004);
}

TEST(Size, StaysInBounds) {
    const ReproductionParams r;
    for (uint64_t t = 0; t < 300; ++t) {
        EXPECT_GE(daughter_radius(r.radius_min, t), r.radius_min);
        EXPECT_LE(daughter_radius(r.radius_max, t), r.radius_max);
    }
}

TEST(Size, MatingStartsFromAverage) {
    double sum = 0.0;
    const int n = 300;
    for (uint64_t t = 1; t <= n; ++t) {   // tick 0 = the parents' birth tick: they can't breed yet
        SimState s;
        Genome a = make_blank_genome(); a.sex = 0;
        Genome b = make_blank_genome(); b.sex = 1;
        add_test_cell(s, 500.f, 500.f, a, 0.9f, 6.f);
        add_test_cell(s, 512.f, 500.f, b, 0.9f, 10.f);
        s.expr[0][MATE] = s.expr[1][MATE] = 1.f;
        SpatialHash h;
        build_spatial_hash(h, s, 2560.f, 1440.f, 40.f);
        apply_mating(s, h, ReproductionParams{}, MutationParams{}, 42, t, dt);
        ASSERT_EQ(s.x.size(), 3u);
        sum += std::log(s.radius[2] / 8.f);
    }
    EXPECT_NEAR(sum / n, 0.0, 0.01) << "centred on the parents' average (8)";
}

TEST(Lens, SizeMapsSmallToLarge) {
    SimState s;
    for (float r : { 2.f, 8.f, 20.f }) add_test_cell(s, 0.f, 0.f, make_blank_genome(), 1.f, r);
    const ForceParams f;
    EXPECT_LT(lens_value(Lens::Size, s, 0, 0, f), lens_value(Lens::Size, s, 1, 0, f));
    EXPECT_LT(lens_value(Lens::Size, s, 1, 0, f), lens_value(Lens::Size, s, 2, 0, f));
    EXPECT_FLOAT_EQ(lens_value(Lens::Size, s, 0, 0, f), 0.f);
    EXPECT_FLOAT_EQ(lens_value(Lens::Size, s, 2, 0, f), 1.f);
}

TEST(Determinism, SameSeedSameStateWithSize) {
    Simulation a(300, 51), b(300, 51);
    for (int t = 0; t < 300; ++t) {
        a.tick_once();
        b.tick_once();
    }
    EXPECT_EQ(a.state.radius, b.state.radius);
}
