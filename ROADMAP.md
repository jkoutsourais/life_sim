# life_sim — Roadmap

## Guiding principle

There is exactly one kind of entity in this simulation: **the cell**. There is
no `Organism`, no `Creature`, no `Species`, no discrete "tier." A
multicellular body is whatever connected component of bonded cells happens to
exist at a given tick. The transition from single-celled to multicellular to
"creatures" is *never coded* — it is an emergent consequence of cells gaining
adhesion, signaling, and differentiated behavior through mutation and
selection.

Everything below serves that principle. If a proposed feature can only be
expressed by introducing a higher-order entity, we're doing it wrong and
should find a cell-local formulation first.

**Clarification — "organism as cache, not source of truth."** It is fine, and
eventually necessary, to maintain a *derived* `clusters` data structure over
the bond graph for performance (rigid-body fast paths, sleeping islands,
locomotion at body scale, broadphase). What stays forbidden is treating that
structure as authoritative: no cluster-level genome, no cluster-level
life/death. The cluster table is a view that the simulator rebuilds; the
cells are the truth.

A small refinement of the above: clusters above a size threshold are allowed
to carry a **persistent ID** (so we can name, track, and curate them across
ticks). That ID is still derived from bond topology — when a cluster forms
or splits, IDs are reassigned by rules described in axis 6 — but once
assigned, it's stable enough for "that big purple thing in the middle" to
mean a specific cluster for as long as it exists. IDs never own genome and
never persist if the underlying connected component dissolves.

**Clarification — engine vs. products.** The thing we are building first is
the *engine*: a cellular sim that runs from primordial soup and produces
emergent organisms. This is the "dev sim." Later, the same binary will gain
two more modes: a **curation tool** that lets us freeze interesting evolved
organisms into a species library, and a **public sim** that seeds those
curated species into an ongoing ecosystem (alongside fresh primordial soup)
for a public-facing server. Curation and public mode are real but explicitly
**post-MVP**. We won't build them in the bite-sized steps below — but we
also won't make architectural choices that preclude them. Anywhere a step
introduces a data structure that will be needed for curation later (notable
organism history, cluster IDs, snapshot serialization), this is called out.

## Capability channels (canonical reference)

Every cell carries the same fixed set of **capability channels** — think of
them as the laws of cellular physics, not biological choices. A cell can't
evolve a *new* channel any more than it can evolve a new fundamental force.
What evolution does is change how strongly each channel is expressed at any
moment, set by the genome and (later) the GRN.

The canonical list, with the axis that introduces each:

| Channel          | Shape          | Driven by                | Read by                                              | Introduced in |
|------------------|----------------|--------------------------|------------------------------------------------------|---------------|
| `motility`       | vec2 (x, y)    | GRN output               | Per-cell thrust force, cluster torque                | C6 / S3       |
| `photosynthesis` | scalar [0..1]  | GRN output               | Metabolism: light + CO₂ → energy + O₂                | E7            |
| `phagocytosis`   | scalar [0..1]  | GRN output               | Metabolism: consume neighbor cells                   | E7b           |
| `respiration`    | scalar [0..1]  | GRN output               | Metabolism: energy + O₂ → CO₂ + upkeep               | E7            |
| `contract`       | scalar [0..1]  | GRN output               | Adhesion: modulates bond `rest_length` (= muscle)    | A2 / S3       |
| `stay_bonded`    | scalar [0..1]  | Genome (later GRN)       | Adhesion: parent–daughter bond on division           | A5            |
| `rigidity`       | scalar [0..1]  | Genome (later GRN)       | Adhesion: scales bond `stiffness` (plant cell wall)  | A4            |
| `openness`       | scalar [0..1]  | Genome                   | Adhesion: probability multiplier on collision-bond   | A4            |
| `adhesion_tag`   | vec_T (T≈4)    | Genome                   | Adhesion: dot-product compatibility for bond formation | A3          |
| `secretion`      | vec_K (K≈2–4)  | GRN output               | Signaling: deposits chemical k each tick             | S1 / S3       |
| `sensitivity`    | vec_K          | Genome (→ GRN after S5)  | Signaling: gain on chemical k as GRN input           | S2 / S3       |

Rules:

- `motility` is the only **vector** channel (direction matters); everything
  else is a scalar per cell, or a vector indexed by `k` for the `[k]`-suffixed
  ones.
- Channels marked "Genome (later GRN)" start life as a genome column and
  later migrate to a GRN output without changing any consumer.
- These are the only "verbs" a cell can do. If a future feature wants a new
  verb, **add it here first** — every consumer system reads from this set,
  never from ad-hoc fields.
- Posthoc analysis ("what species is this?") clusters cells by their channel
  expression vector. No enum, ever.

**Planned channel driver changes** (not blockers; do when you reach the
listed step):

- **`phagocytosis`** — E7 covers photosynthesis + respiration only.
  Neighbor-eats-neighbor gets its own step **E7b** once the spatial hash
  (P1) can find contact neighbors reliably. Until then, `phago_in` in the
  energy balance can stay zero or use a stub.
