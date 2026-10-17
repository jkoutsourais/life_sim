### life_sim perf — `dc5c70a`

tick @ 128000 cells: **83.03 ms** · growth **N^1.16** · vs previous -16%

| system | 1000 cells | 4000 cells | 16000 cells | 64000 cells | 128000 cells | µs / 1k cells | growth | Δ vs prev |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| build_spatial_hash | 5.0 | 20.2 | 86.2 | 368 | 720 | 5.6 | 1.03 | -15% |
| compute_crowding | 72.7 | 468 | 1959 | 8983 | 18993 | 148.4 | 1.13 | -8% |
| update_cell_light | 17.4 | 81.8 | 328 | 1359 | 2958 | 23.1 | 1.05 | -8% |
| update_grn | 115 | 480 | 2316 | 17449 | 35671 | 278.7 | 1.21 | -23% |
| ↳ sense | 0.8 | 4.4 | 25.1 | 252 | 705 | 5.5 | 1.42 | -22% |
| ↳ weighted_sum | 44.7 | 180 | 943 | 4903 | 9877 | 77.2 | 1.13 | -33% |
| ↳ activate | 56.0 | 240 | 1148 | 11460 | 23395 | 182.8 | 1.28 | -18% |
| ↳ swap | 12.9 | 51.9 | 209 | 843 | 1686 | 13.2 | 1.01 | -9% |
| apply_photosynthesis | 1.3 | 6.2 | 38.5 | 451 | 1433 | 11.2 | 1.46 | -16% |
| update_physics | 77.6 | 508 | 2165 | 10268 | 22062 | 172.4 | 1.15 | -9% |
| apply_energy_upkeep | 1.7 | 9.3 | 51.2 | 427 | 908 | 7.1 | 1.31 | -26% |
| apply_division | 0.0 | 0.1 | 0.1 | 0.3 | 0.4 | 0.0 | 0.48 | -16% |
| apply_mating | 0.0 | 0.0 | 0.0 | 0.0 | 0.0 | 0.0 | 0.00 | — |
| resolve_world_bounds | 2.0 | 7.6 | 24.1 | 85.5 | 159 | 1.2 | 0.90 | -34% |
| remove_dead_cells | 0.3 | 1.2 | 5.4 | 19.4 | 37.9 | 0.3 | 0.98 | -51% |

Median µs per tick. growth ≈1 linear, ≈2 quadratic. Δ is at the largest size both runs measured; CI timings jitter ±10–20%.

![history](charts/history.png)

![scaling](charts/scaling.png)
