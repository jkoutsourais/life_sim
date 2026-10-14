# Step 1 Build Plan — Genome + GRN (cell decides how it moves)

Ordered, file-by-file plan with a **Verify** at each stage so you never build three
things before testing one. Defaults are suggestions to keep momentum; override freely.

**Progress:** Phases A–D complete (genome, lifecycle, GRN tick, motility → motion).
Gate 00 replaced Verlet with overdamped motion, made init sparse, and covered
Phase E (determinism, birth-reset) with tests. Next: Phase F (inspector), then
movement energy cost.

Current constants (from `backend/src/sim/genome.h`, after [Gate 00](gates/00-foundation.md)):
- `max_genome_size = 40`, in fixed blocks so nothing shifts when a sense/channel is added:
  - Inputs 0–7: `LIGHT=0, ENERGY=1, DEPTH=2`; 3–7 reserved (clamped at 0)
  - Outputs 8–23 (**antagonistic motility pairs**): `MOTILITY_X=8, MOTILITY_X_NEG=9, MOTILITY_Y=10, MOTILITY_Y_NEG=11, PHOTOSYNTHESIS=12, DIVIDE=13, MATE=14, RESPIRATION=15, PHAGOCYTOSIS=16`; 17–23 reserved (inactive)
  - `POS_ID` 24–27 (ROADMAP §3.12) — reserved, dormant until step 11
  - Free internal 28–39 — 2 active at birth, the rest switchable by evolution

---

## Phase A — Define the network's shape and the `Genome` type ✅ DONE

**A1. Constants** (already in `genome.h`).
- `max_genome_size = 32`, slot layout as above so `role` is implicit (no per-cell role field needed).
- Reserve the `POS_ID_*` block in the internal pool now (see header note); dormant in step 1.

**A2. The `Genome` struct** (done — for reference). Members:
- `W` — `Eigen::Matrix<float, max_genome_size, max_genome_size>` (convention: `W(i,j)` = arrow from `j` into `i`).
- `bias` — `std::array<float, max_genome_size>`.
- `tau` — `std::array<float, max_genome_size>` (**per-gene** time constant, heritable; floored at `dt`).
- `conn_active` — `std::bitset<max_genome_size * max_genome_size>` (one bit per `W(i,j)`; init all-true).
- `node_active` — `std::bitset<max_genome_size>` (one bit per gene; init all-true).
- `gene_id` — `std::array<uint32_t, max_genome_size>` (carry it; dormant until division/crossover).

**Verify:** compiles; `Genome` is a plain copyable value type (~few KB).

---

## Phase B — Put genome + expression into the cell and its lifecycle ✅ DONE

