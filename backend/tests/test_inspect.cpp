#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "inspect.h"
#include "simulation.h"
#include "test_helpers.h"

// --------- PICKING --------- //

TEST(Pick, SelectsCellUnderCursor) {
    SimState s;
    add_test_cell(s, 100.f, 100.f, make_blank_genome(), 1.f, 10.f);
    add_test_cell(s, 300.f, 300.f, make_blank_genome(), 1.f, 10.f);

    const auto picked = pick_cell(s, 305.f, 296.f);
    ASSERT_TRUE(picked.has_value());
    EXPECT_EQ(*picked, s.cell_id[1]);
}

TEST(Pick, NoneInEmptyWater) {
    SimState s;
    add_test_cell(s, 100.f, 100.f, make_blank_genome(), 1.f, 10.f);
    EXPECT_FALSE(pick_cell(s, 111.f, 100.f).has_value()) << "just outside the radius";
    EXPECT_FALSE(pick_cell(SimState{}, 0.f, 0.f).has_value()) << "no cells at all";
}

TEST(Pick, OverlapChoosesNearestCenter) {
    SimState s;
    add_test_cell(s, 100.f, 100.f, make_blank_genome(), 1.f, 20.f);
    add_test_cell(s, 110.f, 100.f, make_blank_genome(), 1.f, 20.f);
    EXPECT_EQ(*pick_cell(s, 108.f, 100.f), s.cell_id[1]);
    EXPECT_EQ(*pick_cell(s, 102.f, 100.f), s.cell_id[0]);
    EXPECT_EQ(*pick_cell(s, 105.f, 100.f), s.cell_id[0]) << "exact tie -> lower id";
}

// --------- SELECTION --------- //

TEST(Selection, FollowsCellAcrossCompaction) {
    SimState s;
    for (int k = 0; k < 5; ++k) add_test_cell(s, static_cast<float>(k), 0.f, make_blank_genome());
    Selection sel;
    sel.select(s.cell_id[1]);

    s.alive[0] = 0;   // swap-and-pop moves cells around
    s.alive[3] = 0;
    remove_dead_cells(s);
    sel.update(s, 10);

    ASSERT_TRUE(sel.index.has_value());
    EXPECT_EQ(s.cell_id[*sel.index], 1u);
    EXPECT_FLOAT_EQ(s.x[*sel.index], 1.f);
    EXPECT_FALSE(sel.died_at_tick.has_value());
}

TEST(Selection, ReportsDeathTick) {
    SimState s;
    add_test_cell(s, 0.f, 0.f, make_blank_genome());
    add_test_cell(s, 0.f, 0.f, make_blank_genome());
    Selection sel;
    sel.select(s.cell_id[0]);
    sel.update(s, 5);

    s.alive[0] = 0;
    remove_dead_cells(s);
    sel.update(s, 123);
    EXPECT_FALSE(sel.index.has_value());
    ASSERT_TRUE(sel.died_at_tick.has_value());
    EXPECT_EQ(*sel.died_at_tick, 123u);

    sel.update(s, 200);
    EXPECT_EQ(*sel.died_at_tick, 123u) << "death tick is recorded once, not refreshed";
}

TEST(Selection, TwoPinsResolveIndependently) {
    SimState s;
    for (int k = 0; k < 4; ++k) add_test_cell(s, static_cast<float>(k), 0.f, make_blank_genome());
    Selection a, b;
    a.select(s.cell_id[0]);
    b.select(s.cell_id[2]);

    s.alive[0] = 0;
    remove_dead_cells(s);
    a.update(s, 7);
    b.update(s, 7);

    EXPECT_EQ(*a.died_at_tick, 7u);
    ASSERT_TRUE(b.index.has_value());
    EXPECT_EQ(s.cell_id[*b.index], 2u);
}

// --------- AGE --------- //

TEST(BirthTick, SetAtBirth) {
    Simulation sim(10, 1);
    sim.reproduction.population_cap = 0;   // founders only: no daughters born mid-test
    for (int t = 0; t < 5; ++t) sim.tick_once();
    for (uint64_t b : sim.state.birth_tick) EXPECT_EQ(b, 0u) << "founders are born at tick 0";

    const size_t i = add_cell(sim.state, sim.tick);
    EXPECT_EQ(sim.state.birth_tick[i], 5u);
    EXPECT_EQ(age_ticks(sim.state, i, sim.tick + 3), 3u);
}

// --------- GENE NAMES + LAYOUT --------- //

