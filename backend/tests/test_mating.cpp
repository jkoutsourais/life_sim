#include <gtest/gtest.h>
#include <cmath>
#include <random>

#include "colour.h"
#include "mutation.h"
#include "simulation.h"
#include "test_helpers.h"

namespace {

const float dt = 1.f / 60.f;

Genome sexed(uint8_t sex) {
    Genome g = make_blank_genome();
    g.sex = sex;
    return g;
}

// Two cells `gap` apart (centre distance), both wanting to mate unless told otherwise.
SimState pair(uint8_t sex_a, uint8_t sex_b, float distance = 15.f, float energy = 0.9f, float mate_a = 1.f, float mate_b = 1.f) {
    SimState s;
    add_test_cell(s, 500.f, 500.f, sexed(sex_a), energy, 10.f);
    add_test_cell(s, 500.f + distance, 500.f, sexed(sex_b), energy, 10.f);
    s.expr[0][MATE] = mate_a;
    s.expr[1][MATE] = mate_b;
    return s;
}

void mate_once(SimState& s, uint64_t tick = 10, const ReproductionParams& r = ReproductionParams{}) {
    SpatialHash h;
    build_spatial_hash(h, s, 2560.f, 1440.f, 40.f);
    apply_mating(s, h, r, MutationParams{}, 42, tick, dt);
}

}

// --------- WHEN MATING HAPPENS --------- //

TEST(Mating, NeedsOppositeSexes) {
    SimState same = pair(0, 0);
    mate_once(same);
    EXPECT_EQ(same.x.size(), 2u);

    SimState opposite = pair(0, 1);
    mate_once(opposite);
    EXPECT_EQ(opposite.x.size(), 3u);
}

TEST(Mating, NeedsContact) {
    SimState apart = pair(0, 1, 25.f);   // radii 10 + 10: 25 apart is a gap
    mate_once(apart);
    EXPECT_EQ(apart.x.size(), 2u);
}

TEST(Mating, BothMustWant) {
    SimState s = pair(0, 1, 15.f, 0.9f, 1.f, 0.f);
    mate_once(s);
    EXPECT_EQ(s.x.size(), 2u);
}

TEST(Mating, NeedsEnergy) {
    const ReproductionParams r;
    SimState s = pair(0, 1, 15.f, r.mate_energy_min - 0.01f);
    mate_once(s);
    EXPECT_EQ(s.x.size(), 2u);
}

TEST(Mating, EnergyFromBothParents) {
    const ReproductionParams r;
    SimState s;
    add_test_cell(s, 500.f, 500.f, sexed(0), 0.9f, 10.f);
    add_test_cell(s, 515.f, 500.f, sexed(1), 0.7f, 10.f);
    s.expr[0][MATE] = s.expr[1][MATE] = 1.f;
    mate_once(s);
    ASSERT_EQ(s.x.size(), 3u);

    const float give_a = (0.9f - r.mating_cost) * r.mating_share;
    const float give_b = (0.7f - r.mating_cost) * r.mating_share;
    EXPECT_NEAR(s.energy[0], 0.9f - r.mating_cost - give_a, 1e-6f);
    EXPECT_NEAR(s.energy[1], 0.7f - r.mating_cost - give_b, 1e-6f);
    EXPECT_NEAR(s.energy[2], give_a + give_b, 1e-6f);
}

TEST(Mating, OnePairingPerCellPerTick) {
    SimState s;
    add_test_cell(s, 500.f, 500.f, sexed(0), 0.9f, 10.f);
    add_test_cell(s, 512.f, 500.f, sexed(1), 0.9f, 10.f);
    add_test_cell(s, 488.f, 500.f, sexed(1), 0.9f, 10.f);   // a second partner touching the first
    for (int k = 0; k < 3; ++k) s.expr[k][MATE] = 1.f;
    mate_once(s);
    EXPECT_EQ(s.x.size(), 4u) << "cell 0 mates once; the leftover male has no free partner";
}

TEST(Mating, OffspringIsNewbornBetweenParents) {
    SimState s = pair(0, 1, 16.f);
    s.expr[0].fill(0.8f);
    s.expr[0][MATE] = 1.f;
    mate_once(s, 77);
    ASSERT_EQ(s.x.size(), 3u);
    EXPECT_EQ(s.birth_tick[2], 77u);
    EXPECT_FLOAT_EQ(s.x[2], 508.f);
    EXPECT_FLOAT_EQ(s.y[2], 500.f);
    for (float v : s.expr[2]) EXPECT_FLOAT_EQ(v, 0.f) << "expression is born fresh";
}

TEST(Mating, NotTheSameTickAsDividing) {
    SimState s = pair(0, 1);
    s.last_repro_tick[0] = 10;   // as if it divided earlier this tick
    mate_once(s, 10);
    EXPECT_EQ(s.x.size(), 2u);
}

