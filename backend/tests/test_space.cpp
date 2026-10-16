#include <gtest/gtest.h>
#include <cmath>
#include <random>
#include <set>
#include <utility>

#include "simulation.h"
#include "spatial_hash.h"
#include "test_helpers.h"

namespace {

const float dt = 1.f / 60.f;

// Random cells at a given density: n cells in a w x h world, radius 2..20.
SimState random_layout(int n, float w, float h, uint32_t seed) {
    std::mt19937 gen(seed);
    std::uniform_real_distribution<float> ux(0.f, w), uy(0.f, h), ur(2.f, 20.f);
    SimState s;
    for (int k = 0; k < n; ++k) add_test_cell(s, ux(gen), uy(gen), make_blank_genome(), 1.f, ur(gen));
    return s;
}

bool touching(const SimState& s, size_t i, size_t j) {
    const float dx = s.x[i] - s.x[j], dy = s.y[i] - s.y[j];
    const float reach = s.radius[i] + s.radius[j];
    return dx * dx + dy * dy < reach * reach;
}

}

// --------- SPATIAL HASH --------- //

TEST(SpatialHash, FindsExactlyTheBruteForceNeighbours) {
    const SimState s = random_layout(600, 800.f, 500.f, 1);
    SpatialHash h;
    build_spatial_hash(h, s, 800.f, 500.f, 40.f);

    std::set<std::pair<size_t, size_t>> from_hash, brute;
    for (size_t i = 0; i < s.x.size(); ++i) {
        for_each_candidate(h, s, i, [&](size_t j) {
            if (touching(s, i, j)) from_hash.insert({ i, j });
        });
        for (size_t j = 0; j < s.x.size(); ++j) {
            if (j != i && touching(s, i, j)) brute.insert({ i, j });
        }
    }
    EXPECT_GT(brute.size(), 100u) << "layout should have plenty of contacts";
    EXPECT_EQ(from_hash, brute);
}

TEST(SpatialHash, WorkScalesLinearly) {
    // same density, 4x the cells: candidates checked per cell should stay ~flat
    auto per_cell = [](int n, float w, float h) {
        const SimState s = random_layout(n, w, h, 2);
        SpatialHash hash;
        build_spatial_hash(hash, s, w, h, 40.f);
        for (size_t i = 0; i < s.x.size(); ++i) for_each_candidate(hash, s, i, [](size_t) {});
        return static_cast<double>(hash.candidates_checked) / n;
    };
    const double small = per_cell(1000, 1000.f, 600.f);
    const double large = per_cell(4000, 2000.f, 1200.f);
    EXPECT_LT(large, small * 1.3) << "work per cell grew with N: not O(N)";
    EXPECT_LT(large, 200.0) << "far fewer candidates than cells: the grid is pruning";
}

// --------- REPULSION --------- //

namespace {

// Step physics with repulsion until settled; returns the state.
SimState settle(SimState s, int ticks = 600) {
    SpatialHash h;
    for (int t = 0; t < ticks; ++t) {
        build_spatial_hash(h, s, 2560.f, 1440.f, 40.f);
        update_physics(s, dt, ForceParams{}, &h);
    }
    return s;
}

}

TEST(Repulsion, OverlappingCellsSeparate) {
    SimState s;
    add_test_cell(s, 500.f, 500.f, make_blank_genome(), 1.f, 10.f);
    add_test_cell(s, 505.f, 500.f, make_blank_genome(), 1.f, 10.f);
    s = settle(s);
    const float d = std::hypot(s.x[1] - s.x[0], s.y[1] - s.y[0]);
    EXPECT_NEAR(d, 20.f, 0.5f) << "should end up just touching";
}

TEST(Repulsion, CoincidentCellsSeparate) {
    SimState a;
    add_test_cell(a, 500.f, 500.f, make_blank_genome(), 1.f, 10.f);
    add_test_cell(a, 500.f, 500.f, make_blank_genome(), 1.f, 10.f);
    SimState b = a;
    a = settle(a, 120);
    b = settle(b, 120);
    EXPECT_GT(std::hypot(a.x[1] - a.x[0], a.y[1] - a.y[0]), 10.f) << "exact overlap must still pop apart";
    EXPECT_EQ(a.x, b.x) << "and in the same direction every time";
    EXPECT_EQ(a.y, b.y);
}

TEST(Repulsion, NoForceWhenNotTouching) {
    SimState s;
    add_test_cell(s, 500.f, 500.f, make_blank_genome(), 1.f, 10.f);
    add_test_cell(s, 521.f, 500.f, make_blank_genome(), 1.f, 10.f);   // 1 px gap
    SpatialHash h;
    build_spatial_hash(h, s, 2560.f, 1440.f, 40.f);
    update_physics(s, dt, ForceParams{}, &h);
    EXPECT_FLOAT_EQ(s.x[0], 500.f);
    EXPECT_FLOAT_EQ(s.x[1], 521.f);
}

