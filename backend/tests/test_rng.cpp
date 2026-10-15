#include <gtest/gtest.h>
#include <cmath>
#include <set>

#include "rng.h"

TEST(CellRng, SameKeyGivesSameSequence) {
    CellRng a(42, 7, 100, RNG_OP_DIVIDE);
    CellRng b(42, 7, 100, RNG_OP_DIVIDE);
    for (int k = 0; k < 100; ++k) EXPECT_EQ(a(), b());
}

TEST(CellRng, EachKeyPartChangesTheStream) {
    const uint64_t base = CellRng(42, 7, 100, RNG_OP_DIVIDE)();
    EXPECT_NE(base, CellRng(43, 7, 100, RNG_OP_DIVIDE)());   // seed
    EXPECT_NE(base, CellRng(42, 8, 100, RNG_OP_DIVIDE)());   // cell
    EXPECT_NE(base, CellRng(42, 7, 101, RNG_OP_DIVIDE)());   // tick
    EXPECT_NE(base, CellRng(42, 7, 100, RNG_OP_MUTATE)());   // op
}

// Swapping two key parts must not collide (e.g. cell 1 tick 2 vs cell 2 tick 1).
TEST(CellRng, KeyPartsAreNotInterchangeable) {
    EXPECT_NE(CellRng(42, 1, 2, RNG_OP_DIVIDE)(), CellRng(42, 2, 1, RNG_OP_DIVIDE)());
}

TEST(CellRng, UniformIsInUnitRangeWithSaneMean) {
    CellRng r(1, 2, 3, RNG_OP_DIVIDE);
    double sum = 0.0;
    const int n = 100000;
    for (int k = 0; k < n; ++k) {
        const float u = r.uniform();
        ASSERT_GE(u, 0.f);
        ASSERT_LT(u, 1.f);
        sum += u;
    }
    EXPECT_NEAR(sum / n, 0.5, 0.01);
}

TEST(CellRng, ManyCellsSameTickGetDistinctStreams) {
    std::set<uint64_t> firsts;
    for (uint64_t id = 0; id < 10000; ++id) firsts.insert(CellRng(42, id, 0, RNG_OP_DIVIDE)());
    EXPECT_EQ(firsts.size(), 10000u);
}

TEST(CellRng, NormalHasZeroMeanUnitVariance) {
    CellRng r(9, 9, 9, RNG_OP_MUTATE);
    const int n = 200000;
    double sum = 0.0, sum2 = 0.0;
    for (int k = 0; k < n; ++k) {
        const double v = r.normal();
        ASSERT_TRUE(std::isfinite(v));
        sum += v;
        sum2 += v * v;
    }
    const double mean = sum / n;
    EXPECT_NEAR(mean, 0.0, 0.01);
    EXPECT_NEAR(sum2 / n - mean * mean, 1.0, 0.02);
}