**B1. Add to `SimState` (`sim_state.h`):**
- `std::vector<Genome> genome;`
- `std::vector<std::array<float, max_genome_size>> expr, expr_next;` (kept **separate** from genome on purpose).
- Recommended: `std::vector<uint64_t> cell_id;` (stable id for the inspector + invariant #7).

**Verify:** compiles; `EigenMapState` untouched (genome does not belong there).

**B2. Initialize in `init_cells` (`systems.cpp`).** Per cell:
- Fill `W` with small randoms (≈ −1…+1); for step 1 leave it dense (all active).
- `bias` small random (≈ −0.5…+0.5).
- `tau` per gene in a sane range (e.g. a few × `dt`), **floored at `dt`**.
- `node_active`/`conn_active` all true; assign `gene_id` from a counter.
- `expr` and `expr_next` all zero.

**Verify:** print one cell's `W` and confirm small randoms.

**B3. Extend `remove_cell` (`systems.cpp`, swap-and-pop block).** Add `genome`, `expr`,
`expr_next` (and `cell_id`) to **both** the swap and the `pop_back` sections, alongside
the existing arrays.

**Verify:** run as-is (cells still starve and die); no crash, count drops cleanly.

---

## Phase C — The GRN tick (the core) ✅ DONE

> **As built:** matvec via `Eigen::Map` (`total = W * expr + bias`); sigmoid scaled by a
> **cached** `inv_sqrt_fan_in` per gene (computed once in `make_genome`, not per tick);
> per-gene `tau` leak; double-buffer flip per cell. Inputs re-sensed at the top each tick.

**C1. Write `update_grn(SimState&, params)` in `systems.cpp` (declare in `systems.h`).**
Per cell, in this order:
1. **Clamp inputs** into `expr` at input slots, normalized to ~0..1:
   - `expr[LIGHT]  = current_sun_intensity[i]`
   - `expr[ENERGY] = clamp(energy[i] / ENERGY_SCALE, 0, 1)`
   - `expr[POS_X]  = x[i] / world_width`
   - `expr[POS_Y]  = y[i] / world_height`
2. **Weighted sum** for every non-input slot: `total = W * expr_vector + bias`
   (Eigen matvec gives all rows at once; ignore the input rows).
3. **Squash:** `target = sigmoid(total)` per non-input slot.
4. **Leak:** `expr_next[g] = expr[g] + (dt / tau[g]) * (target[g] − expr[g])` for non-input
   slots (**per-gene `tau`**); copy inputs straight across.
5. **Swap** `expr` and `expr_next`.

**Verify:** log slot values for one cell over ~10 ticks; they move, settle, no NaN.

---

## Phase D — Turn motility output into motion ✅ DONE

> **As built (differs from original sketch):**
> - **Antagonistic pairs** chosen over center-map: net per-axis thrust =
>   `(expr[MOTILITY_X] − expr[MOTILITY_X_NEG]) * thrust_scale` (and same for Y).
> - Forces live in a dedicated **`accumulate_forces(state, const ForceParams&)`** free
>   function (motility only for now), called from `update_physics` at the **Verlet
>   force-recompute slot** (between drift and the second half-kick — replaced the old
>   `setZero`). `thrust_scale` is grouped in a **`ForceParams`** struct on `Simulation`
>   (Option 2), so the integrator never carries loose tunables.
> - Acceleration = force ÷ `mass[i]` (mass init floored at 1, so no /0).

**D1. Map motility slots to thrust** → `ax/ay`. *(done — antagonistic pairs)*
**D2. Step order** in `Simulation::step`: `update_cell_light → update_grn → apply_energy_upkeep → update_physics (calls accumulate_forces) → resolve_world_bounds → ++tick`. *(done)*
**D3. Zero initial velocities** so any motion is GRN-driven. *(done)*

**Verify (big one):** cells move, and a cell in bright water thrusts differently than one
in the dark — same genome, different inputs → different behavior.

---

## Phase D½ — Movement costs energy (NEW — do before Phase E)

**Intent:** make motility *consequential*. Right now thrust is free, so there's no
pressure against thrashing. Charging energy for movement gives the GRN something real
to trade off (move toward light vs. conserve), which makes the step-2/step-3 selection
loop meaningful instead of "everyone jitters for free."

**D½1. Charge energy proportional to thrust effort** (`systems.cpp`). In/after
`accumulate_forces` (or its own small pass), deduct from `energy[i]` based on the
**commanded thrust magnitude**, not acceleration (effort is what costs, independent of
mass). Per cell, per tick:

```
effort = |fx| + |fy|              // or sqrt(fx*fx + fy*fy) for isotropic cost
energy[i] -= motility_cost_rate * effort * dt
```

- Use the **thrust force** (pre mass-division) so a heavier cell paying for the same
  push costs the same — cost is about the work the cell commands, not how fast it goes.
- Scale by `dt` so the cost is rate-correct and `time_scale`-independent.

**D½2. Add the tunable to `ForceParams`** (`systems.h`): `float motility_cost_rate`.
Keeps it grouped with `thrust_scale`, no new threading. (Or a separate `MetabolismParams`
if you'd rather not mix "forces" with "costs" — judgment call; `ForceParams` is fine for now.)

**D½3. Order / double-buffer note:** energy is read by the GRN next tick (the `ENERGY`
input). Deduct it in the same `update_physics`/force pass so the GRN sees an up-to-date
energy at the next `update_grn`. Watch interaction with `apply_energy_upkeep` (which
already removes cells at `energy < 0`) — a big movement cost can now kill cells, which is
the point, but make sure removal still happens (upkeep's death check runs after).

**Verify:** a cell commanding hard thrust drains noticeably faster than an idle one;
with no light income yet (pre-step-2), restless cells die *sooner* than still ones —
the first whiff of selection against pointless movement.

**Sit with:**
- **Linear vs quadratic** cost (`effort` vs `effort²`). Quadratic punishes big bursts
  harder and favors smooth cruising; linear is simplest. Start linear.
- **Cost coefficient** is a balance dial against upkeep and (soon) photosynthesis intake
  — too high and nothing dares move, too low and it's free. Tune alongside step 2.
- **Idle baseline:** with antagonistic pairs, expr near-balanced ≈ zero thrust ≈ near-zero
  cost — good, "standing still" should be cheap. Confirm the GRN can actually reach
  low-thrust states (it can: both pair genes low, or equal).

---

## Phase E — Prove it's real

**E1. Determinism:** same seed twice → identical positions after N ticks.
**E2. Birth-reset:** when a dead cell's slot is reused, the new occupant's `expr` is fresh,
not inherited.

**Verify:** both hold. ✅ Covered by `Determinism.*` and `AddCell.*` tests (Gate 00).

---

## Phase F — The cell inspector (gate visualization)

**F1. Picking (`main.cpp`, frame loop).** On left click:
`GetScreenToWorld2D(GetMousePosition(), camera)` → world point; find nearest cell with
distance < radius; store its **`cell_id`** (not index).

**F2. Resolve `selected_id` → current index each frame** by quick scan (indices move under
swap-and-pop; ids don't). If not found, clear selection.

**F3. Draw the panel (ImGui window).**
- Text: energy, position, gene_id of a few slots.
- Network view (ImGui draw list): a dot per active gene (inputs left, internal middle,
  outputs right); fill brightness ∝ `expr[g]`; active connections as lines
  (green for `W>0`, red for `W<0`).

**Verify (gate):** click a cell → panel opens; the **light input node brightens in bright
water and dims in the dark, live**; nodes pulse as the network runs.

---

## Dependency spine

```
A1 constants → A2 Genome → B1 SimState fields → B2 init → B3 remove_cell   [DONE]
   → C1 GRN tick (VERIFY logs) → D1 thrust → D2 reorder step → D3 kill init vel   [DONE]
   → D½ movement energy cost   [NEXT]
   → E1/E2 determinism → F1–F3 inspector
```

Build to the **VERIFY** after C1 before touching motion. Get one cell visibly responding
to light (end of Phase D) before building the inspector.

## Decisions worth a conscious think before C1
- **Input normalization** — keep inputs ~0..1 or the sigmoid saturates.
- **Signed-thrust mapping** — center-map vs antagonistic pairs.
- **Per-gene `tau` init range + mutation step** — decided to be genome-encoded per
  gene from day one (heritable, floored at `dt`); pick its starting range now.
- **`POS_ID` slot count (`K`)** — reserve ~3–4 internal slots for positional identity
  now (ROADMAP §3.12). They're dormant until step 11, but reserving them fixes the
  internal-pool budget so you don't retrofit the layout later.
