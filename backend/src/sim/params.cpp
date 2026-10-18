#include <cstring>

#include "params.h"

namespace {

struct Param {
    const char* name;
    float& (*ref)(Simulation&);
};

#define PARAM(name, expr) { name, [](Simulation& s) -> float& { return s.expr; } }

const Param params[] = {
    // metabolism
    PARAM("photo_rate",             metabolism.photo_rate),
    PARAM("photo_upkeep",           metabolism.photo_upkeep),
    PARAM("size_ref",               metabolism.size_ref),
    PARAM("respiration_saving",     metabolism.respiration_saving),
    PARAM("cost_per_internal_gene", metabolism.cost_per_internal_gene),
    PARAM("cost_per_connection",    metabolism.cost_per_connection),
    PARAM("feed_rate",              metabolism.feed_rate),
    PARAM("feed_efficiency",        metabolism.feed_efficiency),
    PARAM("feed_upkeep",            metabolism.feed_upkeep),
    PARAM("feed_ratio_start",       metabolism.feed_ratio_start),
    PARAM("feed_ratio_full",        metabolism.feed_ratio_full),
    // reproduction
    PARAM("divide_energy_min",      reproduction.divide_energy_min),
    PARAM("division_cost",          reproduction.division_cost),
    PARAM("mate_energy_min",        reproduction.mate_energy_min),
    PARAM("mating_cost",            reproduction.mating_cost),
    PARAM("mating_share",           reproduction.mating_share),
    PARAM("defer_division_for_mate", reproduction.defer_division_for_mate),
    PARAM("radius_log_sigma",       reproduction.radius_log_sigma),
    // mutation
    PARAM("weight_sigma",           mutation.weight_sigma),
    PARAM("bias_sigma",             mutation.bias_sigma),
    PARAM("p_add_connection",       mutation.p_add_connection),
    PARAM("p_remove_connection",    mutation.p_remove_connection),
    PARAM("p_toggle_internal",      mutation.p_toggle_internal),
    PARAM("p_flip_sex",             mutation.p_flip_sex),
    // movement + world
    PARAM("thrust_scale",           force_params.thrust_scale),
    PARAM("motility_cost_rate",     force_params.motility_cost_rate),
    PARAM("shade_strength",         shade_strength),
    PARAM("upkeep_rate",            upkeep_rate),
};

#undef PARAM

const Param* find(const std::string& name) {
    for (const Param& p : params) {
        if (name == p.name) return &p;
    }
    return nullptr;
}

}

bool set_param(Simulation& sim, const std::string& name, float value) {
    const Param* p = find(name);
    if (!p) return false;
    p->ref(sim) = value;
    return true;
}

bool get_param(const Simulation& sim, const std::string& name, float& value) {
    const Param* p = find(name);
    if (!p) return false;
    value = p->ref(const_cast<Simulation&>(sim));
    return true;
}

std::vector<std::string> param_names() {
    std::vector<std::string> names;
    for (const Param& p : params) names.push_back(p.name);
    return names;
}
