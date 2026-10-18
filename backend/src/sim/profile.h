#pragma once
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

// --------- TRACY --------- //
// Built with -DLIFE_SIM_TRACY=ON (default for the app): zones go to the Tracy viewer.
// Otherwise these compile to nothing.
#ifdef LIFE_SIM_TRACY
#include <tracy/Tracy.hpp>
#define LIFE_SIM_ZONE(name) ZoneScopedN(name)
#define LIFE_SIM_FRAME_MARK() FrameMark
#else
#define LIFE_SIM_ZONE(name)
#define LIFE_SIM_FRAME_MARK()
#endif

// --------- PROFILED SYSTEMS --------- //
// One entry per timed system. Sub-parts follow their parent and name it in
// profile_system_parent; their time is *inside* the parent's, never added on top.
// Adding a system = add it here, to profile_system_name, and (if a sub-part) the parent.
enum ProfileSystem : int {
    SYS_HASH,
    SYS_CROWDING,
    SYS_LIGHT,
    SYS_GRN,
        SYS_GRN_SENSE,
        SYS_GRN_SUM,
        SYS_GRN_ACTIVATE,
        SYS_GRN_SWAP,
    SYS_PHOTO,
    SYS_FEED,
    SYS_PHYSICS,
    SYS_FIELDS,
    SYS_UPKEEP,
    SYS_DIVIDE,
    SYS_MATE,
    SYS_BOUNDS,
    SYS_REMOVE_DEAD,
    SYS_COUNT
};

inline const char* profile_system_name(int system) {
    switch (system) {
        case SYS_HASH:         return "build_spatial_hash";
        case SYS_CROWDING:     return "compute_crowding";
        case SYS_LIGHT:        return "update_cell_light";
        case SYS_GRN:          return "update_grn";
        case SYS_GRN_SENSE:    return "update_grn:sense";
        case SYS_GRN_SUM:      return "update_grn:weighted_sum";
        case SYS_GRN_ACTIVATE: return "update_grn:activate";
        case SYS_GRN_SWAP:     return "update_grn:swap";
        case SYS_PHOTO:        return "apply_photosynthesis";
        case SYS_FEED:         return "apply_feeding";
        case SYS_UPKEEP:       return "apply_energy_upkeep";
        case SYS_DIVIDE:       return "apply_division";
        case SYS_MATE:         return "apply_mating";
        case SYS_PHYSICS:      return "update_physics";
        case SYS_FIELDS:       return "update_fields";
        case SYS_BOUNDS:       return "resolve_world_bounds";
        case SYS_REMOVE_DEAD:  return "remove_dead_cells";
        default:               return "";
    }
}

// -1 = top-level system.
inline int profile_system_parent(int system) {
    switch (system) {
        case SYS_GRN_SENSE:
        case SYS_GRN_SUM:
        case SYS_GRN_ACTIVATE:
        case SYS_GRN_SWAP:     return SYS_GRN;
        default:               return -1;
    }
}

// --------- TICK PROFILE --------- //
// Per-system timings for the in-app profiler panel. Owned by Simulation (invariant #2);
// the sim only writes it, never reads it, so it can't change results.
struct TickProfile {
    static constexpr int window_ticks = 60;   // averaging window (~1 s at 60 ticks/s)

    std::array<double, SYS_COUNT> last_ms{};   // this tick
    std::array<double, SYS_COUNT> avg_ms{};    // exponential moving average over ~window_ticks
    double last_tick_ms = 0.0;
    double avg_tick_ms = 0.0;
    size_t cell_count = 0;
    uint64_t ticks_recorded = 0;
    std::array<bool, SYS_COUNT> recorded{};

    void begin_tick() {
        recorded.fill(false);
        last_ms.fill(0.0);
    }

    void record(int system, double ms) {
        last_ms[system] += ms;
        recorded[system] = true;
    }

    void end_tick(double tick_ms, size_t cells) {
        last_tick_ms = tick_ms;
        cell_count = cells;

        // first sample seeds the average so it doesn't crawl up from zero
        const double alpha = (ticks_recorded == 0) ? 1.0 : 1.0 / window_ticks;
        for (int s = 0; s < SYS_COUNT; ++s) {
            avg_ms[s] += alpha * (last_ms[s] - avg_ms[s]);
        }
        avg_tick_ms += alpha * (tick_ms - avg_tick_ms);
        ++ticks_recorded;
    }

    bool all_recorded() const {
        for (bool r : recorded) {
            if (!r) return false;
        }
        return true;
    }

    // Average cost normalised by population: flat as N grows = linear system.
    double us_per_1k_cells(int system) const {
        if (cell_count == 0) return 0.0;
        return avg_ms[system] * 1000.0 / (static_cast<double>(cell_count) / 1000.0);
    }
};

// --------- SCOPE TIMER --------- //
// Times its own lifetime into a TickProfile. nullptr profile = profiling off.
using ProfileClock = std::chrono::steady_clock;

inline double ms_since(ProfileClock::time_point start) {
    return std::chrono::duration<double, std::milli>(ProfileClock::now() - start).count();
}

struct ProfileScope {
    TickProfile* profile;
    int system;
    ProfileClock::time_point start;

    ProfileScope(TickProfile* p, int s) : profile(p), system(s), start(ProfileClock::now()) {}
    ~ProfileScope() {
        if (profile) profile->record(system, ms_since(start));
    }
};

// One line per system feeds both the in-app panel and Tracy. Give each its own { }
// block — Tracy's zone variable can only be declared once per scope.
#define PROFILE_SYSTEM(profile_ptr, system, name) \
    LIFE_SIM_ZONE(name);                          \
    ProfileScope profile_scope_(profile_ptr, system)
