#include <algorithm>
#include <random>
#include <iostream>
#include <Eigen/Dense>
#include <cmath>

#include "colour.h"
#include "sim_state.h"
#include "systems.h"


// --------------------------------------------------------------------- //
// ---------------------------STATE MANAGEMENT-------------------------- //
// --------------------------------------------------------------------- //

void init_cells(SimState& state, std::mt19937& generator, int num_cells, float world_height, float world_width, float radius_max, float dt, const GenomeParams& genome_params) {
    std::uniform_real_distribution<float> distribution_x(0, world_width-radius_max);
    std::uniform_real_distribution<float> distribution_y(0, world_height-radius_max);
    std::uniform_real_distribution<float> distribution_energy(.5, 1);
    std::uniform_real_distribution<float> distribution_radius(radius_max/10, radius_max);
    std::uniform_real_distribution<float> distribution_view_distance(0, 100);
    std::uniform_real_distribution<float> distribution_hue(0.f, 1.f);


    for (int c = 0; c < num_cells; c++) {
        const size_t i = add_cell(state, 0);   // founders are born at tick 0
        state.x[i] = distribution_x(generator);
        state.y[i] = distribution_y(generator);
        state.energy[i] = distribution_energy(generator);
        state.radius[i] = distribution_radius(generator);
        state.view_distance[i] = distribution_view_distance(generator);
        state.hue[i] = distribution_hue(generator);
        set_genome(state, i, make_genome(generator, dt, genome_params));
    }
}


// Appends one cell born at `tick`, every other field default-initialized
// (zeros; expression born fresh).
size_t add_cell(SimState& state, uint64_t tick) {
    for_each_field(state, [](auto& field) { field.emplace_back(); });
    const size_t i = state.x.size() - 1;
    state.alive[i] = 1;
    state.cell_id[i] = state.next_cell_id++;
    state.birth_tick[i] = tick;
    state.last_repro_tick[i] = UINT64_MAX;   // never reproduced
    state.lineage.parent.push_back(no_parent);   // registry index == cell_id
    state.lineage.generation.push_back(0);
    return i;
}


// The one way to give a cell a genome: stores the cold heritable copy and compiles the
// hot per-tick form, so the two can't drift apart.
void set_genome(SimState& state, size_t index, const Genome& genome) {
    state.genome[index] = genome;
    state.grn[index] = compile_grn(genome);
}


void set_primary_parent(SimState& state, size_t child_index, uint64_t parent_id) {
    const uint64_t child = state.cell_id[child_index];
    state.lineage.parent[child] = parent_id;
    state.lineage.generation[child] = state.lineage.generation[parent_id] + 1;
}


void print_cells(SimState& state) {
    for (size_t i = 0; i < state.x.size(); i++) {
        std::cout << "Cell " << state.cell_id[i] << std::endl;
        std::cout << "Position " << i << ": (" << state.x[i] << ", " << state.y[i] << ")" << std::endl;
        std::cout << "Velocity " << i << ": (" << state.vx[i] << ", " << state.vy[i] << ")" << std::endl;
        std::cout << "Radius " << i << ": " << state.radius[i] << std::endl;
        std::cout << "View Distance " << i << ": " << state.view_distance[i] << std::endl;
        std::cout << "Hue " << i << ": " << state.hue[i] << std::endl;
        std::cout << "Energy " << i << ": " << state.energy[i] << std::endl;
    }
}


// Swap-and-pop one cell: the last cell moves into the gap. O(1), changes index order.
// Systems mark alive = 0 instead of calling this mid-tick; remove_dead_cells does it.
void remove_cell(SimState& state, size_t index_to_remove) {
    const size_t last_index = state.x.size() - 1;
    for_each_field(state, [&](auto& field) {
        field[index_to_remove] = std::move(field[last_index]);
        field.pop_back();
    });
}


