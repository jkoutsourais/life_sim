#include "inspect.h"


std::optional<uint64_t> pick_cell(const SimState& state, float wx, float wy) {
    std::optional<uint64_t> best;
    float best_d2 = 0.f;
    for (size_t i = 0; i < state.x.size(); ++i) {
        const float dx = state.x[i] - wx;
        const float dy = state.y[i] - wy;
        const float d2 = dx * dx + dy * dy;
        if (d2 > state.radius[i] * state.radius[i]) continue;

        const bool closer = !best || d2 < best_d2 || (d2 == best_d2 && state.cell_id[i] < *best);
        if (closer) {
            best = state.cell_id[i];
            best_d2 = d2;
        }
    }
    return best;
}


std::optional<size_t> find_cell(const SimState& state, uint64_t cell_id) {
    for (size_t i = 0; i < state.cell_id.size(); ++i) {
        if (state.cell_id[i] == cell_id) return i;
    }
    return std::nullopt;
}


// Death tick is when the inspector first notices the cell is gone — exact at 1×,
// within one frame's worth of ticks at fast-forward.
void Selection::update(const SimState& state, uint64_t tick) {
    if (!id) return;
    index = find_cell(state, *id);
    if (!index && !died_at_tick) died_at_tick = tick;
}
