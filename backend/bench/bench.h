#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "profile.h"

// One population size's result. Times are medians over the measured ticks, in µs.
struct BenchSize {
    int cells = 0;                              // population at the start
    size_t cells_end = 0;                       // population after the run (deaths shrink it)
    std::array<double, SYS_COUNT> median_us{};
    double median_tick_us = 0.0;
};

struct BenchResult {
    int warmup_ticks = 0;
    int measured_ticks = 0;
    uint32_t seed = 0;
    std::vector<BenchSize> sizes;
    std::array<double, SYS_COUNT> exponent{};   // growth exponent per system across sizes
    double tick_exponent = 0.0;
};

BenchResult run_bench(const std::vector<int>& sizes, int warmup_ticks, int measured_ticks, uint32_t seed);
std::string to_json(const BenchResult& result, const std::string& commit);
