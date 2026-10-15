### life_sim perf — `190f25a`

tick @ 128000 cells: **45.28 ms** · growth **N^1.20** · vs previous +14%

| system | 1000 cells | 4000 cells | 16000 cells | 64000 cells | 128000 cells | µs / 1k cells | growth | Δ vs prev |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| update_cell_light | 0.3 | 1.2 | 4.8 | 19.6 | 38.2 | 0.3 | 0.99 | +3% |
| update_grn | 143 | 579 | 3738 | 20214 | 40847 | 319.1 | 1.19 | +11% |
| ↳ sense | 0.9 | 3.9 | 28.1 | 262 | 708 | 5.5 | 1.41 | +71% |
| ↳ weighted_sum | 53.1 | 208 | 1297 | 5391 | 10853 | 84.8 | 1.12 | -6% |
| ↳ activate | 72.3 | 292 | 2137 | 13456 | 27088 | 211.6 | 1.26 | +19% |
| ↳ swap | 16.7 | 67.2 | 267 | 1088 | 2171 | 17.0 | 1.00 | +10% |
| apply_photosynthesis | 1.6 | 8.3 | 65.4 | 703 | 1758 | 13.7 | 1.47 | +118% |
| update_physics | 4.5 | 17.7 | 76.7 | 547 | 1161 | 9.1 | 1.16 | +28% |
| apply_energy_upkeep | 2.1 | 11.6 | 66.8 | 472 | 983 | 7.7 | 1.28 | +32% |
| apply_division | 0.0 | 0.1 | 0.2 | 0.3 | 0.3 | 0.0 | 0.47 | -31% |
| resolve_world_bounds | 1.5 | 7.0 | 38.6 | 202 | 450 | 3.5 | 1.18 | +16% |
| remove_dead_cells | 0.5 | 1.6 | 6.9 | 24.7 | 47.7 | 0.4 | 0.97 | +9% |

Median µs per tick. growth ≈1 linear, ≈2 quadratic. Δ is at the largest size both runs measured; CI timings jitter ±10–20%.

![history](charts/history.png)

![scaling](charts/scaling.png)
