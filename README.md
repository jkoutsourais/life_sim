### life_sim perf — `ccd3772`

tick @ 128000 cells: **98.60 ms** · growth **N^1.18** · vs previous -87%

| system | 1000 cells | 4000 cells | 16000 cells | 64000 cells | 128000 cells | µs / 1k cells | growth | Δ vs prev |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| build_spatial_hash | 5.9 | 22.3 | 94.0 | 379 | 845 | 6.6 | 1.02 | -100% |
| compute_crowding | 79.8 | 514 | 2084 | 9376 | 20753 | 162.1 | 1.13 | — |
| update_cell_light | 18.8 | 91.2 | 361 | 1488 | 3220 | 25.2 | 1.05 | -56% |
| update_grn | 121 | 508 | 3059 | 22240 | 46154 | 360.6 | 1.26 | +24% |
| ↳ sense | 0.8 | 4.5 | 29.5 | 349 | 899 | 7.0 | 1.47 | +81% |
| ↳ weighted_sum | 49.8 | 207 | 1328 | 6818 | 14778 | 115.5 | 1.19 | +23% |
| ↳ activate | 56.0 | 236 | 1466 | 14138 | 28660 | 223.9 | 1.33 | +26% |
| ↳ swap | 14.2 | 57.7 | 229 | 910 | 1860 | 14.5 | 1.00 | -8% |
| apply_photosynthesis | 1.4 | 6.2 | 63.6 | 696 | 1715 | 13.4 | 1.52 | +46% |
| update_physics | 85.3 | 552 | 2300 | 11022 | 24177 | 188.9 | 1.15 | -93% |
| apply_energy_upkeep | 1.8 | 9.5 | 86.5 | 578 | 1230 | 9.6 | 1.38 | +48% |
| apply_division | 0.0 | 0.0 | 0.2 | 0.3 | 0.4 | 0.0 | 0.63 | +48% |
| resolve_world_bounds | 2.6 | 9.5 | 32.5 | 124 | 240 | 1.9 | 0.93 | -4% |
| remove_dead_cells | 0.6 | 2.5 | 10.0 | 39.4 | 76.6 | 0.6 | 0.99 | +72% |

Median µs per tick. growth ≈1 linear, ≈2 quadratic. Δ is at the largest size both runs measured; CI timings jitter ±10–20%.

![history](charts/history.png)

![scaling](charts/scaling.png)
