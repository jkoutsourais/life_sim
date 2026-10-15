### life_sim perf — `e01b9e2`

tick @ 16000 cells: **9.21 ms** · growth **N^1.30** · vs previous -7%

| system | 1000 cells | 4000 cells | 16000 cells | µs / 1k cells | growth | Δ vs prev |
|---|---:|---:|---:|---:|---:|---:|
| update_cell_light | 0.3 | 1.0 | 4.3 | 0.3 | 1.00 | +24% |
| update_grn | 241 | 1683 | 9081 | 567.5 | 1.31 | -7% |
| ↳ sense | 0.8 | 4.9 | 34.4 | 2.2 | 1.35 | +48% |
| ↳ weighted_sum | 159 | 1325 | 6834 | 427.1 | 1.36 | +8% |
| ↳ activate | 67.3 | 296 | 1987 | 124.2 | 1.22 | -39% |
| ↳ swap | 13.6 | 54.0 | 218 | 13.6 | 1.00 | +52% |
| update_physics | 3.7 | 15.6 | 67.3 | 4.2 | 1.04 | +25% |
| apply_energy_upkeep | 0.7 | 2.6 | 10.7 | 0.7 | 0.98 | +55% |
| resolve_world_bounds | 2.0 | 8.3 | 40.1 | 2.5 | 1.09 | +135% |
| remove_dead_cells | 0.6 | 2.6 | 9.5 | 0.6 | 0.99 | +87% |

Median µs per tick. growth ≈1 linear, ≈2 quadratic. Δ is at the largest size; CI timings jitter ±10–20%.

![history](charts/history.png)

![scaling](charts/scaling.png)
