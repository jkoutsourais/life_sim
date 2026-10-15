### life_sim perf — `5d68012`

tick @ 128000 cells: **41.34 ms** · growth **N^1.17** · vs previous -1%

| system | 1000 cells | 4000 cells | 16000 cells | 64000 cells | 128000 cells | µs / 1k cells | growth | Δ vs prev |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| update_cell_light | 0.3 | 1.1 | 4.4 | 18.6 | 38.4 | 0.3 | 1.00 | -3% |
| update_grn | 150 | 600 | 4012 | 18807 | 37864 | 295.8 | 1.17 | -2% |
| ↳ sense | 0.9 | 6.8 | 39.9 | 223 | 541 | 4.2 | 1.30 | +7% |
| ↳ weighted_sum | 51.6 | 210 | 1456 | 5809 | 11776 | 92.0 | 1.14 | -3% |
| ↳ activate | 81.9 | 318 | 2254 | 11766 | 23544 | 183.9 | 1.20 | -1% |
| ↳ swap | 14.7 | 59.2 | 243 | 994 | 1990 | 15.5 | 1.01 | -0% |
| apply_photosynthesis | 2.4 | 10.8 | 66.4 | 526 | 1174 | 9.2 | 1.31 | +3% |
| update_physics | 4.0 | 15.8 | 72.0 | 482 | 999 | 7.8 | 1.16 | -2% |
| apply_energy_upkeep | 2.2 | 13.6 | 45.4 | 399 | 809 | 6.3 | 1.21 | -6% |
| apply_division | 0.0 | 0.0 | 0.2 | 0.2 | 0.4 | 0.0 | 0.52 | +127% |
| resolve_world_bounds | 1.8 | 7.5 | 38.7 | 192 | 385 | 3.0 | 1.12 | -2% |
| remove_dead_cells | 0.4 | 1.4 | 6.4 | 24.5 | 48.0 | 0.4 | 0.99 | -4% |

Median µs per tick. growth ≈1 linear, ≈2 quadratic. Δ is at the largest size both runs measured; CI timings jitter ±10–20%.

![history](charts/history.png)

![scaling](charts/scaling.png)
