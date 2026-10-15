# Gate 00 — Foundation fixes

Status: passed (2026-10-15) — suite green locally + CI, manual checks confirmed
Roadmap: step 1 cleanup, before the inspector and step 2

## Addition
Eight architecture fixes from the project review, plus the test suite, CI, and
repo layout they're verified by.

1. **Reserved slot blocks.** `max_genome_size` 32 → 40 with fixed blocks:
   inputs 0–7, outputs 8–23, `POS_ID` 24–27, free internal 28–39. New senses and
   channels claim a reserved slot; nothing shifts.
2. **Inputs.** `POS_X` dropped (a GPS sense bypasses phototaxis). `POS_Y` renamed
   `DEPTH`. `ENERGY` clamped to 0..1.
3. **Overdamped physics.** Velocity = force / (`drag_coefficient` × radius) each
   tick; no momentum, no Verlet. `ax`, `ay`, `mass`, `wall_restitution` removed.
   Walls clamp position.
4. **`tau` range.** Log-uniform over `[dt, tau_max = 30 s]` so fast sensors and
   slow memory genes both exist.
5. **Sparse start.** Only used I/O + 2 internal genes active; each eligible
   connection on with p = 0.25. The GRN now uses `W_active` (masks applied,
   cached by `rebuild_derived`). Tunables in `GenomeParams`.
6. **End-of-tick death + field registry.** `apply_energy_upkeep` marks
   `alive = 0`; `remove_dead_cells` swap-and-pops them at the end of the tick.
   `for_each_field` is the single list of per-cell vectors; `add_cell` /
   `remove_cell` / `remove_dead_cells` use it.
7. **Per-cell RNG.** `CellRng(seed, cell_id, tick, op)` in `rng.h` — counter-
   based, own `uniform()` so results match across compilers. Unused until step 3.
8. **Fast-forward.** `Simulation::tick_once()`; app runs as many ticks as fit in
   ~12 ms per frame when toggled (`F` or checkbox). Overlay shows ticks/frame.

## Decisions
- `max_genome_size = 40` (not 32): fits 8 in / 16 out / 4 POS_ID and still
  leaves 12 free internal. Cost ~1600 multiply-adds per cell per tick.
- Drag scales with radius (Stokes-like) → big cells are slower.
- Dormant weights are kept in `W` when a connection/node is off, so re-enabling
  restores them.
- Swap-and-pop at end of tick, O(deaths). (Tried stable compaction first: it kept
  index = id order but moved ~N genomes per tick with any death — nothing needs
  that order, so reverted.)
- GoogleTest (via FetchContent) + CTest; CI on ubuntu + windows.

## Gate tests
| Test | Proves |
|------|--------|
| `GenomeLayout.*` | blocks contiguous, named slots in the right block |
| `MakeGenome.ActivatesUsedIoAndRequestedInternalsOnly` | sparse node init; POS_ID dormant (#1, #5) |
| `MakeGenome.ConnectionsOnlyBetweenActiveNodesAndNeverIntoInputs` | mask sanity (#5) |
| `MakeGenome.StartsSparse` | not dense (#5) |
| `MakeGenome.TauIsFlooredAtDtAndSpansFastToSlow` | `tau` range (#4) |
| `RebuildDerived.*` | `W_active`/fan-in match masks; dormant weights kept |
| `Grn.InputsAreClampedFromTheWorldAndSurviveTheSwap` | regression for the zeroed-inputs bug (#2) |
| `Grn.EnergyInputIsClampedToUnitRange`, `Grn.ReservedInputsStayZero` | input normalisation (#1, #2) |
| `Grn.TauEqualToDtJumpsStraightToTarget`, `Grn.LargeTauMovesSlowly` | leaky-integrator math |
| `Grn.InactiveGenesStayAtZero`, `Grn.InactiveConnectionsContributeNothing` | masks respected in the tick (#5) |
| `Grn.SameGenomeDifferentLightGivesDifferentOutput` | step-1 core claim |
| `Grn.RandomGenomesStayBoundedAndFinite` | no NaN / out-of-range over 300 ticks |
| `Physics.*`, `WorldBounds.*`, `Light.*` | overdamped motion, bounded speed, clamping (#3) |
| `FieldRegistry.EveryPerCellVectorIsRegistered` | nothing forgotten in `for_each_field` (#6) |
| `AddCell.*`, `Upkeep.*`, `RemoveDeadCells.*`, `RemoveCell.*` | birth fresh, deferred death, fields move together, dead tail handled (#6) |
| `CellRng.*` | reproducible, key-sensitive, uniform (#7) |
| `Determinism.*` | same seed → identical state, including with deaths; `step` ≡ `tick_once` (#8) |

## Manual checks
- [x] App runs; cells move under GRN control and stop/slow rather than accelerating forever.
- [x] `F` toggles fast-forward; ticks/frame jumps well above 1; overlay stays responsive.
- [x] Cells still die over time (no light income yet).

## Notes
- Genome is ~13 KB per cell (two 40×40 float matrices). Fine now; at step 12
  scale, clones could share a genome instead of each holding a copy.
- `thrust_scale` / `drag_coefficient` are untuned: a radius-2 cell tops out
  near 300 px/s. Tune alongside D½ (movement cost) and step 2.
- `view_distance` is still unused; left in place.
