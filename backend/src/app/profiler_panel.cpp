#include <algorithm>
#include <cstdio>
#include <cstring>
#include "imgui.h"

#include "profiler_panel.h"

namespace {

const double frame_budget_ms = 1000.0 / 60.0;

const ImU32 col_sim    = IM_COL32( 90, 170, 255, 255);
const ImU32 col_render = IM_COL32(120, 220, 120, 255);
const ImU32 col_ui     = IM_COL32(240, 180,  80, 255);
const ImU32 col_budget = IM_COL32(255,  80,  80, 200);


// Stacked bars, one per frame (oldest left): sim | render | ui, with the 60 fps budget line.
void draw_frame_history(const FrameHistory& history) {
    const ImVec2 size(ImGui::GetContentRegionAvail().x, 80.f);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(origin, ImVec2(origin.x + size.x, origin.y + size.y), IM_COL32(25, 25, 30, 255));

    // scale so the budget line sits at ~60% height unless frames run over it
    double max_ms = frame_budget_ms / 0.6;
    for (int k = 0; k < history.count; ++k) {
        const FrameTimes& f = history.frames[k];
        max_ms = std::max(max_ms, f.sim_ms + f.render_ms + f.ui_ms);
    }
    const float px_per_ms = size.y / static_cast<float>(max_ms);
    const float bar_w = size.x / FrameHistory::capacity;

    const int oldest = (history.next - history.count + FrameHistory::capacity) % FrameHistory::capacity;
    for (int k = 0; k < history.count; ++k) {
        const FrameTimes& f = history.frames[(oldest + k) % FrameHistory::capacity];
        const float x0 = origin.x + k * bar_w;
        const float x1 = x0 + std::max(bar_w - 1.f, 1.f);
        float y = origin.y + size.y;

        const double parts[3] = { f.sim_ms, f.render_ms, f.ui_ms };
        const ImU32 colors[3] = { col_sim, col_render, col_ui };
        for (int p = 0; p < 3; ++p) {
            const float h = static_cast<float>(parts[p]) * px_per_ms;
            draw->AddRectFilled(ImVec2(x0, y - h), ImVec2(x1, y), colors[p]);
            y -= h;
        }
    }

    const float budget_y = origin.y + size.y - static_cast<float>(frame_budget_ms) * px_per_ms;
    draw->AddLine(ImVec2(origin.x, budget_y), ImVec2(origin.x + size.x, budget_y), col_budget);

    ImGui::Dummy(size);
    ImGui::TextColored(ImColor(col_sim), "sim");    ImGui::SameLine();
    ImGui::TextColored(ImColor(col_render), "render"); ImGui::SameLine();
    ImGui::TextColored(ImColor(col_ui), "ui");      ImGui::SameLine();
    ImGui::TextColored(ImColor(col_budget), "16.6 ms budget");
}


// Columns 2..5 of one system row (column 1 — the name — is drawn by the caller).
void draw_system_columns(const TickProfile& profile, int s) {
    const double share = profile.avg_tick_ms > 0.0 ? profile.avg_ms[s] / profile.avg_tick_ms : 0.0;
    ImGui::TableNextColumn(); ImGui::Text("%.3f", profile.last_ms[s]);
    ImGui::TableNextColumn(); ImGui::Text("%.3f", profile.avg_ms[s]);
    ImGui::TableNextColumn(); ImGui::ProgressBar(static_cast<float>(share), ImVec2(-1.f, 0.f));
    ImGui::TableNextColumn(); ImGui::Text("%.1f", profile.us_per_1k_cells(s));
}

bool has_sub_parts(int s) {
    return s + 1 < SYS_COUNT && profile_system_parent(s + 1) == s;
}

// Sub-part names are "parent:part" — show just the part, indented under the parent.
const char* short_name(int s) {
    const char* name = profile_system_name(s);
    const char* colon = std::strchr(name, ':');
    return colon ? colon + 1 : name;
}

// Top-level system that took the biggest share of the tick (for the collapsed title bar).
int top_system(const TickProfile& profile) {
    int top = 0;
    for (int s = 0; s < SYS_COUNT; ++s) {
        if (profile_system_parent(s) == -1 && profile.avg_ms[s] > profile.avg_ms[top]) top = s;
    }
    return top;
}

}


void draw_profiler_panel(const TickProfile& profile, const FrameHistory& history, int ticks_this_frame) {
    // --------- TASK BAR --------- //
    // Full width, pinned to the bottom edge, growing upward when expanded. Starts collapsed
    // every launch; the title bar doubles as a one-line summary.
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(0.f, display.y), ImGuiCond_Always, ImVec2(0.f, 1.f));
    ImGui::SetNextWindowSize(ImVec2(display.x, 0.f), ImGuiCond_Always);   // 0 height = fit contents
    ImGui::SetNextWindowCollapsed(true, ImGuiCond_Once);

    const int top = top_system(profile);
    const double top_share = profile.avg_tick_ms > 0.0 ? 100.0 * profile.avg_ms[top] / profile.avg_tick_ms : 0.0;
    char title[160];
    std::snprintf(title, sizeof(title), "profiler   |   tick %.3f ms   |   %d ticks/frame   |   %zu cells   |   top: %s %.0f%%###profiler",
                  profile.avg_tick_ms, ticks_this_frame, profile.cell_count, profile_system_name(top), top_share);

    const ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings;
    if (!ImGui::Begin(title, nullptr, window_flags)) {
        ImGui::End();
        return;
    }

    // --------- FRAME --------- //
    if (history.count > 0) {
        const FrameTimes& f = history.frames[(history.next - 1 + FrameHistory::capacity) % FrameHistory::capacity];
        ImGui::Text("frame: sim %.2f  render %.2f  ui %.2f ms", f.sim_ms, f.render_ms, f.ui_ms);
    }
    ImGui::Text("ticks/frame: %d   tick avg: %.3f ms   cells: %zu", ticks_this_frame, profile.avg_tick_ms, profile.cell_count);
    draw_frame_history(history);

    // --------- PER SYSTEM --------- //
    ImGui::Separator();
    const ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchProp;
    if (ImGui::BeginTable("systems", 5, flags)) {
        ImGui::TableSetupColumn("system");
        ImGui::TableSetupColumn("last ms");
        ImGui::TableSetupColumn("avg ms");
        ImGui::TableSetupColumn("% tick");
        ImGui::TableSetupColumn("us / 1k cells");
        ImGui::TableHeadersRow();

        for (int s = 0; s < SYS_COUNT; ++s) {
            if (profile_system_parent(s) != -1) continue;   // drawn under its parent

            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            if (!has_sub_parts(s)) {
                ImGui::TreeNodeEx(profile_system_name(s), ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen);
                draw_system_columns(profile, s);
                continue;
            }

            // parent with sub-parts: expandable, % column of children is still % of the whole tick
            const bool open = ImGui::TreeNodeEx(profile_system_name(s), ImGuiTreeNodeFlags_SpanFullWidth);
            draw_system_columns(profile, s);
            if (open) {
                for (int c = s + 1; c < SYS_COUNT && profile_system_parent(c) == s; ++c) {
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::TreeNodeEx(short_name(c), ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_Bullet | ImGuiTreeNodeFlags_NoTreePushOnOpen);
                    draw_system_columns(profile, c);
                }
                ImGui::TreePop();
            }
        }
        ImGui::EndTable();
    }

    ImGui::End();
}
