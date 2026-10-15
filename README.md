### life_sim perf — `a1c1730`

tick @ 16000 cells: **10.29 ms** · growth **N^1.31** · vs previous +12%

| system | 1000 cells | 4000 cells | 16000 cells | µs / 1k cells | growth | Δ vs prev |
|---|---:|---:|---:|---:|---:|---:|
| update_cell_light | 0.3 | 1.1 | 4.5 | 0.3 | 0.98 | +5% |
| update_grn | 261 | 2115 | 10064 | 629.0 | 1.32 | +11% |
| ↳ sense | 0.9 | 5.6 | 43.3 | 2.7 | 1.40 | +26% |
| ↳ weighted_sum | 171 | 1672 | 7267 | 454.2 | 1.35 | +6% |
| ↳ activate | 73.4 | 381 | 2496 | 156.0 | 1.27 | +26% |
| ↳ swap | 14.4 | 62.9 | 239 | 14.9 | 1.01 | +9% |
| apply_photosynthesis | 1.5 | 14.9 | 70.1 | 4.4 | 1.39 | — |
| update_physics | 4.0 | 17.4 | 80.5 | 5.0 | 1.08 | +20% |
| apply_energy_upkeep | 0.8 | 2.9 | 11.7 | 0.7 | 0.98 | +10% |
| resolve_world_bounds | 1.6 | 7.7 | 45.4 | 2.8 | 1.21 | +13% |
| remove_dead_cells | 0.4 | 1.8 | 6.3 | 0.4 | 0.99 | -34% |

Median µs per tick. growth ≈1 linear, ≈2 quadratic. Δ is at the largest size; CI timings jitter ±10–20%.

![history](charts/history.png)

![scaling](charts/scaling.png)
