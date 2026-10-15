#pragma once
#include <raylib.h>
#include <vector>

#include "look.h"
#include "sim_state.h"

// Everything the renderer reads besides the cells themselves.
struct RenderView {
    float world_width, world_height, min_depth_light;
    float raw_sun;          // -1..1 day curve, tints the water
    uint64_t tick;
    Lens lens;
    ForceParams forces;
    bool cell_shader;       // false = plain circles (comparison / fallback)
};

class Renderer {
public:
    void reset_camera(float world_width, float world_height);
    void update_camera(float world_width, float world_height);
    void render(const SimState& state, const RenderView& view) const;
    void load_assets();     // after InitWindow: cell shader + 1x1 texture for the quads
    void unload_assets();
    bool cell_shader_ready() const { return shader_ready_; }
    void center_on(float x, float y) { camera_.target = { x, y }; }
    const Camera2D& camera() const { return camera_; }

private:
    Camera2D camera_{};
    Shader cell_shader_{};
    int time_loc_ = -1;
    Texture2D white_{};
    bool shader_ready_ = false;
    mutable std::vector<CellQuad> quads_;   // rebuilt every frame; kept to reuse its memory
    static constexpr float kZoomMin = 0.1f;
    static constexpr float kZoomMax = 8.0f;
};