# Gate 07a — Lineage colour, colour-by lenses, water gradient (step 3V, part 1)

Status: passed (2026-10-15) — CI run 38811873326 green, manual checks confirmed
Roadmap: step 3V items 1–3. (07b: instancing + cell shader. 07c: trails, light
rays, particles, bloom.)

## Addition
1. **Lineage colour** — founders get random hues; each daughter inherits its
   parent's colour with a small random **hue drift**, so a lineage reads as a
   colour family that slowly diverges. Lives in the existing `r, g, b` fields
   (a neutral marker: nothing in the sim reads it). Drift uses the per-cell RNG
   (`RNG_OP_COLOUR`), so it stays deterministic.
2. **Colour-by lens** (renderer only, toggle in the overlay + key `C` to cycle):
   lineage · energy · photosynthesis output · thrust · age · internal genes.
   Non-lineage lenses use one shared gradient (dark → bright) with a small legend.
3. **Water background** — one vertical gradient draw instead of 720 rows; tinted
   by time of day: blue noon, warm sunrise/sunset, deep blue night.

## Decisions (agreed: all recommended options)
1. **Drift** — (a) **hue only**, σ ≈ 0.015 of the colour wheel per division,
   saturation/brightness fixed ← recommended (families stay recognisable, lenses
   can use brightness); (b) drift all of RGB (muddier over time).
2. **Lenses** — the six above ← recommended; add/remove any.
3. **Day tint** — (a) **subtle**: tint the water gradient only ← recommended;
   (b) strong: also tint cells.
4. **Testing visuals** — logic tested (drift statistics, lens mappings, tint
   curve are pure functions in a graphics-free `src/look/`), visuals by manual
   checks ← recommended; screenshot-diff tests can come later if visuals start
   regressing.

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `Lineage.DaughterHueStaysClose` | daughter hue within a few σ of parent's |
| `Lineage.DriftIsUnbiased` | over many divisions, mean drift ≈ 0 |
| `Lineage.SaturationAndValueFixed` | only hue changes |
| `Lineage.Deterministic` | same seed → same colours |
| `Lens.EnergyMapsLowToDarkHighToBright` | lens mapping monotonic, clamped |
| `Lens.EveryLensHasNameAndLegend` | toggle + legend never blank |
| `WaterTint.NoonIsBlueTwilightIsWarm` | tint curve hits its anchors |

## Manual checks
- [x] After a few minutes at fast-forward, the lit band shows a few dominant colour families.
- [x] `C` cycles lenses; energy lens makes starving regions obvious.
- [x] Water shifts colour through the day; looks smooth (no banding).
- [x] Render time in the profiler drops (one gradient instead of 720 rows).

## Notes
- As built: colour is a single `hue` per cell (replacing `r, g, b`) — drifting a
  float hue is exact, 8-bit RGB would accumulate rounding. HSV maths sits in
  `src/sim/colour.h` because division (sim) applies the drift; lenses and water
  tint are in `src/look/`.
- Colour lives in SimState but never influences the sim — it's a label the
  renderer reads (invariant #10 holds: renderer still only reads).
