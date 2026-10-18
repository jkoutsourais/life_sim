#include "imgui.h"

#include "toolbar.h"

namespace {

// One tool button; highlighted while it's the active tool.
void tool_button(Tool& tool, Tool which, const char* label, const char* tip) {
    const bool active = tool == which;
    if (active) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
    if (ImGui::Button(label)) tool = which;
    if (active) ImGui::PopStyleColor();
    ImGui::SetItemTooltip("%s", tip);
}

}


float draw_toolbar(Tool& tool, float bottom_offset) {
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(0.f, display.y - bottom_offset), ImGuiCond_Always, ImVec2(0.f, 1.f));
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                                   ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoFocusOnAppearing;
    ImGui::Begin("##toolbar", nullptr, flags);
    tool_button(tool, Tool::Select, "Select (V)", "Default pointer.");
    ImGui::SameLine();
    tool_button(tool, Tool::Inspect, "Inspect (I)",
                "Click a cell to inspect it; shift+click adds a second to compare (max 2).\n"
                "E backs out: closes panels, then returns to Select.");
    const float height = ImGui::GetWindowHeight();
    ImGui::End();
    return height;
}
