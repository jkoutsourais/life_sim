# Gate 07c — Atmosphere: trails, tails, light rays, particles, bloom (step 3V, part 3)

Status: passed (2026-10-15) — CI run 38816747821 green, manual checks confirmed
Roadmap: step 3V items 6–8. Last part of the visual pass.

## Addition
1. **Motion trails** — cells leave short fading trails.
2. **Thrust tail** — a small tail/flagellum on the side opposite the cell's thrust.
3. **Light rays** — soft slanted shafts from the surface, strongest at noon,
   fading with depth, gently drifting.
4. **Drifting particles** — small specks in two depth layers, slowly drifting,
   for a sense of water and scale.
5. **Bloom + vignette** — scene rendered to a texture, bright areas glow, edges
   darken slightly. ImGui is drawn after, unaffected.
6. **Every effect has its own checkbox** in an "effects" section, and its cost
   shows in the profiler (render time).

## Decisions (agreed: all recommended options)
1. **Trails**
   (a) **world-space trail texture**: each frame, fade it slightly and draw the
   cells into it; it pans/zooms with the world. One extra full-texture pass,
   independent of cell count ← recommended. Trails get slightly soft when zoomed
   far in (texture at 2× world resolution).
   (b) per-cell position history drawn as fading lines: crisp, but costs grow with
   cells × history length.
2. **Tail** — (a) **in the cell shader**: the quad is rotated to the thrust
   direction and widened; the shader draws the tail behind the body. No extra
   draw calls ← recommended. (b) separate line per cell on the CPU.
3. **Particles** — ~1500 specks, two parallax layers, drift + gentle bob,
   deterministic from a seed (no sim RNG used) ← recommended.
4. **Defaults** — all effects on, bloom subtle (glow only on the brightest
   cells), vignette light ← recommended.

## Gate tests (agreed)
| Test | Proves |
|------|--------|
| `Tail.QuadRotatesToThrust` | quad angle follows the thrust direction; idle cell = no tail |
| `Tail.QuadWideEnoughForTail` | widened quad still centred on the cell |
| `LightRays.StrongerAtNoonAndShallow` | ray intensity rises with sun, falls with depth, 0 at night |
| `Particles.StayInsideTheWorld` | drift wraps at the edges; never escape |
| `Particles.Deterministic` | same seed + time → same positions |
| `Assets.AllShadersExist` | every shader the renderer loads exists with `#version 330` |

## Manual checks
- [x] Trails and tails show which way cells are going at a glance.
- [x] Light rays + particles make it read as water; noon vs night clearly different.
- [x] Bloom/vignette look good, not overpowering; each checkbox toggles its effect.
- [x] 50k cells with everything on still holds ≥ 30 fps; profiler shows each effect's cost.

## Notes
- Bloom built, then removed at the user's request (post pass keeps only the vignette).
- Trails/bloom need render textures: resize them with the window.
- Effects are renderer-only — nothing touches the sim.
- Manual: 50k cells at 60 fps with all effects on.
