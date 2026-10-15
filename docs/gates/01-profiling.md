# Gate 01 — Profiling (in-app panel + Tracy)

Status: passed (2026-10-15) — suite green locally + CI run 38666121120
Roadmap: cross-cutting; lands before Gate 02 so the inspector's cost is measurable

## Addition
Track what each part of the sim costs as it grows, and how the parts add up.

**In-app profiler panel (ImGui)**
- Per system (`update_cell_light`, `update_grn`, `apply_energy_upkeep`,
  `update_physics`, `resolve_world_bounds`, `remove_dead_cells`, …): ms last
  tick, rolling average (~1 s), % of the tick.
- Aggregates: total ms/tick, ticks/frame, and the frame split into
  **sim / render / UI** against the 16.6 ms budget.
- **µs per 1k cells** per system — normalises by N so you can see whether a
  system's cost grows faster than the population (the "how it scales" view).
- A stacked history graph of the last few seconds.
- Docked as a **task bar** along the bottom, collapsed on launch; the title bar
  shows a one-line summary (tick ms, ticks/frame, cells, top system).
- **Sub-parts:** `update_grn` runs as 4 passes (`sense`, `weighted_sum`,
  `activate`, `swap`), each timed; nested zones in Tracy, an expandable row in
  the panel. Sub-part time is inside the parent's, never added on top.

**Tracy** (external profiler, timeline view)
- Zones around every system and around render/UI, `FrameMark` once per frame.
- Built in **on-demand** mode: near-zero cost until the Tracy GUI connects.
- Compiled out entirely when disabled (tests / CI test job).

Both are fed by **one macro** per system, so a new system gets both views by
adding one line.

## Decisions (agreed: all recommended options)
1. **One macro for both** (`PROFILE_SYSTEM(profile, SYS_GRN, "update_grn")`
   → Tracy zone + in-app timer) ← recommended; vs. separate instrumentation.
2. **Where the in-app data lives** — a `TickProfile` owned by `Simulation`
   (invariant #2: no global mutable state) ← recommended. Timing via
   `std::chrono::steady_clock`. Sim results never read it.
3. **Tracy default** — ON (on-demand) in the app build, OFF in the test build
   ← recommended. CMake option `LIFE_SIM_TRACY`.
4. **Tracy version** — pin a release tag in FetchContent; the Tracy GUI
   (`tracy-profiler.exe`, from the same GitHub release) must match it.
5. **Granularity** — per system only. No per-cell zones (millions of tiny
   zones swamp Tracy).

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `TickProfile.RecordsEverySystemEachTick` | no system missing from the profile |
| `TickProfile.SystemTimesSumToAtMostTickTotal` | top-level systems add up to ≤ the tick |
| `TickProfile.SubPartsSumToAtMostParent` | sub-parts add up to ≤ their parent |
| `TickProfile.SubPartsComeRightAfterTheirParent` | enum order the panel's tree relies on |
| `TickProfile.RollingAverageConverges` | averaging window math |
| `TickProfile.PerThousandCellsNormalisation` | µs/1k-cells computed correctly (incl. N = 0) |
| `Profiling.DoesNotChangeSimResults` | same seed with profiling on/off → identical state |
| *(CI)* app job builds with `LIFE_SIM_TRACY=ON` | Tracy integration compiles on Windows |

## Manual checks
- [x] Panel shows every system with plausible numbers; `update_grn` dominates.
- [x] Fast-forward: ticks/frame and sim share rise; frame stays near budget.
- [x] Tracy GUI connects to the running app; one zone per system per tick,
      frames marked; render/UI zones visible.
- [x] With Tracy GUI disconnected, no measurable frame-time change.

## Notes
- First thing the numbers will likely show: `update_grn` is O(N·G²) because it
  multiplies the full 40×40 `W_active`, though only ~40 connections are active.
  Whether to go sparse is a decision for after we can measure it.
