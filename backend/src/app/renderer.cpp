#include <algorithm>
#include <cmath>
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


// --------------------------------------------------------------------- //
// ------------------------------ ASSETS -------------------------------- //
// --------------------------------------------------------------------- //

Renderer::LoadedShader Renderer::load_shader(const char* name) {
    // shaders are copied next to the exe at build time (see CMakeLists)
    const std::string path = std::string(GetApplicationDirectory()) + "assets/shaders/" + name;
    LoadedShader s;
    s.shader = LoadShader(nullptr, path.c_str());
    s.ready = IsShaderValid(s.shader) && s.shader.id != rlGetShaderIdDefault();
    if (!s.ready) TraceLog(LOG_WARNING, "shader not loaded (%s): that effect is disabled", path.c_str());
    return s;
}


void Renderer::load_assets(float world_w, float world_h) {
    Image pixel = GenImageColor(1, 1, WHITE);
    white_ = LoadTextureFromImage(pixel);
    UnloadImage(pixel);

    cell_shader_ = load_shader(shader_cell);
    rays_shader_ = load_shader(shader_rays);
    post_shader_ = load_shader(shader_post);

    trails_ = LoadRenderTexture(static_cast<int>(world_w * kTrailScale), static_cast<int>(world_h * kTrailScale));
    BeginTextureMode(trails_);
    ClearBackground(BLANK);
    EndTextureMode();
}


// Field as a heat map: one texel per grid point, normalised to the current maximum,
// stretched over the world with bilinear filtering.
void Renderer::draw_field(const ScalarField& f, float world_w, float world_h) {
    if (field_tex_.id == 0 || field_tex_.width != f.width || field_tex_.height != f.height) {
        if (field_tex_.id != 0) UnloadTexture(field_tex_);
        Image img = GenImageColor(f.width, f.height, BLANK);
        field_tex_ = LoadTextureFromImage(img);
        UnloadImage(img);
        SetTextureFilter(field_tex_, TEXTURE_FILTER_BILINEAR);
    }
    // presence: 0 .. current peak. Gases: 0 .. 2x background, so background sits mid-scale.
    float lo = f.baseline, span = 1e-6f;
    if (f.floor >= 0.f) {
        lo = 0.f;
        span = 2.f * f.baseline;
    } else {
        float peak = f.baseline;
        for (float v : f.values) peak = std::max(peak, v);
        span = std::max(peak - f.baseline, 1e-6f);
    }
    field_pixels_.resize(f.values.size() * 4);
    for (size_t k = 0; k < f.values.size(); ++k) {
        const float t = std::clamp((f.values[k] - lo) / span, 0.f, 1.f);
        const Rgb c = lens_gradient(t);
        field_pixels_[4 * k + 0] = c.r;
        field_pixels_[4 * k + 1] = c.g;
        field_pixels_[4 * k + 2] = c.b;
        field_pixels_[4 * k + 3] = static_cast<uint8_t>((f.floor >= 0.f ? 0.75f : t) * 170.f);
    }
    UpdateTexture(field_tex_, field_pixels_.data());
    DrawTexturePro(field_tex_, { 0.f, 0.f, static_cast<float>(f.width), static_cast<float>(f.height) },
                   { 0.f, 0.f, world_w, world_h }, { 0.f, 0.f }, 0.f, WHITE);
}


void Renderer::unload_assets() {
    for (LoadedShader* s : { &cell_shader_, &rays_shader_, &post_shader_ }) {
        if (s->ready) UnloadShader(s->shader);
        s->ready = false;
    }
    UnloadRenderTexture(trails_);
    if (scene_w_ > 0) UnloadRenderTexture(scene_);
    UnloadTexture(white_);
    if (field_tex_.id != 0) UnloadTexture(field_tex_);
}