- **`sensitivity`** — starts as a genome column for S2/S3 plumbing. After
  **S5**, promote to a GRN output so cells can dynamically tune receptor
  gain (closer to real biology). Consumers keep reading the same
  per-channel values; only the producer changes.

## Parallelism & distribution invariants

We're not parallelizing yet, but every architectural choice today should be
compatible with multi-threading on one machine *and* spatial sharding across
multiple machines later. These are the disciplines that keep that future
cheap. Adhere to them now; the optimization work becomes mechanical when it
arrives.

1. **A tick is a pure function**: `next_state = step(prev_state, rng,
   params)`. No hidden mutation, no module-level state, no singletons. Every
   dependency is passed in.
2. **No global mutable state.** RNG, world parameters, tick counter, time —
   all live on `Simulation` or `SimState`. No `static` locals retaining
   state across calls.
3. **RNG is per-cell or per-task, not global.** When per-cell randomness
   enters (mutation noise, collision-bond probability, Brownian kicks), use
   a stateless counter-based RNG keyed by `(cell_id, tick, op_id)` — or give
   each cell its own seed in `SimState`. `Simulation::rng` is fine for init
   and serial fallback; never use it inside a per-cell loop that will one
   day parallelize.
4. **Double-buffer mutable state.** A tick reads from a "current" buffer
   and writes to a "next" buffer, then swaps. Eigen SoA makes this cheap.
   No system reads-then-writes the same field within a tick.
5. **Locality via spatial hash.** All neighbor-dependent work goes through
   axis-1 P1's spatial hash. No `O(N²)` iteration anywhere. This is what
   lets future spatial sharding (one region per machine, halo cells across
   borders) work without rewriting per-cell logic.
6. **Deterministic reductions.** Force sums on a cell, food consumption at
   a grid cell, etc. produce the same numeric result regardless of
   iteration order. Default: iterate in stable id-order; revisit only if it
   becomes a bottleneck.
7. **Compound cell IDs.** A cell's identity is conceptually
   `(region_id, local_id)`, not a single monotonic counter. Today every
   cell is `(0, idx)`; tomorrow regions shard across machines without
   renumbering. Plan to store IDs packed in a `uint64_t`.
8. **Hardware-portable snapshots.** Serialization uses fixed-width
   little-endian floats and ints. No pointer fields, no padding-sensitive
   layouts. Same snapshot loads on any machine.
9. **Systems own no long-lived state.** A "system" (physics, adhesion,
   signaling, metabolism, division, …) is conceptually a free function
   `system(prev, next, params)`. No member fields to synchronize. Trivially
   wrappable in `parallel_for` or a task scheduler later.
10. **Renderer reads from sim; sim never reads from renderer.** This lets
    the dev renderer, the web frontend, and any future remote viewer all
    coexist without affecting determinism. It's also what makes a future
    `--no-render` headless mode trivial.

When in doubt: ask "could two threads run this without locking?" If the
answer needs an explanation longer than two sentences, the design needs
fixing now, not later.

## Current state (as of this commit)

The backend is a minimal SoA (struct-of-arrays) particle simulator in C++ with
Eigen, built with CMake.

- `sim_state.h` — `SimState` holds parallel vectors for cell position
  (`x`, `y`), velocity (`vx`, `vy`), `mass`, `radius`, `view_distance`, and
  display color (`r`, `g`, `b`).
- `systems.cpp` / `systems.h` — `init_cells` populates `SimState` with random
  values; `print_cells` dumps positions; `advance_positions` does a vectorized
  position update via Eigen `Map`.
- `simulation.cpp` / `simulation.h` — `Simulation` owns a `SimState` and an
  RNG, runs `step()` at a fixed `dt` (currently 1 s wall clock), and contains
  `main()`. Loops twice and exits.

What is **not** here yet: physics integration (velocities are unused), any
notion of energy, neighbors, bonds, chemicals, division, mutation, death, or
any frontend rendering. Just particles you can stamp positions for.

## Direction

We grow the simulation outward from the cell along six orthogonal axes,
adding the *minimum* per axis to keep things working. None of these axes
require any of the others to exist (with one prerequisite: axis 6 needs
axis 4 to have something to cluster):

1. **Physics** — real integration, bounded world, collisions, neighbor queries.
2. **Energy & metabolism** — bootstrapped with a simple food field, then
   replaced by a real substrate model (light + CO₂ + O₂ + organic) once
   chemical infrastructure lands. Includes a global day/night cycle.
3. **Reproduction** — division on energy threshold, mutation on division,
   death on starvation. Selection appears the moment this axis exists.
4. **Adhesion** — cells are free-floating; bonds form **on collision**, gated
   by per-cell adhesion-tag compatibility and an "openness" trait. A separate
   heritable `stay_bonded` trait controls whether a divided cell is born
   bonded to its parent (clonal multicellularity). Bonds are sprung; they
   break under stress. The single-cell ↔ multicellular spectrum lives here.
5. **Signaling & GRN** — diffusible chemical grids and a tiny per-cell network
   reading neighbors/chemicals to drive behavior. This is where body plans,
   differentiation, and "creatures" emerge.
