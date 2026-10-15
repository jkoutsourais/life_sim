#include <algorithm>
#include <string>
#include <raylib.h>
#include <rlgl.h>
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


void Renderer::render(const SimState& state, const RenderView& view) const {
    ClearBackground({ 14, 16, 22, 255 });

    BeginMode2D(camera_);

    // --------------------------------------------------------------------- //
    // ------------------------------- WATER -------------------------------- //
    // --------------------------------------------------------------------- //
    // Light falls off linearly with depth, so one vertical gradient is exact: the
    // day-tinted surface colour at the top, scaled by the depth floor at the bottom.
    const Rgb tint = water_tint(view.raw_sun);
    const Color top = { tint.r, tint.g, tint.b, 255 };
    const Color bottom = {
        static_cast<unsigned char>(tint.r * view.min_depth_light),
        static_cast<unsigned char>(tint.g * view.min_depth_light),
        static_cast<unsigned char>(tint.b * view.min_depth_light),
        255,
    };
    DrawRectangleGradientV(0, 0, static_cast<int>(view.world_width), static_cast<int>(view.world_height), top, bottom);
    DrawRectangleLines(0, 0, static_cast<int>(view.world_width), static_cast<int>(view.world_height), GRAY);

    // --------------------------------------------------------------------- //
    // ------------------------------- CELLS -------------------------------- //
    // --------------------------------------------------------------------- //
    if (view.cell_shader && shader_ready_) {
        // one textured quad per cell through raylib's batch; the shader draws the cell
        build_cell_quads(state, view.lens, view.tick, view.forces, quads_);
        const float time = static_cast<float>(GetTime());
        BeginShaderMode(cell_shader_);
        SetShaderValue(cell_shader_, time_loc_, &time, SHADER_UNIFORM_FLOAT);
        const Rectangle src = { 0.f, 0.f, 1.f, 1.f };
        for (const CellQuad& q : quads_) {
            DrawTexturePro(white_, src, { q.x, q.y, q.size, q.size }, { 0.f, 0.f }, 0.f,
                           { q.colour.r, q.colour.g, q.colour.b, q.energy_byte });
        }
        EndShaderMode();
    } else {
        for (size_t i = 0; i < state.x.size(); ++i) {
            const Rgb c = cell_colour(view.lens, state, i, view.tick, view.forces);
            DrawCircleV({ state.x[i], state.y[i] }, state.radius[i], { c.r, c.g, c.b, 255 });
        }
    }
    EndMode2D();
}


void Renderer::load_assets() {
    Image pixel = GenImageColor(1, 1, WHITE);
    white_ = LoadTextureFromImage(pixel);
    UnloadImage(pixel);

    // shaders are copied next to the exe at build time (see CMakeLists)
    const std::string path = std::string(GetApplicationDirectory()) + "assets/shaders/cell.fs";
    cell_shader_ = LoadShader(nullptr, path.c_str());
    shader_ready_ = IsShaderValid(cell_shader_) && cell_shader_.id != rlGetShaderIdDefault();
    if (shader_ready_) time_loc_ = GetShaderLocation(cell_shader_, "time");
    else TraceLog(LOG_WARNING, "cell shader not loaded (%s): falling back to circles", path.c_str());
}


void Renderer::unload_assets() {
    if (shader_ready_) UnloadShader(cell_shader_);
    UnloadTexture(white_);
    shader_ready_ = false;
}
