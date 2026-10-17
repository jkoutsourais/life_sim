#include <algorithm>
#include <cmath>

#include "field.h"


void ScalarField::init(float world_w, float world_h, float cell_size, float diffusion_rate, float decay_rate, float base) {
    cell = cell_size;
    width = std::max(1, static_cast<int>(std::ceil(world_w / cell_size)));
    height = std::max(1, static_cast<int>(std::ceil(world_h / cell_size)));
    diffusion = diffusion_rate;
    decay = decay_rate;
    baseline = base;
    values.assign(static_cast<size_t>(width) * height, base);
    next.assign(values.size(), base);
    pending.assign(values.size(), 0.f);
}


namespace {

// Bilinear footprint of world point (x, y): the 4 surrounding grid points + weights.
struct Footprint {
    int i0, j0, i1, j1;
    float fx, fy;   // weight toward i1 / j1
};

Footprint footprint(const ScalarField& f, float x, float y) {
    const float gx = std::clamp(x / f.cell - 0.5f, 0.f, static_cast<float>(f.width - 1));
    const float gy = std::clamp(y / f.cell - 0.5f, 0.f, static_cast<float>(f.height - 1));
    const int i0 = static_cast<int>(gx), j0 = static_cast<int>(gy);
    return { i0, j0, std::min(i0 + 1, f.width - 1), std::min(j0 + 1, f.height - 1), gx - i0, gy - j0 };
}

}


void ScalarField::deposit(float x, float y, float amount) {
    const Footprint p = footprint(*this, x, y);
    auto add = [&](int i, int j, float w) { pending[static_cast<size_t>(j) * width + i] += amount * w; };
    add(p.i0, p.j0, (1.f - p.fx) * (1.f - p.fy));
    add(p.i1, p.j0, p.fx * (1.f - p.fy));
    add(p.i0, p.j1, (1.f - p.fx) * p.fy);
    add(p.i1, p.j1, p.fx * p.fy);
}


float ScalarField::sample(float x, float y) const {
    const Footprint p = footprint(*this, x, y);
    const float top = at(p.i0, p.j0) * (1.f - p.fx) + at(p.i1, p.j0) * p.fx;
    const float bottom = at(p.i0, p.j1) * (1.f - p.fx) + at(p.i1, p.j1) * p.fx;
    return top * (1.f - p.fy) + bottom * p.fy;
}


void ScalarField::step(float dt) {
    // (1) diffuse: explicit 5-point Laplacian, closed walls (a missing neighbour counts
    //     as the point itself, so no flux leaves). Stable while D*dt/h^2 <= 0.25, so
    //     split the step when it would exceed that.
    const float rate = diffusion * dt / (cell * cell);
    const int substeps = std::max(1, static_cast<int>(std::ceil(rate / 0.2f)));
    const float r = rate / substeps;
    for (int s = 0; s < substeps && diffusion > 0.f; ++s) {
        for (int j = 0; j < height; ++j) {
            for (int i = 0; i < width; ++i) {
                const float v = at(i, j);
                const float left = i > 0 ? at(i - 1, j) : v;
                const float right = i < width - 1 ? at(i + 1, j) : v;
                const float up = j > 0 ? at(i, j - 1) : v;
                const float down = j < height - 1 ? at(i, j + 1) : v;
                next[static_cast<size_t>(j) * width + i] = v + r * (left + right + up + down - 4.f * v);
            }
        }
        values.swap(next);
    }
    last_substeps = substeps;
    points_updated += static_cast<uint64_t>(width) * height * substeps;

    // (2) this tick's deposits join, (3) exact exponential decay toward the baseline
    const float keep = std::exp(-decay * dt);
    for (size_t k = 0; k < values.size(); ++k) {
        values[k] = std::max(baseline + (values[k] + pending[k] - baseline) * keep, floor);
        pending[k] = 0.f;
    }
}