// End-of-tick removal, O(deaths). Walks backwards so the cell swapped into a gap
// came from further back and was already checked (it's alive).
void remove_dead_cells(SimState& state) {
    for (size_t i = state.x.size(); i > 0;) {
        --i;
        if (!state.alive[i]) {
            remove_cell(state, i);
        }
    }
}



// --------------------------------------------------------------------- //
// ---------------------- PHYSICS & GENOME UPDATES --------------------- //
// --------------------------------------------------------------------- //

// Overdamped (low Reynolds number) motion: a cell in water has no meaningful
// momentum, so velocity is force / drag each tick and stops when thrust stops.
void update_physics(SimState& state, float dt, const ForceParams& forces, const SpatialHash* hash) {
    EigenMapState m(state);
    if (m.n == 0) return;

    // (1) forces -> velocity (and the energy that thrust costs)
    accumulate_forces(state, forces, dt, hash);

    // (2) drift to the new position
    m.x.array() += m.vx.array() * dt;
    m.y.array() += m.vy.array() * dt;
}


void resolve_world_bounds(SimState& state, float world_height, float world_width) {
    const size_t n = state.x.size();
    if (n == 0) return;

    for (size_t i = 0; i < n; ++i) {
        const float r = state.radius[i];
        const float x_min = r, x_max = world_width - r;
        const float y_min = r, y_max = world_height - r;

        if (state.x[i] < x_min) { state.x[i] = x_min; state.vx[i] = 0.f; }
        else if (state.x[i] > x_max) { state.x[i] = x_max; state.vx[i] = 0.f; }

        if (state.y[i] < y_min) { state.y[i] = y_min; state.vy[i] = 0.f; }
        else if (state.y[i] > y_max) { state.y[i] = y_max; state.vy[i] = 0.f; }
    }
}


float depth_light_at_y(float y, float world_height, float min_depth_light) {
    const float t = (world_height - y) / world_height;
    return min_depth_light + (1.f - min_depth_light) * t;
}

void update_cell_light(SimState& state, float sun_intensity, float world_height, float min_depth_light,
                       const SpatialHash* hash, float shade_strength) {
    const size_t n = state.x.size();
    if (n == 0) return;

    for (size_t i = 0; i < n; ++i) {
        state.current_sun_intensity[i] =
            sun_intensity * depth_light_at_y(state.y[i], world_height, min_depth_light);
    }
    if (!hash || shade_strength <= 0.f) return;

    // Shading: walk each grid column top to bottom; every cell above casts a shadow
    // proportional to its width across the column. light *= exp(-k * cover_above).
    const SpatialHash& h = *hash;
    std::vector<uint32_t> column;
    for (int col = 0; col < h.cols; ++col) {
        column.clear();
        for (int row = 0; row < h.rows; ++row) {
            const int b = row * h.cols + col;
            column.insert(column.end(), h.items.begin() + h.start[b], h.items.begin() + h.start[b + 1]);
        }
        std::stable_sort(column.begin(), column.end(), [&](uint32_t a, uint32_t b) {
            return state.y[a] < state.y[b] || (state.y[a] == state.y[b] && state.cell_id[a] < state.cell_id[b]);
        });
        float cover = 0.f;
        float cover_at_y = 0.f, last_y = -1.f;
        for (uint32_t i : column) {
            if (state.y[i] != last_y) {   // cells at exactly the same depth don't shade each other
                cover_at_y = cover;
                last_y = state.y[i];
            }
            state.current_sun_intensity[i] *= std::exp(-shade_strength * cover_at_y);
            cover += 2.f * state.radius[i] / h.bucket;
        }
    }
}


// How hard neighbours press on each cell: sum of overlap fractions with touching
// neighbours (overlap / combined radii), clamped to 1. Fed to the GRN as CROWDING.
void compute_crowding(SimState& state, const SpatialHash& hash) {
    const size_t n = state.x.size();
    for (size_t i = 0; i < n; ++i) {
        float pressure = 0.f;
        for_each_candidate(hash, state, i, [&](size_t j) {
            const float dx = state.x[i] - state.x[j], dy = state.y[i] - state.y[j];
            const float reach = state.radius[i] + state.radius[j];
            const float d2 = dx * dx + dy * dy;
            if (d2 >= reach * reach) return;
            pressure += (reach - std::sqrt(d2)) / reach;
        });
        state.crowding[i] = std::min(pressure, 1.f);
    }
}



