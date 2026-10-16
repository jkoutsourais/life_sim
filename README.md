### life_sim perf — `66edd64`

tick @ 128000 cells: **730.61 ms** · growth **N^1.62** · vs previous +1513%

| system | 1000 cells | 4000 cells | 16000 cells | 64000 cells | 128000 cells | µs / 1k cells | growth | Δ vs prev |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| build_spatial_hash | 57.9 | 600 | 5245 | 84263 | 312214 | 2439.2 | 1.77 | — |
| update_cell_light | 25.5 | 94.8 | 459 | 3119 | 7363 | 57.5 | 1.18 | +19183% |
| update_grn | 144 | 596 | 3847 | 18616 | 37343 | 291.7 | 1.17 | -9% |
| ↳ sense | 1.2 | 8.9 | 52.7 | 254 | 496 | 3.9 | 1.24 | -30% |
| ↳ weighted_sum | 55.8 | 226 | 1410 | 6004 | 12006 | 93.8 | 1.13 | +11% |
| ↳ activate | 72.0 | 297 | 2122 | 11331 | 22809 | 178.2 | 1.22 | -16% |
| ↳ swap | 14.8 | 59.6 | 244 | 1008 | 2011 | 15.7 | 1.01 | -7% |
| apply_photosynthesis | 1.6 | 18.6 | 73.6 | 537 | 1173 | 9.2 | 1.34 | -33% |
| update_physics | 60.1 | 622 | 5819 | 100877 | 371169 | 2899.8 | 1.80 ⚠ (was 1.16) | +31865% |
| apply_energy_upkeep | 2.6 | 19.2 | 115 | 417 | 829 | 6.5 | 1.18 | -16% |
| apply_division | 0.0 | 0.0 | 0.2 | 0.3 | 0.3 | 0.0 | 0.50 | -6% |
| resolve_world_bounds | 2.2 | 8.4 | 32.2 | 122 | 250 | 2.0 | 0.97 | -44% |
| remove_dead_cells | 0.4 | 1.4 | 6.4 | 22.3 | 44.5 | 0.3 | 0.97 | -7% |

Median µs per tick. growth ≈1 linear, ≈2 quadratic. Δ is at the largest size both runs measured; CI timings jitter ±10–20%. ⚠ = growth rose by more than 0.3 — a real complexity change.

![history](charts/history.png)

![scaling](charts/scaling.png)
