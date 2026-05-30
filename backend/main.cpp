#include "raylib.h"
#include "simulation.h"
#include "renderer.h"

int main()
{
    Simulation sim(2, 42);

    InitWindow(1280, 720, "life_sim");
    SetTargetFPS(60);

    Renderer renderer;

    float time = 0.f;
    while (!WindowShouldClose()) {
        sim.step();

        BeginDrawing();
        renderer.render(sim.state, sim.world_width, sim.world_height);
        EndDrawing();
    }
    
    CloseWindow();
    return 0;
}
