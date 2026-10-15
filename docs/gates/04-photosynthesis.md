# Gate 04 — Light makes energy (roadmap step 2)

Status: passed (2026-10-15) — CI run 38674368519 green, manual checks confirmed after retune
Roadmap: step 2 (light-only photosynthesis)

## Addition
The first way to *earn* energy. Each tick:

    gain = photo_rate × expr[PHOTOSYNTHESIS] × photo_capacity × light × dt
    cost = photo_upkeep × expr[PHOTOSYNTHESIS] × dt

- `expr[PHOTOSYNTHESIS]` — the GRN's output: how hard the cell chooses to photosynthesize.
- `photo_capacity` — new heritable **genome scalar** in 0..1: how good this lineage
  *can* be at it (the "capacity ceiling" in ROADMAP §2). Mutates from step 3.
- `light` — `current_sun_intensity` (time of day × depth), already computed.
- New system `apply_photosynthesis` (after GRN, before physics), profiled.

Where the cell swims, and whether it bothers photosynthesizing, now decide survival.

## Decisions (agreed: all recommended options)
1. **Running cost for photosynthesizing**
   (a) **cost ∝ output level** (keeping the machinery on costs something even in
   the dark) ← recommended: gives the GRN a real decision — photosynthesize in
   light, switch off in the dark. Break-even light ≈ 0.37 with the defaults.
   (b) free — the output just saturates at 1; nothing to decide.
2. **Energy cap** — (a) **cap at 1.0** so the `ENERGY` input stays meaningful and
   step 3 has a clear "full" ← recommended; (b) uncapped.
3. **Defaults** — `photo_rate = 0.05/s` (≈6× idle upkeep at full sun),
   `photo_upkeep = 0.01/s`, `photo_capacity ~ U(0.5, 1)` at init ← recommended;
   tune by watching.

**Retuned after first manual check** (typical random surface cells were losing
energy — thrashing cost more than light paid): `photo_rate` 0.05 → **0.10**, and
`motility_cost_rate` (Gate 03) 2.5e-4 → **1.25e-4**. Day-averaged: random surface
cell ≈ +0.005/s (≈ +0.018/s at noon); full photosynthesizer on the floor ≈ −0.005/s.

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `Photosynthesis.NoLightNoIncome` | dark → only the running cost |
| `Photosynthesis.GainIsOutputTimesCapacityTimesLight` | the formula, each factor |
| `Photosynthesis.SwitchedOffCostsNothing` | output 0 → no gain, no cost |
| `Photosynthesis.EnergyCappedAtMax` | never exceeds 1.0 |
| `Photosynthesis.CapacityInitInRange` | genome scalar initialised in 0.5..1 |
| `Photosynthesis.BrightOutlivesDark` | whole sim: same genome, surface cell outlives floor cell |
| `Photosynthesis.CapacityChangesLifespan` | higher capacity → longer life in the same spot |

## Manual checks
- [x] Inspector: a photosynthesizing cell near the surface gains energy by day.
- [x] Population no longer dies out uniformly — survivors cluster where it's bright.
- [x] Profiler / perf report: `apply_photosynthesis` is O(N), small.

## Notes
- Still no reproduction, so the population still trends down overall (step 3).
- Inspector gets `photo_capacity` in the info line.
