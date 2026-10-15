### life_sim perf — `36aedb8`

tick @ 128000 cells: **41.57 ms** · growth **N^1.18** · vs previous +5%

| system | 1000 cells | 4000 cells | 16000 cells | 64000 cells | 128000 cells | µs / 1k cells | growth | Δ vs prev |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| update_cell_light | 0.3 | 1.1 | 4.4 | 19.5 | 38.5 | 0.3 | 1.01 | +7% |
| update_grn | 141 | 561 | 3442 | 19022 | 37975 | 296.7 | 1.18 | +2% |
| ↳ sense | 0.9 | 6.6 | 42.9 | 250 | 536 | 4.2 | 1.32 | +26% |
| ↳ weighted_sum | 51.7 | 206 | 1319 | 6145 | 12194 | 95.3 | 1.15 | +6% |
| ↳ activate | 73.3 | 280 | 1833 | 11581 | 23106 | 180.5 | 1.22 | +0% |
| ↳ swap | 15.1 | 60.1 | 244 | 1023 | 2042 | 16.0 | 1.01 | +0% |
| apply_photosynthesis | 1.8 | 13.3 | 68.3 | 597 | 1203 | 9.4 | 1.35 | +18% |
| update_physics | 4.1 | 15.9 | 73.5 | 513 | 1030 | 8.0 | 1.16 | +15% |
| apply_energy_upkeep | 2.1 | 9.7 | 98.1 | 430 | 860 | 6.7 | 1.27 | +724% |
| apply_division | 0.0 | 0.0 | 0.1 | 0.2 | 0.3 | 0.0 | 0.43 | — |
| resolve_world_bounds | 1.7 | 7.6 | 39.5 | 187 | 388 | 3.0 | 1.13 | -0% |
| remove_dead_cells | 0.4 | 1.4 | 6.3 | 26.8 | 46.2 | 0.4 | 1.00 | -6% |

Median µs per tick. growth ≈1 linear, ≈2 quadratic. Δ is at the largest size both runs measured; CI timings jitter ±10–20%.

![history](charts/history.png)

![scaling](charts/scaling.png)
