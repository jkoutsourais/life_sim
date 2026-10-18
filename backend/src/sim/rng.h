#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

// --------- COUNTER-BASED PER-CELL RNG --------- //
// Invariant #3: randomness is keyed by (seed, cell_id, tick, op), not drawn from a
// shared generator, so results don't depend on which cell is processed first or
// on which thread processes it. No stored state — rebuild one wherever you need it.

enum RngOp : uint64_t {
    RNG_OP_DIVIDE = 1,
    RNG_OP_MUTATE = 2,
    RNG_OP_COLOUR = 3,
    RNG_OP_MATE = 4,
    RNG_OP_CROSSOVER = 5,
    RNG_OP_SIZE = 6,
};

inline uint64_t splitmix64(uint64_t z) {
    z += 0x9E3779B97F4A7C15ull;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

struct CellRng {
    using result_type = uint64_t;

    uint64_t key;
    uint64_t counter = 0;

    CellRng(uint64_t seed, uint64_t cell_id, uint64_t tick, uint64_t op)
        : key(splitmix64(splitmix64(splitmix64(splitmix64(seed) ^ cell_id) ^ tick) ^ op)) {}

    static constexpr result_type min() { return 0; }
    static constexpr result_type max() { return std::numeric_limits<result_type>::max(); }

    result_type operator()() { return splitmix64(key + counter++); }

    // [0, 1) with 24 bits of mantissa — defined here (not std::uniform_real_distribution)
    // so the same seed gives the same numbers on every compiler/standard library.
    float uniform() { return static_cast<float>((*this)() >> 40) * (1.f / 16777216.f); }

    // Standard normal via Box-Muller, built on uniform() for the same cross-compiler
    // reproducibility (std::normal_distribution differs between standard libraries).
    float normal() {
        const float u1 = std::max(uniform(), 1e-7f);   // avoid log(0)
        const float u2 = uniform();
        return std::sqrt(-2.f * std::log(u1)) * std::cos(6.28318530718f * u2);
    }
};
