#include <gtest/gtest.h>
#include <filesystem>
#include <fstream>
#include <random>
#include <iterator>
#include <string>

#include "census.h"
#include "clades.h"
#include "simulation.h"
#include "test_helpers.h"

namespace {

const float dt = 1.f / 60.f;

std::filesystem::path fresh_dir(const char* name) {
    const auto dir = std::filesystem::temp_directory_path() / (std::string("life_sim_test_") + name);
    std::filesystem::remove_all(dir);
    return dir;
}

int count_lines(const std::filesystem::path& file) {
    std::ifstream f(file);
    int n = 0;
    for (std::string line; std::getline(f, line);) n += !line.empty();
    return n;
}

}

// --------- VITALS (sim side) --------- //

TEST(Vitals, CountsBirthsByKind) {
    SimState s;
    add_test_cell(s, 500.f, 300.f, make_blank_genome(), 1.f);
    s.expr[0][DIVIDE] = 1.f;
    apply_division(s, ReproductionParams{}, MutationParams{}, 42, 5, dt);
    EXPECT_EQ(s.vitals.births_division, 1u);
    EXPECT_EQ(s.vitals.births_mating, 0u);

    SimState m;
    Genome a = make_blank_genome(); a.sex = 0;
    Genome b = make_blank_genome(); b.sex = 1;
    add_test_cell(m, 500.f, 500.f, a, 0.9f, 10.f);
    add_test_cell(m, 515.f, 500.f, b, 0.9f, 10.f);
    m.expr[0][MATE] = m.expr[1][MATE] = 1.f;
    SpatialHash h;
    build_spatial_hash(h, m, 2560.f, 1440.f, 40.f);
    apply_mating(m, h, ReproductionParams{}, MutationParams{}, 42, 5, dt);
    EXPECT_EQ(m.vitals.births_mating, 1u);
    EXPECT_EQ(m.vitals.births_division, 0u);
}

TEST(Vitals, CountsDeathsByCause) {
    MetabolismParams m;
    m.feed_rate = 1000.f;   // eaten to nothing in one bite
    SimState s;
    add_test_cell(s, 500.f, 500.f, make_blank_genome(), 0.5f, 10.f);   // eater
    add_test_cell(s, 512.f, 500.f, make_blank_genome(), 0.01f, 5.f);   // prey
    add_test_cell(s, 900.f, 500.f, make_blank_genome(), 0.0001f, 5.f); // starving loner
    s.expr[0][PHAGOCYTOSIS] = 1.f;
    SpatialHash h;
    build_spatial_hash(h, s, 2560.f, 1440.f, 40.f);
    apply_feeding(s, h, m, dt);
    apply_energy_upkeep(s, 0.01f, m, dt);
    EXPECT_EQ(s.vitals.deaths_eaten, 1u);
    EXPECT_EQ(s.vitals.deaths_starved, 1u);
}

// --------- STATS --------- //

TEST(Census, Stats) {
    std::vector<float> v;
    for (int k = 0; k <= 100; ++k) v.push_back(static_cast<float>(k));   // 0..100
    const TraitStats t = trait_stats(v, 0.f, 100.f);
    EXPECT_FLOAT_EQ(t.mean, 50.f);
    EXPECT_NEAR(t.p10, 10.f, 1e-4f);
    EXPECT_NEAR(t.p50, 50.f, 1e-4f);
    EXPECT_NEAR(t.p90, 90.f, 1e-4f);

    const TraitStats empty = trait_stats({}, 0.f, 1.f);
    EXPECT_FLOAT_EQ(empty.mean, 0.f);
}

TEST(Census, HistogramCoversEveryCell) {
    const std::vector<float> v = { -5.f, 0.f, 0.49f, 0.5f, 0.99f, 1.f, 7.f };
    const TraitStats t = trait_stats(v, 0.f, 1.f);
    int total = 0;
    for (int c : t.hist) total += c;
    EXPECT_EQ(total, 7);
    EXPECT_EQ(t.hist.front(), 2) << "-5 clamps into the first bin with 0";
    EXPECT_EQ(t.hist.back(), 3) << "0.99, 1 and 7 land in the last bin";
}

// --------- RECORDS --------- //

TEST(Census, HeadlineMatchesState) {
    Simulation sim(0, 1);
    Genome male = make_blank_genome(dt); male.sex = 1;
    for (int k = 0; k < 4; ++k) add_test_cell(sim.state, 100.f + 30.f * k, 300.f, k < 1 ? male : make_blank_genome(dt), 0.5f);
    sim.state.vitals.births_division = 7;
    sim.state.vitals.deaths_eaten = 2;
    CladeTracker clades;
    const VitalCounts since{ 3, 0, 0, 1 };   // counts at the previous census
    const std::string json = census_json(sim, clades, since, 1, CensusParams{});
    EXPECT_NE(json.find("\"population\":4"), std::string::npos) << json.substr(0, 300);
    EXPECT_NE(json.find("\"male_fraction\":0.25"), std::string::npos);
    EXPECT_NE(json.find("\"division\":4"), std::string::npos) << "7 - 3 since the last census";
    EXPECT_NE(json.find("\"eaten\":1"), std::string::npos) << "2 - 1";
}

