#include <cmath>
#include <cstdio>
#include <sstream>

#include "bench.h"
#include "bench_stats.h"
#include "simulation.h"


BenchWorld bench_world_for(int cells) {
    const float area = static_cast<float>(cells) * bench_area_per_cell;
    const float width = std::sqrt(area * 16.f / 9.f);
    return { width, width * 9.f / 16.f };
}


BenchResult run_bench(const std::vector<int>& sizes, int warmup_ticks, int measured_ticks, uint32_t seed) {
    BenchResult result;
    result.warmup_ticks = warmup_ticks;
    result.measured_ticks = measured_ticks;
    result.seed = seed;

    for (int cells : sizes) {
        const BenchWorld world = bench_world_for(cells);
        Simulation sim(cells, seed, world.width, world.height);
        sim.reproduction.population_cap = 0;   // fixed N: births would blur the per-size timings
        for (int t = 0; t < warmup_ticks; ++t) sim.tick_once();

        // per-tick samples, one vector per system
        std::array<std::vector<double>, SYS_COUNT> samples;
        std::vector<double> tick_samples;
        for (int t = 0; t < measured_ticks; ++t) {
            sim.tick_once();
            for (int s = 0; s < SYS_COUNT; ++s) samples[s].push_back(sim.profile.last_ms[s] * 1000.0);
            tick_samples.push_back(sim.profile.last_tick_ms * 1000.0);
        }

        BenchSize size;
        size.cells = cells;
        size.cells_end = sim.state.x.size();
        for (int s = 0; s < SYS_COUNT; ++s) size.median_us[s] = median(samples[s]);
        size.median_tick_us = median(tick_samples);
        result.sizes.push_back(size);
    }

    // growth exponents across sizes
    std::vector<double> n, tick_t;
    for (const BenchSize& size : result.sizes) {
        n.push_back(size.cells);
        tick_t.push_back(size.median_tick_us);
    }
    for (int s = 0; s < SYS_COUNT; ++s) {
        std::vector<double> t;
        for (const BenchSize& size : result.sizes) t.push_back(size.median_us[s]);
        result.exponent[s] = fit_exponent(n, t);
    }
    result.tick_exponent = fit_exponent(n, tick_t);
    return result;
}


// Hand-written JSON — the shape is small and fixed, not worth a dependency.
std::string to_json(const BenchResult& r, const std::string& commit) {
    std::ostringstream out;
    out.precision(6);
    out << "{\n";
    out << "  \"commit\": \"" << commit << "\",\n";
    out << "  \"warmup_ticks\": " << r.warmup_ticks << ",\n";
    out << "  \"measured_ticks\": " << r.measured_ticks << ",\n";
    out << "  \"seed\": " << r.seed << ",\n";

    out << "  \"sizes\": [";
    for (size_t i = 0; i < r.sizes.size(); ++i) out << (i ? ", " : "") << r.sizes[i].cells;
    out << "],\n";
    out << "  \"cells_end\": [";
    for (size_t i = 0; i < r.sizes.size(); ++i) out << (i ? ", " : "") << r.sizes[i].cells_end;
    out << "],\n";

    out << "  \"tick\": {\"median_us\": [";
    for (size_t i = 0; i < r.sizes.size(); ++i) out << (i ? ", " : "") << r.sizes[i].median_tick_us;
    out << "], \"exponent\": " << r.tick_exponent << "},\n";

    out << "  \"systems\": [\n";
    for (int s = 0; s < SYS_COUNT; ++s) {
        const int parent = profile_system_parent(s);
        out << "    {\"name\": \"" << profile_system_name(s) << "\", \"parent\": "
            << (parent == -1 ? std::string("null") : "\"" + std::string(profile_system_name(parent)) + "\"")
            << ", \"median_us\": [";
        for (size_t i = 0; i < r.sizes.size(); ++i) out << (i ? ", " : "") << r.sizes[i].median_us[s];
        out << "], \"exponent\": " << r.exponent[s] << "}" << (s + 1 < SYS_COUNT ? "," : "") << "\n";
    }
    out << "  ]\n";
    out << "}\n";
    return out.str();
}
