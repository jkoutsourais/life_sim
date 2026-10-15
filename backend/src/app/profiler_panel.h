#pragma once
#include <array>

#include "profile.h"

// Wall-clock split of one rendered frame (app side — the sim knows nothing about frames).
struct FrameTimes {
    double sim_ms = 0.0;
    double render_ms = 0.0;
    double ui_ms = 0.0;
};

// Ring buffer of recent frames for the stacked history graph.
struct FrameHistory {
    static constexpr int capacity = 240;   // ~4 s at 60 fps
    std::array<FrameTimes, capacity> frames{};
    int next = 0;
    int count = 0;

    void push(const FrameTimes& f) {
        frames[next] = f;
        next = (next + 1) % capacity;
        if (count < capacity) ++count;
    }
};

// Returns the bar's on-screen height so other bottom-docked UI can sit above it.
float draw_profiler_panel(const TickProfile& profile, const FrameHistory& history, int ticks_this_frame);
