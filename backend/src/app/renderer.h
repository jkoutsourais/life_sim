#pragma once
#include <raylib.h>
#include <vector>

#include "look.h"
#include "sim_state.h"

// Visual effects, each toggleable (Gate 07c). Renderer-only: nothing touches the sim.
struct Effects {
    bool cell_shader = true;   // false = plain circles (comparison / fallback)
    bool tails = true;
    bool trails = true;
    bool light_rays = true;
    bool particles = true;
    bool vignette = true;
    bool field_overlay = false;   // a field as a heat map
    int overlay_field = 0;        // 0 presence, 1 CO2, 2 O2
};

// Everything the renderer reads besides the cells themselves.
struct RenderView {
    float world_width, world_height, min_depth_light;
    float raw_sun;          // -1..1 day curve: water tint, light rays
    uint64_t tick;
    Lens lens;
    ForceParams forces;
    Effects effects;
    float time;             // seconds since start (animation)
    float frame_dt;         // seconds since last frame (trail fade)
    const std::vector<uint8_t>* family;   // optional: dim non-family cells
    const ScalarField* field;             // optional: drawn when effects.field_overlay
    const std::vector<Rgb>* clade_colours;   // optional: per-cell colours for the clade lens
};

class Renderer {
public:
    void reset_camera(float world_width, float world_height);
    void update_camera(float world_width, float world_height);
    void render(const SimState& state, const RenderView& view);
    void load_assets(float world_width, float world_height);   // after InitWindow
    void unload_assets();
    bool cell_shader_ready() const { return cell_shader_.ready; }
    void center_on(float x, float y) { camera_.target = { x, y }; }
    const Camera2D& camera() const { return camera_; }

private:
    struct LoadedShader {
        Shader shader{};
        bool ready = false;
    };

    void draw_world(const SimState& state, const RenderView& view);
    void draw_cells(const RenderView& view, bool shaded);
    void update_trails(const RenderView& view);
    void ensure_scene_target();
    LoadedShader load_shader(const char* name);

    Camera2D camera_{};
    Texture2D white_{};
    LoadedShader cell_shader_, rays_shader_, post_shader_;
    RenderTexture2D trails_{};      // world-space, trail_scale x world size
    RenderTexture2D scene_{};       // screen-size, for the vignette pass
    int scene_w_ = 0, scene_h_ = 0;
    std::vector<CellQuad> quads_;
    Texture2D field_tex_{};             // field overlay, one texel per grid point
    std::vector<uint8_t> field_pixels_;
    void draw_field(const ScalarField& f, float world_w, float world_h);   // rebuilt every frame; kept to reuse its memory

    static constexpr float kZoomMin = 0.1f;
    static constexpr float kZoomMax = 8.0f;
    static constexpr float kTrailScale = 1.f;       // trail texture pixels per world unit
    static constexpr float kTrailHalfLife = 0.25f;  // seconds for a trail to fade to half
    static constexpr float kVignette = 0.35f;
};
