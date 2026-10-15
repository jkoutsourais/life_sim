#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <cstring>

#include "colour.h"
#include "look.h"
#include "simulation.h"
#include "test_helpers.h"

namespace {

const float dt = 1.f / 60.f;

// Signed hue difference on the colour wheel, in (-0.5, 0.5].
float hue_delta(float from, float to) {
    float d = to - from;
    if (d > 0.5f) d -= 1.f;
    if (d <= -0.5f) d += 1.f;
    return d;
}

// Daughter hue after one division of a parent with hue `parent_hue`.
float daughter_hue(float parent_hue, uint64_t tick) {
    SimState s;
    add_test_cell(s, 500.f, 300.f, make_blank_genome(), 1.f);
    s.hue[0] = parent_hue;
    s.expr[0][DIVIDE] = 1.f;
    apply_division(s, ReproductionParams{}, MutationParams{}, 42, tick, dt);
    return s.hue[1];
}

float luminance(Rgb c) { return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b; }

}

// --------- LINEAGE COLOUR --------- //

TEST(Lineage, DaughterHueStaysClose) {
    const float sigma = ReproductionParams{}.hue_drift_sigma;
    for (uint64_t t = 0; t < 500; ++t) {
        const float h = daughter_hue(0.98f, t);   // near the wrap point on purpose
        ASSERT_GE(h, 0.f);
        ASSERT_LT(h, 1.f);
        ASSERT_LT(std::abs(hue_delta(0.98f, h)), 5.f * sigma);
    }
}

TEST(Lineage, DriftIsUnbiased) {
    const float sigma = ReproductionParams{}.hue_drift_sigma;
    double sum = 0.0, sum2 = 0.0;
    const int n = 5000;
    for (uint64_t t = 0; t < n; ++t) {
        const double d = hue_delta(0.3f, daughter_hue(0.3f, t));
        sum += d;
        sum2 += d * d;
    }
    EXPECT_NEAR(sum / n, 0.0, 0.001);
    EXPECT_NEAR(std::sqrt(sum2 / n), sigma, 0.002);
}

TEST(Lineage, SaturationAndValueFixed) {
    for (int k = 0; k < 36; ++k) {
        const Rgb c = lineage_colour(k / 36.f);
        const int hi = std::max({ c.r, c.g, c.b });
        const int lo = std::min({ c.r, c.g, c.b });
        EXPECT_NEAR(hi / 255.f, lineage_value, 0.01f) << "hue " << k;
        EXPECT_NEAR((hi - lo) / float(hi), lineage_saturation, 0.02f) << "hue " << k;
    }
}

TEST(Lineage, Deterministic) {
    Simulation a(150, 4);
    Simulation b(150, 4);
    for (int t = 0; t < 300; ++t) {
        a.tick_once();
        b.tick_once();
    }
    ASSERT_GT(a.state.next_cell_id, 150u) << "expected births";
    EXPECT_EQ(a.state.hue, b.state.hue);
}

// --------- LENSES --------- //

TEST(Lens, EnergyMapsLowToDarkHighToBright) {
    SimState s;
    for (float e : { 0.f, 0.5f, 1.f, 3.f }) add_test_cell(s, 0.f, 0.f, make_blank_genome(), e);
    const ForceParams f;
    const float l0 = luminance(cell_colour(Lens::Energy, s, 0, 0, f));
    const float l1 = luminance(cell_colour(Lens::Energy, s, 1, 0, f));
    const float l2 = luminance(cell_colour(Lens::Energy, s, 2, 0, f));
    const float l3 = luminance(cell_colour(Lens::Energy, s, 3, 0, f));
    EXPECT_LT(l0, l1);
    EXPECT_LT(l1, l2);
    EXPECT_FLOAT_EQ(l2, l3) << "values past the top of the scale clamp";
}

TEST(Lens, EveryLensHasNameAndLegend) {
    for (int k = 0; k < static_cast<int>(Lens::Count); ++k) {
        const Lens lens = static_cast<Lens>(k);
        EXPECT_GT(std::strlen(lens_name(lens)), 0u) << k;
        EXPECT_GT(std::strlen(lens_legend(lens)), 0u) << k;
    }
    EXPECT_EQ(next_lens(Lens::InternalGenes), Lens::Lineage) << "C cycles back around";
}

// --------- WATER --------- //

TEST(WaterTint, NoonIsBlueTwilightIsWarm) {
    const Rgb noon = water_tint(1.f);
    const Rgb twilight = water_tint(0.f);
    const Rgb night = water_tint(-1.f);
    EXPECT_GT(noon.b, noon.r) << "noon water is blue";
    EXPECT_GT(twilight.r, twilight.b) << "sunrise/sunset is warm";
    EXPECT_LT(luminance(night), luminance(twilight));
    EXPECT_LT(luminance(night), luminance(noon));
}
