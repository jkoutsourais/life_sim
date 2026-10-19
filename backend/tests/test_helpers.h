#pragma once
#include "genome.h"
#include "sim_state.h"
#include "systems.h"

// A genome with every weight/bias zero and nothing active except the used inputs.
// Tests switch on exactly the nodes/connections they want, then call rebuild_derived.
inline Genome make_blank_genome(float tau = 1.f) {
    Genome g;
    g.W.setZero();
    g.bias.fill(0.f);
    g.tau.fill(tau);
    g.conn_active.reset();
    g.node_active.reset();
    for (int j = INPUT_START; j < INPUT_USED_END; ++j) g.node_active.set(j);
    for (int j = 0; j < max_genome_size; ++j) g.gene_id[j] = static_cast<uint32_t>(j);
    g.photo_capacity = 1.f;
    g.sex = 0;
    rebuild_derived(g);
    return g;
}

inline void connect(Genome& g, int to, int from, float weight) {
    g.node_active.set(to);
    g.node_active.set(from);
    g.conn_active.set(conn_index(to, from));
    g.W(to, from) = weight;
}

// One cell at (x, y) carrying the given genome.
inline size_t add_test_cell(SimState& state, float x, float y, const Genome& g, float energy = 1.f, float radius = 10.f) {
    const size_t i = add_cell(state, 0);
    state.x[i] = x;
    state.y[i] = y;
    state.energy[i] = energy;
    state.radius[i] = radius;
    set_genome(state, i, g);
    return i;
}

// Metabolism with the size reference pinned at radius 10 (the test cells' default size), so
// tests can check the formulas exactly whatever size_ref the balance tuning settled on.
inline MetabolismParams pinned_metabolism() {
    MetabolismParams m;
    m.size_ref = 10.f;
    return m;
}