// Screen-size target for post-processing; recreated when the window size changes.
void Renderer::ensure_scene_target() {
    const int w = GetScreenWidth(), h = GetScreenHeight();
    if (w == scene_w_ && h == scene_h_) return;
    if (scene_w_ > 0) UnloadRenderTexture(scene_);
    scene_ = LoadRenderTexture(w, h);
    scene_w_ = w;
    scene_h_ = h;
}


// --------------------------------------------------------------------- //
// ------------------------------ FRAME --------------------------------- //
// --------------------------------------------------------------------- //

void Renderer::render(const SimState& state, const RenderView& view) {
    build_cell_quads(state, view.lens, view.tick, view.forces, quads_, view.family, view.clade_colours);
    if (view.effects.trails) update_trails(view);

    const bool post = post_shader_.ready && view.effects.vignette;
    if (!post) {
        draw_world(state, view);
        return;
    }

    // world into a texture, then onto the screen through the post shader
    ensure_scene_target();
    BeginTextureMode(scene_);
    draw_world(state, view);
    EndTextureMode();

    const float vignette = kVignette;
    Shader& s = post_shader_.shader;
    BeginShaderMode(s);
    SetShaderValue(s, GetShaderLocation(s, "vignette"), &vignette, SHADER_UNIFORM_FLOAT);
    // render textures are stored upside down: negative height flips them back
    DrawTextureRec(scene_.texture, { 0.f, 0.f, static_cast<float>(scene_w_), -static_cast<float>(scene_h_) }, { 0.f, 0.f }, WHITE);
    EndShaderMode();
}


void Renderer::draw_world(const SimState& state, const RenderView& view) {
    ClearBackground({ 14, 16, 22, 255 });
    BeginMode2D(camera_);
    const Rectangle world = { 0.f, 0.f, view.world_width, view.world_height };

    // --------- WATER --------- //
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
    DrawRectangleGradientV(0, 0, static_cast<int>(world.width), static_cast<int>(world.height), top, bottom);

    // --------- LIGHT RAYS (additive) --------- //
    if (view.effects.light_rays && rays_shader_.ready && view.raw_sun > 0.f) {
        Shader& s = rays_shader_.shader;
        const float strength = light_ray_intensity(0.f, view.raw_sun);
        BeginBlendMode(BLEND_ADDITIVE);
        BeginShaderMode(s);
        SetShaderValue(s, GetShaderLocation(s, "time"), &view.time, SHADER_UNIFORM_FLOAT);
        SetShaderValue(s, GetShaderLocation(s, "strength"), &strength, SHADER_UNIFORM_FLOAT);
        DrawTexturePro(white_, { 0.f, 0.f, 1.f, 1.f }, world, { 0.f, 0.f }, 0.f, WHITE);
        EndShaderMode();
        EndBlendMode();
    }

    // --------- FIELD OVERLAY --------- //
    if (view.effects.field_overlay && view.field) draw_field(*view.field, world.width, world.height);

    // --------- PARTICLES (far layer moves less with the camera: parallax) --------- //
    if (view.effects.particles) {
        EndMode2D();
        for (int layer = 0; layer < particle_layers; ++layer) {
            Camera2D cam = camera_;
            const float follow = layer == 0 ? 0.75f : 1.f;
            const Vector2 centre = { world.width * 0.5f, world.height * 0.5f };
            cam.target = { centre.x + (camera_.target.x - centre.x) * follow,
                           centre.y + (camera_.target.y - centre.y) * follow };
            BeginMode2D(cam);
            for (int k = 0; k < particles_per_layer; ++k) {
                const Particle p = particle_at(k, layer, view.time, world.width, world.height);
                DrawRectangleV({ p.x, p.y }, { p.size, p.size }, Fade(RAYWHITE, p.alpha));
            }
            EndMode2D();
        }
        BeginMode2D(camera_);
    }

    // --------- TRAILS --------- //
    if (view.effects.trails) {
        const Rectangle src = { 0.f, 0.f, static_cast<float>(trails_.texture.width), -static_cast<float>(trails_.texture.height) };
        DrawTexturePro(trails_.texture, src, world, { 0.f, 0.f }, 0.f, Fade(WHITE, 0.55f));
    }

    DrawRectangleLines(0, 0, static_cast<int>(world.width), static_cast<int>(world.height), GRAY);

    // --------- CELLS --------- //
    if (view.effects.cell_shader && cell_shader_.ready) {
        draw_cells(view, true);
    } else {
        for (const CellQuad& q : quads_) {
            const float r = 0.5f * q.size;
            DrawCircleV({ q.x + r, q.y + r }, r, { q.colour.r, q.colour.g, q.colour.b, 255 });
        }
    }
    EndMode2D();
}