// Asexual division (roadmap step 3). Only cells alive at the start of the call can
// divide — daughters are appended past `n` and wait for the next tick. Randomness is
// per cell (CellRng keyed by parent id + tick), so results don't depend on order.
void apply_division(SimState& state, const ReproductionParams& r, const MutationParams& mp, uint64_t seed, uint64_t tick, float dt,
                    const SpatialHash* hash) {
    const size_t n = state.x.size();
    for (size_t i = 0; i < n; ++i) {
        if (state.x.size() >= r.population_cap) break;
        if (!state.alive[i] || state.energy[i] < r.divide_energy_min) continue;

        CellRng roll(seed, state.cell_id[i], tick, RNG_OP_DIVIDE);
        if (roll.uniform() >= state.expr[i][DIVIDE]) continue;

        // a cell that would rather mate holds off while a compatible partner touches it
        if (r.defer_division_for_mate > 0.f && hash && state.expr[i][MATE] > state.expr[i][DIVIDE]) {
            bool partner = false;
            for_each_candidate(*hash, state, i, [&](size_t j) {
                if (partner || j >= n || !state.alive[j] || state.grn[j].sex == state.grn[i].sex) return;
                const float dx = state.x[i] - state.x[j], dy = state.y[i] - state.y[j];
                const float reach = state.radius[i] + state.radius[j];
                partner = dx * dx + dy * dy < reach * reach;
            });
            if (partner) continue;
        }

        // split energy; the daughter is born fresh (no expression inherited)
        const float each = (state.energy[i] - r.division_cost) * 0.5f;
        state.energy[i] = each;
        state.last_repro_tick[i] = tick;

        const size_t d = add_cell(state, tick);   // may reallocate: use indices only from here
        const float angle = roll.uniform() * 6.28318530718f;
        state.x[d] = state.x[i] + std::cos(angle) * state.radius[i];
        state.y[d] = state.y[i] + std::sin(angle) * state.radius[i];
        CellRng size_rng(seed, state.cell_id[i], tick, RNG_OP_SIZE);
        state.radius[d] = std::clamp(state.radius[i] * std::exp(r.radius_log_sigma * size_rng.normal()), r.radius_min, r.radius_max);
        state.view_distance[d] = state.view_distance[i];
        CellRng colour_rng(seed, state.cell_id[i], tick, RNG_OP_COLOUR);
        state.hue[d] = wrap_hue(state.hue[i] + r.hue_drift_sigma * colour_rng.normal());
        state.energy[d] = each;

        // inherit + mutate
        Genome genome = state.genome[i];
        CellRng mutation_rng(seed, state.cell_id[i], tick, RNG_OP_MUTATE);
        mutate_genome(genome, mutation_rng, mp, dt, state.next_gene_id);
        set_genome(state, d, genome);
        set_primary_parent(state, d, state.cell_id[i]);
        ++state.vitals.births_division;
    }
}