TEST(GeneNames, EveryUsedSlotHasAName) {
    EXPECT_EQ(gene_name(LIGHT), "light");
    EXPECT_EQ(gene_name(DEPTH), "depth");
    EXPECT_EQ(gene_name(MOTILITY_X_NEG), "motility_x-");
    EXPECT_EQ(gene_name(DIVIDE), "divide");
    EXPECT_EQ(gene_name(POS_ID_START), "pos_id_0");
    EXPECT_EQ(gene_name(INTERNAL_START + 2), "internal_2");
    for (int g = 0; g < max_genome_size; ++g) {
        EXPECT_FALSE(gene_name(g).empty()) << "slot " << g;
    }
}

TEST(GraphLayout, ColumnsOrderedByBlock) {
    EXPECT_LT(gene_column(LIGHT), gene_column(POS_ID_START));
    EXPECT_EQ(gene_column(POS_ID_START), gene_column(INTERNAL_START)) << "POS_ID and internal share the middle column";
    EXPECT_LT(gene_column(INTERNAL_START), gene_column(MOTILITY_X));

    // rows are unique within a column and start at 0
    for (int col = 0; col < 3; ++col) {
        std::vector<int> rows;
        for (int g = 0; g < max_genome_size; ++g) {
            if (gene_column(g) == col) rows.push_back(gene_row(g));
        }
        std::sort(rows.begin(), rows.end());
        for (size_t k = 0; k < rows.size(); ++k) EXPECT_EQ(rows[k], static_cast<int>(k)) << "column " << col;
    }
}

// --------- HISTORY --------- //

TEST(GeneHistory, KeepsLastNSamples) {
    GeneHistory h;
    h.track(7);
    std::array<float, max_genome_size> e{};
    for (int t = 0; t < GeneHistory::capacity + 5; ++t) {
        e[LIGHT] = static_cast<float>(t);
        h.push(e);
    }
    EXPECT_EQ(h.count, GeneHistory::capacity);
    EXPECT_FLOAT_EQ(h.sample(0)[LIGHT], 5.f) << "oldest kept sample";
    EXPECT_FLOAT_EQ(h.sample(h.count - 1)[LIGHT], static_cast<float>(GeneHistory::capacity + 4)) << "newest";
}

TEST(GeneHistory, ResetsOnNewSelection) {
    GeneHistory h;
    h.track(1);
    h.push({});
    h.push({});
    h.track(1);
    EXPECT_EQ(h.count, 2) << "same cell: keep history";
    h.track(2);
    EXPECT_EQ(h.count, 0) << "new cell: no history bleeding across";
}

// --------- "WHY IS THIS GENE HIGH?" --------- //

namespace {

// Two inputs + an internal gene feeding MOTILITY_X, with tau = dt so one tick lands on target.
Genome breakdown_genome(float dt) {
    Genome g = make_blank_genome(dt);
    connect(g, MOTILITY_X, LIGHT, 2.f);
    connect(g, MOTILITY_X, ENERGY, -3.f);
    connect(g, MOTILITY_X, INTERNAL_START, 0.5f);
    connect(g, INTERNAL_START, LIGHT, 1.f);
    g.bias[MOTILITY_X] = 0.25f;
    rebuild_derived(g);
    return g;
}

}

TEST(Contributions, SumPlusBiasMatchesGrnTotal) {
    const float dt = 1.f / 60.f;
    SimState s;
    add_test_cell(s, 0.f, 360.f, breakdown_genome(dt), 0.4f);
    s.current_sun_intensity[0] = 0.8f;
    update_grn(s, 720.f, dt);   // settle inputs + internal into expr

    const GeneBreakdown b = explain_gene(s.genome[0], s.expr[0], MOTILITY_X);
    float sum = b.bias;
    for (const Contribution& c : b.terms) sum += c.term;
    EXPECT_FLOAT_EQ(b.total, sum);

    // next tick, same world -> same inputs; tau = dt means the level jumps to b.target
    update_grn(s, 720.f, dt);
    EXPECT_NEAR(s.expr[0][MOTILITY_X], b.target, 1e-6f) << "breakdown disagrees with update_grn";
}

TEST(Contributions, SortedByMagnitude) {
    SimState s;
    add_test_cell(s, 0.f, 360.f, breakdown_genome(1.f / 60.f), 0.9f);
    s.current_sun_intensity[0] = 0.5f;
    update_grn(s, 720.f, 1.f / 60.f);

    const GeneBreakdown b = explain_gene(s.genome[0], s.expr[0], MOTILITY_X);
    ASSERT_EQ(b.terms.size(), 3u);
    for (size_t k = 1; k < b.terms.size(); ++k) {
        EXPECT_GE(std::abs(b.terms[k - 1].term), std::abs(b.terms[k].term));
    }
    EXPECT_EQ(b.terms[0].source, ENERGY) << "-3 * 0.9 is the biggest push";
}

