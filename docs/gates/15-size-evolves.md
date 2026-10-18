# Gate 15 — Size evolves

Status: built — tests green, awaiting manual checks
Roadmap: follow-up to step 8 (feeding made size a real trade-off)

## Addition
- Radius becomes a **mutating inherited trait**: every birth nudges it
  multiplicatively, `radius × exp(σ·N)`, σ = 0.05 (~5% per birth), clamped to
  2..20 (20 is also the spatial-hash bucket limit). Divisions start from the
  parent's radius, matings from the parents' average. Own RNG stream (`RNG_OP_SIZE`).
- The trade-off is already in the physics: big = slower (drag ∝ radius) but can eat
  smaller cells and can't be eaten by them; small = fast and cheap but edible.
- New colour-by lens **size** (small ↔ large).

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `Size.DaughterCloseToParent` | daughter radius within a few σ (log scale) |
| `Size.DriftIsUnbiased` | mean log-change ≈ 0, spread ≈ σ |
| `Size.StaysInBounds` | never below 2 or above 20 |
| `Size.MatingStartsFromAverage` | sexual offspring ≈ mean of parents |
| `Lens.SizeMapsSmallToLarge` | lens monotonic in radius |
| `Determinism.SameSeedSameStateWithSize` | still deterministic |

## Manual checks
- [ ] Size lens: lineages drift apart in size over a long run.

## Notes
- `Division.DaughterIsNewbornNearParent` used to require an identical radius; it now
  allows the intended drift (within 5σ). Changed with the spec, not weakened.
