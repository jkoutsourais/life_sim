# Gate 03 — Movement costs energy

Status: passed (2026-10-15) — CI run 38673107103 green; perf report: physics stays N^1.04
Roadmap: step 1 Phase D½ (docs/STEP1_BUILD_PLAN.md)

## Addition
Thrust is free today, so nothing selects against pointless thrashing. Each tick a
cell pays energy for the thrust its GRN commands:

    energy -= motility_cost_rate × cost(|F|) × dt

charged on the **commanded force** (not speed), so a big slow cell pays the same
as a small fast one for the same effort. `motility_cost_rate` joins `ForceParams`.

## Decisions (agreed: all recommended options)
1. **Cost shape**
   (a) **linear in |F|** (Euclidean magnitude — a diagonal push costs the same as a
   straight one of equal strength) ← recommended; simplest, matches the build plan.
   (b) quadratic |F|² — punishes bursts, favours gentle cruising.
   (c) mechanical power F·v = |F|²/drag — physically grounded, but makes big
   cells cheaper to run per unit force.
2. **Tick order** — move upkeep *after* physics:
   light → grn → physics (+ movement cost) → upkeep (drain + death mark) → bounds → remove,
   so one death check sees both costs in the same tick ← recommended.
   (Alternative: keep order, accept a one-tick lag before an over-spender dies.)
3. **Default rate** — full thrust (|F| = 300) costs ~10× idle upkeep:
   `motility_cost_rate = 2.5e-4` ← recommended; tune with step 2.

Later retuned to `1.25e-4` (full thrust ~5× upkeep) in Gate 04 — see there.

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `MotilityCost.IdleCellPaysNothing` | balanced pairs → zero thrust → zero cost |
| `MotilityCost.ProportionalToThrust` | 2× force → 2× cost |
| `MotilityCost.DiagonalCostsSameAsStraight` | Euclidean, not |fx|+|fy| |
| `MotilityCost.IndependentOfSize` | same force, different radius → same cost |
| `MotilityCost.ScalesWithDt` | rate-correct, time-scale independent |
| `MotilityCost.CanKillInTheSameTick` | over-spender is marked dead and removed that tick |
| `MotilityCost.RestlessDiesBeforeStill` | whole-sim: thrusting cell starves first |

## Manual checks
- [x] In the inspector, a thrusting cell's energy visibly drains faster than an idle one's.
- [x] Perf report: no new growth-rate change (cost is O(N)).

## Notes
- Without light income (step 2) this only shortens lives; the trade-off becomes
  interesting once energy can be earned.
