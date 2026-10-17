#pragma once
#include <array>
#include <vector>

#include "inspect.h"
#include "simulation.h"

// App-side inspector state: up to two pinned cells (click = primary, shift+click =
// compare), their expression history, and which gene each panel is explaining.
struct InspectorState {
    std::array<Selection, 2> pins;
    std::array<GeneHistory, 2> history;       // 5 s window: every tick
    std::array<GeneHistory, 2> history_day;   // one day: every 12th tick (both always fill)
    bool highlight_family = false;
    int family_generations = 3;
    std::vector<uint8_t> family;   // rebuilt each frame while highlighting
    int history_window = 0;   // 0 = 5 s, 1 = one day (int: ImGui radio buttons write an int)
    bool history_auto_zoom = false;

    InspectorState() {
        for (GeneHistory& h : history_day) h.stride = 12;
    }
    std::array<int, 2> focus_gene = { MOTILITY_X, MOTILITY_X };
    bool follow = false;   // camera tracks the primary cell
    int focused_pin = -1;  // which panel had keyboard focus last frame (-1 = none); feeds the E ladder
};

// Left click in the world at (wx, wy). compare = shift held -> second pin.
void inspector_click(InspectorState& insp, const SimState& state, uint64_t tick, float wx, float wy, bool compare);

// Run after every sim tick: re-resolve pins, record history.
void inspector_after_tick(InspectorState& insp, const SimState& state, uint64_t tick);

// Mask of the inspected cell's family (or nullptr when not highlighting).
const std::vector<uint8_t>* inspector_family(InspectorState& insp, const SimState& state);

// World-space overlay (call between BeginMode2D / EndMode2D): rings + thrust arrows.
void draw_inspector_world(const InspectorState& insp, const SimState& state);

// ImGui windows, one per pin.
void draw_inspector_panels(InspectorState& insp, const Simulation& sim);
