#pragma once
#include <cstdint>
#include <optional>

#include "sim_state.h"

// --------- INSPECTOR LOGIC (graphics-free, tested) --------- //
// Everything the inspector *decides*; src/app only draws it. Reads SimState, never
// writes it (invariant #10).

// Cell whose disc contains world point (wx, wy); nearest centre wins, ties -> lower id.
std::optional<uint64_t> pick_cell(const SimState& state, float wx, float wy);

// Current index of a cell id (indices move under swap-and-pop; ids don't).
std::optional<size_t> find_cell(const SimState& state, uint64_t cell_id);

inline uint64_t age_ticks(const SimState& state, size_t index, uint64_t tick) {
    return tick - state.birth_tick[index];
}

// One tracked cell. Call update() once per frame after the sim has stepped.
struct Selection {
    std::optional<uint64_t> id;
    std::optional<size_t> index;           // valid until the sim next steps
    std::optional<uint64_t> died_at_tick;  // first tick the cell was found missing

    void select(uint64_t cell_id) {
        id = cell_id;
        index.reset();
        died_at_tick.reset();
    }

    void clear() {
        id.reset();
        index.reset();
        died_at_tick.reset();
    }

    void update(const SimState& state, uint64_t tick);
};