TEST(Census, IsOneJsonLine) {
    Simulation sim(200, 3);
    for (int t = 0; t < 60; ++t) sim.tick_once();
    CladeTracker clades;
    CensusParams full;
    full.detail = CensusDetail::Full;
    const std::string json = census_json(sim, clades, VitalCounts{}, 0, full);
    EXPECT_EQ(json.find('\n'), std::string::npos);
    EXPECT_EQ(json.front(), '{');
    EXPECT_EQ(json.back(), '}');
    int depth = 0;
    for (char c : json) depth += (c == '{') - (c == '}');
    EXPECT_EQ(depth, 0);
    for (const char* key : { "\"tick\"", "\"population\"", "\"births\"", "\"deaths\"", "\"traits\"",
                             "\"radius\"", "\"connections\"", "\"feeding\"", "\"hist\"", "\"clades\"" }) {
        EXPECT_NE(json.find(key), std::string::npos) << key;
    }
    EXPECT_EQ(json.find("nan"), std::string::npos);
    EXPECT_EQ(json.find("inf"), std::string::npos);
}

TEST(Census, GenomesOnlyEveryNth) {
    Simulation sim(0, 4);   // a clonal population, so there is a clade with a representative genome
    std::mt19937 gen(4);
    const Genome founder = make_genome(gen, dt, GenomeParams{});
    for (int k = 0; k < 30; ++k) add_test_cell(sim.state, 100.f + 20.f * k, 300.f, founder);
    CladeTracker clades;
    CensusParams p;
    p.detail = CensusDetail::Full;
    for (int index = 0; index < 9; ++index) {
        const std::string json = census_json(sim, clades, VitalCounts{}, index, p);
        const bool has = json.find("\"genome\"") != std::string::npos;
        EXPECT_EQ(has, index % p.genome_every == 0) << "census " << index;
    }
}

TEST(Census, LeanIsMuchSmaller) {
    Simulation sim(0, 4);
    std::mt19937 gen(4);
    const Genome a = make_genome(gen, dt, GenomeParams{}), b = make_genome(gen, dt, GenomeParams{});
    for (int k = 0; k < 40; ++k) add_test_cell(sim.state, 50.f + 20.f * k, 300.f, k % 2 ? a : b);
    CladeTracker clades;
    CensusParams lean, full;
    full.detail = CensusDetail::Full;
    const std::string l = census_json(sim, clades, VitalCounts{}, 1, lean);
    const std::string f = census_json(sim, clades, VitalCounts{}, 0, full);
    EXPECT_LT(l.size() * 3, f.size()) << "lean " << l.size() << " vs full " << f.size();
    EXPECT_EQ(l.find("\"hist\""), std::string::npos);
    EXPECT_EQ(l.find("\"genome\""), std::string::npos);
    EXPECT_NE(l.find("\"clades\""), std::string::npos);
}

TEST(Census, FinalCensusCarriesGenomes) {
    Simulation sim(0, 4);
    std::mt19937 gen(4);
    const Genome founder = make_genome(gen, dt, GenomeParams{});
    for (int k = 0; k < 30; ++k) add_test_cell(sim.state, 100.f + 20.f * k, 300.f, founder);
    CladeTracker clades;
    const std::string json = census_json(sim, clades, VitalCounts{}, 3, CensusParams{}, true);
    EXPECT_NE(json.find("\"genome\""), std::string::npos);
}

// --------- RECORDER --------- //

TEST(Recorder, RecordsEveryHalfDay) {
    const auto root = fresh_dir("census_every");
    Simulation sim(60, 5);
    CladeTracker clades;
    CensusRecorder rec;
    ASSERT_TRUE(rec.open(root.string(), sim, "run"));
    rec.after_tick(sim, clades);   // tick 0: the baseline census
    for (int t = 0; t < 3700; ++t) {
        sim.tick_once();
        rec.after_tick(sim, clades);
    }
    rec.close();
    EXPECT_EQ(count_lines(std::filesystem::path(rec.dir()) / "census.jsonl"), 1 + 3700 / 1800);
    EXPECT_EQ(rec.count(), 3);
    std::filesystem::remove_all(root);
}

TEST(Recorder, WritesRunMetadata) {
    const auto root = fresh_dir("census_meta");
    Simulation sim(10, 77);
    CensusRecorder rec;
    ASSERT_TRUE(rec.open(root.string(), sim, "run"));
    rec.close();
    std::string meta;
    {
        std::ifstream f(std::filesystem::path(rec.dir()) / "run.json");
        meta.assign((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    }   // closed before the folder is deleted (Windows won't remove open files)
    EXPECT_NE(meta.find("\"seed\":77"), std::string::npos) << meta;
    EXPECT_NE(meta.find("\"census_every_ticks\":1800"), std::string::npos);
    EXPECT_NE(meta.find("\"world_width\""), std::string::npos);
    EXPECT_NE(rec.dir().find("seed77"), std::string::npos);
    std::filesystem::remove_all(root);
}
