#pragma once
#include <cstdint>
#include <vector>

#include "colour.h"
#include "sim_state.h"

// --------- NAMED CLADES (readability R-1) --------- //
// Posthoc grouping of cells by how similar their *working* genomes are — "species"
// as clustering, never a sim primitive (ROADMAP §2). App-side only.

// The working genome as a vector: biases of the used non-input genes, then every
// weight between used genes, with 0 wherever the connection or either gene is inactive
// (dormant weights don't change behaviour, so they don't count).
using Fingerprint = std::vector<float>;
Fingerprint fingerprint(const Genome& g);
float fingerprint_distance(const Fingerprint& a, const Fingerprint& b);

const int unclassified = -1;

struct Clade {
    int id;
    Fingerprint rep;    // representative member's fingerprint
    int members = 0;    // living cells at the last recluster
};

struct CladeTracker {
    float threshold = 2.5f;      // max distance to a representative to belong
    size_t max_sample = 2000;    // cells clustered per pass (the rest are only assigned)
    int min_members = 3;         // smaller groups are dropped (lone mutants aren't clades)
    int next_id = 1;             // ids are never reused

    std::vector<Clade> clades;           // sorted by members, largest first
    std::vector<int> clade_of;           // per cell index, as of the last recluster
    std::vector<int> clade_by_id;        // per cell_id (newborns resolve via their parent)

    // Re-group the population; existing clades seed the pass so they keep ids/colours.
    void recluster(const SimState& state);

    // Clade of a living cell by id: its own assignment, else its nearest assigned
    // ancestor's (cells born since the last recluster), else unclassified.
    int clade_for(const SimState& state, uint64_t cell_id) const;

    Rgb colour_of(int id) const;                                       // palette; grey if unclassified
    void cell_colours(std::vector<Rgb>& out) const;                    // per index, last recluster
    void cell_colours(const SimState& state, std::vector<Rgb>& out) const;   // per index, now
};
