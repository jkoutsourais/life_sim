# Gate 02 — Cell inspector

Status: passed (2026-10-15) — CI run 38672550713 green, manual checks confirmed
Roadmap: step 1, "cell inspector" (+ docs/STEP1_BUILD_PLAN.md Phase F)

## Addition
Click a cell to open an inspector that shows what it is and what its network is
doing, live. Read-only: the inspector reads `SimState`, never writes it
(invariant #10). Everything that's logic (not drawing) lives in a
graphics-free layer so it can be tested.

**A. Cell info** — id, energy, position, velocity, radius, local light, **age**
(new per-cell `birth_tick` field in the sim).

**B. Live GRN graph** — nodes in columns: inputs | POS_ID + internal |
outputs. Fill brightness = expression level. Edges green (W > 0) / red (W < 0),
thickness ∝ |W|. Inactive genes hidden or ghosted. Hover a node → name, level,
bias, `tau`. Hover an edge → weight.

**C. Sparkline history** — last N ticks of each active gene's level. Ring
buffer lives in the app, keyed by `cell_id`, never in the sim.

**D. "Why is this gene high?"** — for a selected gene, every incoming term
`W(i,j) × level_j` plus bias, sorted by magnitude; the sum matches what the GRN
actually computed.

**E. Weight-matrix heatmap** — the whole 40×40 genome; inactive entries dimmed;
block boundaries (in / out / POS_ID / internal) marked.

**F. World view** — selected cell highlighted, thrust arrow drawn, optional
camera follow.

**G. Compare two cells** — pin a second cell; two inspector panels side by side.

**H. Death** — if the selected cell dies, the panel shows "died at tick N"
instead of vanishing.

## Decisions (agreed: all recommended options)
1. **Where logic lives** — (a) new `backend/src/inspect/` library (no raylib,
   tested) used by the app ← recommended; (b) all inside `src/app` (simpler,
   untestable).
2. **Inactive genes in the graph** — (a) ghosted (shows dormant capacity)
   ← recommended; (b) hidden (cleaner).
3. **History length** — 300 samples, one per **tick** (5 s at 1×; at
   fast-forward the window covers fewer seconds but every tick is seen).
4. **Graph layout** — fixed columns by block ← recommended, vs. force-directed
   (prettier, jumpy).

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `Pick.SelectsCellUnderCursor` | click inside a cell's radius returns its id |
| `Pick.NoneInEmptyWater` | click outside every cell returns nothing |
| `Pick.OverlapChoosesNearestCenter` | deterministic choice when cells overlap |
| `Selection.FollowsCellAcrossCompaction` | id → index still correct after other cells die |
| `Selection.ReportsDeathTick` | selected cell dying yields "died at tick N" (H) |
| `Selection.TwoPinsResolveIndependently` | compare mode tracks two cells (G) |
| `BirthTick.SetAtBirth` | age = tick − birth_tick (A) |
| `GeneNames.EveryUsedSlotHasAName` | node labels exist for all named slots (B) |
| `GraphLayout.ColumnsOrderedByBlock` | inputs left of internal left of outputs (B) |
| `GeneHistory.KeepsLastNSamples` | ring buffer wraps correctly (C) |
| `GeneHistory.ResetsOnNewSelection` | no history bleeding between cells (C) |
| `Contributions.SumPlusBiasMatchesGrnTotal` | breakdown agrees with `update_grn` (D) |
| `Contributions.SortedByMagnitude` | biggest influence first (D) |
| `Contributions.ExcludeInactiveConnections` | masks respected (D) |

## Manual checks
- [x] Click a cell → panel opens; click empty water → selection clears.
- [x] Light input node brightens near the surface / at midday, dims deep / at night, live.
- [x] Nodes pulse; slow-`tau` genes visibly lag fast ones in the sparklines.
- [x] Hover tooltips show correct values; heatmap matches graph edges.
- [x] Highlight + thrust arrow track the cell; camera follow works.
- [x] Two pinned cells display side by side.
- [x] Selected cell's death shows "died at tick N".
- [x] No visible frame-time hit with the inspector open (check against the profiler).

## Notes
- Adds one sim field (`birth_tick`) — goes through `for_each_field`.