// Sexual reproduction (roadmap step 5). Two touching cells of opposite sex that both
// want to (each rolls its `mate` output) and both have the energy make one offspring:
// genome = crossover aligned by gene id (fitter = more energy), then mutated; placed
// between the parents; expression born fresh; hue a blend of the parents'.
// Pairing is deterministic: lowest index first, with its lowest-index free partner.
void apply_mating(SimState& state, const SpatialHash& hash, const ReproductionParams& r, const MutationParams& mp,
                  uint64_t seed, uint64_t tick, float dt) {
    const size_t n = state.x.size();
    if (n == 0 || n >= r.population_cap) return;

    // who wants to and can, this tick (each cell rolls once)
    std::vector<uint8_t> ready(n, 0);
    for (size_t i = 0; i < n; ++i) {
        if (!state.alive[i] || state.energy[i] < r.mate_energy_min) continue;
        if (state.last_repro_tick[i] == tick || state.birth_tick[i] == tick) continue;   // one reproduction per tick
        CellRng roll(seed, state.cell_id[i], tick, RNG_OP_MATE);
        ready[i] = roll.uniform() < state.expr[i][MATE];
    }

    for (size_t i = 0; i < n; ++i) {
        if (!ready[i]) continue;
        if (state.x.size() >= r.population_cap) break;

        // lowest-index ready, touching partner of the opposite sex
        size_t partner = SIZE_MAX;
        for_each_candidate(hash, state, i, [&](size_t j) {
            if (j >= n || !ready[j] || j >= partner) return;
            if (state.grn[j].sex == state.grn[i].sex) return;
            const float dx = state.x[i] - state.x[j], dy = state.y[i] - state.y[j];
            const float reach = state.radius[i] + state.radius[j];
            if (dx * dx + dy * dy < reach * reach) partner = j;
        });
        if (partner == SIZE_MAX) continue;
        const size_t j = partner;
        ready[i] = ready[j] = 0;

        // each parent pays the cost, then gives a share of what's left
        state.energy[i] -= r.mating_cost;
        state.energy[j] -= r.mating_cost;
        const float give_i = state.energy[i] * r.mating_share;
        const float give_j = state.energy[j] * r.mating_share;
        state.energy[i] -= give_i;
        state.energy[j] -= give_j;
        state.last_repro_tick[i] = state.last_repro_tick[j] = tick;

        // genome: crossover then mutation (both streams keyed by the lower-id parent)
        const bool i_fitter = state.energy[i] + give_i >= state.energy[j] + give_j;
        const uint64_t key = std::min(state.cell_id[i], state.cell_id[j]);
        CellRng cross_rng(seed, key, tick, RNG_OP_CROSSOVER);
        Genome genome = crossover(state.genome[i], state.genome[j], i_fitter, cross_rng);
        CellRng mutation_rng(seed, key, tick, RNG_OP_MUTATE);
        mutate_genome(genome, mutation_rng, mp, dt, state.next_gene_id);
        CellRng colour_rng(seed, key, tick, RNG_OP_COLOUR);
        const float hue = wrap_hue(hue_blend(state.hue[i], state.hue[j]) + r.hue_drift_sigma * colour_rng.normal());

        const size_t d = add_cell(state, tick);   // may reallocate: indices only from here
        state.x[d] = 0.5f * (state.x[i] + state.x[j]);
        state.y[d] = 0.5f * (state.y[i] + state.y[j]);
        CellRng size_rng(seed, key, tick, RNG_OP_SIZE);
        state.radius[d] = std::clamp(0.5f * (state.radius[i] + state.radius[j]) * std::exp(r.radius_log_sigma * size_rng.normal()),
                                     r.radius_min, r.radius_max);
        state.view_distance[d] = 0.5f * (state.view_distance[i] + state.view_distance[j]);
        state.energy[d] = give_i + give_j;
        state.hue[d] = hue;
        set_genome(state, d, genome);
        set_primary_parent(state, d, state.cell_id[i_fitter ? i : j]);
        ++state.vitals.births_mating;
    }
}


// Light-only photosynthesis (roadmap step 2). Gain scales with how hard the GRN
// photosynthesizes x this lineage's capacity x the light here; running it costs
// something even in the dark, so switching it off is a real choice.
float gas_limit(float level, float half_saturation) {
    level = std::max(level, 0.f);
    return level * (1.f + half_saturation) / (level + half_saturation);
}

