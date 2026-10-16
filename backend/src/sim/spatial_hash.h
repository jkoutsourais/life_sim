#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

#include "sim_state.h"

// --------- SPATIAL HASH (roadmap step 4, invariant #5) --------- //
// Uniform grid over the world, rebuilt every tick in O(N) with a counting sort.
// Bucket size >= the largest cell diameter, so any two touching cells are in the same
// or adjacent buckets: a neighbour query only looks at the 3x3 block around a cell.
// Derived scratch, owned by Simulation; indices are valid until cells are added/removed.
struct SpatialHash {
    float bucket = 1.f;
    int cols = 0, rows = 0;
    std::vector<uint32_t> start;   // cols*rows + 1 offsets into `items`
    std::vector<uint32_t> items;   // cell indices grouped by bucket, ascending within each
    mutable uint64_t candidates_checked = 0;   // work counter: proves O(N) in tests

    int col_of(float x) const { return std::clamp(static_cast<int>(x / bucket), 0, cols - 1); }
    int row_of(float y) const { return std::clamp(static_cast<int>(y / bucket), 0, rows - 1); }
};

void build_spatial_hash(SpatialHash& h, const SimState& state, float world_w, float world_h, float bucket);

// Calls f(j) for every other cell in the 3x3 buckets around cell i (a superset of the
// cells touching i — callers test the actual distance). Deterministic order.
template <typename F>
void for_each_candidate(const SpatialHash& h, const SimState& state, size_t i, F&& f) {
    const int c = h.col_of(state.x[i]);
    const int r = h.row_of(state.y[i]);
    for (int rr = std::max(r - 1, 0); rr <= std::min(r + 1, h.rows - 1); ++rr) {
        for (int cc = std::max(c - 1, 0); cc <= std::min(c + 1, h.cols - 1); ++cc) {
            const int b = rr * h.cols + cc;
            for (uint32_t k = h.start[b]; k < h.start[b + 1]; ++k) {
                const size_t j = h.items[k];
                if (j == i) continue;
                ++h.candidates_checked;
                f(j);
            }
        }
    }
}
