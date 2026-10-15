#pragma once
#include <raylib.h>

#include "look.h"
#include "sim_state.h"

// Everything the renderer reads besides the cells themselves.
struct RenderView {
    float world_width, world_height, min_depth_light;
    float raw_sun;          // -1..1 day curve, tints the water
    uint64_t tick;
    Lens lens;
    ForceParams forces;
};

class Renderer {
public:
    void reset_camera(float world_width, float world_height);
    void update_camera(float world_width, float world_height);
    void render(const SimState& state, const RenderView& view) const;
    void center_on(float x, float y) { camera_.target = { x, y }; }
    const Camera2D& camera() const { return camera_; }

private:
    Camera2D camera_{};
    static constexpr float kZoomMin = 0.1f;
    static constexpr float kZoomMax = 8.0f;
};