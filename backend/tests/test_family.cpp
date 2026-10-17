#include <gtest/gtest.h>
#include <vector>

#include "inspect.h"
#include "look.h"
#include "simulation.h"
#include "test_helpers.h"

namespace {

const float dt = 1.f / 60.f;

// Make cell at `index` divide once (forced); returns the daughter's index.
size_t divide(SimState& s, size_t index, uint64_t tick) {
    s.energy[index] = 1.f;
    s.expr[index][DIVIDE] = 1.f;
    const size_t before = s.x.size();
    // only this cell may divide: silence the others for this call
    std::vector<float> saved(s.x.size());
    for (size_t k = 0; k < s.x.size(); ++k) {
        saved[k] = s.expr[k][DIVIDE];
        if (k != index) s.expr[k][DIVIDE] = 0.f;
    }
    apply_division(s, ReproductionParams{}, MutationParams{}, 42, tick, dt);
    for (size_t k = 0; k < saved.size(); ++k) s.expr[k][DIVIDE] = saved[k];
    EXPECT_EQ(s.x.size(), before + 1);
    return s.x.size() - 1;
}

bool in_family(const std::vector<uint8_t>& mask, const SimState& s, uint64_t id) {
    return mask[*find_cell(s, id)] != 0;
}

}

// --------- REGISTRY --------- //

TEST(Registry, FoundersHaveNoParent) {
    Simulation sim(5, 1);
    for (uint64_t id = 0; id < 5; ++id) {
        EXPECT_EQ(sim.state.lineage.parent[id], no_parent);
        EXPECT_EQ(sim.state.lineage.generation[id], 0u);
    }
}

TEST(Registry, DivisionRecordsParentAndGeneration) {
    SimState s;
    add_test_cell(s, 500.f, 300.f, make_blank_genome(), 1.f);
    const size_t d1 = divide(s, 0, 1);
    const size_t d2 = divide(s, d1, 2);
    EXPECT_EQ(s.lineage.parent[s.cell_id[d1]], s.cell_id[0]);
    EXPECT_EQ(s.lineage.generation[s.cell_id[d1]], 1u);
    EXPECT_EQ(s.lineage.parent[s.cell_id[d2]], s.cell_id[d1]);
    EXPECT_EQ(s.lineage.generation[s.cell_id[d2]], 2u);
}

TEST(Registry, MatingRecordsFitterParent) {
    SimState s;
    Genome a = make_blank_genome(); a.sex = 0;
    Genome b = make_blank_genome(); b.sex = 1;
    add_test_cell(s, 500.f, 500.f, a, 0.9f, 10.f);   // fitter
    add_test_cell(s, 515.f, 500.f, b, 0.7f, 10.f);
    s.expr[0][MATE] = s.expr[1][MATE] = 1.f;
    SpatialHash h;
    build_spatial_hash(h, s, 2560.f, 1440.f, 40.f);
    apply_mating(s, h, ReproductionParams{}, MutationParams{}, 42, 5, dt);
    ASSERT_EQ(s.x.size(), 3u);
    EXPECT_EQ(s.lineage.parent[s.cell_id[2]], s.cell_id[0]);
    EXPECT_EQ(s.lineage.generation[s.cell_id[2]], 1u);
}

// --------- FAMILY --------- //
// Tree: founder F -> A, B (siblings) ; A -> A1 ; unrelated founder U.

class FamilyTree : public ::testing::Test {
protected:
    SimState s;
    uint64_t F, A, B, A1, U;
    void SetUp() override {
        add_test_cell(s, 500.f, 300.f, make_blank_genome(), 1.f);
        add_test_cell(s, 900.f, 300.f, make_blank_genome(), 1.f);
        F = s.cell_id[0];
        U = s.cell_id[1];
        const size_t a = divide(s, 0, 1);
        const size_t b = divide(s, 0, 2);
        const size_t a1 = divide(s, a, 3);
        A = s.cell_id[a];
        B = s.cell_id[b];
        A1 = s.cell_id[a1];
    }
};

TEST_F(FamilyTree, ZeroGenerationsIsCellAndDescendants) {
    const auto mask = family_mask(s, A, 0);
    EXPECT_TRUE(in_family(mask, s, A));
    EXPECT_TRUE(in_family(mask, s, A1));
    EXPECT_FALSE(in_family(mask, s, B)) << "sibling needs k >= 1";
    EXPECT_FALSE(in_family(mask, s, F));
}

TEST_F(FamilyTree, OneGenerationIncludesSiblings) {
    const auto mask = family_mask(s, A, 1);
    for (uint64_t id : { F, A, B, A1 }) EXPECT_TRUE(in_family(mask, s, id)) << id;
    EXPECT_FALSE(in_family(mask, s, U));
}

TEST_F(FamilyTree, UnrelatedFoundersExcluded) {
    const auto mask = family_mask(s, A1, 20);   // way past the root
    EXPECT_FALSE(in_family(mask, s, U));
    EXPECT_TRUE(in_family(mask, s, B));
}

TEST_F(FamilyTree, DeadAncestorsStillLink) {
    s.alive[*find_cell(s, F)] = 0;
    remove_dead_cells(s);
    const auto mask = family_mask(s, A, 1);
    EXPECT_TRUE(in_family(mask, s, B)) << "siblings stay related after their parent dies";
    EXPECT_EQ(mask.size(), s.x.size());
}

// --------- RENDER --------- //

TEST(CellQuads, DimmedOutsideFamily) {
    SimState s;
    add_test_cell(s, 0.f, 0.f, make_blank_genome());
    add_test_cell(s, 50.f, 0.f, make_blank_genome());
    s.hue[0] = s.hue[1] = 0.3f;
    const std::vector<uint8_t> family = { 1, 0 };
    std::vector<CellQuad> quads;
    build_cell_quads(s, Lens::Lineage, 0, ForceParams{}, quads, &family);
    const Rgb full = lineage_colour(0.3f);
    EXPECT_EQ(quads[0].colour.g, full.g);
    EXPECT_LT(quads[1].colour.g, full.g / 2) << "non-family dimmed";
}
