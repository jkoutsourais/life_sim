#include <algorithm>
#include <cmath>
#include <vector>

#include "mutation.h"

namespace {

bool edge_live(const Genome& g, int to, int from) {
    return g.conn_active[conn_index(to, from)] && g.node_active[to] && g.node_active[from];
}

// Uniform pick of one element; caller guarantees non-empty.
template <typename T>
const T& pick(const std::vector<T>& items, CellRng& rng) {
    const size_t k = std::min(static_cast<size_t>(rng.uniform() * items.size()), items.size() - 1);
    return items[k];
}

}


void mutate_genome(Genome& g, CellRng& rng, const MutationParams& p, float dt, uint64_t& next_gene_id) {
    // --------- PERTURB --------- //
    for (int to = OUTPUT_START; to < max_genome_size; ++to) {
        if (!g.node_active[to]) continue;
        g.bias[to] += p.bias_sigma * rng.normal();
        g.tau[to] = std::max(g.tau[to] * std::exp(p.tau_log_sigma * rng.normal()), dt);
        for (int from = 0; from < max_genome_size; ++from) {
            if (edge_live(g, to, from)) g.W(to, from) += p.weight_sigma * rng.normal();
        }
    }
    g.photo_capacity = std::clamp(g.photo_capacity + p.capacity_sigma * rng.normal(), 0.f, 1.f);

    // --------- STRUCTURAL --------- //
    // add a connection between active genes (never into an input); a re-enabled
    // connection keeps its dormant weight
    if (rng.uniform() < p.p_add_connection) {
        std::vector<int> candidates;
        for (int to = OUTPUT_START; to < max_genome_size; ++to) {
            if (!g.node_active[to]) continue;
            for (int from = 0; from < max_genome_size; ++from) {
                if (g.node_active[from] && !g.conn_active[conn_index(to, from)]) candidates.push_back(conn_index(to, from));
            }
        }
        if (!candidates.empty()) g.conn_active.set(pick(candidates, rng));
    }

    // remove a live connection (its weight stays, dormant)
    if (rng.uniform() < p.p_remove_connection) {
        std::vector<int> live;
        for (int to = OUTPUT_START; to < max_genome_size; ++to) {
            for (int from = 0; from < max_genome_size; ++from) {
                if (edge_live(g, to, from)) live.push_back(conn_index(to, from));
            }
        }
        if (!live.empty()) g.conn_active.reset(pick(live, rng));
    }

    // toggle a free internal gene (reserved I/O and POS_ID slots are never touched)
    if (rng.uniform() < p.p_toggle_internal) {
        std::vector<int> slots;
        for (int j = INTERNAL_START; j < max_genome_size; ++j) slots.push_back(j);
        const int j = pick(slots, rng);
        if (g.node_active[j]) {
            g.node_active.reset(j);
        } else {
            g.node_active.set(j);
            g.gene_id[j] = static_cast<uint32_t>(next_gene_id++);
        }
    }

    rebuild_derived(g);
}
