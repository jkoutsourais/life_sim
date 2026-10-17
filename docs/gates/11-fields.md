# Gate 11 — A field, not just particles (roadmap step 6)

Status: passed (2026-10-16) — CI run 38992903609 green, manual checks confirmed
Roadmap: step 6. Shared substrate for the gas cycle (step 7) and chemical
signalling (step 10).

## Addition
- **`ScalarField`** (`src/sim/field.h`): a grid over the world (cell size 20 → 128×72
  for the 2560×1440 tank), double-buffered.
  - **deposit(x, y, amount)** — split across the 4 nearest grid points (bilinear), into
    a pending buffer so the tick never reads what it's writing (invariant #4).
  - **step(dt)** — diffuse (5-point Laplacian, explicit; sub-steps automatically when
    `D·dt/h²` would exceed the stable 0.25), add pending deposits, decay toward a
    baseline, swap.
  - **sample(x, y)** — bilinear, clamped at the world edges.
  - Walls are closed (zero flux): nothing leaks out of the tank.
- **First field: `presence`** — every cell deposits a little each tick, decays over
  ~10 s, diffuses slowly: a live density map. No consumer yet (step 7/10 bring real
  chemistry); it proves the machinery and shows up as an overlay.
- **Field overlay** (renderer): toggle in "effects"; the field drawn as a translucent
  heat map over the water.
- Profiled: `update_fields`.

## Decisions (agreed: recommended defaults)
1. Grid 20 world units per cell; explicit diffusion with auto sub-stepping.
2. Closed walls (reflecting), decay toward baseline 0.
3. Lives on `Simulation` (world state, not per-cell); deposits from systems, step
   once per tick after physics.
4. Demo field = presence; overlay off by default.

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `Field.DiffusionConservesTotal` | no decay → total amount constant (closed walls) |
| `Field.SpreadsSymmetrically` | a point spreads equally in all four directions |
| `Field.DecaysTowardBaseline` | no deposits → approaches baseline at the set rate |
| `Field.StableAtHighDiffusion` | huge D·dt: no blow-up, no negatives (sub-stepping) |
| `Field.DepositConservesAmount` | bilinear split adds exactly `amount` |
| `Field.SampleIsDefinedAtEdges` | sampling outside / on edges clamps, never NaN |
| `Field.EmptyWorldStaysAtBaseline` | zero cells → uniform baseline forever |
| `Field.CellsLeaveAPresenceMap` | whole sim: field higher where cells are |
| `Field.WorkScalesWithGridNotCells` | step cost independent of cell count |

## Manual checks
- [x] Overlay shows a density map that follows the population and fades behind it.
- [x] Profiler: `update_fields` small and flat as cells grow.
