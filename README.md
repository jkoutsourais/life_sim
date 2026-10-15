### life_sim perf — `a027815`

tick @ 128000 cells: **39.55 ms** · growth **N^1.17** · vs previous -71% (at 16000 cells)

| system | 1000 cells | 4000 cells | 16000 cells | 64000 cells | 128000 cells | µs / 1k cells | growth | Δ vs prev |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| update_cell_light | 0.3 | 1.1 | 4.3 | 18.5 | 36.0 | 0.3 | 0.99 | -4% |
| update_grn | 141 | 571 | 2783 | 18159 | 37067 | 289.6 | 1.17 | -72% |
| ↳ sense | 0.9 | 5.7 | 36.2 | 212 | 426 | 3.3 | 1.28 | -17% |
| ↳ weighted_sum | 53.4 | 214 | 1195 | 5652 | 11496 | 89.8 | 1.12 | -84% |
| ↳ activate | 71.0 | 285 | 1299 | 11303 | 23082 | 180.3 | 1.22 | -48% |
| ↳ swap | 15.1 | 58.3 | 245 | 968 | 2040 | 15.9 | 1.01 | +3% |
| apply_photosynthesis | 1.6 | 11.0 | 51.9 | 344 | 1016 | 7.9 | 1.31 | -26% |
| update_physics | 4.0 | 15.7 | 67.9 | 440 | 899 | 7.0 | 1.13 | -16% |
| apply_energy_upkeep | 0.8 | 3.1 | 12.4 | 53.7 | 104 | 0.8 | 1.00 | +6% |
| resolve_world_bounds | 1.7 | 7.4 | 37.8 | 186 | 388 | 3.0 | 1.13 | -17% |
| remove_dead_cells | 0.4 | 1.6 | 9.9 | 25.2 | 49.3 | 0.4 | 0.98 | +56% |

Median µs per tick. growth ≈1 linear, ≈2 quadratic. Δ is at the largest size both runs measured; CI timings jitter ±10–20%.

![history](charts/history.png)

![scaling](charts/scaling.png)
