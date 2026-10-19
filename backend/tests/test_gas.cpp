#include <gtest/gtest.h>
#include <cmath>
#include <numeric>

#include "simulation.h"
#include "test_helpers.h"

namespace {

const float dt = 1.f / 60.f;

ScalarField gas(float level) {
    ScalarField f;
    f.init(400.f, 200.f, 20.f, 0.f, 0.f, 1.f);
    f.floor = 0.f;
    for (float& v : f.values) v = level;
    return f;
}

double total(const ScalarField& f) { return std::accumulate(f.values.begin(), f.values.end(), 0.0); }

// One photosynthesizing cell (output 1, capacity 1, full light) at (100, 100).
SimState photosynthesizer(float energy = 0.5f) {
    SimState s;
    add_test_cell(s, 100.f, 100.f, make_blank_genome(), energy);
    s.expr[0][PHOTOSYNTHESIS] = 1.f;
    s.current_sun_intensity[0] = 1.f;
    return s;
}

}

// --------- PHOTOSYNTHESIS + CO2 --------- //

TEST(Gas, PhotosynthesisDrawsCo2ReleasesO2) {
    const MetabolismParams m = pinned_metabolism();
    SimState s = photosynthesizer();
    ScalarField co2 = gas(1.f), o2 = gas(1.f);
    const double co2_before = total(co2), o2_before = total(o2);
    apply_photosynthesis(s, m, dt, &co2, &o2);
    const float gained = s.energy[0] - 0.5f + m.photo_upkeep * dt;   // gross gain
    co2.step(dt);
    o2.step(dt);
    EXPECT_NEAR(co2_before - total(co2), m.gas_per_energy * gained, 1e-5);
    EXPECT_NEAR(total(o2) - o2_before, m.gas_per_energy * gained, 1e-5);
}

TEST(Gas, NoCo2NoGain) {
    const MetabolismParams m = pinned_metabolism();
    SimState s = photosynthesizer();
    ScalarField co2 = gas(0.f), o2 = gas(1.f);
    apply_photosynthesis(s, m, dt, &co2, &o2);
    EXPECT_NEAR(s.energy[0], 0.5f - m.photo_upkeep * dt, 1e-7f) << "only the running cost";
}

TEST(Gas, BackgroundMatchesOldRate) {
    SimState with_gas = photosynthesizer();
    SimState without = photosynthesizer();
    ScalarField co2 = gas(1.f), o2 = gas(1.f);
    apply_photosynthesis(with_gas, pinned_metabolism(), dt, &co2, &o2);
    apply_photosynthesis(without, pinned_metabolism(), dt);
    EXPECT_NEAR(with_gas.energy[0], without.energy[0], 1e-7f);
}

TEST(Gas, DensePatchSelfLimits) {
    // a packed patch vs a loner, same gas fields, several seconds of draw-down
    Simulation crowd(0, 1), loner(0, 1);
    auto add = [](Simulation& sim, float x, float y) {
        Genome g = make_blank_genome(dt);
        g.node_active.set(PHOTOSYNTHESIS);
        g.bias[PHOTOSYNTHESIS] = 10.f;
        rebuild_derived(g);
        add_test_cell(sim.state, x, y, g, 0.3f, 10.f);   // mid-size: photosynthesis scales with width
    };
    // one row at the same depth: cells at equal depth don't shade each other, so any
    // difference comes from CO2, not light
    for (int k = 0; k < 60; ++k) add(crowd, 600.f + k * 20.f, 30.f);
    add(loner, 600.f, 30.f);
    crowd.reproduction.population_cap = 0;
    loner.reproduction.population_cap = 0;
    for (int t = 0; t < 600; ++t) {
        crowd.tick_once();
        loner.tick_once();
    }
    // photosynthesis scales with width, so a full row's draw per unit width is fixed (~8% here)
    EXPECT_LT(crowd.co2.sample(1190.f, 30.f), 0.95f * loner.co2.sample(600.f, 30.f)) << "the patch drew CO2 down";
    double crowd_mean = 0.0;
    for (float e : crowd.state.energy) crowd_mean += e;
    crowd_mean /= crowd.state.energy.size();
    EXPECT_LT(crowd_mean, loner.state.energy[0]) << "so each crowded cell earned less";
}

TEST(Gas, RelaxToBackgroundWithNoCells) {
    Simulation sim(0, 1);
    for (float& v : sim.co2.values) v = 0.2f;
    for (int t = 0; t < 60 * 120; ++t) sim.tick_once();
    for (float v : sim.co2.values) ASSERT_NEAR(v, 1.f, 0.01f);
    for (float v : sim.o2.values) ASSERT_NEAR(v, 1.f, 0.01f);
}

TEST(Gas, NeverNegative) {
    ScalarField co2 = gas(0.01f);
    co2.deposit(100.f, 100.f, -50.f);
    co2.step(dt);
    for (float v : co2.values) ASSERT_GE(v, 0.f);
}

// --------- RESPIRATION --------- //

namespace {

float upkeep_loss(float respiration, float o2_level, ScalarField* co2_out = nullptr, ScalarField* o2_out = nullptr) {
    SimState s;
    add_test_cell(s, 100.f, 100.f, make_blank_genome(), 0.5f);
    s.expr[0][RESPIRATION] = respiration;
    ScalarField co2 = gas(1.f), o2 = gas(o2_level);
    apply_energy_upkeep(s, 0.01f, pinned_metabolism(), dt, &co2, &o2);
    if (co2_out) *co2_out = co2;
    if (o2_out) *o2_out = o2;
    return 0.5f - s.energy[0];
}

}

TEST(Respiration, SavesUpkeepWithOxygen) {
    EXPECT_LT(upkeep_loss(1.f, 1.f), upkeep_loss(0.f, 1.f));
    EXPECT_NEAR(upkeep_loss(1.f, 1.f), 0.01f * (1.f - pinned_metabolism().respiration_saving), 1e-6f);
}

TEST(Respiration, NoOxygenNoSaving) {
    EXPECT_NEAR(upkeep_loss(1.f, 0.f), 0.01f, 1e-7f);
}

TEST(Respiration, ConsumesO2ReleasesCo2) {
    ScalarField co2, o2;
    const float loss = upkeep_loss(1.f, 1.f, &co2, &o2);
    const float saved = 0.01f - loss;
    const MetabolismParams m = pinned_metabolism();
    EXPECT_NEAR(-std::accumulate(o2.pending.begin(), o2.pending.end(), 0.0), m.gas_per_energy * saved, 1e-6);
    EXPECT_NEAR(std::accumulate(co2.pending.begin(), co2.pending.end(), 0.0), m.gas_per_energy * saved, 1e-6);
}

// --------- WHOLE SIM --------- //

TEST(Determinism, SameSeedSameStateWithGases) {
    Simulation a(300, 31), b(300, 31);
    for (int t = 0; t < 300; ++t) {
        a.tick_once();
        b.tick_once();
    }
    EXPECT_EQ(a.state.energy, b.state.energy);
    EXPECT_EQ(a.co2.values, b.co2.values);
    EXPECT_EQ(a.o2.values, b.o2.values);
}
