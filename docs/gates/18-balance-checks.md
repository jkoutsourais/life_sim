# Gate 18 — Balance checks on every push (+ tuner)

Status: passed (2026-10-20) — full check PASS with tuned defaults, rerun skips, bands signed off
Roadmap: cross-cutting (keeps the world's character steady across releases)

## Addition

### 1. Targets file — `balance/targets.json` (versioned)
```json
{
  "scenario":   { "cells": 1000, "days": 500, "seeds": [1, 2, 3, 4, 5], "window": [100, 500] },
  "musts": {
    "min_population": 20,                       // every seed, every census
    "male_fraction": [0.1, 0.9],                // window mean, every seed
    "births_every_days": 50,                    // every 50-day stretch has births
    "photosynthesis_p90_min": 0.3,              // producers exist (window median)
    "feeding_p90_min": 0.1                      // eaters exist
  },
  "bands": {                                    // median of seeds' window medians
    "population":        [..., ...],
    "radius_spread":     [min, null],           // p90 - p10
    "eaten_share":       [0.10, 0.40],          // of deaths
    "sexual_share":      [min, null],           // of births
    "clades_over_10pct": [2, null],
    "depth_median":      [null, max],
    "connections_median":[min, max]
  }
}
```
Band numbers are set *after* tuning (step 3 below), with your sign-off.
Never-finite values, extinction, or population at the safety cap fail as musts.

### 2. `tools/balance_check.py`
- Runs the scenario: `life_sim_headless` × seeds **in parallel** (one process per seed,
  up to the core count), lean census into a temp folder.
- Computes every must/band from the censuses, prints a table (value, range, pass/fail),
  exits non-zero on any failure.
- **Fingerprint skip:** hashes `backend/src/sim/**`, `balance/targets.json` and the
  headless binary's build inputs; if it matches the last *passing* run
  (`.balance-pass` in the build dir), it skips instantly.

### 3. `tools/balance_tune.py`
- Sweeps chosen knobs (from `balance/knobs.json`: name, range) with random search,
  short runs (e.g. 150 days × 3 seeds) in parallel; scores each by distance to the
  bands; prints the best few settings. Knobs are passed to the headless runner as
  `--set name=value` (new), so no rebuild per trial.
- You review, then commit the chosen values into the code defaults + targets.

### 4. Pre-push hook
build → tests → **balance check** (skipped when the fingerprint matches). CI unchanged.

### 5. New knobs for the two known problems
- **Softer size-based eating:** drain × `size_advantage(eater r / prey r)` instead of the
  hard "prey < 0.9 × eater" rule; similar sizes can graze each other a little.
- **Fair chance for sex:** separate `mate_energy_min` (lower than division's), and a
  cell doesn't divide while its `mate` output exceeds its `divide` output and a
  compatible partner touches it.
Both default to today's behaviour until tuned.

## Decisions (agreed: all recommended options)
1. Seeds 5, days 500, window 100–500 ← recommended (≈4 min on 8 cores).
2. Bands fail the push (like musts) ← as you asked; tolerance comes from the 5-seed median.
3. Tuner: random search (simple, parallel) ← recommended; vs grid / CMA-ES later.

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `balance_check` (Py) `test_musts_from_fixture` | each must computed + judged from a census fixture |
| `balance_check` `test_bands_median_of_seeds` | band = median over seeds of window medians |
| `balance_check` `test_fingerprint_skip` | unchanged inputs → skip; touched sim file → run |
| `Headless.SetOverridesParams` | `--set feed_rate=0.2` changes the parameter (unknown name → error) |
| `Feeding.SizeAdvantageSmooth` | drain rises with size ratio; equal sizes graze a little |
| `Mating.LowerMateThreshold` | mating works at energy between mate and divide thresholds |
| `Mating.PartnerDefersDivision` | with mate > divide and a partner touching, no division |

## Manual checks
- [x] `python tools/balance_check.py` prints the table in ~4 min; a second run skips.
- [x] Tuner finds settings that pass every band; you approve the band numbers.

## As built (2026-10-18)
- First full check: 5.2 min. All seeds finish 500 days, but **no extinction** fails: one seed
  dipped to 7 cells in the founding crash (1000 random founders → a few dozen). The user
  chose to keep the floor **strict from day 0**, so pushes are blocked until tuning fixes it.
- Bands are provisional (`bands_enforced: false`): population 258 (want 500–6000),
  radius spread 2.2 (want ≥ 6), sexual share 0.0002 (want ≥ 0.1) fail; eaten share 0.36,
  clades 3, depth 0.013, connections 40 pass.
- Python tests: 8 in `tools/tests/test_balance_check.py` (musts incl. extinction / one sex /
  births gap / NaN, band median-of-seeds, out-of-band score, fingerprint).

## Revision (2026-10-18): full check only when it matters
The 5-minute check no longer runs on every push. It runs when a push **closes a gate**
(a `docs/gates/*.md` line becomes `Status: passed`), when a commit message contains
**`[balance]`**, or when forced with **`LIFE_SIM_BALANCE=1 git push`** (hook only).
One rule, `tools/balance_needed.py`, drives both the pre-push hook and CI (a small
`balance-needed` job on GitHub's machine decides; the self-hosted job runs only on "yes").
Tests: `tools/tests/test_balance_needed.py` (5).
