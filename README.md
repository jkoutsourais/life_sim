### life_sim perf — `148ec74`

tick @ 16000 cells: **10.09 ms** · growth **N^1.29** · vs previous -0%

| system | 1000 cells | 4000 cells | 16000 cells | µs / 1k cells | growth | Δ vs prev |
|---|---:|---:|---:|---:|---:|---:|
| update_cell_light | 0.3 | 1.2 | 4.4 | 0.3 | 0.97 | -1% |
| update_grn | 276 | 2047 | 9960 | 622.5 | 1.29 | -0% |
| ↳ sense | 0.9 | 6.4 | 39.3 | 2.5 | 1.36 | -5% |
| ↳ weighted_sum | 178 | 1567 | 7445 | 465.3 | 1.35 | +1% |
| ↳ activate | 80.4 | 411 | 2222 | 138.8 | 1.20 | -6% |
| ↳ swap | 14.9 | 59.4 | 244 | 15.3 | 1.01 | -0% |
| apply_energy_upkeep | 0.8 | 3.3 | 12.9 | 0.8 | 1.01 | +1% |
| update_physics | 2.5 | 13.4 | 61.1 | 3.8 | 1.15 | -11% |
| resolve_world_bounds | 1.7 | 7.4 | 40.3 | 2.5 | 1.15 | -3% |
| remove_dead_cells | 0.4 | 2.5 | 10.8 | 0.7 | 1.15 | +49% |

Median µs per tick. growth ≈1 linear, ≈2 quadratic. Δ is at the largest size; CI timings jitter ±10–20%.

![history](charts/history.png)

![scaling](charts/scaling.png)
