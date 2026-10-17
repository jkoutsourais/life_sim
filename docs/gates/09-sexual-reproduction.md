# Gate 09 — Sexual reproduction: two sexes + crossover (roadmap step 5)

Status: passed (2026-10-16) — CI run 38990228957 green, manual checks confirmed
Roadmap: step 5 (ROADMAP §3.11)

## Addition
New system `apply_mating` (after division). Two **touching** cells of
**compatible sex**, both "wanting" to (each rolls its `mate` output as a per-tick
chance), both with enough energy, produce **one offspring** placed between them.
The offspring's genome is a **crossover of both parents aligned by gene ID**, then
mutated as usual; expression born fresh. Asexual division stays — a lineage's mix
of the two is itself under selection.

## Decisions (agreed: all recommended options)
1. **Sex** — (a) **one heritable bit** (2 sexes, opposite sexes compatible); a
   sexual offspring gets a random sex, an asexual daughter copies its parent's
   ← recommended. (b) a few mating types, any two different ones compatible.
   (c) hermaphrodites (any two can mate) — simplest, but no "two sexes".
2. **Pairing** — each cell mates at most once per tick; pairs form in a fixed
   order (lowest index first, its lowest-index eligible touching partner), so it
   stays deterministic and parallel-friendly later ← recommended.
3. **Who pays** — (a) **both parents put in equally**: each gives
   (offspring energy / 2) + a small cost ← recommended. (b) one sex pays most
   (egg vs sperm) — richer dynamics, more to tune; could come later.
4. **Crossover rule** — walk the gene slots:
   - same gene ID active in both → take that gene (its bias, tau, and incoming
     weights + connection bits) from a random parent;
   - otherwise (disjoint: active in one, or different IDs) → take it from the
     **fitter parent** (higher energy) ← recommended; alternative: random.
   `photo_capacity` from a random parent. Then normal mutation.
5. **Colour** — offspring hue = circular mean of the parents' hues + drift, so
   hybrids look like a blend ← recommended.

Also: a cell can't divide and mate in the same tick (mating skips cells that
divided). `mate` threshold: same energy gate as division (0.6).

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `Mating.NeedsOppositeSexes` | same-sex pair never mates |
| `Mating.NeedsContact` | compatible but apart → nothing |
| `Mating.BothMustWant` | one partner's `mate` = 0 → nothing |
| `Mating.NeedsEnergy` | either parent below the gate → nothing |
| `Mating.EnergyFromBothParents` | each parent pays half + cost; offspring gets the sum |
| `Mating.OnePairingPerCellPerTick` | three-way contact still makes at most one offspring per cell |
| `Mating.OffspringIsNewbornBetweenParents` | new id, fresh expression, placed between |
| `Crossover.MatchingGenesComeFromBothParents` | over many matings, each parent contributes |
| `Crossover.DisjointGenesFromFitterParent` | genes only one parent has come from the fitter one |
| `Crossover.AlignsByGeneIdNotSlot` | same slot, different IDs → treated as disjoint |
| `Sex.AsexualDaughterCopiesSexualOffspringRandom` | inheritance rule; ~50/50 over many births |
| `Colour.HybridHueIsBetweenParents` | circular mean (incl. across the 0/1 wrap) |
| `Determinism.SameSeedSameStateWithMating` | still deterministic |

## Manual checks
- [x] Sexual offspring appear (inspector: a cell's parents — or count births by kind).
- [x] Some lineages lean sexual, some asexual, over a long run.
- [x] Hybrid colours visible where two families meet.

## Notes
- Crowding/contact comes from the step-4 spatial hash.
- Gene IDs laid down in steps 1 & 3 are finally used.
