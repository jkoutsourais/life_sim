# Gate 08b — History as tabbed plots (inspector polish)

Status: passed (2026-10-16) — CI run 38990228957 green, manual checks confirmed
Roadmap: inspector polish (Gate 02 follow-up); ImPlot also serves readability R-4 later.

## Addition
- History section becomes **tabs by category** — Senses · Movement · Metabolism &
  reproduction · Internal · All (the old compact rows).
- Each category tab: one **large ImPlot graph**, every gene a coloured line; legend
  click hides/shows a line; hover shows every line's value at that moment.
- **Fixed 0..1** axis by default, **auto-zoom** toggle for small drifts.
- **Window toggle:** 5 s (every tick) or 1 day (every 12th tick, 300 samples = 60 s).
  Both buffers fill all the time, so switching is instant.
- ImPlot added via FetchContent (pinned).

## Decisions (agreed)
- ImPlot over hand-drawn plots (legend/hover/zoom built in; reused by R-4).
- Categories as above; POS_ID genes count as Internal.

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `GeneCategory.EveryUsedSlotHasExactlyOne` | each named slot belongs to one tab |
| `GeneCategory.BlocksMapAsExpected` | senses = inputs, motility = movement, POS_ID/internal = internal |
| `GeneHistory.StrideRecordsEveryNth` | day window keeps every 12th tick |
| `GeneHistory.StrideAndTrackingReset` | switching cell clears both windows |

## Manual checks
- [x] Tabs switch; lines readable; legend toggles lines; hover shows values.
- [x] 1-day window shows genes following day/night.
- [x] Auto-zoom reveals small drifts.