6. **Clusters & performance** — a derived data structure over the bond graph
   that lets us cheat physics on bonded groups (rigid-body fast path, sleeping
   islands, cluster-scale locomotion, hierarchical broadphase) AND name
   things long enough to be interesting (size-gated persistent IDs and a
   running history of the most notable organisms the run has ever produced).
   This is the axis that lets the cell count go from thousands to millions
   *and* gives us hooks for curation later. Each cluster step is designed to
   parallelize cleanly (no cross-cluster sync inside a tick).

Two **parallel tracks** run alongside the cell axes:

- **Dev renderer** (axis D, native raylib): in-process, runs from day one so
  we can see what we're building. Eventually the basis for the Steam desktop
  build. See the "Dev renderer" section under bite-sized challenges.
- **Public web frontend** (axis V, browser + websocket): minimum-viable web
  viewer for testing the eventual public sim. The full version (per-client
  viewport, LOD, chat, stats) is in the Platform axis under post-MVP.

## Next steps — bite-sized challenges

Each challenge is scoped to roughly an hour of focused work. They are
loosely ordered but mostly independent within an axis. Do them in any order
that keeps you interested.

### Currently working on (this batch, ~5 hours)

These are the immediate next five steps. Each has explicit **Done when**
criteria in its full description below. End state after all five: cells
moving in a bounded world, rendered in a raylib window you can pan and zoom,
with a live parameter overlay you can pause/tune from.

1. **F1 — Velocity Verlet integration** *(Foundations)*
2. **F2 — Bounded world with wall collision** *(Foundations)*
3. **D1 — raylib window + cells as circles** *(Dev renderer)*
4. **D2 — Camera2D with pan/zoom** *(Dev renderer)*
5. **D3 — Dear ImGui parameter overlay** *(Dev renderer)*

After this batch lands, the natural follow-ons are **F3** (drop the
wall-clock sleep so the sim can run fast), **F4** (CLI args), **O1 + O3**
(CSV snapshots + per-tick metrics), then **E1 + E2** to start making cells
*do* something beyond drift.

### Foundations

