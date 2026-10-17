#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "sim_state.h"

// --------- INSPECTOR LOGIC (graphics-free, tested) --------- //
// Everything the inspector *decides*; src/app only draws it. Reads SimState, never
// writes it (invariant #10).

// Cell whose disc contains world point (wx, wy); nearest centre wins, ties -> lower id.
std::optional<uint64_t> pick_cell(const SimState& state, float wx, float wy);

// Current index of a cell id (indices move under swap-and-pop; ids don't).
std::optional<size_t> find_cell(const SimState& state, uint64_t cell_id);

// Which of the two pins a click goes to: 0 = inspect, 1 = compare. Plain click always
// inspects; shift+click adds — inspect slot first if empty, otherwise compare (max 2).
inline int choose_pin(bool shift_held, bool inspect_taken) {
    return (shift_held && inspect_taken) ? 1 : 0;
}

// E is a single "back out" key: close the focused panel, else the compare panel, else
// the inspect panel; with nothing left open, drop back to the Select tool.
enum class EscapeAction { CloseInspect, CloseCompare, SelectTool };

inline EscapeAction escape_action(int focused_pin, bool inspect_open, bool compare_open) {
    if (focused_pin == 0 && inspect_open) return EscapeAction::CloseInspect;
    if (focused_pin == 1 && compare_open) return EscapeAction::CloseCompare;
    if (compare_open) return EscapeAction::CloseCompare;
    if (inspect_open) return EscapeAction::CloseInspect;
    return EscapeAction::SelectTool;
}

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

// --------- FAMILY (readability R-2) --------- //
// Ancestor `generations` steps up the primary line (stops at a founder).
uint64_t ancestor_of(const SimState& state, uint64_t cell_id, int generations);
// 1 for every living cell descended (along primary lines) from the selected cell's
// ancestor `generations_back` steps up; index-aligned with the state.
std::vector<uint8_t> family_mask(const SimState& state, uint64_t cell_id, int generations_back);

// --------- GENE NAMES + GRAPH LAYOUT --------- //

std::string gene_name(int slot);

// One or two sentences: what this gene is and what it does in this sim (inspector tooltips).
std::string gene_description(int slot);

// History tabs group genes by what they're for.
enum class GeneCategory { Senses, Movement, Metabolism, Internal, Count };
GeneCategory gene_category(int slot);
const char* gene_category_name(GeneCategory category);

// Network view columns: 0 = inputs, 1 = POS_ID + internal, 2 = outputs.
int gene_column(int slot);
// Position within its column, from 0, in slot order.
int gene_row(int slot);

// --------- EXPRESSION HISTORY (sparklines) --------- //
// Last `capacity` expression vectors of one cell, one per tick. Lives in the app,
// never in the sim.
struct GeneHistory {
    static constexpr int capacity = 300;

    std::optional<uint64_t> cell_id;
    std::array<std::array<float, max_genome_size>, capacity> frames{};
    int next = 0;
    int count = 0;
    int stride = 1;    // keep every stride-th tick: 1 = 5 s window, 12 = one day
    int pending = 0;   // ticks since the last kept sample

    // Follow a cell; switching to a different cell drops the old history.
    void track(uint64_t id) {
        if (cell_id == id) return;
        cell_id = id;
        next = 0;
        count = 0;
        pending = 0;
    }

    // Called every tick: keeps one sample per `stride` ticks.
    void offer(const std::array<float, max_genome_size>& expr) {
        if (pending == 0) push(expr);
        pending = (pending + 1) % stride;
    }

    void push(const std::array<float, max_genome_size>& expr) {
        frames[next] = expr;
        next = (next + 1) % capacity;
        if (count < capacity) ++count;
    }

    // k = 0 is the oldest kept sample, count - 1 the newest.
    const std::array<float, max_genome_size>& sample(int k) const {
        return frames[(next - count + k + capacity) % capacity];
    }
};

// --------- "WHY IS THIS GENE HIGH?" --------- //

struct Contribution {
    int source;      // regulating gene j
    float weight;    // W(gene, j)
    float level;     // expr[j]
    float term;      // weight * level
};

// The pieces of one gene's update, from the cell's current expression: what the
// GRN will push it toward next tick. Input genes are clamped, so they have no terms.
struct GeneBreakdown {
    std::vector<Contribution> terms;   // active incoming connections, biggest |term| first
    float bias = 0.f;
    float total = 0.f;                 // bias + sum of terms
    float target = 0.f;                // sigmoid(total * inv_sqrt_fan_in) — where the level is heading
};

GeneBreakdown explain_gene(const Genome& genome, const std::array<float, max_genome_size>& expr, int gene);
