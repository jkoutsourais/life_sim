# Gate 13 — Atmosphere: photosynthesis becomes a cycle (roadmap step 7)

Status: passed (2026-10-18) — CI run 39157976378 green, manual checks confirmed
Roadmap: step 7

## Addition
Two gas fields on the step-6 grid, **CO₂** and **O₂** (background level 1.0 each;
diffuse; relax back toward background over ~20 s — exchange with the wider water).

- **Photosynthesis is CO₂-limited and gas-emitting.** Gain is multiplied by
  `f(CO₂) = CO₂·(1+K)/(CO₂+K)` (K = 0.5; f(1) = 1, so today's balance holds at
  background, f(0) = 0). It draws `gas_per_energy × gain` CO₂ from the local grid
  point and releases the same O₂.
- **Respiration becomes real:** an aerobic saving on upkeep. Saving =
  `upkeep × 0.5 × expr[RESPIRATION] × g(O₂)` (same saturating form), consuming
  `gas_per_energy × saving` O₂ and releasing the same CO₂. No O₂ → no saving.
- Gases never go below 0.
- Overlay picks **presence / CO₂ / O₂**.
- Respiration's in-world description updated.

## Decisions (agreed: recommended defaults)
1. Saturating (Michaelis–Menten) limits, normalised so background = today's rates.
2. Respiration = upkeep discount, not a new income — it rewards living near O₂ makers.
3. `gas_per_energy = 0.6`, exchange 0.05/s, diffusion 300 units²/s. Tune by eye.
4. No new GRN senses yet (chemical senses are step 10).

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `Gas.PhotosynthesisDrawsCo2ReleasesO2` | equal and opposite, proportional to gain |
| `Gas.NoCo2NoGain` | CO₂ = 0 → photosynthesis earns nothing (running cost stays) |
| `Gas.BackgroundMatchesOldRate` | at CO₂ = 1 the gain equals the step-2 formula |
| `Gas.DensePatchSelfLimits` | crowded photosynthesizers deplete CO₂ and earn less per cell than a loner |
| `Gas.RelaxToBackgroundWithNoCells` | empty world → both fields at 1.0 |
| `Gas.NeverNegative` | heavy draw-down floors at 0 |
| `Respiration.SavesUpkeepWithOxygen` | O₂ present → less energy lost per tick |
| `Respiration.NoOxygenNoSaving` | O₂ = 0 → plain upkeep |
| `Respiration.ConsumesO2ReleasesCo2` | gas bookkeeping matches the saving |
| `Determinism.SameSeedSameStateWithGases` | still deterministic |

## Manual checks
- [x] CO₂ overlay: depleted under the canopy, background elsewhere; O₂ the mirror image.
- [x] Population still persists; canopy density visibly limited by CO₂.
