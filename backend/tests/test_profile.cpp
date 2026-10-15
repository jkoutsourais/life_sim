#include <gtest/gtest.h>

#include "profile.h"
#include "simulation.h"

// --------- PER-TICK BOOKKEEPING --------- //

TEST(TickProfile, TracksWhichSystemsReportedThisTick) {
    TickProfile p;
    p.begin_tick();
    for (int s = 0; s < SYS_COUNT - 1; ++s) p.record(s, 0.1);
    EXPECT_FALSE(p.all_recorded()) << "last system never reported";

    p.record(SYS_COUNT - 1, 0.1);
    EXPECT_TRUE(p.all_recorded());

    p.begin_tick();
    EXPECT_FALSE(p.all_recorded()) << "flags reset each tick";
}

TEST(TickProfile, EverySystemHasAName) {
    for (int s = 0; s < SYS_COUNT; ++s) {
        EXPECT_STRNE(profile_system_name(s), "") << "system " << s;
    }
}

// --------- AVERAGING --------- //

TEST(TickProfile, FirstSampleSeedsTheAverage) {
    TickProfile p;
    p.begin_tick();
    p.record(SYS_GRN, 4.0);
    p.end_tick(5.0, 100);
    EXPECT_DOUBLE_EQ(p.avg_ms[SYS_GRN], 4.0);
    EXPECT_DOUBLE_EQ(p.avg_tick_ms, 5.0);
}

TEST(TickProfile, RollingAverageConverges) {
    TickProfile p;
    for (int t = 0; t < 10; ++t) {
        p.begin_tick();
        p.record(SYS_GRN, 1.0);
        p.end_tick(1.0, 100);
    }
    // cost jumps to 3 ms and stays there: the average should approach it, not overshoot
    for (int t = 0; t < 10 * TickProfile::window_ticks; ++t) {
        p.begin_tick();
        p.record(SYS_GRN, 3.0);
        p.end_tick(3.0, 100);
        ASSERT_LE(p.avg_ms[SYS_GRN], 3.0);
    }
    EXPECT_NEAR(p.avg_ms[SYS_GRN], 3.0, 1e-3);
    EXPECT_DOUBLE_EQ(p.last_ms[SYS_GRN], 3.0);
}

// --------- NORMALISATION --------- //

TEST(TickProfile, PerThousandCellsNormalisation) {
    TickProfile p;
    p.begin_tick();
    p.record(SYS_GRN, 2.0);        // 2 ms = 2000 us
    p.end_tick(2.0, 4000);         // over 4k cells -> 500 us per 1k cells
    EXPECT_DOUBLE_EQ(p.us_per_1k_cells(SYS_GRN), 500.0);

    p.begin_tick();
    p.record(SYS_GRN, 2.0);
    p.end_tick(2.0, 0);
    EXPECT_DOUBLE_EQ(p.us_per_1k_cells(SYS_GRN), 0.0) << "no cells -> no division by zero";
}

// --------- WIRED INTO THE TICK --------- //

// The clock ticks in ~100 ns steps, so sub-parts can measure exactly equal to their
// parent and the double sum rounds a hair above it. 1 ns of slack absorbs rounding;
// a part counted twice would still be off by a whole part's time.
const double sum_tolerance_ms = 1e-6;

TEST(TickProfile, RecordsEverySystemEachTick) {
    Simulation sim(50, 1);
    sim.tick_once();
    EXPECT_TRUE(sim.profile.all_recorded()) << "a system in tick_once isn't wrapped in PROFILE_SYSTEM";
    EXPECT_EQ(sim.profile.ticks_recorded, 1u);
    EXPECT_EQ(sim.profile.cell_count, sim.state.x.size());
}

// Only top-level systems add up to the tick — sub-parts are already inside their parent.
TEST(TickProfile, SystemTimesSumToAtMostTickTotal) {
    Simulation sim(200, 1);
    for (int t = 0; t < 20; ++t) {
        sim.tick_once();
        double sum = 0.0;
        for (int s = 0; s < SYS_COUNT; ++s) {
            if (profile_system_parent(s) == -1) sum += sim.profile.last_ms[s];
        }
        ASSERT_GT(sim.profile.last_tick_ms, 0.0);
        ASSERT_LE(sum, sim.profile.last_tick_ms + sum_tolerance_ms);
    }
}

TEST(TickProfile, SubPartsSumToAtMostParent) {
    Simulation sim(200, 1);
    for (int t = 0; t < 20; ++t) {
        sim.tick_once();
        std::array<double, SYS_COUNT> child_sum{};
        for (int s = 0; s < SYS_COUNT; ++s) {
            const int parent = profile_system_parent(s);
            if (parent != -1) child_sum[parent] += sim.profile.last_ms[s];
        }
        for (int s = 0; s < SYS_COUNT; ++s) {
            ASSERT_LE(child_sum[s], sim.profile.last_ms[s] + sum_tolerance_ms) << profile_system_name(s);
        }
    }
}

TEST(TickProfile, SubPartsComeRightAfterTheirParent) {
    // the panel draws a parent's sub-parts as the rows directly below it
    for (int s = 0; s < SYS_COUNT; ++s) {
        const int parent = profile_system_parent(s);
        if (parent == -1) continue;
        EXPECT_LT(parent, s);
        for (int between = parent + 1; between < s; ++between) {
            EXPECT_EQ(profile_system_parent(between), parent) << profile_system_name(s) << " is separated from its parent";
        }
    }
}

TEST(Profiling, DoesNotChangeSimResults) {
    Simulation on(100, 3);
    Simulation off(100, 3);
    off.profiling = false;
    for (int t = 0; t < 300; ++t) {
        on.tick_once();
        off.tick_once();
    }
    EXPECT_EQ(off.profile.ticks_recorded, 0u) << "profiling off records nothing";
    EXPECT_EQ(on.state.cell_id, off.state.cell_id);
    EXPECT_EQ(on.state.x, off.state.x);
    EXPECT_EQ(on.state.y, off.state.y);
    EXPECT_EQ(on.state.energy, off.state.energy);
    EXPECT_EQ(on.state.expr, off.state.expr);
}
