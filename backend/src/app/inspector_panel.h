#pragma once
#include <array>

#include "inspect.h"
#include "simulation.h"

// App-side inspector state: up to two pinned cells (click = primary, shift+click =
// compare), their expression history, and which gene each panel is explaining.
struct InspectorState {
    std::array<Selection, 2> pins;
    std::array<GeneHistory, 2> history;
    std::array<int, 2> focus_gene = { MOTILITY_X, MOTILITY_X };
    bool follow = false;   // camera tracks the primary cell
    int focused_pin = -1;  // which panel had keyboard focus last frame (-1 = none); feeds the E ladder
};

// Left click in the world at (wx, wy). compare = shift held -> second pin.
void inspector_click(InspectorState& insp, const SimState& state, uint64_t tick, float wx, float wy, bool compare);

// Run after every sim tick: re-resolve pins, record history.
void inspector_after_tick(InspectorState& insp, const SimState& state, uint64_t tick);

// World-space overlay (call between BeginMode2D / EndMode2D): rings + thrust arrows.
void draw_inspector_world(const InspectorState& insp, const SimState& state);

// ImGui windows, one per pin.
void draw_inspector_panels(InspectorState& insp, const Simulation& sim);