// --------- CROSSOVER --------- //

namespace {

// Parent genomes that are easy to tell apart: every active gene's bias is +1 in A, -1 in B.
std::pair<Genome, Genome> marked_parents() {
    std::mt19937 gen(3);
    Genome a = make_genome(gen, dt, GenomeParams{});
    Genome b = a;   // same topology + ids
    for (int j = 0; j < max_genome_size; ++j) {
        a.bias[j] = 1.f;
        b.bias[j] = -1.f;
    }
    return { a, b };
}

}

TEST(Crossover, MatchingGenesComeFromBothParents) {
    auto [a, b] = marked_parents();
    int from_a = 0, from_b = 0;
    for (uint64_t t = 0; t < 200; ++t) {
        CellRng rng(1, t, 0, RNG_OP_CROSSOVER);
        const Genome child = crossover(a, b, true, rng);
        for (int j = OUTPUT_START; j < max_genome_size; ++j) {
            if (!child.node_active[j]) continue;
            from_a += child.bias[j] > 0.f;
            from_b += child.bias[j] < 0.f;
        }
    }
    const double share_a = from_a / double(from_a + from_b);
    EXPECT_NEAR(share_a, 0.5, 0.05) << "matching genes should come ~half from each parent";
}

TEST(Crossover, DisjointGenesFromFitterParent) {
    auto [a, b] = marked_parents();
    const int slot = INTERNAL_START + 5;
    a.node_active.set(slot);
    a.gene_id[slot] = 500;
    b.node_active.reset(slot);
    rebuild_derived(a);
    rebuild_derived(b);
    for (uint64_t t = 0; t < 50; ++t) {
        CellRng r1(2, t, 0, RNG_OP_CROSSOVER);
        EXPECT_TRUE(crossover(a, b, true, r1).node_active[slot]) << "A fitter: A's extra gene comes along";
        CellRng r2(2, t, 0, RNG_OP_CROSSOVER);
        EXPECT_FALSE(crossover(a, b, false, r2).node_active[slot]) << "B fitter: B doesn't have it";
    }
}

TEST(Crossover, AlignsByGeneIdNotSlot) {
    auto [a, b] = marked_parents();
    const int slot = INTERNAL_START + 6;
    a.node_active.set(slot);
    b.node_active.set(slot);
    a.gene_id[slot] = 600;   // same slot, different genes (switched on independently)
    b.gene_id[slot] = 700;
    for (uint64_t t = 0; t < 50; ++t) {
        CellRng rng(3, t, 0, RNG_OP_CROSSOVER);
        const Genome child = crossover(a, b, false, rng);
        EXPECT_EQ(child.gene_id[slot], 700u) << "different ids = disjoint: always from the fitter (B)";
        EXPECT_LT(child.bias[slot], 0.f);
    }
}

// --------- SEX + COLOUR --------- //

TEST(Sex, AsexualDaughterCopiesSexualOffspringRandom) {
    // asexual: daughter copies
    SimState s;
    add_test_cell(s, 500.f, 300.f, sexed(1), 1.f);
    s.expr[0][DIVIDE] = 1.f;
    apply_division(s, ReproductionParams{}, MutationParams{}, 42, 5, dt);
    ASSERT_EQ(s.x.size(), 2u);
    EXPECT_EQ(s.genome[1].sex, 1);
    EXPECT_EQ(s.grn[1].sex, 1) << "compact form carries sex too";

    // sexual: ~50/50
    int males = 0;
    const int n = 2000;
    auto [a, b] = marked_parents();
    for (uint64_t t = 0; t < n; ++t) {
        CellRng rng(4, t, 0, RNG_OP_CROSSOVER);
        males += crossover(a, b, true, rng).sex;
    }
    EXPECT_NEAR(males / double(n), 0.5, 0.04);
}

TEST(Colour, HybridHueIsBetweenParents) {
    EXPECT_NEAR(hue_blend(0.2f, 0.4f), 0.3f, 1e-5f);
    const float wrapped = hue_blend(0.95f, 0.05f);   // across the 0/1 seam: ~0.0, not 0.5
    EXPECT_TRUE(wrapped < 0.01f || wrapped > 0.99f) << wrapped;
}

// --------- WHOLE SIM --------- //

TEST(Determinism, SameSeedSameStateWithMating) {
    Simulation a(400, 23);
    Simulation b(400, 23);
    for (int t = 0; t < 300; ++t) {
        a.tick_once();
        b.tick_once();
    }
    EXPECT_EQ(a.state.cell_id, b.state.cell_id);
    EXPECT_EQ(a.state.x, b.state.x);
    EXPECT_EQ(a.state.hue, b.state.hue);
}
