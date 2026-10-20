# Gate 17 — Size has a cost; sex can't be lost for good

Status: passed (2026-10-20) — balance check 2026-10-18: pop 452, both sexes every seed, sexual 19%
Roadmap: balance fix after the first 500-day census (Gate 16)

## Why
The 500-day run (seed 42) showed: every cell evolved to near max radius within a day
(big = can eat, can't be eaten, no downside), which capped the population at ~150;
and one clonal (all-male) lineage won the early crash, so mating was gone by day 5.

## Addition
- **Photosynthesis ∝ width:** gain × (radius / 10). Light comes from above; a cell
  catches it across its width (shading already uses width).
- **Upkeep ∝ area:** base upkeep × (radius / 10)². Radius 10 is unchanged.
- **Sex mutates:** each birth flips the sex bit with probability 2% (`p_flip_sex`), so
  a one-sex lineage regains the other.

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `SizeCost.PhotosynthesisScalesWithWidth` | radius 5 gains half of radius 10 |
| `SizeCost.UpkeepScalesWithArea` | radius 20 pays 4× radius 10 |
| `SizeCost.MidSizeUnchanged` | radius 10 gains/pays exactly as before |
| `Sex.FlipsAtMutationRate` | ~2% of daughters switch sex |

## Manual checks (from the census, 500 days, seed 42)
- [x] Median radius settles below the cap; size spread stays wide.
- [x] Both sexes persist; matings keep happening.
- [x] Population larger than the ~150 of the first run.

## Notes
- `Gas.DensePatchSelfLimits` used radius-4 cells drawing full-size light (now impossible);
  it now uses mid-size cells and asks for a clear (>5%) draw-down instead of >20%.
  With light caught by width, a packed row's draw per unit width is fixed at ~8%.
