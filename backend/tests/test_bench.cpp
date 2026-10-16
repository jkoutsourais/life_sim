#include <gtest/gtest.h>
#include <cmath>
#include <string>
#include <vector>

#include "bench.h"
#include "bench_stats.h"

// --------- STATS --------- //

TEST(BenchStats, MedianOddAndEvenCounts) {
    EXPECT_DOUBLE_EQ(median({3.0, 1.0, 2.0}), 2.0);
    EXPECT_DOUBLE_EQ(median({4.0, 1.0, 3.0, 2.0}), 2.5);
    EXPECT_DOUBLE_EQ(median({7.0}), 7.0);
    EXPECT_DOUBLE_EQ(median({}), 0.0);
}

TEST(BenchStats, FitsExponentOfPowerLaw) {
    const std::vector<double> n = {1000, 4000, 16000};
    for (double k : {1.0, 1.5, 2.0}) {
        std::vector<double> t;
        for (double v : n) t.push_back(0.003 * std::pow(v, k));
        EXPECT_NEAR(fit_exponent(n, t), k, 1e-9) << "k = " << k;
    }
}

TEST(BenchStats, ExponentIgnoresConstantFactor) {
    const std::vector<double> n = {1000, 4000, 16000};
    const std::vector<double> fast = {1.0, 4.1, 15.8};
    std::vector<double> slow;
    for (double v : fast) slow.push_back(v * 10.0);   // same code, 10x slower machine
    EXPECT_NEAR(fit_exponent(n, fast), fit_exponent(n, slow), 1e-9);
}

TEST(BenchStats, ExponentNeedsTwoUsablePoints) {
    EXPECT_DOUBLE_EQ(fit_exponent({1000}, {1.0}), 0.0);
    EXPECT_DOUBLE_EQ(fit_exponent({1000, 4000}, {0.0, 0.0}), 0.0) << "zero times are skipped";
}

// --------- BENCH RUN --------- //

TEST(Bench, ResultsCoverEverySystemAndSize) {
    const BenchResult r = run_bench({20, 40}, 2, 5, 42);
    ASSERT_EQ(r.sizes.size(), 2u);
    for (const BenchSize& s : r.sizes) {
        EXPECT_GT(s.median_tick_us, 0.0);
        for (int sys = 0; sys < SYS_COUNT; ++sys) {
            EXPECT_GE(s.median_us[sys], 0.0) << profile_system_name(sys);
        }
    }

    const std::string json = to_json(r, "abc1234");
    EXPECT_NE(json.find("\"commit\": \"abc1234\""), std::string::npos);
    for (int sys = 0; sys < SYS_COUNT; ++sys) {
        EXPECT_NE(json.find(std::string("\"") + profile_system_name(sys) + "\""), std::string::npos)
            << profile_system_name(sys) << " missing from JSON";
    }
}

TEST(Bench, WorldScalesWithPopulation) {
    // fixed density: growth exponents measure the algorithm, not ever-tighter packing
    const BenchWorld small = bench_world_for(1000);
    const BenchWorld large = bench_world_for(128000);
    EXPECT_NEAR(small.width * small.height / 1000.f, bench_area_per_cell, 1.f);
    EXPECT_NEAR(large.width * large.height / 128000.f, bench_area_per_cell, 1.f);
    EXPECT_NEAR(large.width / large.height, 16.f / 9.f, 1e-3f);
}