- [ ] **F1. Velocity Verlet integration.** Replace the constant `(dx, dy)`
      drift in `advance_positions` with a proper Velocity Verlet step:
      `v += 0.5 * a * dt; x += v * dt; recompute a from current forces;
      v += 0.5 * a * dt`. For now `a` is zero (no forces yet) so this
      collapses to `x += v * dt` — but the structure is in place for when
      spring bonds, collisions, drag, and chemical/motility forces start
      contributing to `a`. Add per-cell `ax, ay` to `SimState` (or a
      scratch buffer recomputed each step). Make `dt` a float (seconds),
      not a `chrono::duration`, inside the step.

      **Done when:**
      - `SimState` has `ax, ay` (or you have a clearly-named scratch
        acceleration buffer that's reset each tick).
      - `Simulation::step()` runs the symmetric four-phase Verlet update.
      - `dt` is a `float` (seconds) at the integration call site.
      - Smoke check: cell at `(0, 0)` with `(vx=1, vy=0)` and `a=0` is at
        `x = N * dt` after `N` ticks (verified by `print_cells` or a
        quick assertion).
      - Determinism check: same seed → same positions twice in a row.
- [ ] **F2. Bounded world with wall collision.** Add `world_width`,
      `world_height` on `Simulation` (or a `WorldConfig`). After integration
      each tick, resolve each cell against the four world edges: clamp
      center position to `[radius, world_width - radius] × [radius,
      world_height - radius]`, and **reflect** velocity on the hit axis
      (`vx = -vx * restitution` or `vy = -vy * restitution`). Use a
      global `wall_restitution` (default `1.0` = perfect bounce; `< 1`
      = energy loss). This is a **per-cell loop** — walls are four known
      planes, not a spatial search; vectorized modulo wrap was rejected
      in favor of visible tank edges.

      **Done when:**
      - World dimensions and `wall_restitution` live in one place, not
        as magic numbers in hot loops.
      - A cell at `(x_max - ε, y)` with `vx > 0` bounces: position stays
        inside bounds and `vx` flips sign (× restitution).
      - After thousands of ticks, no cell center is outside the
        radius-adjusted box.
      - `Simulation::step()` calls boundary resolution after
        `update_physics`.
- [ ] **F3. Drop the wall-clock sleep.** `step()` currently sleeps to a real
      time. Move that into an optional debug "realtime" mode so the headless
      sim can run as fast as the CPU allows.
- [ ] **F4. CLI args.** Parse `--cells N --seed S --ticks T` in `main` so
      experiments are reproducible without recompiling.

### Observability

- [ ] **O1. Snapshot to CSV.** Add `dump_csv(state, path)` that writes one row
      per cell. Call it every N ticks. This is the first way you'll inspect
      anything more complex than print statements.
- [ ] **O2. Tiny Python plotter.** A `scripts/plot.py` that reads a CSV
      snapshot and scatter-plots positions colored by `(r,g,b)`. Throwaway,
      but invaluable for sanity-checking every later step.
- [ ] **O3. Per-tick metrics line.** Print `tick, n_cells, mean_energy,
      n_bonds` (zeros for fields that don't exist yet) to stdout each tick.

### Physics (axis 1)

- [ ] **P1. Uniform-grid spatial hash.** Build `O(N)` neighbor lookup: bucket
      cells into a coarse grid by position, query the 9 surrounding cells of
      each cell. Returns an `(i, j)` neighbor list. Do *not* use it yet.
- [ ] **P2. Soft repulsion / collision.** Use the neighbor list to apply a
      short-range repulsive force when `distance(i, j) < r_i + r_j`. Update
      velocities, then positions. Damp velocity slightly each tick so things
      settle.
- [ ] **P3. Optional drag and Brownian noise.** Add linear drag (`v *= 1-k`)
      and small per-tick gaussian velocity kicks. This keeps cells from
      stalling in vacuum.

### Energy & metabolism (axis 2)

This axis has two phases. **Phase 1** (E1–E4) is a bootstrap using an
undifferentiated "food" field — minimal, gets death/division/selection
working end-to-end. **Phase 2** (E5–E8) replaces it with the substrate
model (light + CO₂ + O₂) once chemical-grid infrastructure exists in S1.
This is where plants and animals diverge for real.

**Phase 1 — bootstrap food:**

- [ ] **E1. Per-cell `energy` field.** Add `std::vector<float> energy` to
      `SimState`, initialize from a distribution in `init_cells`.
- [ ] **E2. Upkeep.** Each tick, subtract a small upkeep proportional to
      `mass` (or constant) from every cell's energy. Mark cells with
      `energy <= 0` as dead.
- [ ] **E3. Cell death and compaction.** Implement a `remove_dead(state)` that
      compacts every parallel array by overwriting holes with the last
      element (swap-and-pop). Verify counts in your O3 metrics line.
- [ ] **E4. Food grid (bootstrap, retired in E8).** Add a 2D
      `Eigen::MatrixXf food` field over the world (e.g. 256×256). Each
      tick: cells at position `(x,y)` consume from the nearest cell of the
      grid; the grid regrows toward a max value at some rate. Tune so
      things don't trivially die or trivially explode.

**Phase 2 — real metabolism (substrate model):**

- [ ] **E5. Day/night cycle (global sun).** A single global float
      `sun_intensity(t) = max(0, sin(2π * t / day_period))`, updated each
      tick. Surface in metrics and the parameter overlay. Optionally
      modulate by a `depth_factor` so light dims with `y` (creates a
      photic zone for free).
- [ ] **E6. Substrate chemical grids.** Once S1's chemical grid exists,
      add two specific grids: `co2` and `o2`. Both diffuse via the same
      stencil S1 introduces, and both slowly decay/regenerate toward
      atmospheric baselines. Initialize at rough equilibrium.
- [ ] **E7. Photosynthesis + respiration reactions.** Per cell, per tick,
      using the `photosynthesis` and `respiration` capability channels
      (phagocytosis is a separate step, E7b):
      - `photo = photosynthesis * sun_intensity(t,x,y) * min(co2_local, 1)`
      - `resp  = respiration * min(o2_local, 1)`
      - Energy: `energy += photo * eff_photo + phago_in * eff_phago
        − resp * cost_resp − upkeep` (leave `phago_in = 0` until E7b).
      - Chemicals: `co2_local -= photo; o2_local += photo;
        o2_local -= resp; co2_local += resp` (all scaled by `dt`).
- [ ] **E7b. Phagocytosis (neighbor consumption).** Own step — do not fold
      into E7. Requires P1 spatial hash (and ideally P2 contact). When cell
      `i` has high `phagocytosis` and a neighbor `j` is in contact /
      overlap, transfer energy from `j` to `i` (and optionally kill or
      shrink `j`). `phago_in` in the E7 energy balance is computed here.
      This is what makes heterotrophs real; tune after photosynthesis
      (E7) is stable.
- [ ] **E8. Retire the bootstrap food grid.** Once E5–E7 (+ E7b when
      ready) are tuned and populations can survive on photosynthesis +
      phagocytosis alone,
      delete the E4 grid (or keep behind `--legacy-food` for comparison
      runs). Energy now flows entirely through the substrate cycle.

### Reproduction (axis 3)

- [ ] **R1. Division on threshold.** When `energy > divide_threshold`, halve
      the parent's energy and append a daughter with the same parameters at a
      small random offset. (Mutation comes next.)
- [ ] **R2. Genome vector.** Add `Eigen::MatrixXf genome` (rows = cells, cols
      = G, start with G=8) to `SimState`. Initialize random in `init_cells`.
      Some columns can already replace the random fields you have today
      (e.g. genome col 0 → max radius, col 1 → metabolism efficiency).
- [ ] **R3. Mutation on division.** Daughter copies parent's genome row plus
      a small gaussian perturbation. Add a global `mutation_sigma`.
- [ ] **R4. Express genome.** Use 2–3 genome columns to actually control
      something visible: cell radius, color, max speed. Now selection has
      something to act on.

### Adhesion (axis 4)

The model: cells default to **free-floating** in an aqueous-feeling world
(drag from P3, possibly Brownian kicks). They bond *only* when something
makes them — most often a collision between two compatible cells, sometimes
a division where the parent's `stay_bonded` trait is high. Both mechanisms
write to the same bond list (A1) and are subject to the same physics (A2)
and breakage (A6).

- [ ] **A1. Bond list data structure.** A separate SoA: vectors of
      `(cell_i, cell_j, rest_length, stiffness)`. Append-only for now;
      compaction handled in A6 / A7.
- [ ] **A2. Bond spring forces.** Each tick, for each bond, apply a Hookean
      force pulling endpoints toward `rest_length`. Accumulate into the
      per-cell `(ax, ay)` so Velocity Verlet (F1) integrates them
      uniformly with all other forces.
- [ ] **A3. Per-cell adhesion tag vector.** Add `Eigen::MatrixXf
      adhesion_tag` (rows = cells, cols = T, start with T=4) to
      `SimState`. Initialize from a small slice of the genome (R2) so it
      is heritable from day one; if you do A3 before R2, just init random
      and connect it to the genome later.
- [ ] **A4. Collision-driven bond formation.** When P2's collision pass
      finds two cells in contact that are not already bonded, compute
      `compatibility = clamp(dot(tag_i, tag_j), 0, 1)` and form a bond
      with probability `compatibility * openness_i * openness_j`.
      `openness` is a single float per cell (genome-derived). Bond's
      `rest_length` = sum of radii; `stiffness` = a function of
      compatibility (more compatible → stiffer). This is the main way
      multicellularity bootstraps.
- [ ] **A5. Heritable `stay_bonded` trait → division bonds.** Add one
      genome column for `stay_bonded` (0..1). When a cell divides, if
      both `stay_bonded_parent` and `stay_bonded_daughter` exceed a
      threshold, the daughter is born bonded to the parent with a
      stiffness from the same trait. Otherwise the daughter is born
      free-floating. This makes clonal multicellularity a heritable
      strategy that selection can find. (Later, after S3, `stay_bonded`
      becomes a GRN output rather than a fixed genome value — change is
      mechanical.)
- [ ] **A6. Bond breakage.** Break bonds when current length exceeds
      `rest_length * break_factor`, or when either endpoint's
      `stay_bonded` drops below a release threshold. Compact the bond
      list by swap-and-pop, same pattern as cells.
- [ ] **A7. Index stability on death.** When a cell dies and you
      swap-and-pop in E3, you must rewrite all bonds that referenced the
      moved cell. Centralize this in a `remove_cell(i)` helper used by
      both death and any future removal. Also kill any bond whose
      endpoint just died.

### Signaling & differentiation (axis 5)

- [ ] **S1. Single chemical grid.** Add `Eigen::MatrixXf chem0` like the food
      grid. Cells deposit a small amount at their cell; each tick, diffuse
      via a 3×3 stencil and decay.
- [ ] **S2. Cell reads local chemical.** Each cell samples the chem grid at
      its position and stores it in a per-cell `signal_in` vector. Doesn't
      have to do anything yet — just plumb it.
- [ ] **S3. Tiny per-cell GRN.** Store an `Eigen::MatrixXf weights` of shape
      `(G_w, S_in + 1) → S_out` in the genome (or alongside it). Each tick:
      `signal_out = tanh(W * [signal_in; bias])`. Have `signal_out[0]`
      modulate motility or chemical secretion. Start with a single hidden
      layer of width ~4.
- [ ] **S4. Second chemical + Turing test.** Add a second chemical with
      different diffusion/decay rates. With activator/inhibitor dynamics you
      should be able to *manually* set genome weights that produce patterns.
      No evolution required yet — just a sanity check that the GRN can
      express interesting things.
- [ ] **S5. Inheritance of GRN weights.** Weights mutate on division just
      like the rest of the genome. Now you can leave the sim running and
      look for emergent specialization within bonded clusters.
- [ ] **S5b. Promote `sensitivity` to GRN output.** After S5, migrate
      `sensitivity[k]` from fixed genome columns to GRN outputs so cells
      can dynamically tune how strongly they read each chemical (receptor
      gain). GRN inputs still include sampled chem concentrations; the
      effective gain is `sensitivity[k]` each tick. No consumer changes —
      only where `sensitivity` is written.

### Clusters & performance (axis 6)

Prerequisite: adhesion (A1–A2) exists, so there's a bond list to derive
clusters from. Order matters more here than in other axes — each step builds
on the previous one.

- [ ] **C1. Connected components via union-find.** Build a `cluster_id`
      vector (length = n_cells). On bond create: `union(i, j)`. On bond
      break or cell death: mark the cluster dirty and rebuild it (BFS from
      one endpoint) — cheaper than maintaining a fancy dynamic
      connectivity structure. Each tick's metrics line gains `n_clusters`.
- [ ] **C2. Per-cluster aggregates.** A `ClusterState` SoA with `com_x`,
      `com_y`, `vx`, `vy`, `omega`, `total_mass`, `aabb_*`, `n_cells`,
      `stiffness_score`. Recompute each tick by a single pass over cells
      grouped by `cluster_id`. Invariant: no field on `ClusterState` is
      ever read by anything that mutates cells directly — it's
      visualization + physics scheduling only.
- [ ] **C3. Size-gated persistent cluster IDs.** Most clusters are tiny
      and ephemeral; we don't want to track every two-cell clump. Pick a
      threshold (e.g. ≥ 8 cells). When a cluster *crosses* that
      threshold, assign it a fresh persistent ID from a monotonic
      counter and store it in a side map `{persistent_id →
      cluster_metadata}`. While the cluster stays above threshold, it
      keeps the ID across ticks. Rules for transitions:
      - **Drops below threshold** → retire the ID (it goes into history,
        see C4).
      - **Splits** while above threshold → the larger surviving piece
        keeps the ID; any other piece that's still above threshold gets
        a new ID; small pieces are ID-less.
      - **Merges** → larger ID wins; the other's metadata moves to
        history.

      IDs are derived data — they're rebuildable from bond topology over
      time — but treated as stable enough for naming, curation, and the
      "that big purple thing" affordance for both you and viewers.
- [ ] **C4. Notable-organisms history.** Every K ticks, score each
      currently-persistent cluster by a complexity metric (start simple:
      `n_cells`; later: `n_cells * distinct_expression_profiles` once
      GRNs exist). Maintain a top-X leaderboard (X = 50 or so) on disk.
      Whenever a cluster enters the top-X for the first time, snapshot
      its state — member cells' positions (relative to COM), genomes,
      bonds, channel expressions — to a file under `history/`. Cheap
      append-only. This **is** the seed of the future curation library:
      when you later build the freeze/library tooling, you'll be
      browsing this directory.
- [ ] **C5. Rigid-body fast path.** For each cluster, compute a
      `is_rigid` flag (e.g. mean bond stiffness above a threshold AND
      cluster age above K ticks). When `is_rigid`: integrate the cluster
      as a single 2D rigid body (linear + angular), and reconstruct each
      member cell's `(x, y, vx, vy)` from a stored
      `(local_x, local_y)` offset and the cluster's transform. Skip the
      per-bond spring force pass entirely for rigid clusters — this is
      where the big speedup lives.
- [ ] **C6. Cluster-scale locomotion.** A cell's GRN gains a `thrust_x,
      thrust_y` output. For free cells, thrust adds to the cell's own
      force. For cells inside a rigid cluster, thrust applied at the
      cell's local offset contributes both linear force and torque on
      the cluster's COM. A fish-shaped cluster with thrusters along its
      sides will naturally swim and turn.
- [ ] **C7. Sleeping islands.** Track per-cluster KE. When KE stays under
      a small threshold for K ticks, mark the cluster `asleep` and skip
      its integration entirely. Wake on: external collision, bond
      create/break in the cluster, GRN thrust above threshold from a
      member cell. This is what makes 10⁵ cells viable on one thread.
- [ ] **C8. Hierarchical broadphase.** Extend the P1 spatial hash so that
      clusters above some size N_big are inserted by their AABB instead
      of having each member cell inserted. Small clusters and free cells
      stay in the per-cell hash. Two-tier queries: cluster–cluster for
      bulk collisions, cell–cell for fine resolution inside or between
      mixed cell soup.
- [ ] **C9. Soft-cluster middle ground (optional).** For clusters that
      aren't rigid enough for C5 but are still mostly cohesive,
      integrate bulk velocity at the COM and apply only intra-cluster
      spring forces as small perturbations around the bulk motion.
      Cheaper than full per-cell physics, more flexible than rigid.

### Dev renderer (axis D — parallel track, starts now)

Native, in-process, raylib-based. Exists so we can see what we're building
in seconds. Also the basis for the eventual Steam desktop build (same
binary, just without network code).

**Architectural invariant**: the renderer is a *consumer* of `SimState`,
never a producer. Multiple renderers (dev + future web + future PNG dump)
can coexist; they read state, write nothing back to it. This is also
parallelism invariant #10.

The basic half (D1–D3) is the immediate "this batch" work. The upgrade half
(D4–D10) lands progressively as the sim becomes worth photographing.

#### Basic — minimum visual feedback

- [ ] **D1. raylib window + cells as circles.** Add raylib via
      `FetchContent` in CMake (or system install). Create
      `renderer.h` / `renderer.cpp` with a `Renderer` class exposing
      `void render(const SimState&, const Camera2D&)`. In `main`: open a
      window, run a frame loop, call `sim.step()` per frame (subject to
      D3's pause), then `renderer.render(...)`. Cells drawn at `(x, y)`
      with `radius`, color `(r, g, b, 255)` via `DrawCircle`.

      **Done when:**
      - The binary opens a window and shows N cells as filled circles.
      - With F1 done, you can watch them drift in their initial
        velocities.
      - Closing the window exits cleanly (no leaks, no crash on shutdown).
      - The `Renderer` is a class behind a method (`render`) — the seam
        for future renderer implementations (D5/D6/D7) exists even with
        just one implementation.
- [ ] **D2. Camera2D with pan/zoom.** Add a raylib `Camera2D` (held by
      `Renderer` or threaded through). Right-mouse drag pans; mouse
      wheel zooms toward the cursor. Zoom clamped to a sensible range
      (e.g. `0.1f` to `8.0f`).

      **Done when:**
      - You can right-drag to pan around the world.
      - Mouse wheel zooms in/out, recentering on the cursor.
      - Sim coords are untouched by camera state; only the rendered view
        transforms.
      - You can zoom in on a single cell and out to see the whole world.
      - Pressing a key (e.g. `R`) resets the camera to a known default.
- [ ] **D3. Dear ImGui parameter overlay.** Integrate ImGui via
      `rlImGui` (a thin raylib binding). Add a floating panel with:
      - tick count (read-only)
      - FPS (read-only)
      - cell count (read-only)
      - a **Pause** toggle (consumed by `Simulation`)
      - at least one live slider that mutates a sim parameter — start
        with `time_scale` (a float multiplier on `dt`), which is the
        simplest and most immediately useful parameter.

      **Done when:**
      - The overlay panel renders on top of the world.
      - Pausing freezes cell motion; unpausing resumes.
      - Dragging the `time_scale` slider visibly speeds up / slows down
        motion.
      - The overlay can be toggled hidden with a key (e.g. `F1`).
      - All slider-mutable parameters live on `Simulation` (or a
        `SimParams` struct) — not on the renderer or in globals
        (parallelism invariants #2 and #10).

#### Upgrade — once cells are doing things worth showing

- [ ] **D4. Sprite rendering.** Replace `DrawCircle` with `DrawTexture`
      per cell, using a small pre-generated sprite (a soft-edged
      gradient blob, procedurally drawn at startup is fine). Color tint
      comes from `(r, g, b)`. This is your first step toward "looks like
      a game, not a debug viewer."

      **Done when:**
      - Cells render as soft-edged sprites, not flat circles.
      - At zoom 1.0, each sprite is approximately `2 * radius` pixels.
- [ ] **D5. Instanced rendering.** Switch to one batched draw call for
      all cells via `DrawMeshInstanced` (or a custom VAO + per-instance
      attribute buffer). Per-instance data: `(x, y, radius, r, g, b)`
      plus headroom for genome/expression data later. One draw call
      per frame regardless of N.

      **Done when:**
      - 100k cells render at 60fps in typical viewports (smoke test;
        actual N may be limited by sim, not renderer).
      - Rendering is no longer the bottleneck for N up to at least
        100k.
      - The `Renderer` still receives only `SimState` + camera; it
        builds the instance buffer internally each frame.
- [ ] **D6. Procedural per-cell shader (genome → pixels).** Once cells
      have capability channels (E7 + S3), extend the per-instance buffer
      to carry the channel expression vector. Write a fragment shader
      that paints each sprite procedurally from those values:
      `photosynthesis` strong → chlorophyll-green tint + leaf-vein
      noise; `phagocytosis` strong → darker red + spiky outline;
      `rigidity` strong → harder-edged silhouette. No sprite atlas
      needed — each cell looks unique because its genome paints it.

      **Done when:**
      - Two cells with different channel expressions visibly look
        different without any sprite-asset changes.
      - A debug toggle falls back to flat color for comparison.
- [ ] **D7. Field rendering for low zoom (Lenia-style).** Render the
      world as a single fullscreen quad with a shader that reads a
      density-field texture (built each frame from cell positions, CPU
      scatter is fine to start). Cells blur together into organic blobs
      at low zoom. One draw call regardless of N.

      **Done when:**
      - At low zoom, the world renders as smooth merged blobs with
        color contribution from each cell's `(r, g, b)`.
      - Cost is bounded by texture resolution, not N.
- [ ] **D8. LOD switch (zoomed-in sprites ↔ zoomed-out field).** Pick
      the renderer mode automatically based on the current
      pixels-per-cell ratio: D5/D6 (instanced + procedural shader)
      when zoomed in, D7 (field rendering) when zoomed out. A small
      crossfade range avoids popping.

      **Done when:**
      - Zooming smoothly transitions between modes.
      - At any zoom, framerate stays above 60fps for the target cell
        count.
- [ ] **D9. Post-processing pass.** Render the world to a
      `RenderTexture2D`, then draw it to screen through a shader doing
      bloom + vignette + subtle color grading. This is the "2D scene
      feels alive" delta.

      **Done when:**
      - Bright cells have a soft glow / halo.
      - Edges fade gently to dark via vignette (toggleable).
      - The pass is one fullscreen quad, costs near zero on modern GPUs.
- [ ] **D10. Multi-renderer coexistence.** Refactor so multiple
      renderers can attach to one `Simulation`: dev raylib renderer,
      future web/websocket renderer, optional PNG-dump renderer for
      time-lapses. They all receive `SimState` after each tick; none
      modify it. Adding a new renderer is purely additive.

      **Done when:**
      - `Simulation` exposes an observer list (or a `current_state()`
        accessor pulled after each tick) that all renderers consume.
      - A `--no-render` CLI flag disables the raylib renderer for
        headless runs.
      - A `--png-dump every-N` flag (stretch) writes frames to disk for
        time-lapse video assembly.

### Public web frontend (axis V — parallel track, pick up later)

This is the **minimum** browser-side view for testing the eventual public
sim. Architecture is still (A): sim runs natively, browser clients connect
over websocket and render what they're sent. The fleshed-out version
(per-client viewport, level-of-detail, ephemeral chat, ambient stats
overlay) lives in the Platform axis under "Post-MVP axes."

Don't start this until D1–D3 are in and you've spent some time with the
dev renderer. The web side is only useful once you actually want non-dev
people to see something.

- [ ] **V1. Single-client websocket broadcast.** Every N ticks,
      broadcast a binary blob `(n, [x, y, r, g, b, radius] * n)` over a
      single websocket connection. No viewport, no LOD, no chat.
- [ ] **V2. Canvas client.** Tiny static page that connects, parses the
      blob, and draws filled circles. No frameworks.
- [ ] **V3. Bond rendering.** Send a second blob of bond endpoint pairs,
      draw as lines underneath the circles.
- [ ] **V4. Chemical overlay.** Send the chem grid downsampled, render
      as a semi-transparent heatmap. This is when you'll start *seeing*
      the GRN.

## What I'm deliberately not doing yet

- No `Organism` / `Body` struct *as a source of truth*. The derived
  `ClusterState` table (axis 6) is allowed and encouraged, and clusters above
  a size threshold may carry a persistent ID for naming/tracking — but the
  ID is rebuildable from bond topology, the cluster never owns cell
  identity, and it never has its own genome.
- No species as a *simulation primitive*. (Species as a *curation artifact*
  — a frozen genome blueprint on disk — is a future axis; see below.) The
  live sim never branches on "what species is this cell"; it only sees cells
  and their genomes.
- No predator/prey distinction. A cell whose metabolism happens to digest
  other cells *is* a predator.
- No neural nets larger than ~4 hidden units. We're not training models —
  we're letting mutation search a tiny weight space.
- No GPU. Everything stays Eigen on CPU until single-thread N has stopped
  being interesting. The axis-6 work is what defers that day; expect to push
  to 10⁵–10⁶ cells on CPU once C5+C7 land.

## Revisit later (committed, not blockers)

Small follow-ups already agreed; tackle when you reach the parent step:

| When              | What |
|-------------------|------|
| With **E7**       | Keep photosynthesis + respiration only; do not implement neighbor-eating in E7. |
| **E7b** (after P1/P2, post-E7) | Dedicated phagocytosis step: spatial-hash contact → energy transfer / prey death. |
| After **S5**      | **S5b**: promote `sensitivity` from genome to GRN output for dynamic receptor tuning. |

See also the "Planned channel driver changes" bullets under Capability
channels.

## Post-MVP axes (acknowledged, not built yet)

These are real and we will get to them, but they're deliberately out of
scope for the bite-sized challenges above. They're listed here so the
choices we make now don't accidentally preclude them.

- **Curation & species library.** Tools for the dev (you) to browse the
  notable-organisms history from C4, pick organisms worth keeping, freeze
  them (both as founder genomes and as full developed-organism snapshots),
  tag/name them, and save them into a species library file. The library is
  just a directory of serialized blueprints on disk.
- **Public-mode runtime.** Same binary, different CLI mode (`--mode
  public`). On startup: load species library, seed copies of each species
  into the world, and *also* keep some primordial-soup spawn rate so new
  lineages can still emerge alongside the curated ones. Whether evolution
  is locked, slow-drifting, or full-rate in public mode is a knob to be
  decided closer to launch.
- **Network/platform layer.** Decoupling the sim from `main` so it can be
  driven by a server thread; binary websocket fan-out to many viewers; per-
  client viewport tracking with level-of-detail aggregates; ephemeral chat;
  ambient stats overlay; snapshot/restore so the public ecosystem survives
  restarts. (Sketched in chat as the "Platform axis"; not yet inlined into
  these challenges.)
- **Native packaging.** A standalone build with the dev renderer
  (axis D) as the embedded renderer, no network code, suitable for offline
  distribution. Keeps the Steam-eventually path open.
- **Parallelism (single machine).** Multi-thread the per-cell systems
  (physics integration, GRN evaluation, signaling deposit, metabolism)
  using `std::execution::par_unseq` or OpenMP. Sleeping islands (C7)
  parallelize trivially — different awake clusters can step on different
  threads with no cross-cluster data sharing inside a tick. Per-cell RNG
  must be in place first (see invariant #3). Expect a clean 4–8× speedup
  on a modern CPU once invariants are honored, with very little code
  change.
- **Distribution (multi-machine).** Shard the world into rectangular
  regions across machines; each region is a sub-sim with halo cells from
  its neighbors. Once-per-tick: exchange halo state via UDP or QUIC,
  reconcile cells that crossed region boundaries, advance. Compound cell
  IDs (`(region_id, local_id)`, invariant #7) and hardware-portable
  snapshots (invariant #8) are the architectural prerequisites; both are
  already designed in. Public-mode multi-shard servers are the eventual
  target.
