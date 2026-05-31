#include <algorithm>
#include <raylib.h>
#include "imgui.h"

#include "renderer.h"

void Renderer::reset_camera(float world_w, float world_h) {
    camera_ = Camera2D{};
    camera_.target   = { world_w * 0.5f, world_h * 0.5f };
    camera_.offset   = { GetScreenWidth() * 0.5f, GetScreenHeight() * 0.5f };
    camera_.rotation = 0.f;
    camera_.zoom     = 1.f;
}


void Renderer::update_camera(float world_w, float world_h) {
    if (ImGui::GetIO().WantCaptureMouse)
    return;

    if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
        Vector2 delta = GetMouseDelta();
        delta.x /= camera_.zoom;
        delta.y /= camera_.zoom;
        camera_.target.x -= delta.x;
        camera_.target.y -= delta.y;
    }

    const float wheel = GetMouseWheelMove();
    if (wheel != 0.f) {
        const Vector2 mouse = GetMousePosition();
        const Vector2 before = GetScreenToWorld2D(mouse, camera_);
        camera_.zoom = std::clamp(camera_.zoom + wheel * 0.15f, kZoomMin, kZoomMax);
        const Vector2 after = GetScreenToWorld2D(mouse, camera_);
        camera_.target.x += before.x - after.x;
        camera_.target.y += before.y - after.y;
    }

    if (IsKeyPressed(KEY_R)) {
        reset_camera(world_w,world_h);
    }
    if (IsWindowResized()) {
        camera_.offset = { GetScreenWidth() * 0.5f, GetScreenHeight() * 0.5f };
    }
}


void Renderer::render(const SimState& state, float world_w, float world_h) const {
    ClearBackground(RAYWHITE);

    BeginMode2D(camera_);

    DrawRectangleLines(0, 0, world_w, world_h, GRAY);

    for (size_t i = 0; i < state.x.size(); ++i) {
        Color c = { state.r[i], state.g[i], state.b[i], 255 };
        DrawCircleV({ state.x[i], state.y[i] }, state.radius[i], c);
    }
    EndMode2D();
}