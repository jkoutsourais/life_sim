### life_sim perf — `c9fa294`

tick @ 16000 cells: **9.87 ms** · growth **N^1.50** · vs previous -2%

| system | 1000 cells | 4000 cells | 16000 cells | µs / 1k cells | growth | Δ vs prev |
|---|---:|---:|---:|---:|---:|---:|
| update_cell_light | 0.2 | 1.0 | 3.5 | 0.2 | 1.01 | -22% |
| update_grn | 149 | 1951 | 9781 | 611.3 | 1.51 | -2% |
| ↳ sense | 0.6 | 2.9 | 23.2 | 1.5 | 1.34 | -41% |
| ↳ weighted_sum | 98.0 | 1481 | 6321 | 395.1 | 1.50 | -15% |
| ↳ activate | 40.7 | 424 | 3245 | 202.8 | 1.58 ⚠ (was 1.20) | +46% |
| ↳ swap | 8.7 | 36.9 | 143 | 9.0 | 1.01 | -41% |
| apply_energy_upkeep | 0.4 | 2.4 | 6.9 | 0.4 | 1.04 | -46% |
| update_physics | 1.4 | 8.6 | 53.9 | 3.4 | 1.31 | -12% |
| resolve_world_bounds | 1.0 | 3.8 | 17.1 | 1.1 | 1.04 | -58% |
| remove_dead_cells | 0.3 | 2.0 | 5.1 | 0.3 | 1.03 | -53% |

Median µs per tick. growth ≈1 linear, ≈2 quadratic. Δ is at the largest size; CI timings jitter ±10–20%. ⚠ = growth rose by more than 0.3 — a real complexity change.

![history](charts/history.png)

![scaling](charts/scaling.png)
