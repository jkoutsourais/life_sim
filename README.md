# life_sim

Emergent cellular evolution simulator in C++20. There is only one entity: the
cell. Multicellular bodies, “species,” and “creatures” are never coded — they
emerge from adhesion, signaling, metabolism, and selection. Each cell is driven
by its own small recurrent gene regulatory network (GRN) built from its genome.

- [ROADMAP.md](ROADMAP.md) — design reference and the numbered steps
- [docs/WORKFLOW.md](docs/WORKFLOW.md) — how each step is defined, tested, and gated
- [docs/gates/](docs/gates/) — one spec per step: what's added + the tests that gate it

## Layout

```
backend/src/sim/   simulation core (library, no graphics)
backend/src/app/   raylib + ImGui dev app
backend/src/inspect/  inspector logic (picking, selection; graphics-free, tested)
backend/src/look/  colour lenses + water tint (graphics-free, tested)
backend/tests/     GoogleTest suite
backend/bench/     headless benchmark (per-commit perf report)
tools/             perf report + census plots (Python)
docs/              workflow, gate specs, build plans
```

## Build & test (Windows)

Requires **VS Build Tools** (MSVC headers/libs), **LLVM** (clang-cl), **CMake**,
and **Ninja**. The `default` preset bakes in the MSVC environment.

```bat
cd backend
cmake --preset default            :: Debug: tests + debugging
cmake --build --preset default
ctest --preset default

cmake --preset release            :: Release: run the app at scale
cmake --build --preset release
build-release\life_sim.exe --cells 50000
```

CI (GitHub Actions) builds and runs the tests on Linux and Windows for every
push and pull request.

## Controls

| Input | Action |
|-------|--------|
| Right-drag | Pan camera |
| Mouse wheel | Zoom (0.1× – 8×) |
| `R` | Reset camera (fit the tank to the window) |
| `I` / `V` | Inspect tool / Select tool (also in the bottom-left tool row) |
| Left click (Inspect tool) | Inspect a cell (click empty water to clear) |
| Shift + left click (Inspect tool) | Add a cell: fills inspect, then compare (max 2) |
| `E` | Back out: close focused panel, then compare, then inspect, then switch to Select |
| `C` | Cycle colour-by lens (lineage, energy, photosynthesis, thrust, age, internal genes) |
| `F` | Toggle fast-forward (as many ticks as fit in a frame) |
| `F1` | Toggle ImGui overlay |

## Progress

Done:

- World: overdamped motion in a bounded tank, day/night sun, depth-attenuated light
- Energy: per-cell energy, upkeep, end-of-tick death
- Step 1 (partial): Option B genome (reserved slot blocks, sparse evolvable
  topology, per-gene `tau`), GRN tick, motility from GRN outputs
- [Gate 00 — foundation fixes](docs/gates/00-foundation.md): test suite, CI, per-cell RNG, fast-forward (passed)
- [Gate 01 — profiling](docs/gates/01-profiling.md): in-app profiler task bar + Tracy (passed)
- [Gate 01b — perf report](docs/gates/01b-perf-report.md): per-commit timings + growth exponents in CI, history on the `perf-data` branch (passed)
- [Gate 02 — cell inspector](docs/gates/02-inspector.md): click to inspect, live GRN graph, regulators, history, heatmap, compare (passed)
- [Gate 03 — movement cost](docs/gates/03-motility-cost.md): thrust costs energy; app opens maximized (passed)
- [Gate 04 — light makes energy](docs/gates/04-photosynthesis.md): roadmap step 2, photosynthesis with heritable capacity (passed)
- [Gate 05 — scale](docs/gates/05-scale.md): hybrid genome (hot compact GRN), release preset, perf report to 128k cells (passed)
- [Gate 06 — division + mutation](docs/gates/06-division-mutation.md): roadmap step 3 — evolution runs; phototaxis emerges (passed)
- [Gate 07a — lineage colour](docs/gates/07a-lineage-colour.md): hue families, colour-by lenses (C), day-tinted water (passed)
- [Gate 07b — cell rendering](docs/gates/07b-cell-rendering.md): batched quads + cell shader, ~40 fps at 100k cells (passed)
- [Gate 07c — atmosphere](docs/gates/07c-atmosphere.md): tails, trails, light rays, particles, vignette — step 3V complete (passed)
- [Gate 08 — cells occupy space](docs/gates/08-occupy-space.md): roadmap step 4 — spatial hash, repulsion, crowding sense, shading, 4× world (passed)
- [Gate 09 — sexual reproduction](docs/gates/09-sexual-reproduction.md): roadmap step 5 — two sexes, gene-ID crossover, hybrid colours (passed)
- [Gate 08b — history plots](docs/gates/08b-history-plot.md): tabbed ImPlot history, 5 s / 1 day windows (passed)
- [Gate 10 — family highlight](docs/gates/10-family-highlight.md): readability R-2, birth registry + highlight relatives (passed)
- [Gate 11 — fields](docs/gates/11-fields.md): roadmap step 6 — diffusing grid fields, presence map (passed)
- [Gate 12 — named clades](docs/gates/12-named-clades.md): readability R-1 — genome clustering, clade lens + legend (passed)
- [Gate 13 — atmosphere](docs/gates/13-atmosphere.md): roadmap step 7 — CO₂/O₂ fields, CO₂-limited photosynthesis, respiration (passed)
- [Gate 14 — eating](docs/gates/14-eating.md): roadmap step 8 — phagocytosis, size-based feeding (passed)
- [Gate 15 — size evolves](docs/gates/15-size-evolves.md): radius mutates at birth (passed)
- [Gate 16 — census](docs/gates/16-census.md): lean population census, headless runner (passed)
- [Gate 17 — size cost + sex](docs/gates/17-size-cost-and-sex.md): photosynthesis by width, upkeep by area, sex can flip (passed)
- [Gate 18 — balance checks](docs/gates/18-balance-checks.md): 5 seeds x 500 days on gate close, tuner, tuned defaults (passed)

Next: step 9 (adhesion / multicellularity, incl. rigidity limiting eating), or readability R-3 / R-4.

## Editor / IntelliSense

clangd reads `backend/build/compile_commands.json` (generated by the preset
with clang-cl). Reload the editor window after reconfiguring if navigation breaks.
