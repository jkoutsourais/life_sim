#include <gtest/gtest.h>
#include <cmath>

#include "simulation.h"
#include "test_helpers.h"

namespace {

const float dt = 1.f / 60.f;

// One cell ready to divide: chosen energy, divide output forced to `divide`.
SimState one_cell(float energy, float divide = 1.f) {
    SimState s;
    add_test_cell(s, 500.f, 300.f, make_blank_genome(), energy, 8.f);
    s.expr[0][DIVIDE] = divide;
    return s;
}

void divide_once(SimState& s, uint64_t tick = 10, const ReproductionParams& r = ReproductionParams{}) {
    apply_division(s, r, MutationParams{}, 42, tick, dt);
}

}

// --------- DIVISION --------- //

TEST(Division, NeedsEnergyAboveThreshold) {
    const ReproductionParams r;
    SimState low = one_cell(r.divide_energy_min - 0.01f);
    divide_once(low);
    EXPECT_EQ(low.x.size(), 1u);

    SimState high = one_cell(r.divide_energy_min + 0.01f);
    divide_once(high);
    EXPECT_EQ(high.x.size(), 2u);
}

TEST(Division, ProbabilityFollowsDivideOutput) {
    int births_off = 0, births_on = 0, births_third = 0;
    const int trials = 3000;
    for (uint64_t t = 0; t < trials; ++t) {
        SimState off = one_cell(1.f, 0.f);
        divide_once(off, t);
        births_off += off.x.size() == 2;

        SimState on = one_cell(1.f, 1.f);
        divide_once(on, t);
        births_on += on.x.size() == 2;

        SimState third = one_cell(1.f, 0.3f);
        divide_once(third, t);
        births_third += third.x.size() == 2;
    }
    EXPECT_EQ(births_off, 0);
    EXPECT_EQ(births_on, trials);
    EXPECT_NEAR(births_third / double(trials), 0.3, 0.03);
}

TEST(Division, SplitsEnergyMinusCost) {
    const ReproductionParams r;
    SimState s = one_cell(0.9f);
    divide_once(s);
    ASSERT_EQ(s.x.size(), 2u);
    const float each = (0.9f - r.division_cost) / 2.f;
    EXPECT_FLOAT_EQ(s.energy[0], each);
    EXPECT_FLOAT_EQ(s.energy[1], each);
}

TEST(Division, DaughterIsNewbornNearParent) {
    SimState s = one_cell(1.f);
    s.expr[0].fill(0.7f);   // parent's working memory must not be inherited
    divide_once(s, 123);
    ASSERT_EQ(s.x.size(), 2u);

    EXPECT_EQ(s.cell_id[1], 1u);
    EXPECT_EQ(s.birth_tick[1], 123u);
    for (float v : s.expr[1]) EXPECT_FLOAT_EQ(v, 0.f);
    EXPECT_NEAR(std::log(s.radius[1] / s.radius[0]), 0.f, 5.f * ReproductionParams{}.radius_log_sigma)
        << "size is inherited with a small drift";
    const float d = std::hypot(s.x[1] - s.x[0], s.y[1] - s.y[0]);
    EXPECT_NEAR(d, s.radius[0], 1e-3f);
}

TEST(Division, RespectsPopulationCap) {
    SimState s;
    for (int k = 0; k < 10; ++k) {
        add_test_cell(s, 100.f + 10.f * k, 300.f, make_blank_genome(), 1.f);
        s.expr[k][DIVIDE] = 1.f;
    }
    ReproductionParams r;
    r.population_cap = 12;
    divide_once(s, 10, r);
    EXPECT_EQ(s.x.size(), 12u);

    r.population_cap = 5;   // already above: nobody divides
    divide_once(s, 11, r);
    EXPECT_EQ(s.x.size(), 12u);
}

TEST(Division, NewbornsDontDivideSameTick) {
    SimState s = one_cell(1.f);
    divide_once(s);
    EXPECT_EQ(s.x.size(), 2u) << "the daughter must not divide in the tick it was born";
}

TEST(Mutation, DaughterCompactMatchesGenome) {
    Simulation sim(0, 1);
    std::mt19937 gen(8);
    add_test_cell(sim.state, 500.f, 300.f, make_genome(gen, dt, GenomeParams{}), 1.f);
    sim.state.expr[0][DIVIDE] = 1.f;
    apply_division(sim.state, ReproductionParams{}, MutationParams{}, 42, 5, dt);
    ASSERT_EQ(sim.state.x.size(), 2u);

    const CompactGrn expected = compile_grn(sim.state.genome[1]);
    const CompactGrn& got = sim.state.grn[1];
    EXPECT_EQ(got.edge_count, expected.edge_count);
    EXPECT_EQ(got.node_mask, expected.node_mask);
    EXPECT_EQ(got.bias, expected.bias);
    EXPECT_EQ(got.w, expected.w);
    EXPECT_FLOAT_EQ(got.photo_capacity, expected.photo_capacity);
    EXPECT_NE(sim.state.genome[1].bias, sim.state.genome[0].bias) << "daughter genome should be mutated";
}

// --------- BRAIN COST --------- //

TEST(BrainCost, ScalesWithGenesAndConnections) {
    const MetabolismParams m;
    Genome brainy = make_blank_genome();
    connect(brainy, MOTILITY_X, INTERNAL_START, 1.f);
    connect(brainy, INTERNAL_START + 1, LIGHT, 1.f);
    connect(brainy, INTERNAL_START, INTERNAL_START + 1, 1.f);
    rebuild_derived(brainy);   // 2 internal genes, 3 connections

    SimState s;
    add_test_cell(s, 0.f, 0.f, make_blank_genome(), 0.5f);
    add_test_cell(s, 0.f, 0.f, brainy, 0.5f);
    apply_energy_upkeep(s, 0.f, m, dt);

    EXPECT_FLOAT_EQ(s.energy[0], 0.5f) << "no internal genes, no connections: no brain cost";
    EXPECT_NEAR(0.5f - s.energy[1], (2.f * m.cost_per_internal_gene + 3.f * m.cost_per_connection) * dt, 1e-7f)
        << "float spacing near 0.5 is ~6e-8, so this is as tight as the check can be";
}

// --------- WHOLE SIM --------- //

TEST(Determinism, SameSeedSameStateWithBirths) {
    Simulation a(150, 13);
    Simulation b(150, 13);
    for (int t = 0; t < 300; ++t) {
        a.tick_once();
        b.tick_once();
    }
    ASSERT_GT(a.state.next_cell_id, 150u) << "expected some births";
    EXPECT_EQ(a.state.cell_id, b.state.cell_id);
    EXPECT_EQ(a.state.x, b.state.x);
    EXPECT_EQ(a.state.energy, b.state.energy);
    EXPECT_EQ(a.state.next_gene_id, b.state.next_gene_id);
}

TEST(Evolution, PopulationPersists) {
    Simulation sim(300, 7);
    for (int t = 0; t < 3600; ++t) sim.tick_once();   // one simulated minute = one day
    EXPECT_GT(sim.state.next_cell_id, 400u) << "births should be happening";
    EXPECT_GT(sim.state.x.size(), 50u) << "population should survive a full day";
}
