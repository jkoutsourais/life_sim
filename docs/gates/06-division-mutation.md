# Gate 06 — Division + mutation: evolution runs (roadmap step 3)

Status: passed (2026-10-15) — CI run 38802499666 green, manual checks confirmed
Roadmap: step 3

## Addition
New system `apply_division` (after upkeep, before bounds/removal). For each
living cell that existed at the start of the tick:

1. **Gate:** energy ≥ `divide_energy_min` (0.6) and population below
   `population_cap` (20k).
2. **Roll:** divide with probability = `expr[DIVIDE]` this tick
   (`CellRng(seed, cell_id, tick, RNG_OP_DIVIDE)`).
3. **Split:** energy → (energy − `division_cost` 0.05) / 2 for parent and daughter.
4. **Daughter:** appended via `add_cell` (fresh id, `birth_tick` = now, expression
   born fresh), placed one radius from the parent in a random direction, same
   radius, parent's colour (lineage colour proper is step 3V).
5. **Inherit + mutate:** daughter genome = parent's, then `mutate_genome`
   (`RNG_OP_MUTATE` stream), then `set_genome` so the compact form matches.

**Mutation (medium):**
- every active weight / bias: Gaussian nudge, σ_W = 0.1, σ_bias = 0.05;
  `tau` log-normal nudge σ = 0.1, floored at `dt`; `photo_capacity` σ = 0.02,
  clamped to 0..1
- structural, per division: 5% add a connection (between active genes, never
  into an input), 5% remove one, 2% toggle a free internal gene. A newly
  activated gene gets a fresh **gene ID** from `SimState::next_gene_id`
  (never reused). Reserved slots (I/O, POS_ID) are never toggled.
- Gaussians come from `CellRng` via Box–Muller (same numbers on every compiler).

**Brain cost:** extra upkeep per tick = (`cost_per_internal_gene` × active
internal genes + `cost_per_connection` × active connections) × dt
(defaults 1e-4/s and 2e-5/s ≈ 10% of base upkeep for a typical network).

**Population cap** is temporary — removed once step 4 (crowding) or shading
makes space a limiting resource.

## Decisions (agreed)
1. Population: temporary hard cap (a)
2. Trigger: `divide` output as per-tick probability, energy-gated (a)
3. Energy: halves minus a division cost (a)
4. Mutation: medium rates above (a)
5. Brain cost: per active internal gene + per connection (a)

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `Division.NeedsEnergyAboveThreshold` | below 0.6 → never divides |
| `Division.ProbabilityFollowsDivideOutput` | output 0 → never; output 1 → every tick |
| `Division.SplitsEnergyMinusCost` | both get (e − 0.05) / 2 |
| `Division.DaughterIsNewbornNearParent` | new id, birth tick, fresh expression, ~1 radius away |
| `Division.RespectsPopulationCap` | never exceeds the cap |
| `Division.NewbornsDontDivideSameTick` | only cells alive at tick start can divide |
| `Mutation.NudgesAreSmallAndCentred` | mean change ≈ 0, spread ≈ σ |
| `Mutation.StructuralRatesMatch` | add/remove/toggle frequencies ≈ 5/5/2% over many trials |
| `Mutation.NewGeneGetsFreshId` | IDs never reused |
| `Mutation.ReservedSlotsUntouched` | I/O stay active, POS_ID dormant, nothing wired into inputs |
| `Mutation.StaysInBounds` | tau ≥ dt, capacity in 0..1 |
| `Mutation.DaughterCompactMatchesGenome` | `grn` == `compile_grn(genome)` after birth |
| `BrainCost.ScalesWithGenesAndConnections` | upkeep grows with network size |
| `CellRng.NormalHasZeroMeanUnitVariance` | Gaussian source is right |
| `Determinism.SameSeedSameStateWithBirths` | births + mutation stay deterministic |
| `Evolution.PopulationPersists` | whole sim: births happen, population survives a few simulated minutes |

## Manual checks
- [x] At fast-forward the population does not wipe out; it hovers below/at the cap.
- [x] Over generations cells drift toward the lit band (first evolved behaviour).
- [x] Inspector: lineages with different active topologies (lean vs. more internal genes).
- [x] Two recent siblings behave differently (expression not inherited).

## Notes
- Daughters inherit `cell_id`-independent data only; nothing about expression.
- Sexual reproduction (step 5) will reuse the gene IDs laid down here.
- First run: population grows and trends toward the surface — phototaxis evolved,
  not coded. Internal gene counts barely move yet (new genes start unwired, so they
  only cost until a later mutation connects them).
- Inspector follow-ups landed alongside: shift+click adds (max 2), tool row
  (Select / Inspect), E back-out ladder, internal-gene count in the info line.
