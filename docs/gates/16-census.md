# Gate 16 — Population census (recording)

Status: passed (2026-10-20) — 500-day headless runs + census_plot charts verified
Roadmap: readability / observability (feeds R-4 dashboard and step-14 curation later)

## Addition
Every **half sim-day** (1800 ticks; a setting) the app appends one **census** — a
single-line JSON record — to the run's `census.jsonl`. Each run gets its own folder:

```
<exe dir>/runs/<YYYY-MM-DD_HH-MM-SS>_seed<seed>/
  run.json        seed, commit, world size, every parameter
  census.jsonl    one census per line, appended (a crash loses nothing written)
```

A census holds (agreed tiers 1–5):
1. **Headline** — tick, day, population, sex ratio, total energy; births since last
   census by kind (division / mating), deaths by cause (starved / eaten).
2. **Trait summaries** — mean, p10, p50, p90 of: radius, connections, internal genes,
   photosynthesis capacity, outputs (photosynthesis, feeding, divide, mate), thrust,
   depth, energy, age.
3. **Histograms** — 16 fixed bins per trait (fixed ranges, so censuses compare).
4. **Clades** — top 10 (recluster at census time): id, count, trait means.
5. **Genomes** — every 4th census, each top clade's representative genome (sparse:
   active genes with id/bias/tau, active connections, capacity, sex).

Sim side gains only **vital counters** (`SimState::vitals`) and a per-cell `bitten`
flag (fed on this tick) so a death can be told apart: eaten vs starved.
Recording code lives in a new graphics-free `src/record/` library.

Sidebar: "recording" checkbox (on by default) + the folder and census count.
`tools/census_plot.py`: charts from a run (population, births/deaths, trait bands,
clade stacked area).

## Decisions (agreed)
- Clock: half sim-day. Format: JSON lines. Tiers 1–5.
- Size: ~3–4 KB per census without genomes, ~+20 KB with; at fast-forward
  ≈ 5–10 MB per hour of running.

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `Vitals.CountsBirthsByKind` | divisions and matings counted separately |
| `Vitals.CountsDeathsByCause` | eaten vs starved |
| `Census.Stats` | mean / percentiles on known data |
| `Census.HistogramCoversEveryCell` | bins sum to the population; out-of-range clamped |
| `Census.HeadlineMatchesState` | population, sex ratio, births/deaths deltas |
| `Census.IsOneJsonLine` | single line, an object, required keys present |
| `Census.GenomesOnlyEveryNth` | genomes in census 0, 4, 8… only |
| `Recorder.RecordsEveryHalfDay` | N ticks → 1 + floor(N / 1800) lines (census 0 is the baseline) |
| `Recorder.WritesRunMetadata` | run.json has seed + params |
| `census_plot` (Python) `test_loads_fixture` | the plot tool reads a census file |

## Manual checks
- [x] A run folder appears; census count climbs every half day (sidebar).
- [x] `python tools/census_plot.py <run folder>` makes sensible charts.

## As built
- First real record (1000 founders, no clades yet): 1.7 KB. Expect ~3–4 KB once clades
  form, ~+1–2 KB per genome (sparse) every 4th census.
- Run folders live next to the exe: `backend/build-release/runs/` (ignored by git).

## Revision (2026-10-18): lean by default, opt-in recording
- The first 500-day run wrote 4.8 MB (≈4.8 KB/census, mostly clade trait means + genomes).
- **Lean** (default): trait mean/p10/p50/p90, no histograms, top 5 clades with 3 trait
  means (radius, photosynthesis, feeding), genomes only in the **final** census.
  **Full** (opt-in) is the original record. 4 significant digits.
- **App records only when asked:** `--record` / `--record full`, or the sidebar box; the
  run folder is created on first use, so casual runs leave nothing behind.
- **Headless:** `--census lean|full|off` (default lean), `--every-days N` (default 0.5);
  always ends with a final census carrying genomes.
- Tests: `Census.LeanIsMuchSmaller`, `Census.FinalCensusCarriesGenomes`; existing genome /
  JSON tests now opt into Full explicitly.
