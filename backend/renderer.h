#pragma once
#include <raylib.h>

#include "sim_state.h"

class Renderer {
public:
    void render(const SimState& state, float world_width, float world_height) const;
};