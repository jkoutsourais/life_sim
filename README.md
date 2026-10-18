### life_sim perf — `b2a6d12`

tick @ 128000 cells: **126.58 ms** · growth **N^1.13** · vs previous +25%

| system | 1000 cells | 4000 cells | 16000 cells | 64000 cells | 128000 cells | µs / 1k cells | growth | Δ vs prev |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| build_spatial_hash | 4.2 | 18.4 | 73.6 | 297 | 684 | 5.3 | 1.04 | -11% |
| compute_crowding | 85.7 | 393 | 1655 | 6697 | 15307 | 119.6 | 1.06 | -21% |
| update_cell_light | 16.6 | 70.4 | 285 | 1160 | 2558 | 20.0 | 1.03 | -12% |
| update_grn | 80.4 | 431 | 1816 | 17735 | 38014 | 297.0 | 1.28 | +7% |
| ↳ sense | 0.9 | 6.7 | 55.7 | 318 | 1426 | 11.1 | 1.48 | +100% |
| ↳ weighted_sum | 31.5 | 193 | 815 | 8563 | 17956 | 140.3 | 1.32 | +78% |
| ↳ activate | 37.4 | 186 | 755 | 7723 | 15807 | 123.5 | 1.27 | -32% |
| ↳ swap | 10.3 | 42.8 | 181 | 1078 | 2677 | 20.9 | 1.15 | +60% |
| apply_photosynthesis | 19.5 | 87.4 | 366 | 3152 | 9373 | 73.2 | 1.27 | +2% |
| apply_feeding | 152 | 695 | 2881 | 12461 | 31270 | 244.3 | 1.08 | — |
| update_physics | 99.8 | 433 | 1854 | 7231 | 16866 | 131.8 | 1.05 | -24% |
| update_fields | 16.5 | 65.3 | 265 | 1622 | 3283 | 25.6 | 1.10 | -4% |
| apply_energy_upkeep | 26.6 | 101 | 392 | 2981 | 8605 | 67.2 | 1.19 | +25% |
| apply_division | 0.0 | 0.1 | 0.2 | 0.6 | 0.5 | 0.0 | 0.61 | -36% |
| apply_mating | 0.0 | 0.0 | 0.0 | 0.0 | 0.2 | 0.0 | 0.31 ⚠ (was -0.06) | +830% |
| resolve_world_bounds | 1.8 | 5.8 | 20.8 | 94.0 | 171 | 1.3 | 0.96 | -29% |
| remove_dead_cells | 0.3 | 5.5 | 22.9 | 126 | 279 | 2.2 | 1.34 ⚠ (was 0.99) | +293% |

Median µs per tick. growth ≈1 linear, ≈2 quadratic. Δ is at the largest size both runs measured; CI timings jitter ±10–20%. ⚠ = growth rose by more than 0.3 — a real complexity change.

![history](charts/history.png)

![scaling](charts/scaling.png)
