#include <algorithm>
#include <raylib.h>
#include "imgui.h"

#include "renderer.h"
#include "systems.h"

void Renderer::reset_camera(float world_w, float world_h) {
    camera_ = Camera2D{};
    camera_.target   = { world_w * 0.5f, world_h * 0.5f };
    camera_.offset   = { GetScreenWidth() * 0.5f, GetScreenHeight() * 0.5f };
    camera_.rotation = 0.f;
    // fit the whole tank in the window, with a small margin
    const float fit = std::min(GetScreenWidth() / world_w, GetScreenHeight() / world_h);
    camera_.zoom     = std::clamp(fit * 0.95f, kZoomMin, kZoomMax);
}


void Renderer::update_camera(float world_w, float world_h) {
    // resize (incl. the maximize at launch) re-fits the tank, even with the mouse over a panel
    if (IsWindowResized()) {
        reset_camera(world_w, world_h);
    }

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
}


void Renderer::render(const SimState& state, float world_w, float world_h, float min_depth_light, float sun_intensity) const {
    ClearBackground(RAYWHITE);

    BeginMode2D(camera_);

    // --------------------------------------------------------------------- //
    // ---------------------------DISTRIBUTE LIGHT-------------------------- //
    // --------------------------------------------------------------------- //
    int num_sections = world_h;
    for (int i = 0; i < num_sections; ++i) {
        float midpoint_y = ((world_h/num_sections) * i + ((world_h/num_sections)/2));
        float light_intensity = depth_light_at_y(midpoint_y, world_h, min_depth_light) * sun_intensity;
        const Color channel_color = {
            static_cast<unsigned char>(std::min(255.f, 40.f * light_intensity)),
            static_cast<unsigned char>(std::min(255.f, 120.f * light_intensity)),
            static_cast<unsigned char>(std::min(255.f, 180.f * light_intensity)),
            255,
        };
        DrawRectangle(0, static_cast<int>((world_h/num_sections) * i), static_cast<int>(world_w), static_cast<int>(world_h/num_sections), channel_color);
    }

    DrawRectangleLines(0, 0, static_cast<int>(world_w), static_cast<int>(world_h), GRAY);

    // --------------------------------------------------------------------- //
    // ---------------------------RENDER CELLS------------------------------ //
    // --------------------------------------------------------------------- //
    for (size_t i = 0; i < state.x.size(); ++i) {
        Color c = { state.r[i], state.g[i], state.b[i], 255 };
        DrawCircleV({ state.x[i], state.y[i] }, state.radius[i], c);
    }
    EndMode2D();
}