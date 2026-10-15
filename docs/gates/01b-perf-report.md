# Gate 01b — Per-commit performance report

Status: passed (2026-10-15) — CI runs 38669693380 + perf-data history verified
Roadmap: cross-cutting; extends Gate 01

## Addition
Every push to `main` produces a short performance report: how much each system
costs and **how its cost grows with cell count**, plus history across commits.

1. **`life_sim_bench`** (`backend/bench/`) — headless, links only the sim core.
   For each size N in {1k, 4k, 16k}: warm up, run a few hundred ticks, record
   each system's per-tick time from `TickProfile`. Writes JSON.
2. **Report** (`tools/perf_report.py`) — turns the JSON into:
   - a table: each system (sub-parts indented) × µs/tick at each N, µs/1k
     cells, **fitted growth exponent** (≈1 linear, ≈2 quadratic), change vs
     the previous commit;
   - a log-log chart (cost vs N, one line per system);
   - a history chart (tick cost and exponents across commits).
3. **CI job `perf`** — runs bench + report after tests pass; the table goes in
   the run's summary page, charts and JSON as downloadable artifacts, and the
   history is appended (see D1).

## Decisions (agreed: all recommended options)
1. **Where history + charts live**
   (a) **`perf-data` branch**: CI commits `history.json` + chart PNGs there;
   viewable in GitHub's file view; works on a private repo ← recommended.
   (b) GitHub Pages + `github-action-benchmark`: nicer interactive page, but
   Pages on a **private** repo needs a paid GitHub plan.
2. **Statistic** — **median** per-tick time per system (robust to CI noise
   spikes) ← recommended; vs. mean.
3. **Sizes / ticks** — N = 1k, 4k, 16k; 60 warm-up + 300 measured ticks each
   (cells don't starve within that window) ← recommended.
4. **Runner** — `ubuntu-latest` only (faster, steadier) ← recommended.
5. **Regression flag** — mark a system ⚠ in the summary when its exponent rises
   by > 0.3 (real complexity change) or its time rises > 25% (likely noise —
   shown, not alarmed) ← recommended. Optional: post a commit comment on
   exponent jumps.
6. **Tracy capture artifact** — defer to a later piece; the table + charts
   cover the per-commit need.

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `BenchStats.MedianOddAndEvenCounts` | median math |
| `BenchStats.FitsExponentOfPowerLaw` | synthetic t = c·N^k → fitted k |
| `BenchStats.ExponentIgnoresConstantFactor` | 10× slower machine → same exponent |
| `Bench.ResultsCoverEverySystemAndSize` | tiny bench run emits all systems × sizes |
| `perf_report` (Python unittest) `test_table_from_fixture` | markdown table from a fixture JSON |
| `perf_report` `test_flags_exponent_jump` | ⚠ appears when exponent rises > 0.3 |
| *(CI)* `perf` job green on push | bench + report run end to end |

## Manual checks
- [x] A commit's CI run shows the perf table in its summary.
- [x] Charts download from the run's artifacts and look right.
- [x] History grows by one entry per push (D1).

## Notes
- CI timings jitter ±10–20%; exponents are the trustworthy signal.
- First report (`57704b1`): `update_grn` grows ~N^1.31, almost all in
  `weighted_sum`. Not algorithmic — each cell carries ~13 KB of genome (two
  40×40 float matrices), which falls out of CPU cache between 1k and 16k cells.
  Candidates later: sparse matvec over active connections, one matrix instead
  of `W` + `W_active`, clones sharing a genome.
- CI is Ninja + ccache everywhere; first run after a cache miss is full-length.
- Bench and report are graphics-free; nothing here touches the app.
