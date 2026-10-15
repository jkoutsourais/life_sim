### life_sim perf — `8d9b0bb`

tick @ 128000 cells: **39.70 ms** · growth **N^1.16** · vs previous -4%

| system | 1000 cells | 4000 cells | 16000 cells | 64000 cells | 128000 cells | µs / 1k cells | growth | Δ vs prev |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| update_cell_light | 0.3 | 1.1 | 4.3 | 18.2 | 36.9 | 0.3 | 0.99 | -4% |
| update_grn | 147 | 590 | 2561 | 18010 | 36720 | 286.9 | 1.16 | -3% |
| ↳ sense | 0.9 | 6.8 | 35.5 | 187 | 415 | 3.2 | 1.25 | -23% |
| ↳ weighted_sum | 51.1 | 204 | 972 | 5668 | 11518 | 90.0 | 1.13 | -2% |
| ↳ activate | 79.4 | 310 | 1297 | 11145 | 22820 | 178.3 | 1.19 | -3% |
| ↳ swap | 14.9 | 59.5 | 239 | 994 | 1972 | 15.4 | 1.01 | -1% |
| apply_photosynthesis | 1.7 | 11.7 | 52.0 | 292 | 806 | 6.3 | 1.24 | -31% |
| update_physics | 4.0 | 15.7 | 66.3 | 391 | 909 | 7.1 | 1.12 | -9% |
| apply_energy_upkeep | 2.2 | 14.7 | 40.7 | 362 | 744 | 5.8 | 1.19 | -8% |
| apply_division | 0.0 | 0.0 | 0.1 | 0.3 | 0.5 | 0.0 | 0.54 | +4% |
| resolve_world_bounds | 1.7 | 7.5 | 38.3 | 190 | 387 | 3.0 | 1.13 | +0% |
| remove_dead_cells | 0.4 | 1.4 | 5.8 | 23.5 | 43.8 | 0.3 | 0.97 | -9% |

Median µs per tick. growth ≈1 linear, ≈2 quadratic. Δ is at the largest size both runs measured; CI timings jitter ±10–20%.

![history](charts/history.png)

![scaling](charts/scaling.png)
