# Gate 07b — Fast cell drawing + cell shader (step 3V, part 2)

Status: passed (2026-10-15) — CI run 38813936960 green, manual checks confirmed
Roadmap: step 3V items 4–5

## Addition
1. **Fast drawing.** Today each cell is `DrawCircleV`: ~36 triangles built on the
   CPU per cell, which is why render dominated at 100k cells. Instead each cell
   becomes **one textured quad** (4 vertices) in raylib's batch, with a fragment
   shader drawing the round cell inside it. ~9× fewer vertices, a handful of draw
   calls for 100k cells.
2. **Cell shader** (GLSL, `assets/shaders/cell.fs`): soft radial body in the lens
   colour, darker membrane ring at the edge, small nucleus dot, brightness
   pulsing gently with energy. Tiny on screen (< ~3 px) → plain disc, no detail.
3. A toggle to fall back to plain circles (debugging, comparison).

## Decisions (agreed: all recommended options)
1. **How to batch**
   (a) **textured quads through raylib's batch + one shader** ← recommended:
   little code, works with what raylib already does, fast enough for 10⁵.
   (b) true GPU instancing (one draw call, per-instance buffers via rlgl):
   fastest, but noticeably more low-level code. Revisit only if (a) isn't enough.
2. **Per-cell data to the shader** — colour in the vertex colour; energy packed
   into vertex alpha (shader reads it for the pulse, draws opaque) ← recommended.
3. **Look details** — membrane ~12% of radius, nucleus ~25%, pulse ±8%
   brightness over ~2 s. All constants in one place to tweak by eye.

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `CellQuads.OneQuadPerCell` | quad builder emits 4 vertices per cell, in order |
| `CellQuads.QuadCoversTheCircle` | quad corners = centre ± radius |
| `CellQuads.ColourAndEnergyPacked` | lens colour in RGB, energy → alpha (clamped) |
| `Assets.ShaderFilesExist` | the build can find `cell.fs` (path resolved like the app does) |

## Manual checks
- [x] Cells look like cells (body, membrane, nucleus), on every lens.
- [x] Profiler: render time at 50k–100k cells drops substantially vs. plain circles
      (toggle to compare).
- [x] Zoomed far out, cells still read as dots (no shimmer / vanishing).

## Notes
- Shader source lives in `assets/shaders/`, copied next to the exe at build time.
- Manual: 100k cells ~40 fps with the shader (was ~10 fps sim+render before Gate
  05/07b); 1M launched but pushed the machine hard (~7.5 GB RAM) — stay ≤ ~250k.
