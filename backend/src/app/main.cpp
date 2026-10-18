#include <cstdlib>
#include <algorithm>
#include <cstring>
#include <ctime>
#include <numeric>
#include <string>
#include "raylib.h"

#include "simulation.h"
#include "renderer.h"
#include "profiler_panel.h"
#include "inspector_panel.h"
#include "toolbar.h"
#include "clades.h"
#include "census.h"
#include "rlImGui.h"
#include "imgui.h"
#include "implot.h"

// life_sim [--cells N] [--record [lean|full]]   (default 1000 cells, not recording)
int main(int argc, char** argv) {
    int cells = 1000;
    bool record = false;
    bool record_full = false;
    for (int a = 1; a < argc; ++a) {
        if (std::strcmp(argv[a], "--cells") == 0 && a + 1 < argc) cells = std::atoi(argv[a + 1]);
        if (std::strcmp(argv[a], "--record") == 0) {
            record = true;
            record_full = a + 1 < argc && std::strcmp(argv[a + 1], "full") == 0;
        }
    }
    Simulation sim(cells, 42);

    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(1280, 720, "life_sim");
    MaximizeWindow();   // launch full size; the resize re-fits the camera
    rlImGuiSetup(true);
    ImPlot::CreateContext();
    SetTargetFPS(60);

    Renderer renderer;
    renderer.load_assets(sim.world_width, sim.world_height);
    Effects effects;
    bool show_overlay = true;
    bool fast_forward = false;
    const double fast_forward_budget = 0.012;   // seconds of sim work per frame (~leaves time to draw at 60 fps)
    int ticks_this_frame = 0;
    FrameHistory frame_history;
    InspectorState inspector;
    Tool tool = Tool::Select;
    Lens lens = Lens::Lineage;
    CladeTracker clades;
    uint64_t last_recluster_tick = 0;
    bool recluster_requested = true;
    int highlighted_clade = unclassified;
    std::vector<Rgb> clade_colours;
    std::vector<uint8_t> clade_mask;
    float profiler_bar_height = 0.f;
    float toolbar_height = 0.f;
    const float sidebar_width = 320.f;
    bool crosshair_shown = false;
    // census: only when asked (--record, or the sidebar box); the run folder is made on first use
    CensusRecorder census;
    census.enabled = record;
    census.params.detail = record_full ? CensusDetail::Full : CensusDetail::Lean;
    const auto ensure_census_open = [&] {
        if (!census.enabled || census.is_open()) return;
        char stamp[32];
        const std::time_t now = std::time(nullptr);
        std::tm local{};
#ifdef _WIN32
        localtime_s(&local, &now);
#else
        localtime_r(&now, &local);
#endif
        std::strftime(stamp, sizeof(stamp), "%Y-%m-%d_%H-%M-%S", &local);
        if (!census.open(std::string(GetApplicationDirectory()) + "runs", sim, stamp)) census.enabled = false;
    };
    ensure_census_open();
    const auto after_tick = [&] {
        inspector_after_tick(inspector, sim.state, sim.tick);
        census.after_tick(sim, clades);
    };

    renderer.reset_camera(sim.world_width, sim.world_height);
    float sim_accumulator = 0;

    while (!WindowShouldClose()) {
        if (IsKeyPressed(KEY_F1)){
            show_overlay = !show_overlay;
        }
        if (IsKeyPressed(KEY_F)) {
            fast_forward = !fast_forward;
        }

        // --------- ADVANCE SIM --------- //
        FrameTimes frame_times;
        const uint64_t tick_before = sim.tick;
        {
            LIFE_SIM_ZONE("sim");
            const ProfileClock::time_point start = ProfileClock::now();
            if (fast_forward && !sim.paused) {
                const double start = GetTime();
                while (GetTime() - start < fast_forward_budget) {
                    sim.tick_once();
                    after_tick();
                }
            } else {
                sim.step(sim_accumulator, after_tick);
            }
            frame_times.sim_ms = ms_since(start);
        }
        ticks_this_frame = static_cast<int>(sim.tick - tick_before);

        renderer.update_camera(sim.world_width, sim.world_height);

        // --------- CLADES (every 10 s of sim time, or on request) --------- //
        if (recluster_requested || sim.tick >= last_recluster_tick + 600) {
            clades.recluster(sim.state);
            last_recluster_tick = sim.tick;
            recluster_requested = false;
        }
        const bool want_clade_colours = lens == Lens::Clade || highlighted_clade != unclassified;
        if (want_clade_colours) clades.cell_colours(sim.state, clade_colours);
        const std::vector<uint8_t>* highlight = nullptr;
        if (highlighted_clade != unclassified) {
            clade_mask.assign(sim.state.x.size(), 0);
            for (size_t i = 0; i < sim.state.x.size(); ++i) {
                clade_mask[i] = clades.clade_for(sim.state, sim.state.cell_id[i]) == highlighted_clade;
            }
            highlight = &clade_mask;
        }

        // --------- TOOLS + INSPECTOR INPUT --------- //
        const ImGuiIO& io = ImGui::GetIO();
        if (!io.WantTextInput) {
            if (IsKeyPressed(KEY_V)) tool = Tool::Select;
            if (IsKeyPressed(KEY_I)) tool = Tool::Inspect;
            if (IsKeyPressed(KEY_C)) lens = next_lens(lens);
            if (IsKeyPressed(KEY_E)) {
                switch (escape_action(inspector.focused_pin, inspector.pins[0].id.has_value(), inspector.pins[1].id.has_value())) {
                    case EscapeAction::CloseInspect: inspector.pins[0].clear(); inspector.follow = false; break;
                    case EscapeAction::CloseCompare: inspector.pins[1].clear(); break;
                    case EscapeAction::SelectTool:   tool = Tool::Select; break;
                }
            }
        }
        // crosshair over the world while inspecting; hand the cursor back to ImGui over panels
        const bool want_crosshair = tool == Tool::Inspect && !io.WantCaptureMouse;
        if (want_crosshair != crosshair_shown) {
            SetMouseCursor(want_crosshair ? MOUSE_CURSOR_CROSSHAIR : MOUSE_CURSOR_DEFAULT);
            crosshair_shown = want_crosshair;
        }
        // inspect tool: click = inspect, shift+click = add (max 2), click empty water = clear
        if (tool == Tool::Inspect && !io.WantCaptureMouse && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            const Vector2 world = GetScreenToWorld2D(GetMousePosition(), renderer.camera());
            const bool compare = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
            inspector_click(inspector, sim.state, sim.tick, world.x, world.y, compare);
        }
        if (inspector.follow && inspector.pins[0].index) {
            const size_t i = *inspector.pins[0].index;
            renderer.center_on(sim.state.x[i], sim.state.y[i]);
        }

        BeginDrawing();
        {
            LIFE_SIM_ZONE("render");
            const ProfileClock::time_point start = ProfileClock::now();
            const RenderView view = { sim.world_width, sim.world_height, sim.min_depth_light, sim.raw_sun,
                                      sim.tick, lens, sim.force_params, effects,
                                      static_cast<float>(GetTime()), GetFrameTime(),
                                      highlight ? highlight : inspector_family(inspector, sim.state),
                                      effects.overlay_field == 1 ? &sim.co2 : effects.overlay_field == 2 ? &sim.o2 : &sim.presence,
                                      want_clade_colours ? &clade_colours : nullptr };
            renderer.render(sim.state, view);
            BeginMode2D(renderer.camera());
            draw_inspector_world(inspector, sim.state);
            EndMode2D();
            frame_times.render_ms = ms_since(start);   // CPU side of drawing; GPU/vsync wait isn't counted
        }
        if (show_overlay) {
            LIFE_SIM_ZONE("ui");
            const ProfileClock::time_point start = ProfileClock::now();
            rlImGuiBegin();
            // --------- SIDEBAR: pinned left, full height above the tool row; the title-bar
            // arrow retracts it to a single bar --------- //
            const ImVec2 display = ImGui::GetIO().DisplaySize;
            ImGui::SetNextWindowPos(ImVec2(0.f, 0.f), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(sidebar_width, std::max(100.f, display.y - profiler_bar_height - toolbar_height)),
                                     ImGuiCond_Always);
            ImGui::Begin("life_sim", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);
            ImGui::Text("tick: %llu", sim.tick);
            ImGui::Text("fps: %d", GetFPS());
            ImGui::Text("ticks/frame: %d", ticks_this_frame);
            ImGui::Text("cells: %zu", sim.state.x.size());
            ImGui::Text("total energy: %f", std::accumulate(sim.state.energy.begin(), sim.state.energy.end(), 0.f));
            ImGui::Text("sun intensity: %f", sim.sun_intensity);
            ImGui::Checkbox("Pause", &sim.paused);
            ImGui::Checkbox("Fast forward (F)", &fast_forward);
            ImGui::BeginDisabled(fast_forward);
            ImGui::TextUnformatted("time scale");
            ImGui::SetNextItemWidth(-1.f);
            ImGui::SliderFloat("##time_scale", &sim.time_scale, 0.f, 100.f);
            ImGui::EndDisabled();
            ImGui::SeparatorText("colour by (C)");
            ImGui::SetNextItemWidth(-1.f);
            if (ImGui::BeginCombo("##lens", lens_name(lens))) {
                for (int k = 0; k < static_cast<int>(Lens::Count); ++k) {
                    const Lens option = static_cast<Lens>(k);
                    if (ImGui::Selectable(lens_name(option), option == lens)) lens = option;
                }
                ImGui::EndCombo();
            }
            ImGui::SetItemTooltip("%s", lens_legend(lens));
            if (lens != Lens::Lineage) {
                // legend: the shared dark -> bright ramp
                const ImVec2 p = ImGui::GetCursorScreenPos();
                const float w = ImGui::GetContentRegionAvail().x;
                ImDrawList* draw = ImGui::GetWindowDrawList();
                for (int k = 0; k < 32; ++k) {
                    const Rgb c = lens_gradient(k / 31.f);
                    draw->AddRectFilled(ImVec2(p.x + w * k / 32.f, p.y), ImVec2(p.x + w * (k + 1) / 32.f + 1.f, p.y + 8.f),
                                        IM_COL32(c.r, c.g, c.b, 255));
                }
                ImGui::Dummy(ImVec2(w, 10.f));
                const LensEnds ends = lens_ends(lens);
                ImGui::TextDisabled("%s", ends.low);
                ImGui::SameLine(ImGui::GetCursorStartPos().x + w - ImGui::CalcTextSize(ends.high).x);
                ImGui::TextDisabled("%s", ends.high);
            }
            if (ImGui::CollapsingHeader("effects")) {
                // two-column grid: every row fits the sidebar
                if (ImGui::BeginTable("effects_grid", 2)) {
                    ImGui::TableNextColumn();
                    ImGui::BeginDisabled(!renderer.cell_shader_ready());
                    ImGui::Checkbox("cell shader", &effects.cell_shader);
                    ImGui::TableNextColumn();
                    ImGui::Checkbox("tails", &effects.tails);
                    ImGui::EndDisabled();
                    ImGui::TableNextColumn(); ImGui::Checkbox("trails", &effects.trails);
                    ImGui::TableNextColumn(); ImGui::Checkbox("light rays", &effects.light_rays);
                    ImGui::TableNextColumn(); ImGui::Checkbox("particles", &effects.particles);
                    ImGui::TableNextColumn(); ImGui::Checkbox("vignette", &effects.vignette);
                    ImGui::TableNextColumn(); ImGui::Checkbox("field", &effects.field_overlay);
                    ImGui::TableNextColumn();
                    ImGui::SetNextItemWidth(-1.f);
                    ImGui::Combo("##overlay_field", &effects.overlay_field, "presence\0CO2\0O2\0");
                    ImGui::SetItemTooltip("presence: where cells are and have recently been.\n"
                                          "CO2 / O2: dissolved gases. Photosynthesis uses CO2 and gives off O2; "
                                          "respiration does the reverse. Dark = scarce, bright = plentiful.");
                    ImGui::EndTable();
                }
                if (effects.field_overlay) {
                    // field scale: same dark -> bright ramp as the lenses, a word at each end
                    const ImVec2 p = ImGui::GetCursorScreenPos();
                    const float w = ImGui::GetContentRegionAvail().x;
                    ImDrawList* draw = ImGui::GetWindowDrawList();
                    for (int k = 0; k < 32; ++k) {
                        const Rgb c = lens_gradient(k / 31.f);
                        draw->AddRectFilled(ImVec2(p.x + w * k / 32.f, p.y), ImVec2(p.x + w * (k + 1) / 32.f + 1.f, p.y + 8.f),
                                            IM_COL32(c.r, c.g, c.b, 255));
                    }
                    ImGui::Dummy(ImVec2(w, 10.f));
                    ImGui::SetItemTooltip(effects.overlay_field == 0 ? "Scaled to the busiest spot right now."
                                                                     : "The middle of the scale is the usual level in open water.");
                    const char* low = effects.overlay_field == 0 ? "empty" : "lower";
                    const char* high = effects.overlay_field == 0 ? "busiest" : "higher";
                    ImGui::TextDisabled("%s", low);
                    ImGui::SameLine(ImGui::GetCursorStartPos().x + w - ImGui::CalcTextSize(high).x);
                    ImGui::TextDisabled("%s", high);
                }
                if (!renderer.cell_shader_ready()) ImGui::TextWrapped("(cell shader failed to load: plain circles)");
                ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
                ImGui::TextWrapped("The cost of each effect shows in the profiler's render time.");
                ImGui::PopStyleColor();
            }
            ImGui::SeparatorText("census");
            if (ImGui::Checkbox("recording", &census.enabled)) ensure_census_open();
            if (census.is_open()) {
                ImGui::SameLine();
                ImGui::TextDisabled("%d saved", census.count());
                ImGui::SetItemTooltip("Every half day a snapshot of the population is saved to\n%s\\census.jsonl",
                                      census.dir().c_str());
            } else {
                ImGui::SetItemTooltip("Save a snapshot of the population every half day.");
            }
            ImGui::Separator();
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            ImGui::TextWrapped("I: inspect tool   V: select tool   E: back out");
            ImGui::PopStyleColor();
            ImGui::End();
            draw_inspector_panels(inspector, sim);

            // --------- CLADE LEGEND --------- //
            if (lens == Lens::Clade || highlighted_clade != unclassified) {
                ImGui::SetNextWindowPos(ImVec2(sidebar_width + 10.f, 10.f), ImGuiCond_FirstUseEver);
                ImGui::Begin("clades");
                ImGui::TextDisabled("cells grouped by working genome; re-grouped every 10 s");
                ImGui::SetNextItemWidth(140.f);
                if (ImGui::SliderFloat("similarity threshold", &clades.threshold, 0.5f, 6.f, "%.1f")) recluster_requested = true;
                ImGui::SetItemTooltip("Lower = stricter: more, smaller clades. Higher = looser: fewer, bigger ones.");
                if (ImGui::Button("recluster now")) recluster_requested = true;
                if (highlighted_clade != unclassified) {
                    ImGui::SameLine();
                    if (ImGui::Button("clear highlight")) highlighted_clade = unclassified;
                }
                const size_t total = std::max<size_t>(1, sim.state.x.size());
                int shown = 0;
                for (const Clade& c : clades.clades) {
                    if (++shown > 12) {
                        ImGui::TextDisabled("+ %zu smaller clades", clades.clades.size() - 12);
                        break;
                    }
                    const Rgb col = clades.colour_of(c.id);
                    ImGui::ColorButton(("##swatch" + std::to_string(c.id)).c_str(), ImVec4(col.r / 255.f, col.g / 255.f, col.b / 255.f, 1.f),
                                       ImGuiColorEditFlags_NoTooltip, ImVec2(14.f, 14.f));
                    ImGui::SameLine();
                    char label[64];
                    std::snprintf(label, sizeof(label), "clade %d   %d cells (%.0f%%)", c.id, c.members, 100.0 * c.members / total);
                    if (ImGui::Selectable(label, highlighted_clade == c.id)) {
                        highlighted_clade = highlighted_clade == c.id ? unclassified : c.id;
                    }
                }
                ImGui::End();
            }
            profiler_bar_height = draw_profiler_panel(sim.profile, frame_history, ticks_this_frame);
            toolbar_height = draw_toolbar(tool, profiler_bar_height);
            rlImGuiEnd();
            frame_times.ui_ms = ms_since(start);
        }
        frame_history.push(frame_times);
        EndDrawing();
        LIFE_SIM_FRAME_MARK();

    }

    census.close();
    renderer.unload_assets();
    ImPlot::DestroyContext();
    rlImGuiShutdown();
    CloseWindow();
    return 0;
}