TEST(Contributions, ExcludeInactiveConnections) {
    Genome g = breakdown_genome(1.f / 60.f);
    g.conn_active.reset(conn_index(MOTILITY_X, ENERGY));
    rebuild_derived(g);

    std::array<float, max_genome_size> e{};
    e[LIGHT] = 1.f;
    e[ENERGY] = 1.f;
    const GeneBreakdown b = explain_gene(g, e, MOTILITY_X);
    for (const Contribution& c : b.terms) EXPECT_NE(c.source, ENERGY);
    EXPECT_EQ(b.terms.size(), 2u);
}

TEST(GeneDescriptions, EveryUsedSlotHasOne) {
    for (int g = 0; g < max_genome_size; ++g) {
        EXPECT_FALSE(gene_description(g).empty()) << gene_name(g);
    }
    EXPECT_NE(gene_description(LIGHT), gene_description(ENERGY));
    EXPECT_NE(gene_description(INTERNAL_START).find("memory"), std::string::npos);
}

// --------- PIN RULES (click = inspect, shift+click = add, max 2) --------- //

TEST(PinRules, PlainClickAlwaysTargetsInspectSlot) {
    EXPECT_EQ(choose_pin(false, false), 0);
    EXPECT_EQ(choose_pin(false, true), 0);
}

TEST(PinRules, ShiftClickFillsInspectThenCompare) {
    EXPECT_EQ(choose_pin(true, false), 0) << "nothing inspected yet: shift+click starts there";
    EXPECT_EQ(choose_pin(true, true), 1) << "then adds the second cell for comparison";
}

// --------- E: BACK-OUT LADDER --------- //

TEST(EscapeLadder, ClosesFocusedPanelFirst) {
    EXPECT_EQ(escape_action(0, true, true), EscapeAction::CloseInspect);
    EXPECT_EQ(escape_action(1, true, true), EscapeAction::CloseCompare);
}

TEST(EscapeLadder, ThenCompareThenInspect) {
    EXPECT_EQ(escape_action(-1, true, true), EscapeAction::CloseCompare);
    EXPECT_EQ(escape_action(-1, true, false), EscapeAction::CloseInspect);
    EXPECT_EQ(escape_action(-1, false, true), EscapeAction::CloseCompare);
}

TEST(EscapeLadder, NoPanelsLeftDropsToSelect) {
    EXPECT_EQ(escape_action(-1, false, false), EscapeAction::SelectTool);
}

// --------- HISTORY TABS (08b) --------- //

TEST(GeneCategory, EveryUsedSlotHasExactlyOne) {
    for (int g = 0; g < max_genome_size; ++g) {
        const int c = static_cast<int>(gene_category(g));
        EXPECT_GE(c, 0) << gene_name(g);
        EXPECT_LT(c, static_cast<int>(GeneCategory::Count)) << gene_name(g);
        EXPECT_GT(std::string(gene_category_name(gene_category(g))).size(), 0u);
    }
}

TEST(GeneCategory, BlocksMapAsExpected) {
    for (int g : { LIGHT, ENERGY, DEPTH, CROWDING }) EXPECT_EQ(gene_category(g), GeneCategory::Senses) << gene_name(g);
    for (int g : { MOTILITY_X, MOTILITY_X_NEG, MOTILITY_Y, MOTILITY_Y_NEG }) EXPECT_EQ(gene_category(g), GeneCategory::Movement) << gene_name(g);
    for (int g : { PHOTOSYNTHESIS, RESPIRATION, DIVIDE, MATE, PHAGOCYTOSIS }) EXPECT_EQ(gene_category(g), GeneCategory::Metabolism) << gene_name(g);
    EXPECT_EQ(gene_category(POS_ID_START), GeneCategory::Internal);
    EXPECT_EQ(gene_category(INTERNAL_START + 3), GeneCategory::Internal);
}

TEST(GeneHistory, StrideRecordsEveryNth) {
    GeneHistory h;
    h.stride = 12;
    h.track(1);
    std::array<float, max_genome_size> e{};
    for (int t = 0; t < 120; ++t) {
        e[LIGHT] = static_cast<float>(t);
        h.offer(e);
    }
    EXPECT_EQ(h.count, 10);
    EXPECT_FLOAT_EQ(h.sample(0)[LIGHT], 0.f);
    EXPECT_FLOAT_EQ(h.sample(1)[LIGHT], 12.f);
    EXPECT_FLOAT_EQ(h.sample(9)[LIGHT], 108.f);
}

TEST(GeneHistory, StrideAndTrackingReset) {
    GeneHistory h;
    h.stride = 12;
    h.track(1);
    for (int t = 0; t < 30; ++t) h.offer({});
    h.track(2);
    EXPECT_EQ(h.count, 0);
    h.offer({});
    EXPECT_EQ(h.count, 1) << "a new cell starts sampling immediately, not mid-stride";
}
