#include <gtest/gtest.h>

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
    for (int t = 0; t < 5; ++t) sim.tick_once();
    for (uint64_t b : sim.state.birth_tick) EXPECT_EQ(b, 0u) << "founders are born at tick 0";

    const size_t i = add_cell(sim.state, sim.tick);
    EXPECT_EQ(sim.state.birth_tick[i], 5u);
    EXPECT_EQ(age_ticks(sim.state, i, sim.tick + 3), 3u);
}