void apply_photosynthesis(SimState& state, const MetabolismParams& m, float dt, ScalarField* co2, ScalarField* o2) {
    const size_t n = state.x.size();
    for (size_t i = 0; i < n; ++i) {
        const float output = state.expr[i][PHOTOSYNTHESIS];
        float gain = m.photo_rate * output * state.grn[i].photo_capacity * state.current_sun_intensity[i]
                   * (state.radius[i] / m.size_ref);   // light is caught across the cell's width
        if (co2) gain *= gas_limit(co2->sample(state.x[i], state.y[i]), m.gas_half_saturation);   // CO2-limited
        const float cost = m.photo_upkeep * output;
        state.energy[i] = std::min(state.energy[i] + (gain - cost) * dt, m.energy_max);

        // the gas cycle: CO2 in, O2 out, in proportion to the energy made
        const float gas = m.gas_per_energy * gain * dt;
        if (co2 && gas > 0.f) co2->deposit(state.x[i], state.y[i], -gas);
        if (o2 && gas > 0.f) o2->deposit(state.x[i], state.y[i], gas);
    }
}


// Fields (roadmap step 6). For now one demo field, `presence`: a live density map.
// Later steps add gases (step 7) and signals (step 10) with real consumers.
void update_fields(const SimState& state, ScalarField& presence, float presence_rate, float dt) {
    for (size_t i = 0; i < state.x.size(); ++i) {
        if (state.alive[i]) presence.deposit(state.x[i], state.y[i], presence_rate * dt);
    }
    presence.step(dt);
}


void step_gases(ScalarField& co2, ScalarField& o2, float dt) {
    co2.step(dt);
    o2.step(dt);
}


float size_advantage(float eater_r, float prey_r, const MetabolismParams& m) {
    const float q = eater_r / prey_r;
    if (m.feed_ratio_full <= m.feed_ratio_start) return q > m.feed_ratio_start ? 1.f : 0.f;
    return std::clamp((q - m.feed_ratio_start) / (m.feed_ratio_full - m.feed_ratio_start), 0.f, 1.f);
}


// Heterotrophy (roadmap step 8). Read-then-write: every drain is decided from the
// energies at the start of the pass, then applied, so the order cells are visited in
// doesn't matter (invariant #4/#6).
void apply_feeding(SimState& state, const SpatialHash& hash, const MetabolismParams& m, float dt) {
    const size_t n = state.x.size();
    if (n == 0) return;

    struct Bite {
        size_t eater, prey;
        float want;
    };
    std::vector<Bite> bites;
    std::vector<float> wanted(n, 0.f);

    // (1) who wants how much from whom
    for (size_t i = 0; i < n; ++i) {
        const float output = state.expr[i][PHAGOCYTOSIS];
        if (output <= 0.f || !state.alive[i]) continue;
        const float bite = m.feed_rate * output * dt;
        for_each_candidate(hash, state, i, [&](size_t j) {
            if (j >= n || !state.alive[j]) return;
            const float advantage = size_advantage(state.radius[i], state.radius[j], m);
            if (advantage <= 0.f) return;
            const float dx = state.x[i] - state.x[j], dy = state.y[i] - state.y[j];
            const float reach = state.radius[i] + state.radius[j] + m.feed_reach;
            if (dx * dx + dy * dy >= reach * reach) return;
            bites.push_back({ i, j, bite * advantage });
            wanted[j] += bite * advantage;
        });
    }

    // (2) never take more than a prey has: scale every bite on an over-asked prey
    std::vector<float> share(n, 1.f);
    for (size_t j = 0; j < n; ++j) {
        const float available = std::max(state.energy[j], 0.f);
        if (wanted[j] > available) share[j] = wanted[j] > 0.f ? available / wanted[j] : 0.f;
    }

    // (3) apply: prey loses, eater gains (minus digestion losses), running cost for feeding
    std::vector<float> gain(n, 0.f), loss(n, 0.f);
    for (const Bite& b : bites) {
        const float take = b.want * share[b.prey];
        loss[b.prey] += take;
        gain[b.eater] += m.feed_efficiency * take;
    }
    for (size_t i = 0; i < n; ++i) {
        state.bitten[i] = loss[i] > 0.f;
        const float cost = m.feed_upkeep * state.expr[i][PHAGOCYTOSIS] * dt;
        state.energy[i] = std::min(state.energy[i] - loss[i] - cost + gain[i], m.energy_max);
    }
}


