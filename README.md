### life_sim perf — `85b91ba`

tick @ 128000 cells: **94.79 ms** · growth **N^1.13** · vs previous +14%

| system | 1000 cells | 4000 cells | 16000 cells | 64000 cells | 128000 cells | µs / 1k cells | growth | Δ vs prev |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| build_spatial_hash | 5.7 | 23.2 | 100 | 530 | 1104 | 8.6 | 1.09 | +53% |
| compute_crowding | 102 | 502 | 2127 | 10754 | 22705 | 177.4 | 1.11 | +20% |
| update_cell_light | 22.8 | 95.6 | 388 | 1750 | 3656 | 28.6 | 1.05 | +24% |
| update_grn | 143 | 595 | 2897 | 18067 | 36188 | 282.7 | 1.16 | +1% |
| ↳ sense | 1.2 | 9.4 | 42.8 | 237 | 506 | 4.0 | 1.23 | -28% |
| ↳ weighted_sum | 56.2 | 226 | 1212 | 5787 | 11558 | 90.3 | 1.12 | +17% |
| ↳ activate | 69.4 | 295 | 1387 | 11036 | 22157 | 173.1 | 1.21 | -5% |
| ↳ swap | 15.2 | 58.3 | 249 | 1007 | 1939 | 15.1 | 1.01 | +15% |
| apply_photosynthesis | 2.3 | 21.4 | 63.1 | 369 | 1084 | 8.5 | 1.21 | -24% |
| update_physics | 113 | 544 | 2349 | 12261 | 26115 | 204.0 | 1.12 | +18% |
| update_fields | 14.0 | 54.5 | 245 | 1321 | 2796 | 21.8 | 1.10 | — |
| apply_energy_upkeep | 2.6 | 19.4 | 90.1 | 407 | 826 | 6.5 | 1.17 | -9% |
| apply_division | 0.0 | 0.0 | 0.1 | 0.4 | 0.5 | 0.0 | 0.58 | +39% |
| apply_mating | 0.0 | 0.0 | 0.0 | 0.1 | 0.0 | 0.0 | 0.09 | +33% |
| resolve_world_bounds | 2.8 | 8.2 | 26.8 | 96.5 | 186 | 1.5 | 0.87 | +17% |
| remove_dead_cells | 0.4 | 1.4 | 5.2 | 21.0 | 43.5 | 0.3 | 0.99 | +15% |

Median µs per tick. growth ≈1 linear, ≈2 quadratic. Δ is at the largest size both runs measured; CI timings jitter ±10–20%.

![history](charts/history.png)

![scaling](charts/scaling.png)
