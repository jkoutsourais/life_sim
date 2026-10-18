#pragma once
#include <vector>
#include <cstdint>
#include <Eigen/Dense>

#include "genome.h"

// Every cell ever born, indexed by cell_id (ids are dense: 0, 1, 2, ...). Primary parent
// = the dividing parent, or the fitter parent of a sexual offspring. Outlives the cells,
// so relationships survive deaths. Not a per-cell field (not in for_each_field).
const uint64_t no_parent = UINT64_MAX;

struct BirthRegistry {
    std::vector<uint64_t> parent;
    std::vector<uint32_t> generation;
};

// Running totals of births and deaths (the census reports differences between snapshots).
struct VitalCounts {
    uint64_t births_division = 0;
    uint64_t births_mating = 0;
    uint64_t deaths_starved = 0;
    uint64_t deaths_eaten = 0;   // died while being fed on this tick
};

struct SimState {
    std::vector<float> x, y, vx, vy, radius, energy, view_distance, current_sun_intensity;
    std::vector<float> crowding;   // 0..1, how hard neighbours press on this cell (sensed by the GRN)
    std::vector<int> alive;
    std::vector<float> hue;   // lineage colour label in [0,1); renderer-only, the sim never reads it
    std::vector<Genome> genome;      // cold: heritable, dense
    std::vector<CompactGrn> grn;     // hot: compiled from genome by set_genome
    std::vector<std::array<float, max_genome_size>> expr, expr_next;
    std::vector<uint64_t> cell_id;
    std::vector<uint64_t> birth_tick;
    std::vector<uint64_t> last_repro_tick;   // tick of the last division/mating (one per tick)
    std::vector<uint8_t> bitten;             // 1 if something fed on this cell this tick (cause of death)
    BirthRegistry lineage;
    VitalCounts vitals;
    uint64_t next_cell_id = 0;
    uint64_t next_gene_id = max_genome_size;   // founders use ids 0..G-1; mutation hands out the rest
};

// --------- FIELD REGISTRY --------- //
// The one list of every per-cell vector. Adding a field to SimState means adding it
// here too — add_cell / remove_dead_cells / remove_cell all go through this.
// (tests/test_lifecycle.cpp checks nothing was forgotten.)
template <typename State, typename F>
void for_each_field(State& s, F&& f) {
    f(s.x); f(s.y); f(s.vx); f(s.vy); f(s.radius); f(s.energy);
    f(s.view_distance); f(s.current_sun_intensity); f(s.crowding);
    f(s.alive);
    f(s.hue);
    f(s.genome); f(s.grn);
    f(s.expr); f(s.expr_next);
    f(s.cell_id); f(s.birth_tick); f(s.last_repro_tick); f(s.bitten);
}

struct EigenMapState {
    const size_t n;
    Eigen::Map<Eigen::VectorXf> x, y, vx, vy, radius, energy, view_distance, current_sun_intensity;
    Eigen::Map<Eigen::VectorXi> alive;
    EigenMapState(SimState& s)
        : n(s.x.size()),
          x(s.x.data(), n),
          y(s.y.data(), n),
          vx(s.vx.data(), n),
          vy(s.vy.data(), n),
          radius(s.radius.data(), n),
          energy(s.energy.data(), n),
          view_distance(s.view_distance.data(), n),
          current_sun_intensity(s.current_sun_intensity.data(), n),
          alive(s.alive.data(), n)
    {}
};
