#include <gtest/gtest.h>

#include "inspect.h"
#include "simulation.h"
#include "test_helpers.h"

namespace {

const float dt = 1.f / 60.f;

// Eater (radius 10) at the origin of the scene, prey (radius `prey_r`) `distance` away.
SimState scene(float distance, float prey_r = 6.f, float output = 1.f, float eater_e = 0.5f, float prey_e = 0.5f) {
    SimState s;
    add_test_cell(s, 500.f, 500.f, make_blank_genome(), eater_e, 10.f);
    add_test_cell(s, 500.f + distance, 500.f, make_blank_genome(), prey_e, prey_r);
    s.expr[0][PHAGOCYTOSIS] = output;
    return s;
}

void feed(SimState& s, const MetabolismParams& m = MetabolismParams{}) {
    SpatialHash h;
    build_spatial_hash(h, s, 2560.f, 1440.f, 40.f);
    apply_feeding(s, h, m, dt);
}

}

TEST(Feeding, NeedsContact) {
    SimState s = scene(20.f);   // radii 10 + 6: 20 apart is a gap
    feed(s);
    EXPECT_FLOAT_EQ(s.energy[1], 0.5f);
}

TEST(Feeding, OnlySmallerPrey) {
    SimState equal = scene(15.f, 10.f);
    feed(equal);
    EXPECT_FLOAT_EQ(equal.energy[1], 0.5f) << "equal size: not prey";

    SimState bigger = scene(15.f, 12.f);
    feed(bigger);
    EXPECT_FLOAT_EQ(bigger.energy[1], 0.5f);
}

TEST(Feeding, DrainScalesWithOutput) {
    const MetabolismParams m;
    SimState off = scene(12.f, 6.f, 0.f);
    feed(off);
    EXPECT_FLOAT_EQ(off.energy[1], 0.5f);

    SimState on = scene(12.f, 6.f, 1.f);
    feed(on);
    EXPECT_NEAR(0.5f - on.energy[1], m.feed_rate * dt, 1e-7f);

    SimState half = scene(12.f, 6.f, 0.5f);
    feed(half);
    EXPECT_NEAR(0.5f - half.energy[1], 0.5f * m.feed_rate * dt, 1e-7f);
}

TEST(Feeding, EfficiencyLosesSome) {
    const MetabolismParams m;
    SimState s = scene(12.f);
    feed(s);
    const float lost = 0.5f - s.energy[1];
    const float gained = s.energy[0] - 0.5f + m.feed_upkeep * dt;   // add back the running cost
    EXPECT_NEAR(gained, m.feed_efficiency * lost, 1e-7f);
    EXPECT_LT(gained, lost);
}

TEST(Feeding, RunningCostWhenOn) {
    const MetabolismParams m;
    SimState s;
    add_test_cell(s, 500.f, 500.f, make_blank_genome(), 0.5f, 10.f);
    s.expr[0][PHAGOCYTOSIS] = 1.f;
    feed(s);
    EXPECT_NEAR(s.energy[0], 0.5f - m.feed_upkeep * dt, 1e-7f);
}

TEST(Feeding, ManyEatersNeverOverdrain) {
    MetabolismParams m;
    m.feed_rate = 1000.f;   // each eater alone would take far more than the prey has
    SimState s;
    add_test_cell(s, 500.f, 500.f, make_blank_genome(), 0.1f, 4.f);   // small prey in the middle
    const float xs[3] = { 488.f, 512.f, 500.f };
    const float ys[3] = { 500.f, 500.f, 488.f };
    for (int k = 0; k < 3; ++k) {
        add_test_cell(s, xs[k], ys[k], make_blank_genome(), 0.2f, 10.f);
        s.expr[k + 1][PHAGOCYTOSIS] = 1.f;
    }
    feed(s, m);
    EXPECT_NEAR(s.energy[0], 0.f, 1e-6f) << "prey loses exactly what it had";
    const float base = 0.2f - m.feed_upkeep * dt;
    float total_gain = 0.f;
    for (int k = 1; k <= 3; ++k) total_gain += s.energy[k] - base;
    EXPECT_NEAR(total_gain, m.feed_efficiency * 0.1f, 1e-6f);
    EXPECT_NEAR(s.energy[1] - base, s.energy[2] - base, 1e-6f) << "equal eaters get equal shares";
}

TEST(Feeding, PreyCanStarveToDeath) {
    Simulation sim(0, 1);
    sim.reproduction.population_cap = 0;
    Genome eater = make_blank_genome(dt);
    eater.node_active.set(PHAGOCYTOSIS);
    eater.bias[PHAGOCYTOSIS] = 10.f;   // always feeding
    rebuild_derived(eater);
    add_test_cell(sim.state, 600.f, 30.f, eater, 0.5f, 10.f);
    add_test_cell(sim.state, 612.f, 30.f, make_blank_genome(dt), 0.3f, 5.f);
    const uint64_t prey_id = sim.state.cell_id[1];
    for (int t = 0; t < 600 && find_cell(sim.state, prey_id); ++t) sim.tick_once();
    EXPECT_FALSE(find_cell(sim.state, prey_id).has_value()) << "prey should be eaten within 10 s";
}

TEST(Feeding, EnergyCapRespected) {
    const MetabolismParams m;
    SimState s = scene(12.f, 6.f, 1.f, m.energy_max, 0.5f);
    feed(s);
    EXPECT_LE(s.energy[0], m.energy_max);
}

TEST(Determinism, SameSeedSameStateWithFeeding) {
    Simulation a(300, 41), b(300, 41);
    for (int t = 0; t < 300; ++t) {
        a.tick_once();
        b.tick_once();
    }
    EXPECT_EQ(a.state.cell_id, b.state.cell_id);
    EXPECT_EQ(a.state.energy, b.state.energy);
}
