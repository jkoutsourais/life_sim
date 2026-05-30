#include <raylib.h>

#include "renderer.h"

void Renderer::render(const SimState& state, float world_w, float world_h) const {
    ClearBackground(RAYWHITE);
    DrawRectangleLines(0, 0, world_w, world_h, GRAY);

    for (size_t i = 0; i < state.x.size(); ++i) {
        Color c = { state.r[i], state.g[i], state.b[i], 255 };
        DrawCircleV({ state.x[i], state.y[i] }, state.radius[i], c);
    }
}