# Gate 12 — Named clades (readability R-1)

Status: passed (2026-10-16) — CI run 38992903609 green, manual checks confirmed
Roadmap: readability track R-1

## Addition
- **Genome fingerprint**: the *working* genome as a vector — biases of the used
  non-input genes + every weight between used genes, **0 where the connection or a
  gene is inactive** (dormant weights don't count; they don't affect behaviour).
- **Clustering** (app-side, `src/inspect/clades.*`; the sim never sees it), every 10 s:
  1. take a deterministic sample (≤ 2000 cells, every k-th by index);
  2. leader clustering on the sample, **seeded with the previous clades'
     representatives** (largest first) so clades keep their IDs and colours;
     a cell joins the nearest representative within the threshold, else starts a
     new clade;
  3. each clade's representative becomes the member closest to its mean;
     clades under 1% of the sample are dropped;
  4. every living cell is assigned to its nearest representative within the
     threshold — otherwise "unclassified" (grey).
- **Colours**: a fixed 10-colour categorical palette, assigned to a clade when it's
  born and kept; clades beyond 10 reuse colours (shown with their ID).
- **Clade lens** (`C` cycles to it) and a **clade legend** window: swatch, name
  ("clade 7"), living count + %, click to highlight its members; threshold slider;
  "recluster now".

## Decisions (agreed: recommended defaults)
1. Distance = Euclidean between fingerprints; default threshold 2.5 (≈ cells about 10+
   generations apart split; unrelated founders sit near 5).
2. Leader clustering seeded by previous representatives (stable, deterministic,
   O(N × clades)).
3. Every 10 s + on demand; app-side only.

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `Fingerprint.IgnoresDormantWeights` | changing an inactive connection's weight doesn't move the fingerprint |
| `Clades.SeparatesDistinctGenomes` | two families with unrelated genomes → two clades |
| `Clades.GroupsCloseRelatives` | lightly mutated copies of one genome → one clade |
| `Clades.KeepIdsAcrossReclustering` | recluster after small drift → same IDs |
| `Clades.NewLineageGetsNewId` | an unrelated newcomer gets a fresh ID |
| `Clades.EveryCellAssignedOrUnclassified` | assignment covers all cells |
| `Clades.Deterministic` | same state → same clades |
| `Clades.ColourStaysWithId` | a clade keeps its colour across reclusterings |
| `Lens.CladeLensUsesCladeColours` | the lens draws each cell in its clade's colour |

## As built
- Clades need ≥ max(3, 1% of the sample) members; lone mutants stay unclassified.
- `lens_has_scale` marks lineage/clade as categorical; the scale-ends test skips them.
- Cells born since the last recluster take their primary parent's clade.
- Clicking a clade in the legend highlights it (takes priority over family highlight).

## Manual checks
- [x] Clade lens shows a few clear colour regions; unclassified cells grey.
- [x] Legend counts make sense; clicking a clade highlights it.
- [x] Colours stay put across reclusterings while the population evolves.
