### life_sim perf — `149a772`

tick @ 128000 cells: **100.98 ms** · growth **N^1.15** · vs previous +7%

| system | 1000 cells | 4000 cells | 16000 cells | 64000 cells | 128000 cells | µs / 1k cells | growth | Δ vs prev |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| build_spatial_hash | 5.3 | 20.2 | 85.2 | 368 | 772 | 6.0 | 1.03 | -30% |
| compute_crowding | 77.2 | 467 | 1953 | 8844 | 19325 | 151.0 | 1.12 | -15% |
| update_cell_light | 18.4 | 82.5 | 327 | 1360 | 2920 | 22.8 | 1.04 | -20% |
| update_grn | 111 | 462 | 2081 | 17504 | 35679 | 278.7 | 1.22 | -1% |
| ↳ sense | 0.8 | 4.1 | 26.1 | 237 | 713 | 5.6 | 1.42 | +41% |
| ↳ weighted_sum | 44.8 | 178 | 885 | 4993 | 10085 | 78.8 | 1.14 | -13% |
| ↳ activate | 52.4 | 225 | 965 | 11402 | 23205 | 181.3 | 1.29 | +5% |
| ↳ swap | 12.8 | 51.6 | 208 | 844 | 1674 | 13.1 | 1.00 | -14% |
| apply_photosynthesis | 24.4 | 97.2 | 484 | 3733 | 9222 | 72.0 | 1.24 | +751% |
| update_physics | 84.0 | 503 | 2136 | 10150 | 22238 | 173.7 | 1.14 | -15% |
| update_fields | 18.2 | 71.7 | 303 | 1557 | 3420 | 26.7 | 1.08 | +22% |
| apply_energy_upkeep | 31.2 | 119 | 484 | 2518 | 6862 | 53.6 | 1.10 | +730% |
| apply_division | 0.0 | 0.0 | 0.1 | 0.6 | 0.8 | 0.0 | 0.76 | +62% |
| apply_mating | 0.0 | 0.0 | 0.0 | 0.0 | 0.0 | 0.0 | -0.06 | -50% |
| resolve_world_bounds | 2.1 | 8.6 | 27.4 | 96.2 | 241 | 1.9 | 0.95 | +29% |
| remove_dead_cells | 0.6 | 2.2 | 8.7 | 35.4 | 71.0 | 0.6 | 0.99 | +63% |

Median µs per tick. growth ≈1 linear, ≈2 quadratic. Δ is at the largest size both runs measured; CI timings jitter ±10–20%.

![history](charts/history.png)

![scaling](charts/scaling.png)
