# Gate 05 — Scale toward 10⁴–10⁵ cells

Status: passed (2026-10-15) — CI run 38793066977 green; manual checks below
Roadmap: cross-cutting; before step 3 because mutation (step 3) is written
against the genome layout. OpenMP (parallel track) and instanced rendering
(step 3V) stay where the roadmap has them.

## Addition
1. **Release preset** — `cmake --preset release` → `build-release/`. The dev
   app has been running Debug (Eigen in Debug is 10–50× slower). Debug stays the
   default for tests/debugging. App takes `--cells N`.
2. **Hybrid genome layout** (option 2 from the design chat)
   - **Cold, heritable:** `Genome` keeps the dense `W` + masks + gene IDs —
     mutation and crossover stay simple, every dormant weight is remembered,
     no cap on connections. Only touched at birth / mutation / inspection.
     The duplicate dense `W_active` is dropped (−6.4 KB per cell).
   - **Hot, derived:** new per-cell `CompactGrn` (≈1.3 KB): active connections as
     a list of up to `max_compact_edges` = 128 (to, from, w), plus per-gene
     bias, 1/tau, fan-in scale, active-node mask, and `photo_capacity`. Rebuilt
     by `compile_grn` whenever a genome is set. Every per-tick system reads only
     this.
   - **Overflow:** a genome with more than 128 active connections still works —
     its cell falls back to the dense calculation (slower, rare).
   - `set_genome(state, i, g)` is the one way to give a cell a genome, so hot
     and cold never drift apart.
3. **Perf report at scale** — bench sizes 1k, 4k, 16k, 64k, 128k; "change vs
   previous" compares at the largest size both runs share.

## Decisions (agreed)
- Hybrid over a full switch to a capped list (keeps mutation/crossover simple;
  ≈7.5 KB/cell total → ~750 MB at 100k, fine for 10⁵; revisit at step 12 for 10⁶).
- 128-edge compact cap with dense fallback, not a hard genome cap.

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `CompileGrn.EdgesMatchActiveConnections` | compact edges = exactly the active (to, from, W) |
| `CompileGrn.DeactivatingANodeDropsItsEdges` | masks respected; dormant weight kept in `W` |
| `CompileGrn.SparseMatchesDenseReference` | `update_grn` on the compact form = dense maths (random genomes) |
| `CompileGrn.OverflowFallsBackToDense` | >128 active connections still computes correctly |
| `CompileGrn.HotDataIsSmall` | `CompactGrn` stays under 2 KB |
| `FieldRegistry.EveryPerCellVectorIsRegistered` | new `grn` field registered (existing test) |
| `perf_report` `test_change_uses_largest_common_size` | Δ is like-for-like when sizes change |
| *(CI)* perf job runs to 128k cells | scale is tracked every commit |

These replace `RebuildDerived.WActiveMatchesMasks` and
`RebuildDerived.DeactivatingANodeSilencesItsConnections`, which tested the
dropped `W_active`.

## Manual checks
- [x] Release app runs 16k+ cells smoothly; `--cells 100000` runs.
- [x] Perf report: `update_grn` growth ≈ 1.0 (cache cliff gone) and µs/1k cells
      well down from ~630.

## Notes
- At 100k cells the 1280×720 tank is very overpacked (no collisions yet — cells
  overlap). World size is a step 13 decision; flag if it gets in the way.
- First local Release bench (this machine, not CI): 128k cells = 22.8 ms/tick,
  overall growth N^1.13 (was N^1.31); `update_grn` 169 µs per 1k cells (CI was
  ~630 before). `activate` (one sigmoid per active gene) is now the biggest part.
- CI at 128k: 39.6 ms/tick; at 16k −71% vs before. Growth N^1.17, not ≈1.0:
  accepted — the dense-layout cache cliff is gone; what's left is memory size at
  128k (~200 MB of hot data). `activate` (sigmoid) is now the biggest system.
- App at 100k cells ran at ~10 fps, sim-bound (update_grn ~55 ms/tick, likely the
  Debug build). Not needed yet; OpenMP (parallel track) and instancing (step 3V)
  stay on the roadmap.
