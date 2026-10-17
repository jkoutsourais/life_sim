#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <regex>
#include <set>
#include <string>
#include <vector>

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

// --------- CELL QUADS (07b) --------- //

TEST(CellQuads, OneQuadPerCell) {
    SimState s;
    for (int k = 0; k < 7; ++k) add_test_cell(s, 10.f * k, 5.f, make_blank_genome());
    std::vector<CellQuad> quads;
    build_cell_quads(s, Lens::Lineage, 0, ForceParams{}, quads);
    EXPECT_EQ(quads.size(), 7u);
    build_cell_quads(s, Lens::Energy, 0, ForceParams{}, quads);
    EXPECT_EQ(quads.size(), 7u) << "rebuilding replaces, never appends";
}

TEST(CellQuads, QuadCoversTheCircle) {
    SimState s;
    add_test_cell(s, 100.f, 50.f, make_blank_genome(), 1.f, 12.f);
    std::vector<CellQuad> quads;
    build_cell_quads(s, Lens::Lineage, 0, ForceParams{}, quads);
    EXPECT_FLOAT_EQ(quads[0].x, 88.f);
    EXPECT_FLOAT_EQ(quads[0].y, 38.f);
    EXPECT_FLOAT_EQ(quads[0].size, 24.f);
}

TEST(CellQuads, ColourAndEnergyPacked) {
    SimState s;
    add_test_cell(s, 0.f, 0.f, make_blank_genome(), 0.5f);
    add_test_cell(s, 0.f, 0.f, make_blank_genome(), 7.f);
    add_test_cell(s, 0.f, 0.f, make_blank_genome(), -1.f);
    s.hue[0] = 0.25f;
    std::vector<CellQuad> quads;
    build_cell_quads(s, Lens::Lineage, 0, ForceParams{}, quads);

    const Rgb expected = lineage_colour(0.25f);
    EXPECT_EQ(quads[0].colour.r, expected.r);
    EXPECT_EQ(quads[0].colour.g, expected.g);
    EXPECT_EQ(quads[0].colour.b, expected.b);
    EXPECT_NEAR(quads[0].energy_byte, 128, 1);
    EXPECT_EQ(quads[1].energy_byte, 255) << "clamped high";
    EXPECT_EQ(quads[2].energy_byte, 0) << "clamped low";
}

