#pragma once
#include <raylib.h>

#include "sim_state.h"

class Renderer {
public:
    void reset_camera(float world_width, float world_height);
    void update_camera(float world_width, float world_height);
    void render(const SimState& state, float world_width, float world_height, float min_depth_light, float sun_intensity) const;
    void center_on(float x, float y) { camera_.target = { x, y }; }
    const Camera2D& camera() const { return camera_; }

private:
    Camera2D camera_{};
    static constexpr float kZoomMin = 0.1f;
    static constexpr float kZoomMax = 8.0f;
};