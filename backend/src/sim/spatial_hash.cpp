#include <cmath>

#include "spatial_hash.h"


void build_spatial_hash(SpatialHash& h, const SimState& state, float world_w, float world_h, float bucket) {
    h.bucket = bucket;
    h.cols = std::max(1, static_cast<int>(std::ceil(world_w / bucket)));
    h.rows = std::max(1, static_cast<int>(std::ceil(world_h / bucket)));
    const size_t buckets = static_cast<size_t>(h.cols) * h.rows;
    const size_t n = state.x.size();

    // counting sort: count per bucket, prefix-sum into offsets, then fill in index
    // order so each bucket lists its cells in ascending index (deterministic)
    h.start.assign(buckets + 1, 0);
    for (size_t i = 0; i < n; ++i) {
        ++h.start[static_cast<size_t>(h.row_of(state.y[i])) * h.cols + h.col_of(state.x[i]) + 1];
    }
    for (size_t b = 0; b < buckets; ++b) h.start[b + 1] += h.start[b];

    h.items.resize(n);
    std::vector<uint32_t> fill(h.start.begin(), h.start.end() - 1);
    for (size_t i = 0; i < n; ++i) {
        const size_t b = static_cast<size_t>(h.row_of(state.y[i])) * h.cols + h.col_of(state.x[i]);
        h.items[fill[b]++] = static_cast<uint32_t>(i);
    }
    h.candidates_checked = 0;
}
