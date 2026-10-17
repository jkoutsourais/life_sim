#include <gtest/gtest.h>
#include <algorithm>
#include <random>
#include <set>

#include "clades.h"
#include "inspect.h"
#include "look.h"
#include "mutation.h"
#include "test_helpers.h"

namespace {

const float dt = 1.f / 60.f;

Genome founder(uint32_t seed) {
    std::mt19937 gen(seed);
    return make_genome(gen, dt, GenomeParams{});
}

// `count` cells carrying lightly mutated copies of `base` (only weight/bias nudges).
void add_family(SimState& s, const Genome& base, int count, uint64_t salt, float x0) {
    MutationParams gentle;
    gentle.p_add_connection = gentle.p_remove_connection = gentle.p_toggle_internal = 0.f;
    uint64_t ids = max_genome_size;
    for (int k = 0; k < count; ++k) {
        Genome g = base;
        CellRng rng(salt, static_cast<uint64_t>(k), 0, RNG_OP_MUTATE);
        mutate_genome(g, rng, gentle, dt, ids);
        add_test_cell(s, x0 + 3.f * k, 100.f, g);
    }
}

}

TEST(Fingerprint, IgnoresDormantWeights) {
    Genome g = founder(1);
    // find an inactive connection between active genes
    int to = -1, from = -1;
    for (int t = OUTPUT_START; t < max_genome_size && to < 0; ++t) {
        if (!g.node_active[t]) continue;
        for (int f = 0; f < max_genome_size; ++f) {
            if (g.node_active[f] && !g.conn_active[conn_index(t, f)]) { to = t; from = f; break; }
        }
    }
    ASSERT_GE(to, 0);
    const Fingerprint before = fingerprint(g);
    g.W(to, from) += 5.f;
    EXPECT_EQ(fingerprint(g), before);
}

TEST(Clades, SeparatesDistinctGenomes) {
    SimState s;
    add_family(s, founder(1), 40, 1, 100.f);
    add_family(s, founder(2), 40, 2, 900.f);
    CladeTracker t;
    t.recluster(s);
    std::set<int> ids_a, ids_b;
    for (size_t i = 0; i < 40; ++i) ids_a.insert(t.clade_of[i]);
    for (size_t i = 40; i < 80; ++i) ids_b.insert(t.clade_of[i]);
    ASSERT_EQ(ids_a.size(), 1u);
    ASSERT_EQ(ids_b.size(), 1u);
    EXPECT_NE(*ids_a.begin(), *ids_b.begin());
    EXPECT_NE(*ids_a.begin(), unclassified);
}

TEST(Clades, GroupsCloseRelatives) {
    SimState s;
    add_family(s, founder(3), 60, 3, 100.f);
    CladeTracker t;
    t.recluster(s);
    EXPECT_EQ(t.clades.size(), 1u);
    for (int c : t.clade_of) EXPECT_EQ(c, t.clades[0].id);
}

TEST(Clades, KeepIdsAcrossReclustering) {
    SimState s;
    add_family(s, founder(4), 40, 4, 100.f);
    add_family(s, founder(5), 40, 5, 900.f);
    CladeTracker t;
    t.recluster(s);
    const int id_a = t.clade_of[0], id_b = t.clade_of[40];

    // drift: everyone mutates a little more, and the order of cells changes
    MutationParams gentle;
    gentle.p_add_connection = gentle.p_remove_connection = gentle.p_toggle_internal = 0.f;
    uint64_t ids = max_genome_size;
    for (size_t i = 0; i < s.x.size(); ++i) {
        Genome g = s.genome[i];
        CellRng rng(99, i, 1, RNG_OP_MUTATE);
        mutate_genome(g, rng, gentle, dt, ids);
        set_genome(s, i, g);
    }
    remove_cell(s, 3);   // swap-and-pop reorders
    t.recluster(s);
    EXPECT_EQ(t.clade_of[find_cell(s, 0).value()], id_a);
    EXPECT_EQ(t.clade_of[find_cell(s, 45).value()], id_b);
}

TEST(Clades, NewLineageGetsNewId) {
    SimState s;
    add_family(s, founder(6), 40, 6, 100.f);
    CladeTracker t;
    t.recluster(s);
    const int old_id = t.clade_of[0];
    add_family(s, founder(7), 40, 7, 900.f);
    t.recluster(s);
    EXPECT_EQ(t.clade_of[0], old_id);
    EXPECT_NE(t.clade_of[50], old_id);
    EXPECT_GT(t.clade_of[50], old_id) << "ids are never reused";
}

TEST(Clades, EveryCellAssignedOrUnclassified) {
    SimState s;
    add_family(s, founder(8), 30, 8, 100.f);
    for (uint32_t k = 0; k < 5; ++k) add_test_cell(s, 2000.f, 100.f, founder(100 + k));   // loners
    CladeTracker t;
    t.recluster(s);
    ASSERT_EQ(t.clade_of.size(), s.x.size());
    for (size_t i = 0; i < s.x.size(); ++i) {
        const int c = t.clade_of[i];
        const bool known = c == unclassified || std::any_of(t.clades.begin(), t.clades.end(), [&](const Clade& k) { return k.id == c; });
        EXPECT_TRUE(known) << i;
    }
}

TEST(Clades, Deterministic) {
    SimState s;
    add_family(s, founder(9), 40, 9, 100.f);
    add_family(s, founder(10), 40, 10, 900.f);
    CladeTracker a, b;
    a.recluster(s);
    b.recluster(s);
    EXPECT_EQ(a.clade_of, b.clade_of);
}

TEST(Clades, ColourStaysWithId) {
    SimState s;
    add_family(s, founder(11), 40, 11, 100.f);
    add_family(s, founder(12), 40, 12, 900.f);
    CladeTracker t;
    t.recluster(s);
    const Rgb before = t.colour_of(t.clade_of[0]);
    t.recluster(s);
    const Rgb after = t.colour_of(t.clade_of[0]);
    EXPECT_EQ(before.r, after.r);
    EXPECT_EQ(before.g, after.g);
    EXPECT_EQ(before.b, after.b);
    const Rgb other = t.colour_of(t.clade_of[40]);
    EXPECT_TRUE(other.r != before.r || other.g != before.g || other.b != before.b) << "two clades, two colours";
}

TEST(Lens, CladeLensUsesCladeColours) {
    SimState s;
    add_family(s, founder(13), 10, 13, 100.f);
    CladeTracker t;
    t.recluster(s);
    std::vector<Rgb> colours;
    t.cell_colours(colours);
    std::vector<CellQuad> quads;
    build_cell_quads(s, Lens::Clade, 0, ForceParams{}, quads, nullptr, &colours);
    EXPECT_EQ(quads[0].colour.r, t.colour_of(t.clade_of[0]).r);
    EXPECT_EQ(quads[0].colour.g, t.colour_of(t.clade_of[0]).g);
}
