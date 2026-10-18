#include <gtest/gtest.h>

#include "params.h"
#include "simulation.h"
#include "test_helpers.h"

namespace {

const float dt = 1.f / 60.f;

// Eater radius 10 next to prey of radius `prey_r`; returns the energy the prey lost.
float drained(float prey_r, const MetabolismParams& m) {
    SimState s;
    add_test_cell(s, 500.f, 500.f, make_blank_genome(), 0.5f, 10.f);
    add_test_cell(s, 500.f + 10.f + prey_r - 1.f, 500.f, make_blank_genome(), 0.5f, prey_r);
    s.expr[0][PHAGOCYTOSIS] = 1.f;
    SpatialHash h;
    build_spatial_hash(h, s, 2560.f, 1440.f, 40.f);
    apply_feeding(s, h, m, dt);
    return 0.5f - s.energy[1];
}

SimState pair(float energy) {
    SimState s;
    Genome a = make_blank_genome(); a.sex = 0;
    Genome b = make_blank_genome(); b.sex = 1;
    add_test_cell(s, 500.f, 500.f, a, energy, 10.f);
    add_test_cell(s, 515.f, 500.f, b, energy, 10.f);
    return s;
}

}

// --------- --set overrides --------- //

TEST(Headless, SetOverridesParams) {
    Simulation sim(0, 1);
    EXPECT_TRUE(set_param(sim, "feed_rate", 0.2f));
    EXPECT_FLOAT_EQ(sim.metabolism.feed_rate, 0.2f);
    EXPECT_TRUE(set_param(sim, "p_flip_sex", 0.05f));
    EXPECT_FLOAT_EQ(sim.mutation.p_flip_sex, 0.05f);
    EXPECT_TRUE(set_param(sim, "mate_energy_min", 0.4f));
    EXPECT_FLOAT_EQ(sim.reproduction.mate_energy_min, 0.4f);
    EXPECT_FALSE(set_param(sim, "no_such_knob", 1.f));
    float v = 0.f;
    EXPECT_TRUE(get_param(sim, "feed_rate", v));
    EXPECT_FLOAT_EQ(v, 0.2f);
    EXPECT_FALSE(param_names().empty());
}

// --------- softer size-based eating --------- //

TEST(Feeding, DefaultsKeepTheHardRule) {
    const MetabolismParams m;
    EXPECT_FLOAT_EQ(drained(10.f, m), 0.f) << "equal size: not prey by default";
    EXPECT_NEAR(drained(6.f, m), m.feed_rate * dt, 1e-7f) << "clearly smaller: full drain";
}

TEST(Feeding, SizeAdvantageSmooth) {
    MetabolismParams m;
    m.feed_ratio_start = 0.8f;   // starts below equal size: similar cells graze each other a little
    m.feed_ratio_full = 2.f;
    const float equal = drained(10.f, m), smaller = drained(7.f, m), tiny = drained(4.f, m);
    EXPECT_GT(equal, 0.f);
    EXPECT_LT(equal, smaller);
    EXPECT_LT(smaller, tiny);
    EXPECT_NEAR(tiny, m.feed_rate * dt, 1e-7f) << "ratio 2.5 >= full: full drain";
    EXPECT_FLOAT_EQ(drained(14.f, m), 0.f) << "ratio 0.71 below start: nothing";
}

// --------- fair chance for sex --------- //

TEST(Mating, LowerMateThreshold) {
    ReproductionParams r;
    r.mate_energy_min = 0.4f;
    SimState s = pair(0.5f);   // above mating's threshold, below division's 0.6
    s.expr[0][MATE] = s.expr[1][MATE] = 1.f;
    SpatialHash h;
    build_spatial_hash(h, s, 2560.f, 1440.f, 40.f);
    apply_mating(s, h, r, MutationParams{}, 42, 5, dt);
    EXPECT_EQ(s.x.size(), 3u);
}

TEST(Mating, PartnerDefersDivision) {
    ReproductionParams r;
    r.defer_division_for_mate = 1.f;
    SimState s = pair(0.9f);
    s.expr[0][DIVIDE] = 1.f;
    s.expr[0][MATE] = 1.f;   // wants to mate at least as much as to divide... but > is required
    s.expr[0][DIVIDE] = 0.9f;
    SpatialHash h;
    build_spatial_hash(h, s, 2560.f, 1440.f, 40.f);
    apply_division(s, r, MutationParams{}, 42, 5, dt, &h);
    for (size_t i = 0; i < s.x.size(); ++i) EXPECT_NE(s.last_repro_tick[i], 5u) << "cell 0 waits for its partner";

    // no partner touching: it divides as usual
    SimState alone;
    add_test_cell(alone, 500.f, 500.f, make_blank_genome(), 0.9f, 10.f);
    alone.expr[0][DIVIDE] = 1.f;
    alone.expr[0][MATE] = 1.f;   // mate is not > divide here, and nobody is near anyway
    SpatialHash h2;
    build_spatial_hash(h2, alone, 2560.f, 1440.f, 40.f);
    apply_division(alone, r, MutationParams{}, 42, 5, dt, &h2);
    EXPECT_EQ(alone.x.size(), 2u);
}