// One textured quad per cell through raylib's batch; the cell shader draws the cell
// (and, with tails on, the tail in the widened quad behind it).
void Renderer::draw_cells(const RenderView& view, bool shaded) {
    const bool tails = view.effects.tails;
    const float extent = tails ? tail_extent : 1.f;
    Shader& s = cell_shader_.shader;
    if (shaded) {
        BeginShaderMode(s);
        SetShaderValue(s, GetShaderLocation(s, "time"), &view.time, SHADER_UNIFORM_FLOAT);
        SetShaderValue(s, GetShaderLocation(s, "tail_extent"), &extent, SHADER_UNIFORM_FLOAT);
    }
    const Rectangle src = { 0.f, 0.f, 1.f, 1.f };
    for (const CellQuad& q : quads_) {
        const uint8_t alpha = pack_energy_tail(q.energy_byte, tails ? q.tail_byte : 0);
        const Color c = { q.colour.r, q.colour.g, q.colour.b, alpha };
        if (tails) {
            const QuadRect r = tail_quad_rect(q);
            DrawTexturePro(white_, src, { r.cx, r.cy, r.w, r.h }, { r.w * 0.5f, r.h * 0.5f }, q.angle_deg, c);
        } else {
            DrawTexturePro(white_, src, { q.x, q.y, q.size, q.size }, { 0.f, 0.f }, 0.f, c);
        }
    }
    if (shaded) EndShaderMode();
}


// World-space trail texture: fade what's there, then stamp each cell as a small dot.
// It pans/zooms with the world, and its cost doesn't depend on how far you zoom.
void Renderer::update_trails(const RenderView& view) {
    BeginTextureMode(trails_);
    const float tw = static_cast<float>(trails_.texture.width);
    const float th = static_cast<float>(trails_.texture.height);

    // fade: dst *= keep (colour and alpha), then dst -= 2/255 so 8-bit rounding can't
    // leave permanent ghosts
    const float keep = std::pow(0.5f, view.frame_dt / kTrailHalfLife);
    rlSetBlendFactors(RL_ZERO, RL_SRC_ALPHA, RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM);
    DrawRectangle(0, 0, static_cast<int>(tw), static_cast<int>(th), { 255, 255, 255, static_cast<unsigned char>(keep * 255.f) });
    EndBlendMode();
    rlSetBlendFactors(RL_ONE, RL_ONE, RL_FUNC_REVERSE_SUBTRACT);
    BeginBlendMode(BLEND_CUSTOM);
    DrawRectangle(0, 0, static_cast<int>(tw), static_cast<int>(th), { 2, 2, 2, 2 });
    EndBlendMode();

    // stamp: cells as dots, half their radius, in trail-texture pixels
    for (const CellQuad& q : quads_) {
        const float r = 0.5f * q.size;
        const float s = kTrailScale;
        DrawTexturePro(white_, { 0.f, 0.f, 1.f, 1.f },
                       { (q.x + r) * s - r * 0.5f * s, (q.y + r) * s - r * 0.5f * s, r * s, r * s },
                       { 0.f, 0.f }, 0.f, { q.colour.r, q.colour.g, q.colour.b, 255 });
    }
    EndTextureMode();
}
