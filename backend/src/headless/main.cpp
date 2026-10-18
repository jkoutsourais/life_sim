#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <utility>
#include <vector>

#include "census.h"
#include "clades.h"
#include "params.h"
#include "simulation.h"

// life_sim_headless [--cells 1000] [--days 500] [--seed 42] [--out runs]
//                   [--census lean|full|off] [--every-days 0.5] [--set name=value]...
// Runs the sim as fast as it goes, no window, writing a census every half sim-day to
// <out>/<stamp>_seed<seed>/. Prints progress about every 10 sim-days.
int main(int argc, char** argv) {
    int cells = 1000;
    double days = 500.0;
    uint32_t seed = 42;
    std::string out = "runs";
    std::string detail = "lean";
    double every_days = 0.5;
    std::vector<std::pair<std::string, float>> overrides;
    for (int a = 1; a + 1 < argc; a += 2) {
        const std::string flag = argv[a];
        if (flag == "--cells") cells = std::atoi(argv[a + 1]);
        else if (flag == "--days") days = std::atof(argv[a + 1]);
        else if (flag == "--seed") seed = static_cast<uint32_t>(std::strtoul(argv[a + 1], nullptr, 10));
        else if (flag == "--out") out = argv[a + 1];
        else if (flag == "--census") detail = argv[a + 1];
        else if (flag == "--every-days") every_days = std::atof(argv[a + 1]);
        else if (flag == "--set") {
            const std::string kv = argv[a + 1];
            const size_t eq = kv.find('=');
            if (eq == std::string::npos) {
                std::fprintf(stderr, "--set expects name=value, got %s\n", kv.c_str());
                return 2;
            }
            overrides.push_back({ kv.substr(0, eq), static_cast<float>(std::atof(kv.c_str() + eq + 1)) });
        }
    }

    Simulation sim(cells, seed);
    sim.profiling = false;   // timings aren't wanted here
    for (const auto& [name, value] : overrides) {
        if (!set_param(sim, name, value)) {
            std::fprintf(stderr, "unknown parameter '%s'; known:", name.c_str());
            for (const std::string& n : param_names()) std::fprintf(stderr, " %s", n.c_str());
            std::fprintf(stderr, "\n");
            return 2;
        }
    }
    CladeTracker clades;
    CensusRecorder census;

    const bool recording = detail != "off";
    census.params.detail = detail == "full" ? CensusDetail::Full : CensusDetail::Lean;
    census.params.every_ticks = std::max<uint64_t>(1, static_cast<uint64_t>(every_days * sim.day_period / sim.dt + 0.5));

    char stamp[32];
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%d_%H-%M-%S", &local);
    if (recording) {
        if (!census.open(out, sim, std::string(stamp) + "_headless")) {
            std::fprintf(stderr, "could not create a run folder under %s\n", out.c_str());
            return 1;
        }
        std::printf("recording (%s) to %s\n", detail.c_str(), census.dir().c_str());
    } else {
        census.enabled = false;
        std::printf("not recording\n");
    }

    const uint64_t ticks_per_day = static_cast<uint64_t>(sim.day_period / sim.dt + 0.5);
    const uint64_t total = static_cast<uint64_t>(days * ticks_per_day);
    const auto start = std::chrono::steady_clock::now();
    census.after_tick(sim, clades);   // baseline census
    for (uint64_t t = 0; t < total; ++t) {
        sim.tick_once();
        census.after_tick(sim, clades);
        if (sim.tick % (10 * ticks_per_day) == 0) {
            const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            std::printf("day %5.0f  cells %7zu  %6.0f s elapsed\n", static_cast<double>(sim.tick) / ticks_per_day,
                        sim.state.x.size(), secs);
            std::fflush(stdout);
        }
        if (sim.state.x.empty()) {
            std::printf("population died out on day %.1f\n", static_cast<double>(sim.tick) / ticks_per_day);
            break;
        }
    }
    if (recording) {
        census.record_now(sim, clades, true);   // final census: carries the clades' genomes
        std::printf("done: %d censuses in %s\n", census.count(), census.dir().c_str());
    } else {
        std::printf("done\n");
    }
    census.close();
    return 0;
}