// Marks starved cells dead; remove_dead_cells removes them at the end of the tick.
// Base upkeep per tick plus a "brain size" cost: every active internal gene and
// connection costs a little, so a bigger network has to earn its keep.
void apply_energy_upkeep(SimState& state, float upkeep_rate, const MetabolismParams& m, float dt,
                         ScalarField* co2, ScalarField* o2) {
    const size_t n = state.energy.size();
    if (n == 0) return;

    for (size_t i = 0; i < n; ++i) {
        // base upkeep grows with area: more cell to maintain
        const float size = state.radius[i] / m.size_ref;
        const float base = upkeep_rate * size * size;
        state.energy[i] -= base;
        // respiration: burning stores with O2 makes upkeep cheaper; uses O2, releases CO2
        if (o2) {
            const float o2_here = o2->sample(state.x[i], state.y[i]);
            const float saving = base * m.respiration_saving * state.expr[i][RESPIRATION]
                               * std::min(gas_limit(o2_here, m.gas_half_saturation), 1.f);
            if (saving > 0.f) {
                state.energy[i] += saving;
                o2->deposit(state.x[i], state.y[i], -m.gas_per_energy * saving);
                if (co2) co2->deposit(state.x[i], state.y[i], m.gas_per_energy * saving);
            }
        }
        const CompactGrn& c = state.grn[i];
        state.energy[i] -= (m.cost_per_internal_gene * c.internal_count + m.cost_per_connection * c.conn_count) * dt;
    }

    for (size_t i = 0; i < n; ++i) {
        if (state.energy[i] < 0) {
            state.alive[i] = 0;
            if (state.bitten[i]) ++state.vitals.deaths_eaten;
            else ++state.vitals.deaths_starved;
        }
    }
}

// Four passes over all cells, so each part can be timed on its own (profiler sub-parts).
// Every pass reads expr (current) and writes expr_next until the final swap (invariant #4).
void update_grn(SimState& state, float world_height, float dt, TickProfile* prof) {
    const size_t n = state.x.size();
    if (n == 0) return;

    // (1) sense: clamp input genes from the world, normalized to ~0..1
    {
        PROFILE_SYSTEM(prof, SYS_GRN_SENSE, "update_grn:sense");
        for (size_t i = 0; i < n; ++i) {
            state.expr[i][LIGHT] = state.current_sun_intensity[i];
            state.expr[i][ENERGY] = std::clamp(state.energy[i], 0.f, 1.f);
            state.expr[i][DEPTH] = state.y[i] / world_height;
            state.expr[i][CROWDING] = state.crowding[i];
        }
    }

    // (2) weighted sum over active connections + bias, from the compact edge list.
    //     expr_next holds the raw totals until (3) turns them into levels.
    {
        PROFILE_SYSTEM(prof, SYS_GRN_SUM, "update_grn:weighted_sum");
        for (size_t i = 0; i < n; ++i) {
            const CompactGrn& c = state.grn[i];
            const std::array<float, max_genome_size>& cur = state.expr[i];
            std::array<float, max_genome_size>& total = state.expr_next[i];
            total = c.bias;

            if (!c.overflow) {
                for (int e = 0; e < c.edge_count; ++e) {
                    total[c.to[e]] += c.w[e] * cur[c.from[e]];
                }
            } else {
                // rare: more active connections than the compact list holds -> dense genome
                const Genome& g = state.genome[i];
                for (int to = OUTPUT_START; to < max_genome_size; ++to) {
                    if (!g.node_active[to]) continue;
                    for (int from = 0; from < max_genome_size; ++from) {
                        if (g.conn_active[conn_index(to, from)] && g.node_active[from]) total[to] += g.W(to, from) * cur[from];
                    }
                }
            }
        }
    }

    // (3) activate: non-input genes squash the total to [0,1] and leak toward it
    {
        PROFILE_SYSTEM(prof, SYS_GRN_ACTIVATE, "update_grn:activate");
        for (size_t i = 0; i < n; ++i) {
            const CompactGrn& c = state.grn[i];
            for (int g_idx = OUTPUT_START; g_idx < max_genome_size; ++g_idx) {
                if (!((c.node_mask >> g_idx) & 1ull)) {
                    state.expr_next[i][g_idx] = 0.f;
                    continue;
                }

                //sigmoid
                const float total = state.expr_next[i][g_idx];
                float target = 1.0f / (1.0f + std::exp(-total * c.inv_sqrt_fan_in[g_idx]));

                // leak
                float leak = dt * c.rate[g_idx];

                // next calc
                state.expr_next[i][g_idx] = state.expr[i][g_idx] + leak * (target - state.expr[i][g_idx]);
            }
        }
    }

    // (4) swap: copy clamped inputs across so they survive, then next -> current
    {
        PROFILE_SYSTEM(prof, SYS_GRN_SWAP, "update_grn:swap");
        for (size_t i = 0; i < n; ++i) {
            for (int g_idx = INPUT_START; g_idx < INPUT_START + INPUT_COUNT; ++g_idx) {
                state.expr_next[i][g_idx] = state.expr[i][g_idx];
            }
            state.expr[i] = state.expr_next[i];
        }
    }
}

