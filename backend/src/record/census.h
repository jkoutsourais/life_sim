#pragma once
#include <array>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

#include "clades.h"
#include "simulation.h"

// --------- POPULATION CENSUS (graphics-free) --------- //
// Every half sim-day, one single-line JSON record appended to <run>/census.jsonl:
// headline numbers, per-trait summaries + histograms, top clades, and (every few
// censuses) each top clade's representative genome. See docs/gates/16-census.md.

// Lean (default, ~0.8 KB): trait mean/p10/p50/p90, top 5 clades with 3 trait means,
//   genomes only in the final census.
// Full (~5 KB): + 16-bin histograms, top 10 clades with every trait mean, genomes every
//   genome_every censuses.
enum class CensusDetail { Lean, Full };

struct CensusParams {
    uint64_t every_ticks = 1800;   // half a sim day (day = 60 s = 3600 ticks)
    CensusDetail detail = CensusDetail::Lean;
    int genome_every = 4;          // Full: representative genomes in census 0, 4, 8, ...
    int top_clades_full = 10;
    int top_clades_lean = 5;
};

const int census_bins = 16;

struct TraitStats {
    float mean = 0.f, p10 = 0.f, p50 = 0.f, p90 = 0.f;
    std::array<int, census_bins> hist{};   // fixed range [lo, hi], out-of-range clamped to the ends
};

TraitStats trait_stats(std::vector<float> values, float lo, float hi);

// One census as a single line of JSON. `since` = vital counts at the previous census.
// Reclusters `clades` first so the clade section is current.
// `final` = the last census of a run: always carries the clades' genomes.
std::string census_json(const Simulation& sim, CladeTracker& clades, const VitalCounts& since, int index,
                        const CensusParams& params, bool final = false);

class CensusRecorder {
public:
    CensusParams params;
    bool enabled = true;

    // Creates <root>/<stamp>_seed<seed>/ with run.json and an empty census.jsonl.
    bool open(const std::string& root, const Simulation& sim, const std::string& stamp);
    // Call after every tick: writes a census when one is due (tick 0, then every_ticks).
    void after_tick(const Simulation& sim, CladeTracker& clades);
    // Write a census right now (e.g. the final one at the end of a run).
    void record_now(const Simulation& sim, CladeTracker& clades, bool final);
    bool is_open() const { return out_.is_open(); }
    void close();

    const std::string& dir() const { return dir_; }
    int count() const { return count_; }

private:
    std::string dir_;
    std::ofstream out_;
    uint64_t next_due_ = 0;
    VitalCounts last_{};
    int count_ = 0;
};
