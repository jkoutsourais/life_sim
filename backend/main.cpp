#include "simulation.h"

int main()
{
    Simulation sim(100, 42);

    float time = 0.f;
    while (time < 2.f) {
        sim.step();
        time += sim.dt;
    }

    return 0;
}