TEST(Repulsion, CostsNoEnergy) {
    SimState s;
    add_test_cell(s, 500.f, 500.f, make_blank_genome(), 0.7f, 10.f);
    add_test_cell(s, 503.f, 500.f, make_blank_genome(), 0.7f, 10.f);
    SpatialHash h;
    build_spatial_hash(h, s, 2560.f, 1440.f, 40.f);
    update_physics(s, dt, ForceParams{}, &h);
    EXPECT_NE(s.x[0], 500.f) << "they were pushed";
    EXPECT_FLOAT_EQ(s.energy[0], 0.7f) << "but being pushed is free";
    EXPECT_FLOAT_EQ(s.energy[1], 0.7f);
}

// --------- CROWDING --------- //

TEST(Crowding, ZeroWhenAlone) {
    SimState s;
    add_test_cell(s, 100.f, 100.f, make_blank_genome(), 1.f, 10.f);
    add_test_cell(s, 400.f, 100.f, make_blank_genome(), 1.f, 10.f);
    SpatialHash h;
    build_spatial_hash(h, s, 2560.f, 1440.f, 40.f);
    compute_crowding(s, h);
    EXPECT_FLOAT_EQ(s.crowding[0], 0.f);
}

TEST(Crowding, GrowsWithOverlapAndClamps) {
    auto crowding_with_neighbour_at = [](float gap_x) {
        SimState s;
        add_test_cell(s, 500.f, 500.f, make_blank_genome(), 1.f, 10.f);
        add_test_cell(s, 500.f + gap_x, 500.f, make_blank_genome(), 1.f, 10.f);
        SpatialHash h;
        build_spatial_hash(h, s, 2560.f, 1440.f, 40.f);
        compute_crowding(s, h);
        return s.crowding[0];
    };
    EXPECT_LT(crowding_with_neighbour_at(18.f), crowding_with_neighbour_at(10.f));
    EXPECT_LT(crowding_with_neighbour_at(10.f), crowding_with_neighbour_at(2.f));

    SimState packed;
    for (int k = 0; k < 8; ++k) add_test_cell(packed, 500.f, 500.f + k, make_blank_genome(), 1.f, 10.f);
    SpatialHash h;
    build_spatial_hash(h, packed, 2560.f, 1440.f, 40.f);
    compute_crowding(packed, h);
    for (float c : packed.crowding) EXPECT_LE(c, 1.f);
}

TEST(Crowding, FeedsTheGrn) {
    SimState s;
    add_test_cell(s, 500.f, 500.f, make_blank_genome(), 1.f, 10.f);
    s.crowding[0] = 0.42f;
    update_grn(s, 1440.f, dt);
    EXPECT_FLOAT_EQ(s.expr[0][CROWDING], 0.42f);
}

// --------- SHADING --------- //

TEST(Shading, CellsBelowGetLessLight) {
    SimState s;
    for (float y : { 100.f, 200.f, 300.f }) add_test_cell(s, 500.f, y, make_blank_genome(), 1.f, 15.f);
    SpatialHash h;
    build_spatial_hash(h, s, 2560.f, 1440.f, 40.f);
    update_cell_light(s, 1.f, 1440.f, 0.2f, &h, 0.4f);

    const float open_water_at_100 = depth_light_at_y(100.f, 1440.f, 0.2f);
    EXPECT_FLOAT_EQ(s.current_sun_intensity[0], open_water_at_100) << "nothing above the top cell";
    EXPECT_LT(s.current_sun_intensity[1] / depth_light_at_y(200.f, 1440.f, 0.2f), 0.99f) << "shaded by one";
    EXPECT_LT(s.current_sun_intensity[2] / depth_light_at_y(300.f, 1440.f, 0.2f),
              s.current_sun_intensity[1] / depth_light_at_y(200.f, 1440.f, 0.2f)) << "shaded more by two";
}

// --------- WHOLE SIM --------- //

TEST(Determinism, SameSeedSameStateWithCollisions) {
    Simulation a(400, 17);
    Simulation b(400, 17);
    for (int t = 0; t < 300; ++t) {
        a.tick_once();
        b.tick_once();
    }
    EXPECT_EQ(a.state.cell_id, b.state.cell_id);
    EXPECT_EQ(a.state.x, b.state.x);
    EXPECT_EQ(a.state.y, b.state.y);
    EXPECT_EQ(a.state.crowding, b.state.crowding);
}
