# Gate 08 — Cells occupy space (roadmap step 4)

Status: passed (2026-10-16) — CI run 38985970673 green; perf: physics N^1.15, hash N^1.02
Roadmap: step 4

## Addition
1. **Spatial hash** — a uniform grid rebuilt every tick in O(N); every
   neighbour query goes through it (invariant #5: no O(N²) anywhere).
2. **Soft repulsion** — overlapping cells push apart (a spring on the overlap),
   folded into `accumulate_forces`. Free: it's physics, not effort, so it costs
   no energy. Coincident cells separate in a deterministic direction.
3. **Crowding sense** — new input gene `CROWDING` in reserved slot 3: how much
   neighbours press on this cell, 0..1. Wiring it touches only the sense pass —
   the first real test of "new senses are additive".
4. **Shading** (optional, see D4) — cells above dim the light reaching cells
   below, making light a contested resource.
5. **Population cap retired** — space and light limit the population now; a
   high safety cap stays only to protect RAM.

## Decisions (agreed: recommended options, except D5 = (b) bigger world)
1. **Hash** — uniform grid, bucket size = largest cell diameter, rebuilt each
   tick with a counting sort into flat arrays (cache-friendly, deterministic
   order) ← recommended.
2. **Crowding measure** — (a) **sum of overlap fractions with touching
   neighbours, clamped to 1** ← recommended: local, cheap, reads as "pressure";
   (b) neighbour count within a radius, normalised (counts near-misses too).
3. **Repulsion strength** — two fully overlapping cells separate in ~0.5 s;
   no Brownian noise unless cells crystallise into a lattice ← recommended.
4. **Shading** — (a) **yes**: each cell's light is reduced by the cells above it
   in its grid column, `light *= exp(-k × cover_above)` ← recommended (vertical
   competition, "canopies"); (b) not yet — repulsion alone.
5. **World capacity** — today's tank (1280×720, radius 2–20) packs only
   **~2–3k cells**. To keep 10⁴+ interesting:
   (a) **smaller cells, radius 2–6** (~15k fit), same world ← recommended:
   cheapest, keeps the camera framing;
   (b) bigger world (e.g. 4× area at current sizes);
   (c) keep as is (small populations).
6. **Safety cap** — 250k (≈ RAM limit on this machine) ← recommended.

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `SpatialHash.FindsExactlyTheBruteForceNeighbours` | random layouts: same pairs as an O(N²) check |
| `SpatialHash.WorkScalesLinearly` | pairs checked per cell ~constant as N grows at fixed density |
| `Repulsion.OverlappingCellsSeparate` | two overlapping cells end up just touching |
| `Repulsion.CoincidentCellsSeparate` | exact same spot → deterministic split |
| `Repulsion.NoForceWhenNotTouching` | gap → zero force |
| `Repulsion.CostsNoEnergy` | pushing apart isn't charged as thrust |
| `Crowding.ZeroWhenAlone` | isolated cell senses 0 |
| `Crowding.GrowsWithOverlapAndClamps` | more overlap → higher, never above 1 |
| `Crowding.FeedsTheGrn` | `expr[CROWDING]` set by the sense pass; no other code path changed |
| `Shading.CellsBelowGetLessLight` | stacked column: lower cell dimmer (if D4a) |
| `Determinism.SameSeedSameStateWithCollisions` | hash + repulsion stay deterministic |

## Manual checks
- [x] Dense regions pack instead of overlapping; coincident cells pop apart.
- [x] Cells jostle for the lit band at fast-forward; population levels off on its own.
- [x] Inspector: `crowding` input lights up in packed areas.
- [x] Perf report: `update_physics` (+ hash) stays ≈ N¹.

## Notes
- First CI perf report flagged physics/hash at N^1.8: the bench packed up to 128k
  cells into a fixed 2560×1440 world (13× over-packed). Fixed: the bench world now
  grows with N at a typical run's density (`bench_world_for`), and `compute_crowding`
  has its own profiler line.
- D5 as built: world 2560×1440 (4× area, ~10k cells at radius 2–20); trail texture
  drops to 1× resolution to keep VRAM sane.
- Adding `CROWDING` updates `MakeGenome.ActivatesUsedIoAndRequestedInternalsOnly` and
  `Grn.ReservedInputsStayZero` (one more used input) — not a weakening.
- The work-counter test (D1) is the "work counters" idea from the profiling
  brainstorm: deterministic, CI-safe proof of no O(N²).
