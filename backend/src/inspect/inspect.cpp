#include <algorithm>
#include <cmath>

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


// --------- FAMILY --------- //

uint64_t ancestor_of(const SimState& state, uint64_t cell_id, int generations) {
    uint64_t id = cell_id;
    for (int k = 0; k < generations && state.lineage.parent[id] != no_parent; ++k) id = state.lineage.parent[id];
    return id;
}

std::vector<uint8_t> family_mask(const SimState& state, uint64_t cell_id, int generations_back) {
    const uint64_t root = ancestor_of(state, cell_id, generations_back);
    const uint32_t root_gen = state.lineage.generation[root];
    std::vector<uint8_t> mask(state.x.size(), 0);
    for (size_t i = 0; i < state.x.size(); ++i) {
        // walk up exactly (generation - root generation) steps: lands on root iff descended from it
        uint64_t id = state.cell_id[i];
        const uint32_t gen = state.lineage.generation[id];
        if (gen < root_gen) continue;
        for (uint32_t k = gen; k > root_gen; --k) id = state.lineage.parent[id];
        mask[i] = id == root;
    }
    return mask;
}


// --------- GENE NAMES + GRAPH LAYOUT --------- //

std::string gene_name(int slot) {
    switch (slot) {
        case LIGHT:          return "light";
        case ENERGY:         return "energy";
        case DEPTH:          return "depth";
        case CROWDING:       return "crowding";
        case MOTILITY_X:     return "motility_x+";
        case MOTILITY_X_NEG: return "motility_x-";
        case MOTILITY_Y:     return "motility_y+";
        case MOTILITY_Y_NEG: return "motility_y-";
        case PHOTOSYNTHESIS: return "photosynthesis";
        case DIVIDE:         return "divide";
        case MATE:           return "mate";
        case RESPIRATION:    return "respiration";
        case PHAGOCYTOSIS:   return "phagocytosis";
        default: break;
    }
    if (slot < OUTPUT_START)   return "unused_in_" + std::to_string(slot);
    if (slot < POS_ID_START)   return "unused_out_" + std::to_string(slot);
    if (slot < INTERNAL_START) return "pos_id_" + std::to_string(slot - POS_ID_START);
    return "internal_" + std::to_string(slot - INTERNAL_START);
}

std::string gene_description(int slot) {
    switch (slot) {
        case LIGHT:
            return "Sunlight reaching this cell: time of day x depth (0 = dark, 1 = full sun). "
                   "Clamped from the world every tick, not computed by the network.";
        case ENERGY:
            return "The cell's energy store, clipped to 0..1. Upkeep drains it every tick; "
                   "the cell dies below 0.";
        case DEPTH:
            return "Vertical position: 0 = surface, 1 = floor. Lets the network tell "
                   "'deep' apart from 'night', which both mean low light.";
        case CROWDING:
            return "How hard neighbours press on this cell (0 = alone, 1 = packed in). "
                   "Lets the network react to crowds: spread out, or divide less.";
        case MOTILITY_X:
            return "Pushes the cell right. Net sideways thrust = (x+ - x-) x thrust_scale, "
                   "so the pair can push either way or hold still.";
        case MOTILITY_X_NEG:
            return "Pushes the cell left. Works against motility_x+; equal levels cancel.";
        case MOTILITY_Y:
            return "Pushes the cell down (deeper, darker). Works against motility_y-.";
        case MOTILITY_Y_NEG:
            return "Pushes the cell up toward the surface and the light. Works against motility_y+.";
        case PHOTOSYNTHESIS:
            return "How hard the cell photosynthesizes: energy gained = rate x this x the cell's "
                   "capacity x light, limited by the CO2 around it. Uses CO2, gives off O2. "
                   "Keeping it on costs a little even in the dark.";
        case DIVIDE:
            return "Per-tick chance of dividing once energy is at least 0.6. The daughter gets "
                   "half the energy (minus a cost) and a mutated copy of the genome.";
        case MATE:
            return "Per-tick willingness to mate. Two touching cells of opposite sex that both want "
                   "to (and have energy >= 0.6) make one offspring that mixes both genomes.";
        case RESPIRATION:
            return "How much the cell burns its stores with oxygen. Makes upkeep up to half as costly "
                   "where O2 is plentiful; uses O2 and gives off CO2.";
        case PHAGOCYTOSIS:
            return "How hard the cell feeds on touching neighbours smaller than itself, draining their "
                   "energy (it keeps 60%). Keeping it switched on costs energy even with nothing to eat.";
        default: break;
    }
    if (slot < OUTPUT_START) return "Unused input slot. Inactive in every cell.";
    if (slot < POS_ID_START) return "Unused output slot. Inactive in every cell.";
    if (slot < INTERNAL_START) {
        return "Positional-identity gene (Hox-like): labels where a cell sits in a body. "
               "Inactive in every cell.";
    }
    return "Hidden gene: no direct effect on the cell. It acts as memory and computation by "
           "regulating other genes. Evolution can switch it on or off.";
}

GeneCategory gene_category(int slot) {
    if (slot < OUTPUT_START) return GeneCategory::Senses;
    if (slot >= MOTILITY_X && slot <= MOTILITY_Y_NEG) return GeneCategory::Movement;
    if (slot < POS_ID_START) return GeneCategory::Metabolism;
    return GeneCategory::Internal;
}

const char* gene_category_name(GeneCategory category) {
    switch (category) {
        case GeneCategory::Senses:     return "senses";
        case GeneCategory::Movement:   return "movement";
        case GeneCategory::Metabolism: return "metabolism & reproduction";
        case GeneCategory::Internal:   return "internal";
        default:                       return "";
    }
}

int gene_column(int slot) {
    if (slot < OUTPUT_START) return 0;
    if (slot < POS_ID_START) return 2;
    return 1;
}

int gene_row(int slot) {
    switch (gene_column(slot)) {
        case 0:  return slot - INPUT_START;
        case 2:  return slot - OUTPUT_START;
        default: return slot - POS_ID_START;
    }
}


// --------- "WHY IS THIS GENE HIGH?" --------- //

GeneBreakdown explain_gene(const Genome& genome, const std::array<float, max_genome_size>& expr, int gene) {
    GeneBreakdown b;
    if (gene < OUTPUT_START || !genome.node_active[gene]) return b;

    for (int j = 0; j < max_genome_size; ++j) {
        if (!genome.conn_active[conn_index(gene, j)] || !genome.node_active[j]) continue;
        const float w = genome.W(gene, j);
        b.terms.push_back({ j, w, expr[j], w * expr[j] });
    }
    std::stable_sort(b.terms.begin(), b.terms.end(), [](const Contribution& a, const Contribution& c) {
        return std::abs(a.term) > std::abs(c.term);
    });

    b.bias = genome.bias[gene];
    b.total = b.bias;
    for (const Contribution& c : b.terms) b.total += c.term;
    b.target = 1.f / (1.f + std::exp(-b.total * genome.inv_sqrt_fan_in[gene]));
    return b;
}
