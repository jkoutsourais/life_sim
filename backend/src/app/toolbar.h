#pragma once

// What a left click in the world does. Select is the future generic pointer (no-op for
// now); Inspect picks cells (shift = add, max 2). Keys: V = select, I = inspect.
enum class Tool { Select, Inspect };

// Small tool row pinned to the bottom-left, sitting `bottom_offset` px above the
// bottom edge of the window (the profiler bar's height).
void draw_toolbar(Tool& tool, float bottom_offset);
