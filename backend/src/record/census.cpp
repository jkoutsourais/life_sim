#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>

#include "census.h"

#ifndef LIFE_SIM_COMMIT
#define LIFE_SIM_COMMIT "unknown"
#endif

namespace {

// --------- JSON writing (small, no dependency) --------- //

std::string num(double v) {
    if (!std::isfinite(v)) v = 0.0;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.4g", v);
    return buf;
}

std::string key(const char* k) { return std::string("\"") + k + "\":"; }

// --------- TRAITS --------- //
// Each trait: name, fixed histogram range, and how to read it off cell i.

struct Trait {
    const char* name;
    float lo, hi;
    float (*read)(const Simulation& sim, size_t i);
};

float thrust_of(const Simulation& sim, size_t i) {
    const auto& e = sim.state.expr[i];
    const float fx = e[MOTILITY_X] - e[MOTILITY_X_NEG];
    const float fy = e[MOTILITY_Y] - e[MOTILITY_Y_NEG];
    return std::sqrt(fx * fx + fy * fy) / std::sqrt(2.f);
}

const Trait traits[] = {
    { "radius",          2.f,  20.f, [](const Simulation& s, size_t i) { return s.state.radius[i]; } },
    { "connections",     0.f, 128.f, [](const Simulation& s, size_t i) { return static_cast<float>(s.state.grn[i].conn_count); } },
    { "internal_genes",  0.f, static_cast<float>(INTERNAL_COUNT),
                                     [](const Simulation& s, size_t i) { return static_cast<float>(s.state.grn[i].internal_count); } },
    { "photo_capacity",  0.f,   1.f, [](const Simulation& s, size_t i) { return s.state.grn[i].photo_capacity; } },
    { "photosynthesis",  0.f,   1.f, [](const Simulation& s, size_t i) { return s.state.expr[i][PHOTOSYNTHESIS]; } },
    { "feeding",         0.f,   1.f, [](const Simulation& s, size_t i) { return s.state.expr[i][PHAGOCYTOSIS]; } },
    { "divide",          0.f,   1.f, [](const Simulation& s, size_t i) { return s.state.expr[i][DIVIDE]; } },
    { "mate",            0.f,   1.f, [](const Simulation& s, size_t i) { return s.state.expr[i][MATE]; } },
    { "thrust",          0.f,   1.f, thrust_of },
    { "depth",           0.f,   1.f, [](const Simulation& s, size_t i) { return s.state.y[i] / s.world_height; } },
    { "energy",          0.f,   1.f, [](const Simulation& s, size_t i) { return s.state.energy[i]; } },
    { "age_days",        0.f,   4.f, [](const Simulation& s, size_t i) {
          return static_cast<float>(s.tick - s.state.birth_tick[i]) * s.dt / s.day_period; } },
};

std::string stats_json(const TraitStats& t, bool with_hist) {
    std::string out = "{" + key("mean") + num(t.mean) + "," + key("p10") + num(t.p10) + "," + key("p50") + num(t.p50) +
                      "," + key("p90") + num(t.p90);
    if (with_hist) {
        out += "," + key("hist") + "[";
        for (int b = 0; b < census_bins; ++b) out += (b ? "," : "") + std::to_string(t.hist[b]);
        out += "]";
    }
    return out + "}";
}

// Sparse genome: active genes (slot, id, bias, tau), active connections (to, from, w).
std::string genome_json(const Genome& g) {
    std::string out = "{" + key("sex") + std::to_string(g.sex) + "," + key("photo_capacity") + num(g.photo_capacity) +
                      "," + key("genes") + "[";
    bool first = true;
    for (int j = 0; j < max_genome_size; ++j) {
        if (!g.node_active[j]) continue;
        out += (first ? "" : ",") + std::string("[") + std::to_string(j) + "," + std::to_string(g.gene_id[j]) + "," +
               num(g.bias[j]) + "," + num(g.tau[j]) + "]";
        first = false;
    }
    out += "]," + key("connections") + "[";
    first = true;
    for (int to = 0; to < max_genome_size; ++to) {
        if (!g.node_active[to]) continue;
        for (int from = 0; from < max_genome_size; ++from) {
            if (!g.node_active[from] || !g.conn_active[conn_index(to, from)]) continue;
            out += (first ? "" : ",") + std::string("[") + std::to_string(to) + "," + std::to_string(from) + "," +
                   num(g.W(to, from)) + "]";
            first = false;
        }
    }
    return out + "]}";
}

double field_mean(const ScalarField& f) {
    if (f.values.empty()) return 0.0;
    double sum = 0.0;
    for (float v : f.values) sum += v;
    return sum / f.values.size();
}

}


TraitStats trait_stats(std::vector<float> values, float lo, float hi) {
    TraitStats t;
    if (values.empty()) return t;
    double sum = 0.0;
    for (float v : values) {
        sum += v;
        const float u = hi > lo ? (v - lo) / (hi - lo) : 0.f;
        const int b = std::clamp(static_cast<int>(u * census_bins), 0, census_bins - 1);
        ++t.hist[b];
    }
    t.mean = static_cast<float>(sum / values.size());
    std::sort(values.begin(), values.end());
    auto pct = [&](float p) {   // linear interpolation between order statistics
        const float pos = p * (values.size() - 1);
        const size_t k = static_cast<size_t>(pos);
        const size_t k1 = std::min(k + 1, values.size() - 1);
        return values[k] + (pos - k) * (values[k1] - values[k]);
    };
    t.p10 = pct(0.1f);
    t.p50 = pct(0.5f);
    t.p90 = pct(0.9f);
    return t;
}