// Velocity from force, and movement cost: the cell pays for the thrust it *commands*
// (|F|, Euclidean), not for how fast it ends up going — so size doesn't change the bill.
void accumulate_forces(SimState& state, const ForceParams& forces, float dt, const SpatialHash* hash) {
    const size_t n = state.x.size();
    for (size_t i = 0; i < n; ++i) {
        float fx = 0.f;
        float fy = 0.f;

        fx += (state.expr[i][MOTILITY_X] - state.expr[i][MOTILITY_X_NEG]) * forces.thrust_scale;
        fy += (state.expr[i][MOTILITY_Y] - state.expr[i][MOTILITY_Y_NEG]) * forces.thrust_scale;

        // movement cost: thrust only; repulsion and (future) bond springs are free
        state.energy[i] -= forces.motility_cost_rate * std::sqrt(fx * fx + fy * fy) * dt;

        // soft repulsion: a spring on each overlap pushes this cell away from its neighbour.
        // Reads positions only (gather), so every cell's force is independent of order.
        if (hash) {
            for_each_candidate(*hash, state, i, [&](size_t j) {
                float dx = state.x[i] - state.x[j], dy = state.y[i] - state.y[j];
                const float reach = state.radius[i] + state.radius[j];
                const float d2 = dx * dx + dy * dy;
                if (d2 >= reach * reach) return;
                float d = std::sqrt(d2);
                if (d < 1e-6f) {
                    // exactly coincident: split along a direction fixed by the pair's ids
                    const uint64_t lo = std::min(state.cell_id[i], state.cell_id[j]);
                    const uint64_t hi = std::max(state.cell_id[i], state.cell_id[j]);
                    const float angle = CellRng(lo, hi, 0, RNG_OP_DIVIDE).uniform() * 6.28318530718f;
                    const float sign = state.cell_id[i] == lo ? 1.f : -1.f;
                    dx = sign * std::cos(angle);
                    dy = sign * std::sin(angle);
                    d = 1.f;
                }
                const float push = forces.repulsion_stiffness * (reach - std::sqrt(d2));
                fx += push * dx / d;
                fy += push * dy / d;
            });
        }

        // (future) bond springs add their terms here

        const float drag = forces.drag_coefficient * state.radius[i];
        state.vx[i] = fx / drag;
        state.vy[i] = fy / drag;
    }
}
