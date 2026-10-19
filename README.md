### life_sim perf — `2c94a5d`

tick @ 128000 cells: **141.92 ms** · growth **N^1.11** · vs previous +12%

| system | 1000 cells | 4000 cells | 16000 cells | 64000 cells | 128000 cells | µs / 1k cells | growth | Δ vs prev |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| build_spatial_hash | 5.7 | 22.1 | 93.1 | 422 | 1055 | 8.2 | 1.07 | +54% |
| compute_crowding | 101 | 479 | 1990 | 9862 | 20340 | 158.9 | 1.09 | +33% |
| update_cell_light | 21.9 | 91.5 | 369 | 1640 | 3493 | 27.3 | 1.04 | +37% |
| update_grn | 137 | 568 | 2531 | 17314 | 34706 | 271.1 | 1.16 | -9% |
| ↳ sense | 1.2 | 7.9 | 36.1 | 201 | 477 | 3.7 | 1.22 | -67% |
| ↳ weighted_sum | 54.0 | 216 | 1136 | 5640 | 11312 | 88.4 | 1.12 | -37% |
| ↳ activate | 67.4 | 286 | 1126 | 10454 | 20959 | 163.7 | 1.21 | +33% |
| ↳ swap | 14.0 | 58.1 | 230 | 965 | 1890 | 14.8 | 1.01 | -29% |
| apply_photosynthesis | 30.7 | 126 | 673 | 3819 | 9036 | 70.6 | 1.18 | -4% |
| apply_feeding | 183 | 875 | 3759 | 19144 | 40894 | 319.5 | 1.11 | +31% |
| update_physics | 110 | 519 | 2200 | 10902 | 22459 | 175.5 | 1.10 | +33% |
| update_fields | 23.2 | 89.5 | 377 | 1846 | 3595 | 28.1 | 1.05 | +10% |
| apply_energy_upkeep | 39.4 | 146 | 663 | 2952 | 6238 | 48.7 | 1.05 | -28% |
| apply_division | 0.0 | 0.1 | 0.2 | 0.4 | 0.4 | 0.0 | 0.53 | -29% |
| apply_mating | 0.0 | 0.0 | 0.0 | 0.0 | 0.1 | 0.0 | 0.13 | -68% |
| resolve_world_bounds | 2.6 | 7.7 | 24.9 | 89.2 | 195 | 1.5 | 0.89 | +14% |
| remove_dead_cells | 0.4 | 3.4 | 15.5 | 77.6 | 163 | 1.3 | 1.22 | -41% |

Median µs per tick. growth ≈1 linear, ≈2 quadratic. Δ is at the largest size both runs measured; CI timings jitter ±10–20%.

![history](charts/history.png)

![scaling](charts/scaling.png)
