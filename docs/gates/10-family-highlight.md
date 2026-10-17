# Gate 10 — Family highlight (readability R-2)

Status: passed (2026-10-16) — CI run 38990228957 green, manual checks confirmed
Roadmap: readability track R-2

## Addition
- **Birth registry** (sim side, indexed by `cell_id`): each cell's **primary parent**
  and **generation**. Primary parent = the dividing parent, or for sexual offspring the
  fitter parent. Founders: no parent, generation 0. 12 bytes per birth ever made
  (1M births ≈ 12 MB; pruning is a later concern).
- **Family** of a selected cell, `k` generations back = every living descendant of its
  ancestor `k` steps up the primary line. k = 0: the cell and its own descendants;
  k = 1: siblings too; larger k widens to the whole clan.
- **Highlight**: in the inspect panel, "highlight family" + a "generations back"
  slider (0–20) + "N living relatives". Non-family cells are drawn dimmed.

## Decisions (agreed)
1. Primary line only (cheap: one walk up per cell), not full two-parent pedigree.
2. Registry lives in `SimState` but isn't a per-cell field (it outlives the cells).
3. Dimming via the quad colour (no extra draw pass).

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `Registry.DivisionRecordsParentAndGeneration` | daughter: parent = divider, generation + 1 |
| `Registry.MatingRecordsFitterParent` | sexual offspring: primary parent = fitter one |
| `Registry.FoundersHaveNoParent` | generation 0, no parent |
| `Family.ZeroGenerationsIsCellAndDescendants` | k = 0 excludes siblings |
| `Family.OneGenerationIncludesSiblings` | k = 1 includes siblings + parent |
| `Family.UnrelatedFoundersExcluded` | different founders never related |
| `Family.DeadAncestorsStillLink` | relationship survives the ancestor's death |
| `CellQuads.DimmedOutsideFamily` | quads of non-family cells are darkened |

## Manual checks
- [x] Select a cell, highlight family: relatives stand out, others fade.
- [x] Sliding "generations back" grows the family from siblings to the clan.
