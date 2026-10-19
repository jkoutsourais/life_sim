#include <gtest/gtest.h>
#include <algorithm>
#include <random>

#include "simulation.h"
#include "test_helpers.h"

namespace {

const float dt = 1.f / 60.f;

// Energy change from one photosynthesis step.
float delta_of(float output, float capacity, float light, float energy = 0.5f) {
    SimState s;
    Genome g = make_blank_genome();
    g.photo_capacity = capacity;
    add_test_cell(s, 0.f, 0.f, g, energy);
    s.expr[0][PHOTOSYNTHESIS] = output;
    s.current_sun_intensity[0] = light;
    apply_photosynthesis(s, pinned_metabolism(), dt);
    return s.energy[0] - energy;
}

// A genome whose GRN holds PHOTOSYNTHESIS at ~1 and never moves.
Genome photosynthesizer(float capacity) {
    Genome g = make_blank_genome(dt);
    g.node_active.set(PHOTOSYNTHESIS);
    g.bias[PHOTOSYNTHESIS] = 10.f;
    g.photo_capacity = capacity;
    rebuild_derived(g);
    return g;
}

}

TEST(Photosynthesis, NoLightNoIncome) {
    const MetabolismParams m = pinned_metabolism();
    EXPECT_NEAR(delta_of(1.f, 1.f, 0.f), -m.photo_upkeep * dt, 1e-7f) << "dark: only the running cost";
}

TEST(Photosynthesis, GainIsOutputTimesCapacityTimesLight) {
    const MetabolismParams m = pinned_metabolism();
    const float expected = (m.photo_rate * 0.5f * 0.8f * 0.6f - m.photo_upkeep * 0.5f) * dt;
    EXPECT_NEAR(delta_of(0.5f, 0.8f, 0.6f), expected, 1e-7f);

    // each factor scales the gain part
    const float base_gain = delta_of(0.5f, 0.4f, 0.6f) + m.photo_upkeep * 0.5f * dt;
    EXPECT_NEAR(delta_of(0.5f, 0.8f, 0.6f) + m.photo_upkeep * 0.5f * dt, 2.f * base_gain, 1e-7f) << "capacity";
    EXPECT_NEAR(delta_of(0.5f, 0.4f, 1.2f) + m.photo_upkeep * 0.5f * dt, 2.f * base_gain, 1e-7f) << "light";
}

TEST(Photosynthesis, SwitchedOffCostsNothing) {
    EXPECT_FLOAT_EQ(delta_of(0.f, 1.f, 1.f), 0.f);
}

TEST(Photosynthesis, EnergyCappedAtMax) {
    const MetabolismParams m = pinned_metabolism();
    SimState s;
    add_test_cell(s, 0.f, 0.f, make_blank_genome(), m.energy_max - 1e-4f);
    s.expr[0][PHOTOSYNTHESIS] = 1.f;
    s.current_sun_intensity[0] = 1.f;
    for (int t = 0; t < 100; ++t) apply_photosynthesis(s, m, dt);
    EXPECT_FLOAT_EQ(s.energy[0], m.energy_max);
}

TEST(Photosynthesis, CapacityInitInRange) {
    std::mt19937 gen(3);
    const GenomeParams p;
    float lo = 1.f, hi = 0.f;
    for (int k = 0; k < 200; ++k) {
        const float c = make_genome(gen, dt, p).photo_capacity;
        ASSERT_GE(c, p.photo_capacity_min);
        ASSERT_LE(c, p.photo_capacity_max);
        lo = std::min(lo, c);
        hi = std::max(hi, c);
    }
    EXPECT_LT(lo, 0.6f);
    EXPECT_GT(hi, 0.9f);
}

// Same genome, same energy: one at the surface, one on the floor.
TEST(Photosynthesis, BrightOutlivesDark) {
    Simulation sim(0, 1);
    const float r = 10.f;
    add_test_cell(sim.state, 600.f, r, photosynthesizer(1.f), 0.5f, r);
    add_test_cell(sim.state, 600.f, sim.world_height - r, photosynthesizer(1.f), 0.5f, r);
    const uint64_t surface_id = sim.state.cell_id[0];

    for (int t = 0; t < 12000 && sim.state.x.size() == 2; ++t) sim.tick_once();
    ASSERT_EQ(sim.state.x.size(), 1u) << "the floor cell should have starved within 200 s";
    EXPECT_EQ(sim.state.cell_id[0], surface_id);
}

TEST(Photosynthesis, CapacityChangesLifespan) {
    Simulation sim(0, 1);
    const float r = 10.f;
    const float y = sim.world_height - r;   // both in the dim depths, so both eventually starve
    add_test_cell(sim.state, 300.f, y, photosynthesizer(1.f), 0.5f, r);
    add_test_cell(sim.state, 900.f, y, photosynthesizer(0.2f), 0.5f, r);
    const uint64_t strong_id = sim.state.cell_id[0];

    for (int t = 0; t < 12000 && sim.state.x.size() == 2; ++t) sim.tick_once();
    ASSERT_EQ(sim.state.x.size(), 1u);
    EXPECT_EQ(sim.state.cell_id[0], strong_id) << "low capacity should starve first";
}
