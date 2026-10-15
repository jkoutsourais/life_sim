#include <gtest/gtest.h>

#include "profile.h"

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
