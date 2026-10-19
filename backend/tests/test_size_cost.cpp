#include <gtest/gtest.h>
#include <cmath>

#include "mutation.h"
#include "simulation.h"
#include "test_helpers.h"

namespace {

const float dt = 1.f / 60.f;

float photo_gain(float radius) {
    SimState s;
    add_test_cell(s, 100.f, 100.f, make_blank_genome(), 0.f, radius);
    s.expr[0][PHOTOSYNTHESIS] = 1.f;
    s.current_sun_intensity[0] = 1.f;
    const MetabolismParams m = pinned_metabolism();
    apply_photosynthesis(s, m, dt);
    return s.energy[0] + m.photo_upkeep * dt;   // gross gain
}

float upkeep_loss(float radius) {
    SimState s;
    add_test_cell(s, 100.f, 100.f, make_blank_genome(), 0.5f, radius);
    apply_energy_upkeep(s, 0.01f, pinned_metabolism(), dt);
    return 0.5f - s.energy[0];
}

}

TEST(SizeCost, PhotosynthesisScalesWithWidth) {
    EXPECT_NEAR(photo_gain(5.f), 0.5f * photo_gain(10.f), 1e-7f);
    EXPECT_NEAR(photo_gain(20.f), 2.f * photo_gain(10.f), 1e-6f);
}

TEST(SizeCost, UpkeepScalesWithArea) {
    EXPECT_NEAR(upkeep_loss(20.f), 4.f * upkeep_loss(10.f), 1e-6f);
    EXPECT_NEAR(upkeep_loss(5.f), 0.25f * upkeep_loss(10.f), 1e-6f);
}

TEST(SizeCost, MidSizeUnchanged) {
    const MetabolismParams m = pinned_metabolism();
    EXPECT_NEAR(photo_gain(10.f), m.photo_rate * dt, 1e-7f);
    EXPECT_NEAR(upkeep_loss(10.f), 0.01f, 1e-7f);
}

TEST(Sex, FlipsAtMutationRate) {
    const MutationParams p;
    int flips = 0;
    const int n = 20000;
    uint64_t ids = max_genome_size;
    for (int t = 0; t < n; ++t) {
        Genome g = make_blank_genome(dt);
        g.sex = 0;
        CellRng rng(9, static_cast<uint64_t>(t), 0, RNG_OP_MUTATE);
        mutate_genome(g, rng, p, dt, ids);
        flips += g.sex;
    }
    EXPECT_NEAR(flips / double(n), p.p_flip_sex, 0.004);
}
