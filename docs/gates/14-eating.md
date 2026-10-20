# Gate 14 — Heterotrophy: cells eat cells (roadmap step 8)

Status: passed (2026-10-20) — balance check 2026-10-18 (tuned defaults): eaters in every seed, eaten 26% of deaths; feeding N^1.08
Roadmap: step 8

## Addition
New system `apply_feeding` (after photosynthesis, before physics, using the
tick's spatial hash). A cell's `phagocytosis` output is how hard it feeds:

- **Who can be eaten:** a touching neighbour that is **smaller** than the eater
  (radius < `prey_size_ratio` 0.9 × eater's radius). Real phagocytes engulf things
  smaller than themselves; it also means two equal cells can't eat each other.
- **Feeding is grazing, not instant:** each tick the eater drains
  `feed_rate × output × dt` energy from every eligible prey it touches.
- **Losses:** the eater keeps `feed_efficiency` (60%) of what it drains; the rest
  is lost (digestion isn't free).
- **Running cost:** keeping the machinery on costs `feed_upkeep × output` per
  second, like photosynthesis — so feeding is a choice, not free.
- **Prey dies** the normal way: energy below 0 → marked dead by upkeep.
- **Fair under many eaters:** drains are computed from the energies at the start of
  the pass (read-then-write, invariant #4); if several eaters together would take
  more than a prey has, each one's take is scaled down so the total equals what
  the prey has.

Defaults: `feed_rate` 0.3/s at output 1 (~3× full-sun photosynthesis),
`feed_efficiency` 0.6, `feed_upkeep` 0.01/s, `prey_size_ratio` 0.9.

## Decisions (agreed: recommended defaults)
1. Grazing drain over whole-cell engulfing — smoother dynamics, no instant wipes.
2. Size gate (eat only smaller cells) — realistic, and prevents mutual feeding.
3. 60% efficiency + running cost — eating must out-earn photosynthesis to win.
4. Rigidity limiting eating is **planned for step 9** (ROADMAP step 9 note).

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `Feeding.NeedsContact` | apart → nothing moves |
| `Feeding.OnlySmallerPrey` | equal or bigger neighbour isn't eaten |
| `Feeding.DrainScalesWithOutput` | output 0 → no drain; output 1 → feed_rate × dt |
| `Feeding.EfficiencyLosesSome` | eater gains 60% of what prey lost |
| `Feeding.RunningCostWhenOn` | output > 0 costs energy even with nothing to eat |
| `Feeding.ManyEatersNeverOverdrain` | prey loses at most what it had; takes scaled fairly |
| `Feeding.PreyCanStarveToDeath` | sustained feeding kills the prey via the normal death path |
| `Feeding.EnergyCapRespected` | eater never exceeds energy_max |
| `Determinism.SameSeedSameStateWithFeeding` | still deterministic |

## Manual checks
- [x] Inspector: some lineages evolve high `phagocytosis`; they shadow other cells.
- [x] Producer-like and predator-like strategies coexist without instant collapse.
- [x] Perf: `apply_feeding` ≈ N¹.

## As built
- Contact for feeding allows 1 world unit of slack (`feed_reach`), so cells resting just
  touching after repulsion can still feed.
- New colour-by lens **feeding** (phagocytosis output) to spot eaters.