std::string census_json(const Simulation& sim, CladeTracker& clades, const VitalCounts& since, int index,
                        const CensusParams& p, bool final) {
    const bool full = p.detail == CensusDetail::Full;
    const SimState& s = sim.state;
    const size_t n = s.x.size();
    clades.recluster(s);

    // --------- HEADLINE --------- //
    double energy = 0.0;
    size_t males = 0;
    for (size_t i = 0; i < n; ++i) {
        energy += s.energy[i];
        males += s.grn[i].sex == 1;
    }
    const VitalCounts& v = s.vitals;
    std::string out = "{" + key("census") + std::to_string(index) + "," + key("tick") + std::to_string(sim.tick) + "," +
                      key("day") + num(sim.tick * sim.dt / sim.day_period) + "," + key("population") + std::to_string(n) +
                      "," + key("male_fraction") + num(n ? static_cast<double>(males) / n : 0.0) + "," +
                      key("total_energy") + num(energy) + "," + key("co2_mean") + num(field_mean(sim.co2)) + "," +
                      key("o2_mean") + num(field_mean(sim.o2)) + "," +
                      key("births") + "{" + key("division") + std::to_string(v.births_division - since.births_division) +
                      "," + key("mating") + std::to_string(v.births_mating - since.births_mating) + "}," +
                      key("deaths") + "{" + key("starved") + std::to_string(v.deaths_starved - since.deaths_starved) +
                      "," + key("eaten") + std::to_string(v.deaths_eaten - since.deaths_eaten) + "},";

    // --------- TRAITS: summaries + histograms --------- //
    std::vector<float> values(n);
    out += key("traits") + "{";
    bool first = true;
    for (const Trait& t : traits) {
        for (size_t i = 0; i < n; ++i) values[i] = t.read(sim, i);
        out += (first ? "" : ",") + key(t.name) + stats_json(trait_stats(values, t.lo, t.hi), full);
        first = false;
    }
    out += "},";

    // --------- CLADES (+ representative genomes every genome_every censuses) --------- //
    const bool with_genomes = final || (full && p.genome_every > 0 && index % p.genome_every == 0);
    out += key("clades") + "[";
    const int top = full ? p.top_clades_full : p.top_clades_lean;
    const int shown = std::min<int>(top, static_cast<int>(clades.clades.size()));
    for (int c = 0; c < shown; ++c) {
        const Clade& clade = clades.clades[c];
        std::vector<size_t> members;
        for (size_t i = 0; i < n; ++i) {
            if (clades.clade_of[i] == clade.id) members.push_back(i);
        }
        out += (c ? "," : "") + std::string("{") + key("id") + std::to_string(clade.id) + "," + key("count") +
               std::to_string(members.size()) + "," + key("means") + "{";
        bool first_trait = true;
        for (const Trait& t : traits) {
            if (!full && std::strcmp(t.name, "radius") && std::strcmp(t.name, "photosynthesis") && std::strcmp(t.name, "feeding")) {
                continue;   // lean: the three traits that tell a clade's strategy
            }
            double sum = 0.0;
            for (size_t i : members) sum += t.read(sim, i);
            out += (first_trait ? "" : ",") + key(t.name) + num(members.empty() ? 0.0 : sum / members.size());
            first_trait = false;
        }
        out += "}";
        if (with_genomes && !members.empty()) out += "," + key("genome") + genome_json(s.genome[members.front()]);
        out += "}";
    }
    return out + "]}";
}


// --------- RECORDER --------- //

bool CensusRecorder::open(const std::string& root, const Simulation& sim, const std::string& stamp) {
    namespace fs = std::filesystem;
    const fs::path dir = fs::path(root) / (stamp + "_seed" + std::to_string(sim.seed));
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec) return false;
    dir_ = dir.string();

    std::ofstream meta(dir / "run.json");
    const MetabolismParams& m = sim.metabolism;
    const ReproductionParams& r = sim.reproduction;
    meta << "{" << key("seed") << sim.seed << "," << key("commit") << "\"" << LIFE_SIM_COMMIT << "\","
         << key("world_width") << num(sim.world_width) << "," << key("world_height") << num(sim.world_height) << ","
         << key("dt") << num(sim.dt) << "," << key("day_period") << num(sim.day_period) << ","
         << key("census_every_ticks") << params.every_ticks << ","
         << key("census_detail") << (params.detail == CensusDetail::Full ? "\"full\"" : "\"lean\"") << "," << key("start_tick") << sim.tick << ","
         << key("start_population") << sim.state.x.size() << ","
         << key("photo_rate") << num(m.photo_rate) << "," << key("feed_rate") << num(m.feed_rate) << ","
         << key("feed_efficiency") << num(m.feed_efficiency) << "," << key("divide_energy_min") << num(r.divide_energy_min)
         << "," << key("radius_log_sigma") << num(r.radius_log_sigma) << "," << key("weight_sigma")
         << num(sim.mutation.weight_sigma) << "}\n";
    if (!meta) return false;

    out_.open(dir / "census.jsonl", std::ios::app);
    next_due_ = sim.tick;
    last_ = sim.state.vitals;
    count_ = 0;
    return static_cast<bool>(out_);
}

void CensusRecorder::after_tick(const Simulation& sim, CladeTracker& clades) {
    if (!enabled || !out_ || sim.tick < next_due_) return;
    record_now(sim, clades, false);
    while (next_due_ <= sim.tick) next_due_ += params.every_ticks;
}

void CensusRecorder::record_now(const Simulation& sim, CladeTracker& clades, bool final) {
    if (!out_) return;
    out_ << census_json(sim, clades, last_, count_, params, final) << "\n";
    out_.flush();   // one census at a time: a crash loses nothing already written
    last_ = sim.state.vitals;
    ++count_;
}

void CensusRecorder::close() {
    if (out_.is_open()) out_.close();
}
