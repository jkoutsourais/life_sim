#include <algorithm>
#include <cmath>

#include "clades.h"

namespace {

// Slots that can carry behaviour: used inputs, used outputs, positional identity, internal.
std::vector<int> used_slots() {
    std::vector<int> s;
    for (int j = INPUT_START; j < INPUT_USED_END; ++j) s.push_back(j);
    for (int j = OUTPUT_START; j < OUTPUT_USED_END; ++j) s.push_back(j);
    for (int j = POS_ID_START; j < max_genome_size; ++j) s.push_back(j);
    return s;
}

// Tableau-10-style categorical palette: distinct at a glance, colour-blind friendlier.
const Rgb palette[10] = {
    { 78, 121, 167 }, { 242, 142, 43 }, { 225, 87, 89 }, { 118, 183, 178 }, { 89, 161, 79 },
    { 237, 201, 72 }, { 176, 122, 161 }, { 255, 157, 167 }, { 156, 117, 95 }, { 186, 176, 172 },
};
const Rgb unclassified_colour = { 70, 70, 78 };

}


Fingerprint fingerprint(const Genome& g) {
    static const std::vector<int> slots = used_slots();
    Fingerprint f;
    f.reserve(slots.size() * (slots.size() + 1));
    for (int to : slots) {
        if (to < OUTPUT_START) continue;   // inputs have no regulators
        const bool to_on = g.node_active[to];
        f.push_back(to_on ? g.bias[to] : 0.f);
        for (int from : slots) {
            const bool on = to_on && g.node_active[from] && g.conn_active[conn_index(to, from)];
            f.push_back(on ? g.W(to, from) : 0.f);
        }
    }
    return f;
}

float fingerprint_distance(const Fingerprint& a, const Fingerprint& b) {
    float sum = 0.f;
    for (size_t k = 0; k < a.size(); ++k) {
        const float d = a[k] - b[k];
        sum += d * d;
    }
    return std::sqrt(sum);
}


void CladeTracker::recluster(const SimState& state) {
    const size_t n = state.x.size();
    clade_of.assign(n, unclassified);
    if (n == 0) {
        clades.clear();
        return;
    }

    // (1) deterministic sample: every stride-th cell by index
    const size_t stride = std::max<size_t>(1, (n + max_sample - 1) / max_sample);
    std::vector<size_t> sample;
    std::vector<Fingerprint> sample_fp;
    for (size_t i = 0; i < n; i += stride) {
        sample.push_back(i);
        sample_fp.push_back(fingerprint(state.genome[i]));
    }

    // (2) leader clustering, seeded by the previous clades (largest first) so they keep ids
    struct Group {
        int id;
        Fingerprint rep;
        std::vector<size_t> members;   // indices into `sample`
    };
    std::vector<Group> groups;
    for (const Clade& c : clades) groups.push_back({ c.id, c.rep, {} });
    for (size_t s = 0; s < sample.size(); ++s) {
        int best = -1;
        float best_d = threshold;
        for (size_t g = 0; g < groups.size(); ++g) {
            const float d = fingerprint_distance(sample_fp[s], groups[g].rep);
            if (d < best_d) { best_d = d; best = static_cast<int>(g); }
        }
        if (best < 0) {
            groups.push_back({ next_id++, sample_fp[s], {} });
            best = static_cast<int>(groups.size()) - 1;
        }
        groups[best].members.push_back(s);
    }

    // (3) keep real groups; representative = member closest to the group's mean
    const int min_size = std::max<int>(min_members, static_cast<int>(sample.size() / 100));
    std::vector<Clade> next;
    for (Group& g : groups) {
        if (static_cast<int>(g.members.size()) < min_size) continue;
        Fingerprint mean(g.rep.size(), 0.f);
        for (size_t s : g.members) {
            for (size_t k = 0; k < mean.size(); ++k) mean[k] += sample_fp[s][k];
        }
        for (float& v : mean) v /= static_cast<float>(g.members.size());
        size_t centre = g.members[0];
        float best_d = fingerprint_distance(sample_fp[centre], mean);
        for (size_t s : g.members) {
            const float d = fingerprint_distance(sample_fp[s], mean);
            if (d < best_d) { best_d = d; centre = s; }
        }
        next.push_back({ g.id, sample_fp[centre], 0 });
    }
    clades = std::move(next);

    // (4) every living cell: nearest representative within the threshold
    for (size_t i = 0; i < n; ++i) {
        const Fingerprint f = fingerprint(state.genome[i]);
        int best = -1;
        float best_d = threshold;
        for (size_t c = 0; c < clades.size(); ++c) {
            const float d = fingerprint_distance(f, clades[c].rep);
            if (d < best_d) { best_d = d; best = static_cast<int>(c); }
        }
        if (best >= 0) {
            clade_of[i] = clades[best].id;
            ++clades[best].members;
        }
    }
    std::stable_sort(clades.begin(), clades.end(), [](const Clade& a, const Clade& b) { return a.members > b.members; });

    clade_by_id.assign(state.next_cell_id, unclassified);
    for (size_t i = 0; i < n; ++i) clade_by_id[state.cell_id[i]] = clade_of[i];
}


int CladeTracker::clade_for(const SimState& state, uint64_t cell_id) const {
    uint64_t id = cell_id;
    for (int hops = 0; hops < 64; ++hops) {
        if (id < clade_by_id.size()) return clade_by_id[id];   // assigned at the last recluster
        id = state.lineage.parent[id];                         // born since: ask the parent
        if (id == no_parent) break;
    }
    return unclassified;
}


Rgb CladeTracker::colour_of(int id) const {
    if (id == unclassified || id <= 0) return unclassified_colour;
    return palette[(id - 1) % 10];
}

void CladeTracker::cell_colours(std::vector<Rgb>& out) const {
    out.resize(clade_of.size());
    for (size_t i = 0; i < clade_of.size(); ++i) out[i] = colour_of(clade_of[i]);
}

void CladeTracker::cell_colours(const SimState& state, std::vector<Rgb>& out) const {
    out.resize(state.x.size());
    for (size_t i = 0; i < state.x.size(); ++i) out[i] = colour_of(clade_for(state, state.cell_id[i]));
}
