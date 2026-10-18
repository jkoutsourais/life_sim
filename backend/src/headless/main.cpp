#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

#include "census.h"
#include "clades.h"
#include "simulation.h"

// life_sim_headless [--cells 1000] [--days 500] [--seed 42] [--out runs]
// Runs the sim as fast as it goes, no window, writing a census every half sim-day to
// <out>/<stamp>_seed<seed>/. Prints progress about every 10 sim-days.
int main(int argc, char** argv) {
    int cells = 1000;
    double days = 500.0;
    uint32_t seed = 42;
    std::string out = "runs";
    for (int a = 1; a + 1 < argc; a += 2) {
        const std::string flag = argv[a];
        if (flag == "--cells") cells = std::atoi(argv[a + 1]);
        else if (flag == "--days") days = std::atof(argv[a + 1]);
        else if (flag == "--seed") seed = static_cast<uint32_t>(std::strtoul(argv[a + 1], nullptr, 10));
        else if (flag == "--out") out = argv[a + 1];
    }

    Simulation sim(cells, seed);
    sim.profiling = false;   // timings aren't wanted here
    CladeTracker clades;
    CensusRecorder census;

    char stamp[32];
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%d_%H-%M-%S", &local);
    if (!census.open(out, sim, std::string(stamp) + "_headless")) {
        std::fprintf(stderr, "could not create a run folder under %s\n", out.c_str());
        return 1;
    }
    std::printf("recording to %s\n", census.dir().c_str());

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
            census.after_tick(sim, clades);
            break;
        }
    }
    census.close();
    std::printf("done: %d censuses in %s\n", census.count(), census.dir().c_str());
    return 0;
}
