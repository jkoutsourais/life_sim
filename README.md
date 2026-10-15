### life_sim perf — `c8cacd5`

tick @ 128000 cells: **41.96 ms** · growth **N^1.17** · vs previous +1%

| system | 1000 cells | 4000 cells | 16000 cells | 64000 cells | 128000 cells | µs / 1k cells | growth | Δ vs prev |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| update_cell_light | 0.3 | 1.1 | 4.4 | 19.0 | 39.5 | 0.3 | 1.01 | +3% |
| update_grn | 148 | 600 | 3110 | 19248 | 38444 | 300.3 | 1.17 | +1% |
| ↳ sense | 0.9 | 6.9 | 39.4 | 220 | 503 | 3.9 | 1.29 | -6% |
| ↳ weighted_sum | 51.6 | 206 | 1368 | 6073 | 12080 | 94.4 | 1.15 | -1% |
| ↳ activate | 80.4 | 320 | 1467 | 11944 | 23852 | 186.3 | 1.20 | +3% |
| ↳ swap | 14.7 | 59.6 | 238 | 1000 | 1992 | 15.6 | 1.01 | -2% |
| apply_photosynthesis | 1.9 | 12.2 | 58.2 | 407 | 1141 | 8.9 | 1.30 | -5% |
| update_physics | 4.0 | 15.8 | 71.3 | 464 | 1020 | 8.0 | 1.15 | -1% |
| apply_energy_upkeep | 2.2 | 15.1 | 41.2 | 422 | 857 | 6.7 | 1.22 | -0% |
| apply_division | 0.0 | 0.0 | 0.2 | 0.2 | 0.2 | 0.0 | 0.41 | -32% |
| resolve_world_bounds | 1.8 | 7.5 | 38.0 | 188 | 394 | 3.1 | 1.13 | +2% |
| remove_dead_cells | 0.4 | 1.4 | 6.3 | 27.0 | 50.2 | 0.4 | 1.01 | +9% |

Median µs per tick. growth ≈1 linear, ≈2 quadratic. Δ is at the largest size both runs measured; CI timings jitter ±10–20%.

![history](charts/history.png)

![scaling](charts/scaling.png)
