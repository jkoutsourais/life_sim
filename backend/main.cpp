#include "raylib.h"

#include "simulation.h"
#include "renderer.h"
#include "rlImGui.h"
#include "imgui.h"

int main() {
    Simulation sim(100, 42);

    InitWindow(1280, 720, "life_sim");
    rlImGuiSetup(true);
    SetTargetFPS(60);

    Renderer renderer;
    bool show_overlay = true;

    renderer.reset_camera(sim.world_width, sim.world_height);
    float sim_accumulator = 0;

    while (!WindowShouldClose()) {
        if (IsKeyPressed(KEY_F1)){
            show_overlay = !show_overlay;
        }

        renderer.update_camera(sim.world_width, sim.world_height);

        BeginDrawing();
        renderer.render(sim.state, sim.world_width, sim.world_height);
        if (show_overlay) {
            rlImGuiBegin();
            ImGui::Begin("life_sim");
            ImGui::Text("tick: %llu", sim.tick);
            ImGui::Text("fps: %d", GetFPS());
            ImGui::Text("cells: %zu", sim.state.x.size());
            ImGui::Checkbox("Pause", &sim.paused);
            ImGui::SliderFloat("time scale", &sim.time_scale, 0.f, 4.f);
            ImGui::End();
            rlImGuiEnd();
        }
        EndDrawing();

        sim.step(sim_accumulator);
    }

    rlImGuiShutdown();
    CloseWindow();
    return 0;
}