TEST(Assets, ShaderFilesExist) {
    const std::string path = std::string(LIFE_SIM_ASSET_DIR) + "/shaders/cell.fs";
    std::ifstream f(path);
    ASSERT_TRUE(f.good()) << path;
    const std::string src((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    EXPECT_NE(src.find("void main"), std::string::npos);
    EXPECT_NE(src.find("#version 330"), std::string::npos) << "raylib's desktop GL 3.3 shaders need this";
}

// --------- TAILS (07c) --------- //

namespace {

CellQuad quad_for(float mx, float mx_neg, float my, float my_neg) {
    SimState s;
    add_test_cell(s, 100.f, 60.f, make_blank_genome(), 1.f, 10.f);
    s.expr[0][MOTILITY_X] = mx;
    s.expr[0][MOTILITY_X_NEG] = mx_neg;
    s.expr[0][MOTILITY_Y] = my;
    s.expr[0][MOTILITY_Y_NEG] = my_neg;
    std::vector<CellQuad> quads;
    build_cell_quads(s, Lens::Lineage, 0, ForceParams{}, quads);
    return quads[0];
}

}

TEST(Tail, QuadRotatesToThrust) {
    EXPECT_NEAR(quad_for(1.f, 0.f, 0.f, 0.f).angle_deg, 0.f, 1e-3f) << "thrust right";
    EXPECT_NEAR(quad_for(0.f, 0.f, 1.f, 0.f).angle_deg, 90.f, 1e-3f) << "thrust down (y grows downward)";
    EXPECT_NEAR(std::abs(quad_for(0.f, 1.f, 0.f, 0.f).angle_deg), 180.f, 1e-3f) << "thrust left";
    EXPECT_GT(quad_for(1.f, 0.f, 0.f, 0.f).tail_byte, 150) << "full thrust: strong tail";
    EXPECT_EQ(quad_for(0.5f, 0.5f, 0.2f, 0.2f).tail_byte, 0) << "balanced pairs: no thrust, no tail";
}

TEST(Tail, QuadWideEnoughForTail) {
    const CellQuad q = quad_for(1.f, 0.f, 0.f, 0.f);
    const QuadRect r = tail_quad_rect(q);
    EXPECT_FLOAT_EQ(r.cx, 100.f);
    EXPECT_FLOAT_EQ(r.cy, 60.f);
    EXPECT_FLOAT_EQ(r.h, 20.f);
    EXPECT_FLOAT_EQ(r.w, 20.f * tail_extent);
    EXPECT_GT(tail_extent, 1.f);
}

TEST(Tail, EnergyAndTailShareTheAlphaByte) {
    const uint8_t packed = pack_energy_tail(255, 0);
    EXPECT_EQ(packed >> 4, 15);
    EXPECT_EQ(packed & 15, 0);
    const uint8_t mixed = pack_energy_tail(128, 255);
    EXPECT_EQ(mixed >> 4, 8);
    EXPECT_EQ(mixed & 15, 15);
}

// --------- LIGHT RAYS + PARTICLES (07c) --------- //

TEST(LightRays, StrongerAtNoonAndShallow) {
    EXPECT_GT(light_ray_intensity(0.f, 1.f), light_ray_intensity(0.f, 0.5f)) << "more sun, more rays";
    EXPECT_GT(light_ray_intensity(0.1f, 1.f), light_ray_intensity(0.8f, 1.f)) << "fade with depth";
    EXPECT_FLOAT_EQ(light_ray_intensity(0.f, -0.5f), 0.f) << "none at night";
    EXPECT_FLOAT_EQ(light_ray_intensity(1.f, 1.f), 0.f) << "none at the floor";
}

TEST(Particles, StayInsideTheWorld) {
    for (int layer = 0; layer < particle_layers; ++layer) {
        for (int k = 0; k < 500; ++k) {
            for (float t : { 0.f, 13.7f, 999.f, 123456.f }) {
                const Particle p = particle_at(k, layer, t, 1280.f, 720.f);
                ASSERT_GE(p.x, 0.f);
                ASSERT_LT(p.x, 1280.f);
                ASSERT_GE(p.y, 0.f);
                ASSERT_LT(p.y, 720.f);
            }
        }
    }
}

TEST(Particles, Deterministic) {
    const Particle a = particle_at(42, 1, 77.5f, 1280.f, 720.f);
    const Particle b = particle_at(42, 1, 77.5f, 1280.f, 720.f);
    EXPECT_FLOAT_EQ(a.x, b.x);
    EXPECT_FLOAT_EQ(a.y, b.y);
    const Particle later = particle_at(42, 1, 78.5f, 1280.f, 720.f);
    EXPECT_TRUE(later.x != a.x || later.y != a.y) << "particles drift over time";
}

TEST(Assets, AllShadersExist) {
    for (const char* name : all_shaders) {
        const std::string path = std::string(LIFE_SIM_ASSET_DIR) + "/shaders/" + name;
        std::ifstream f(path);
        ASSERT_TRUE(f.good()) << path;
        const std::string src((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        EXPECT_NE(src.find("#version 330"), std::string::npos) << name;
        EXPECT_NE(src.find("void main"), std::string::npos) << name;
    }
}

// GLSL reserves words that are fine in C++ ("packed" broke cell.fs once). CI has no GPU to
// compile shaders, so at least make sure no variable is declared with a reserved name.
TEST(Assets, ShadersAvoidReservedWords) {
    const std::set<std::string> reserved = {
        "common", "partition", "active", "asm", "class", "union", "enum", "typedef", "template",
        "this", "packed", "resource", "goto", "inline", "noinline", "public", "static", "extern",
        "external", "interface", "long", "short", "double", "half", "fixed", "unsigned", "superp",
        "input", "output", "filter", "sizeof", "cast", "namespace", "using", "sample", "precise",
    };
    const std::regex declaration(R"(\b(?:float|int|bool|vec[234]|ivec[234]|mat[234])\s+([A-Za-z_]\w*))");
    for (const char* name : all_shaders) {
        std::ifstream f(std::string(LIFE_SIM_ASSET_DIR) + "/shaders/" + name);
        const std::string src((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        for (std::sregex_iterator it(src.begin(), src.end(), declaration), end; it != end; ++it) {
            EXPECT_EQ(reserved.count((*it)[1].str()), 0u) << name << " declares reserved word '" << (*it)[1].str() << "'";
        }
    }
}

TEST(Lens, ScaleEndsAreLabelled) {
    for (int k = 0; k < static_cast<int>(Lens::Count); ++k) {
        const Lens lens = static_cast<Lens>(k);
        if (!lens_has_scale(lens)) continue;   // categorical: colour = family / clade
        const LensEnds ends = lens_ends(lens);
        EXPECT_GT(std::strlen(ends.low), 0u) << lens_name(lens);
        EXPECT_GT(std::strlen(ends.high), 0u) << lens_name(lens);
    }
}
