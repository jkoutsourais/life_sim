### life_sim perf — `57704b1`

tick @ 16000 cells: **10.14 ms** · growth **N^1.31** · vs previous —

| system | 1000 cells | 4000 cells | 16000 cells | µs / 1k cells | growth | Δ vs prev |
|---|---:|---:|---:|---:|---:|---:|
| update_cell_light | 0.3 | 1.2 | 4.5 | 0.3 | 0.97 | — |
| update_grn | 262 | 2023 | 10007 | 625.4 | 1.31 | — |
| ↳ sense | 0.9 | 6.0 | 41.2 | 2.6 | 1.38 | — |
| ↳ weighted_sum | 166 | 1542 | 7349 | 459.3 | 1.37 | — |
| ↳ activate | 79.4 | 416 | 2360 | 147.5 | 1.22 | — |
| ↳ swap | 14.8 | 58.9 | 245 | 15.3 | 1.01 | — |
| apply_energy_upkeep | 0.8 | 3.3 | 12.8 | 0.8 | 1.00 | — |
| update_physics | 2.4 | 13.3 | 68.4 | 4.3 | 1.21 | — |
| resolve_world_bounds | 1.7 | 7.5 | 41.3 | 2.6 | 1.16 | — |
| remove_dead_cells | 0.4 | 2.4 | 7.3 | 0.5 | 1.03 | — |

Median µs per tick. growth ≈1 linear, ≈2 quadratic. Δ is at the largest size; CI timings jitter ±10–20%.

![history](charts/history.png)

![scaling](charts/scaling.png)
