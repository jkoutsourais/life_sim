### life_sim perf — `1c70a54`

tick @ 128000 cells: **117.47 ms** · growth **N^1.11** · vs previous -17%

| system | 1000 cells | 4000 cells | 16000 cells | 64000 cells | 128000 cells | µs / 1k cells | growth | Δ vs prev |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| build_spatial_hash | 4.3 | 16.7 | 65.7 | 270 | 567 | 4.4 | 1.00 | -46% |
| compute_crowding | 95.0 | 447 | 1743 | 7530 | 16284 | 127.2 | 1.05 | -20% |
| update_cell_light | 16.5 | 71.1 | 265 | 1092 | 2285 | 17.9 | 1.01 | -35% |
| update_grn | 78.0 | 332 | 1594 | 16071 | 32844 | 256.6 | 1.28 | -5% |
| ↳ sense | 0.6 | 2.7 | 12.2 | 84.1 | 207 | 1.6 | 1.20 | -57% |
| ↳ weighted_sum | 32.8 | 127 | 763 | 3961 | 7941 | 62.0 | 1.16 | -30% |
| ↳ activate | 35.3 | 163 | 665 | 11369 | 23464 | 183.3 | 1.38 | +12% |
| ↳ swap | 9.0 | 36.4 | 148 | 611 | 1166 | 9.1 | 1.01 | -38% |
| apply_photosynthesis | 17.7 | 73.3 | 318 | 2764 | 5542 | 43.3 | 1.21 | -39% |
| apply_feeding | 192 | 872 | 3533 | 16213 | 34734 | 271.4 | 1.07 | -15% |
| update_physics | 102 | 482 | 1910 | 8250 | 17712 | 138.4 | 1.05 | -21% |
| update_fields | 13.9 | 51.8 | 215 | 1213 | 2562 | 20.0 | 1.09 | -29% |
| apply_energy_upkeep | 28.4 | 105 | 366 | 1628 | 4241 | 33.1 | 1.02 | -32% |
| apply_division | 0.0 | 0.0 | 0.1 | 0.3 | 0.4 | 0.0 | 0.59 | +7% |
| apply_mating | 0.0 | 0.0 | 0.0 | 0.1 | 0.1 | 0.0 | 0.38 | +133% |
| resolve_world_bounds | 1.9 | 5.8 | 18.6 | 81.7 | 114 | 0.9 | 0.87 | -42% |
| remove_dead_cells | 0.3 | 1.0 | 3.9 | 16.3 | 32.0 | 0.2 | 0.97 | -80% |

Median µs per tick. growth ≈1 linear, ≈2 quadratic. Δ is at the largest size both runs measured; CI timings jitter ±10–20%.

![history](charts/history.png)

![scaling](charts/scaling.png)
