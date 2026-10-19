# life_sim — Roadmap

A clean, step-by-step path forward. The first half of this document is the
**reference** that constrains every step (the one-entity principle, the
capability channels, the **GRN model**, the parallelism invariants). The second
half is **the path**: numbered steps, each with an *exit gate* — what must become
true and how you'll know — rather than a prescription of how to write it.
Deferred and post-MVP material lives at the end.

---

## 1. Guiding principle

There is exactly one kind of entity: **the cell**. No `Organism`, no
`Creature`, no `Species`, no discrete "tier." A multicellular body is whatever
connected component of bonded cells happens to exist at a given tick. The
transition from single-celled to multicellular to "creatures" is *never
coded* — it emerges from cells gaining adhesion, signaling, and differentiated
behavior through mutation and selection.

If a feature can only be expressed by introducing a higher-order entity,
that's the wrong formulation — find the cell-local version first.

**Organism as cache, not source of truth.** A *derived* cluster structure over
the bond graph is fine and eventually necessary (rigid-body fast paths,
sleeping islands, broadphase, naming). What stays forbidden: cluster-level
genome, cluster-level life/death, or any cluster authority over cell identity.
Clusters above a size threshold may carry a *persistent ID* for naming and
curation, but the ID is rebuildable from bond topology and never owns genome.

**Engine first, products later.** We are building the *engine* — a cellular sim
that runs from primordial soup and produces emergent organisms (the "dev
sim"). Two later modes reuse the same binary: a **curation tool** (freeze
evolved organisms into a library) and a **public sim** (seed curated species
into an ongoing ecosystem). Both are explicitly **post-MVP** — we don't build
them in the steps below, but we don't make choices that preclude them.

---

## 2. Capability channels (canonical reference)

Every cell carries the same fixed set of **capability channels** — the laws of
cellular physics, not biological choices. Evolution changes *how strongly* each
channel is expressed. From **step 1**, behavioral channels are **output genes of
a small recurrent gene regulatory network (GRN)** built from the genome (the
model is spelled out in §3); structural/capacity channels are plain genome
scalars the GRN may later modulate. A cell can no more evolve a new channel than
a new fundamental force.

| Channel          | Shape          | Driven by              | Read by                                                | Step |
|------------------|----------------|------------------------|--------------------------------------------------------|------|
| `motility`       | vec2 (x, y)    | **GRN output**         | Per-cell thrust force, cluster torque                  | 1 |
| `photosynthesis` | scalar [0..1]  | GRN output × genome capacity ceiling | Metabolism: light (→ + CO₂) → energy (+ O₂) | 1 / 2 |
| `respiration`    | scalar [0..1]  | Genome capacity (GRN-gated later) | Metabolism: energy + O₂ → CO₂ + upkeep      | 7 |
| `phagocytosis`   | scalar [0..1]  | GRN output             | Metabolism: consume neighbor cells                     | 8 |
| `divide`         | scalar [0..1]  | **GRN output**         | Reproduction: per-tick **asexual** division probability (energy-gated) | 3 |
| `mate`           | scalar [0..1]  | **GRN output**         | Reproduction: willingness to fuse gametes with a contact partner | 5 |
| `sex`            | scalar / bit   | Genome                 | Reproduction: mating type (e.g. male/female); gates who can fuse with whom | 5 |
| `contract`       | scalar [0..1]  | GRN output             | Adhesion: modulates bond `rest_length` (= muscle)      | 9 |
| `stay_bonded`    | scalar [0..1]  | Genome (later GRN)     | Adhesion: parent–daughter bond on division             | 9 |
| `rigidity`       | scalar [0..1]  | Genome (later GRN)     | Adhesion: scales bond `stiffness` (cell wall)          | 9 |
| `openness`       | scalar [0..1]  | Genome                 | Adhesion: probability multiplier on collision-bond     | 9 |
| `adhesion_tag`   | vec_T (T≈4)    | Genome                 | Adhesion: dot-product compatibility for bonding        | 9 |
| `secretion`      | vec_K (K≈2–4)  | GRN output             | Signaling: deposits chemical k each tick               | 10 |
| `sensitivity`    | vec_K          | GRN input gain         | Signaling: gain on chemical k as GRN input             | 10 |

Rules:

- `motility` is the only **vector** channel; everything else is a scalar per
  cell, or a vector indexed by `k`.
- **Behavioral** channels (`motility`, `photosynthesis`, `divide`, `mate`,
  `secretion`, `phagocytosis`, `contract`) are **GRN outputs** — the network
  decides them each tick from what the cell senses. `photosynthesis` is the GRN
  output *scaled by a structural **genome capacity ceiling*** (how good a cell
  *can* be at it). **Structural** channels (`sex`, `respiration`, `rigidity`,
  `openness`, `adhesion_tag`, `stay_bonded`) are genome scalars the GRN may later
  *modulate*, never replace. Either way the consumer reads the same channel value
  — only the producer differs.
- **The GRN's inputs grow additively.** It starts (step 1) reading what already
  exists — local light, depth, own energy — and gains new inputs (crowding,
  chemicals, body-axis position) as later steps add them. Adding an input is a
  weight-column append, not a redesign. Reserved **positional-identity** internal
  genes (§3.12) gain their positional inputs at step 11. This is the no-stopgap
  discipline: never fake a behavior with a throwaway fixed bias and rebuild it as
  a GRN later — wire the GRN once and feed it more over time.
- These are the only verbs a cell can do. A new verb gets **added to this
  table first** — every consumer reads from this set, never from ad-hoc fields.
- "What species is this?" is a *posthoc* clustering over expression vectors.
  No enum, ever.

Axis M (deferred) will add to this table before wiring: `buoyancy` (effective
density) and `respiration_aquatic` / `respiration_aerial`.

---

## 3. The GRN model (read this before step 1)

This is the heart of the project, and it's new ground for you, so this section
explains the *concept* — three-layer separation (§3.1), dynamics (§3.2), what
to store per cell (§3.3), how the weighted sum works (§3.4), sigmoid and scaling
(§3.5), the **evolvable-but-capped topology** that lets network size itself
evolve (§3.6), **positional identity genes** for segmented body plans (§3.12),
the genome encoding and **stable gene IDs for sexual crossover** (§3.9) — and
points you at where to learn more (§3.10). It deliberately stops
short of full implementation; the gates in §6 are where you build it.

**The encoding, in one breath:** every cell carries a network of up to `G_max`
genes. Fixed input and output gene slots are reserved (so the sim always has a
reliable `motility`/`photosynthesis`/`divide`/… to read), while **which internal
genes and which connections are active is itself heritable and mutable** — so
network size and wiring evolve, not just weights. Storage stays fixed-size
(capacity arrays + an active mask) so the layout, double-buffering, and future
OpenMP stay simple. Every gene and connection carries a **stable ID** so two
parents' genomes can be aligned and crossed over for **sexual reproduction**.
This is "Option B" from our design chat.

### 3.1 The three things that must stay separate

The single most important idea. Keep these three as distinct objects in your
head and in the code; conflating them is the classic mistake.

1. **Genome** — the *heritable, mutatable description* that builds the network:
   connection weights, biases, **which genes/connections are active** (topology),
   and a **stable ID per gene/connection** (§3.9). Static across a cell's life.
   Passed to offspring — copied + mutated (asexual) or crossed over + mutated
   (sexual). This is the only thing evolution sees.
2. **Expression state** — the network's *per-cell working memory*: one
   continuous level in `[0, 1]` per gene, updated every tick. It is **born
   fresh** (reset at birth) and **never inherited**. Two clones with
   identical genomes can hold completely different expression states because
   they've lived through different surroundings.
3. **Phenotype** — what the cell *does* this tick, read directly off the
   designated **output genes'** expression levels. No separate storage; the
   phenotype is just a view of certain genes.

> If you ever find yourself copying expression state to a daughter, or storing
> phenotype somewhere the genome doesn't derive it from, stop — a boundary has
> leaked.

### 3.2 The network dynamics

Each cell runs a network whose **values and topology both come from its genome**
(unlike a fixed-shape net, different cells can have different active genes and
wiring — see §3.6). Genes come in three roles:

- **Input genes** — their level is *clamped* each tick from the environment
  (e.g. local light, a food/chemical gradient, local crowding, own energy).
  They don't integrate; they're forced.
- **Internal / recurrent genes** — hidden state. These are what give the
  network memory and let it form attractors.
- **Output genes** — read off as phenotype (motility force, photosynthesis
  rate, division probability, …).

Every non-input gene updates as a **leaky-integrated, sigmoid-squashed weighted
sum** of all genes' current levels plus a per-gene bias. Conceptually, per gene
`i`:

```
total_i      = Σ_j ( W[i,j] * level_j )  +  bias_i        // who regulates gene i
target_i     = sigmoid( total_i )                          // squash into [0,1]
level_i(t+1) = level_i(t) + (dt / tau_i) * (target_i - level_i(t))   // leaky integrate
```

- **`W` and `bias`** come from the genome. `W[i,j]` is "how strongly gene `j`
  regulates gene `i`" (positive = activate, negative = repress).
- **`sigmoid`** keeps levels bounded in `[0, 1]`.
- **The leak term (`tau_i`)** is what makes it *continuous and stateful* rather
  than a snap-to-value. Big `tau` = sluggish, long memory; small `tau` = fast,
  reflexive. **`tau` is per-gene and genome-encoded from day one** (§3.3): each
  gene evolves its own time constant, floored at `tau_i ≥ dt` for stability.

This exact form — continuous units that leak toward a squashed weighted sum — is
a **CTRNN** (continuous-time recurrent neural network) in the neural-net
literature and an **artificial regulatory network** in the ALife literature.
They're the same animal; you're picking the GRN framing on purpose.

### 3.3 Per-cell data layout (Option B — capped, evolvable topology)

The key idea: **fixed-size storage, variable effective network.** Pick a maximum
gene budget `G_max` (e.g. 16–32). Every cell allocates arrays of that size, but
an **active mask** says which genes/connections are really "switched on." Network
*size and wiring* evolve by flipping mask bits; weights evolve by perturbation.
Memory layout stays rectangular, so `remove_cell` swap-and-pop, double-buffering,
and OpenMP all stay trivial. A **weight is a property of a connection** (a pair
of genes), never of a single gene.

| What | Shape | Heritable? | Updated when? |
|------|-------|------------|---------------|
| **Weight matrix `W`** | `G_max × G_max` floats | yes (genome) | mutated on reproduction |
| **Bias** | `G_max` floats | yes (genome) | mutated on reproduction |
| **Time constant `tau`** | `G_max` floats (per gene) | yes (genome) | mutated on reproduction |
| **Node-active mask** | `G_max` bits | yes (genome) | structural mutation |
| **Connection-active mask** | `G_max × G_max` bits | yes (genome) | structural mutation |
| **Gene IDs** | `G_max` stable ints | yes (genome) | assigned once, never reused (§3.9) |
| **Node role** | `G_max` tags (in/internal/out) | yes (genome) | fixed for I/O slots |
| **Expression (current)** | `G_max` floats in `[0,1]` | **no** | every tick |
| **Expression (next)** | `G_max` floats in `[0,1]` | **no** | written during tick, swapped after |

- **Reserved I/O slots.** The first slots are permanently typed as the input and
  output genes (the channels in §2). They are never deactivated or repurposed, so
  the sim always has a reliable `motility`/`divide`/… to read. Only the
  **internal** slots and the **connections** are free to switch on/off.
- **Reserved positional-identity slots (§3.12).** A small block of internal gene
  slots is permanently typed as **positional identity** genes — the Hox-like layer.
  Reserve them in the `G_max` layout from step 1 (like I/O slots); wire their
  inputs and developmental rules at **step 11**. They are never deactivated or
  repurposed once reserved.
- **Active mask = topology.** An inactive node/connection contributes nothing to
  the weighted sum (treat as zero / skip). Evolution adds an internal gene by
  flipping a node-active bit; adds a pathway by flipping a connection bit.
- **Gene IDs** are stable historical markers (§3.9) — they are what let two
  parents' genomes be *aligned* for sexual crossover (§3.11).
- **Per-gene `tau`** (your call, from day one): each gene carries its **own**
  heritable time constant (§3.4 leak step uses `tau_i`), so evolution can make
  some genes fast sensors and others slow integrators/memory. It is a normal
  genome float — mutated by perturbation, crossed over by gene ID — not a global
  constant. Keep it floored at `tau_i ≥ dt` for stability (§3.4).
- **Expression** = one level per (active) gene, double-buffered (invariant #4),
  **reset at birth**, never inherited (§3.1).
- **Cost of the cap:** unused slots waste a little memory and compute; `G_max` is
  a hard ceiling on brain size. Both are acceptable prices for a rectangular,
  parallel-friendly layout. (If you ever truly need unbounded length, that's the
  optional Banzhaf path in §8 — not planned.)

**Storage shape:** a per-cell `Genome` struct (the heritable arrays above) in a
`vector<Genome>` parallel to the SoA, plus current/next expression blocks. **All
of it must ride along in `remove_cell` swap-and-pop**, or a dead cell's brain
lands on a survivor's body.

**Input genes:** their expression is clamped from the world each tick; they don't
use the weighted-sum update (their incoming connections are ignored).

### 3.4 The weighted sum — not a global budget

For each **non-input** gene `i`, each tick:

1. **Gather:** for every gene `j`, add `level_j × W[i,j]`. Add `bias_i`. This
   total is gene `i`'s net regulatory push — a **vote tally**, not a shared
   budget.
2. **Squash:** `target_i = sigmoid(total_i)` (possibly scaled — §3.5).
3. **Leak:** move `level_i` toward `target_i` over `dt / tau_i`.

There is **no rule** that expressions across genes must sum to ≤ 1. Each gene
gets its **own** 0..1 bound from sigmoid, independently. All G genes can sit near
1.0 at once.

Example (gene `i` fed by light and energy):

- light level 0.8, weight +2.0 → +1.6
- energy level 0.3, weight −1.0 → −0.3
- bias −0.5
- **total = 0.8** → sigmoid ≈ 0.69

Positive weights = gene `j` activates `i`; negative = represses. Self-connections
`W[i,i]` and output→internal feedback are allowed and wanted — that's recurrence
and memory.

### 3.5 Sigmoid, saturation, and input scaling

**Sigmoid's job:** map any real `total_i` into `[0,1]`. `sigmoid(10000) ≈ 1` and
`sigmoid(−10000) ≈ 0` — saturation is intentional, not a bug.

| `total_i` (approx.) | sigmoid output | Regime |
|---------------------|----------------|--------|
| −4 … +4 | 0.02 … 0.98 | **Responsive** — inputs change behavior |
| far from 0 | ≈ 0 or ≈ 1 | **Saturated** — gene is a hard switch |

**What keeps genes responsive at step 1:** normalized inputs (light, energy
already ~0..1), **modest initial weights** (e.g. roughly −1..1), small mutation
steps. Selection favors networks that still react to light/dark.

**When more connections arrive** (more inputs, dense recurrence), weighted sums
grow and genes saturate more often. You do **not** need a different sigmoid
function per gene — scale the **input to** sigmoid instead:

- **Fan-in scaling (structural):** `sigmoid(total_i / sqrt(fan_in_i))` or
  `total_i / fan_in_i`. Adding a new input column to `W` auto-rescales; no extra
  genome. Good default when inputs grow additively (§2).
- **Per-gene gain (genome):** `sigmoid(total_i * gain_i)` or
  `sigmoid(total_i / scale_i)` with one float per gene in the genome — evolvable
  sensitivity. Distinct from **`tau`** (how fast expression drifts toward target)
  and from **bias** (baseline push).

**Start step 1 with plain sigmoid.** Add fan-in or gain scaling only if debug
shows most genes pinned at 0/1 and behavior looks inert. Saturation on an output
gene (e.g. divide) is often desirable — a confident switch, not a bug.

### 3.6 Network size as an evolvable trait (within a cap)

Internal genes = hidden state = **memory/compute budget**. With Option B (§3.3)
you **don't pick a fixed internal count** — you pick a *maximum* (`G_max`) and
let evolution decide how many internal genes and connections to actually switch
on. "Brain size" becomes a heritable trait selection can grow or shrink, paid for
in upkeep (see step 3's complexity-cost "sit with").

- **`G_max` (you choose, fixed):** the ceiling. Start modest — total ~16–32 genes
  (inputs, outputs, ~3–4 reserved positional-identity slots §3.12, ~6–10 free
  internal slots). Raising it later widens what's *possible* but enlarges the
  search space and per-cell cost.
- **Active count (evolution chooses):** how many internal slots/connections are
  on, per lineage. A cell can evolve toward a lean reflex network or a larger
  stateful one, as selection favors.

**Why a cap at all?** It keeps storage rectangular and parallel-friendly (§3.3)
and bounds worst-case `O(G_max²)` cost. Unbounded length/duplication is the
optional Banzhaf direction (§8) — explicitly not planned, because Option B
already gives evolvable size.

**Still prefer growing *senses* (new input genes, §2) over raising `G_max`** —
more inputs usually buy more "smart" behavior than more hidden nodes, and adding
an input is a column-append. Raise `G_max` only if lineages are clearly pinned
against the ceiling with useful behavior still improving.

**Relation to "I made creatures, they evolved" (David Miller / biosim):** his
"sensory / internal / action neurons" map to input / internal / output genes; his
genome is a **list of connection genes** whose presence defines topology — which
is exactly what the active masks + gene IDs here encode, just in fixed-capacity
arrays instead of a variable-length list. His net is mostly feed-forward per
step; this design is **recurrent with leaky integration** so expression state
carries history and identical genomes can differentiate (§3.7).

### 3.7 Why recurrent, not feed-forward

A feed-forward net is a pure function: same inputs → same output, no memory. A
**recurrent** network has internal state that persists across ticks, so it can
settle into different **stable expression patterns (attractors)** depending on
its history. That buys you two things you actually want:

- **Memory** — a cell can "remember" it was recently in light and keep acting
  on it for a while.
- **Differentiation** — *the same genome* can rest in different attractors in
  different cells, so a uniform clonal blob can split into cells that behave
  differently. This is the mechanism behind body plans later (steps 10–11). You get
  it for free from recurrence; a feed-forward net cannot do it.

To build intuition about attractors and fixed points, the dynamical-systems
view (Strogatz, *Nonlinear Dynamics and Chaos*) and Kauffman's random Boolean
networks (*The Origins of Order*) are the canonical sources.

### 3.8 Stochastic outputs

Actions that should be probabilistic — dividing, maybe secreting — **fall out
naturally**: treat the relevant output gene's level (already in `[0, 1]`) as a
per-tick probability and roll against it with the per-cell RNG (invariant #3).
No special machinery; the network learns to raise/lower the probability.

### 3.9 Genome encoding — direct, capped, evolvable topology + stable IDs

**The encoding (Option B), built from day one:** the genome is the fixed-capacity
arrays of §3.3 — weights, biases, node/connection active masks, gene IDs, node
roles. There is **no decoder**: the genome *is* the network parameters and
wiring, read directly. This is what makes it the no-stopgap choice — topology is
evolvable immediately, not "fixed now, variable later."

**Mutation operators** (applied on reproduction):

- **Weight / bias perturbation** — small Gaussian nudges to active values.
- **Add / remove connection** — flip a connection-active bit (only between active
  genes).
- **Add / remove internal gene** — flip a node-active bit; a newly activated gene
  gets a fresh **gene ID** (never reused).
- **`tau` perturbation** — small Gaussian nudge to each active gene's per-gene
  time constant (§3.3), clamped to `tau_i ≥ dt`. (Optionally `gain` too, if you
  later encode it per gene.)

**Stable gene IDs (why they matter now).** Every gene/connection slot carries an
ID that is assigned once when it first activates and never reused — a "historical
marker" in NEAT's terminology. You need these the moment you have **sexual
reproduction** (§3.11): they're how two parents' genomes are *aligned* so
crossover combines *the same* gene from each parent instead of scrambling
unrelated genes (the "competing conventions" problem). Designing IDs in at step 1
is the no-stopgap move — sexual reproduction (step 5) then needs no genome
rewrite.

**No crossover within a lineage's asexual division** — clone + mutate doesn't
need alignment. IDs are dormant until step 5; carry them anyway.

**Optional far-future alternative — Banzhaf ARN.** A bit-string genome where
genes/connections *emerge* from promoter/binding-site matching, giving unbounded
length and free gene duplication. Option B already delivers evolvable size, so
this is **not planned** — listed in §8 only as a path you could take if you ever
want truly open-ended genome length. The GRN dynamics (§3.2) wouldn't change;
only the decoder would.

### 3.10 Learning resources (GRN / evolved controllers)

You don't need all of these — start with the first two.

- **Randall D. Beer, "On the Dynamics of Small Continuous-Time Recurrent Neural
  Networks" (1995)** and his CTRNN tutorials — your update rule, explained by
  the person who studies these as dynamical systems. *Start here.*
- **Floreano & Mattiussi, *Bio-Inspired Artificial Intelligence* (MIT Press)**
  — accessible chapters on GRNs and evolutionary methods.
- **Wolfgang Banzhaf, *Artificial Regulatory Networks…* (2003)** — only if you
  ever take the optional unbounded-genome path (§8); not planned.
- **Karl Sims, "Evolving Virtual Creatures" (SIGGRAPH 1994)** — the classic
  proof that evolved recurrent controllers produce lifelike behavior; great
  motivation.
- **Strogatz, *Nonlinear Dynamics and Chaos*** + **Kauffman, *The Origins of
  Order*** — for the "attractors → memory & differentiation" intuition.
- **Stanley & Miikkulainen, "Evolving Neural Networks through Augmenting
  Topologies" (NEAT, 2002)** — read for the **historical-marker crossover** idea
  you'll reuse for sexual reproduction (§3.11); you adopt its *alignment* trick,
  not its full machinery.

### 3.11 Sexual reproduction (two sexes) and crossover

You want **male/female reproduction**, so the genome (§3.9) is designed for it
from the start. The model:

- **`sex` (structural genome trait, §2).** A mating type — simplest is a single
  bit (male/female); a small enum leaves room for more types. Heritable, set at
  birth. Gates *who may fuse with whom* (e.g. opposite types only).
- **`mate` (GRN output, §2).** Per-tick willingness to reproduce sexually —
  distinct from `divide` (asexual) so evolution can invest in each independently.
- **Mate-finding needs proximity** → depends on the spatial hash (step 4). Two
  contacting cells of compatible `sex`, both expressing `mate`, with enough
  energy, produce an offspring.
- **Crossover by gene ID.** Walk both parents' genomes aligned on **gene ID**
  (§3.9). For genes present in *both* (matching IDs), pick the weight/bias/active
  state from one parent (random, or favor the higher-energy parent). Genes in
  only one parent ("disjoint/excess") are inherited by a fixed rule (commonly
  from the fitter parent, or at random). Then apply the usual mutation operators.
  Offspring expression state is **born fresh** (§3.1).
- **Energy bookkeeping** — both parents pay, or one carries the cost; a design
  dial, not a correctness issue.

**Coexistence with asexual division.** Asexual `divide` (step 3) is the bootstrap
that gets selection running fast; sexual `mate` (step 5) is layered on top. A
lineage can use either or both — and *which* it favors is itself an evolvable
strategy (sex has real costs and benefits, which is exactly what makes it
interesting to watch emerge).

**Why this isn't a NEAT clone.** NEAT's innovation numbers exist mostly to enable
crossover; you're borrowing *only* that alignment idea and dropping the rest
(speciation, complexification scheduling). Gene IDs here are simply the stable
keys that make two-parent recombination meaningful.

### 3.12 Positional identity genes (reserved internal slots)

Biological **Hox genes** are master regulators that label *where* a cell sits
along a body axis and strongly influence what it builds. This project adopts that
*role* without introducing a cell-type enum: positional identity is carried by
**reserved internal GRN genes** — same genome, same cell entity, different
expression in different places.

**Design (fits Option B and the GRN from step 1):**

- **Reserved slots.** Carve out a small ordered block of internal genes —
  e.g. `POS_ID_0 … POS_ID_{K−1}` with `K ≈ 3–4` — permanently typed as
  positional-identity genes. Like input/output slots, they are **never
  deactivated or repurposed** once reserved in the layout. Count them in `G_max`
  from step 1; wire them at step 11.
- **Regulators, not actuators.** Positional-identity genes do **not** drive
  `motility` directly. They modulate other genes and §2 channels (`rigidity`,
  `contract`, `adhesion_tag`, `photosynthesis`, …) through outgoing weights in
  `W`. Evolution tunes *what* each address builds, not whether addressing exists.
- **Positional inputs (step 11).** Each tick, clamp new GRN inputs from the cell's
  place in its cluster: morphogen field samples (step 10), distance or coordinate
  along a **cluster body axis**, neighbor/bond topology signals. Adding these is
  the same additive input-column pattern as §2.
- **Developmental lock-in.** Positional-identity genes use **high `tau`** (slow
  leak) and strong self-recurrent weights so expression settles into stable
  attractors — "segment identity" that persists once set, analogous to Hox
  maintenance. Free internal genes may stay fast; identity genes are the slow
  layer.
- **Optional colinearity.** Slots are ordered on the genome (`POS_ID_0` = anterior
  pole of the identity code, `POS_ID_{K−1}` = posterior). You may optionally
  bias wiring so upstream morphogens feed lower-index genes first — a design dial,
  not a requirement for the first pass.
- **No `CellType::Skin`.** A "skin" cell is a cell whose positional-identity
  attractor + channel expression happens to match barrier-like parameters (high
  `rigidity`, low `phagocytosis`, specific `adhesion_tag`). Species and tissue
  names remain posthoc clustering over expression (§2).

**Why reserved slots, not emergent-only?** Step 10 alone can produce differentiated
blobs via Turing patterns and attractors. Reserved positional-identity genes target
**repeatable segmented body plans** (A–B–A–B along an axis) — the step from blob
to worm-like organization — without hardcoding anatomy.

**Growth prerequisites (step 11, not step 3 alone):** real Hox works with
**embryonic growth** — segments appear as the body elongates. Division in step 3
spawns a free daughter at an offset; step 11 adds **developmental division** on
top (see step 11 exit gate). Until then, positional genes have little to organize.

---

## 4. Parallelism & distribution invariants

We're not parallelizing yet, but every choice today should stay compatible with
multi-threading on one machine *and* spatial sharding across machines later.
Adhere now; the optimization becomes mechanical.

1. **A tick is a pure function:** `next = step(prev, rng, params)`. No hidden
   mutation, no module state, no singletons.
2. **No global mutable state.** RNG, params, tick, time all live on
   `Simulation` / `SimState`. No `static` locals retaining state.
3. **RNG is per-cell or per-task, not global.** For per-cell randomness, use a
   counter-based RNG keyed by `(cell_id, tick, op_id)` or a per-cell seed.
   `Simulation::rng` is for init and serial fallback only.
4. **Double-buffer mutable state.** Read "current," write "next," swap. No
   system reads-then-writes the same field within a tick.
5. **Locality via spatial hash.** All neighbor-dependent work goes through the
   hash (step 4). No `O(N²)` anywhere.
6. **Deterministic reductions.** Same numeric result regardless of iteration
   order; default to stable id-order.
7. **Compound cell IDs.** Identity is conceptually `(region_id, local_id)`.
   Today `(0, idx)`; store packed in a `uint64_t` so regions can shard later.
8. **Hardware-portable snapshots.** Fixed-width little-endian; no pointers, no
   padding-sensitive layouts.
9. **Systems own no long-lived state.** A system is conceptually a free
   function `system(prev, next, params)` — trivially `parallel_for`-able later.
10. **Renderer reads from sim; sim never reads from renderer.**

When in doubt: *"could two threads run this without locking?"* If the answer
needs more than two sentences, fix the design now.

---

## 5. Where we are (June 2026)

The backend is a SoA particle simulator in C++20 (Eigen, raylib, rlImGui) with
an in-process dev renderer and fixed-timestep loop.

**Standing on solid ground — done and signed off:**

- **Integration & world** — overdamped motion (velocity = force / drag; cells
  in water carry no momentum), bounded tank with clamping walls, `dt` in
  seconds, deterministic per seed (tested).
- **Dev renderer** — `Camera2D` (pan/zoom/reset), cells as circles, ImGui
  overlay (tick, FPS, cell count, total energy, sun intensity, pause, time
  scale), `F1` to toggle. Renderer reads `SimState` only.
- **Energy bookkeeping** — per-cell `energy`, per-tick upkeep, immediate
  death on starvation: cells are marked dead and removed by a stable end-of-tick
  compaction (`remove_dead_cells`) over the `for_each_field` registry.
- **Environment clock & depth** — global `sun_intensity` over a day cycle with
  a night floor; per-cell `current_sun_intensity` from depth attenuation;
  renderer shows depth bands. Light is computed but does **not** yet affect
  survival — that coupling is intentionally deferred to the metabolism step.

**Honest current behavior:** populations go extinct. Nothing replenishes
energy, and cells pass through each other (no collisions yet). Every step below
exists to change one of those symptoms.

**Deliberately skipped:** bootstrap food grid, headless/CLI mode. We go
straight to substrate metabolism and keep the visual dev loop.

---

## 6. The path

Each step names its **exit gate** (what must become true), a short **clear when**
(how you'll know you're through), and a **sit with** (the judgment call that
matters more than the code). Steps are ordered by dependency.

**Steps 1–3 are the core evolutionary loop** and should be built in series:
the GRN that moves a cell (1), the light reaction that rewards where it moved
(2), and division that lets the winners reproduce (3). Once that loop turns,
everything after enriches it — more inputs for the GRN, more chemistry,
bonds, scale — all **additive**, never a rewrite.

> **Working agreement:** lead, don't dictate. The gates describe the
> destination; the implementation is yours to discover.
>
> **No-stopgap rule (your call):** the GRN is the control substrate from day
> one. We never fake a behavior with a throwaway fixed bias and replace it with
> a network later. We build the network once, with whatever senses exist, and
> feed it more over time.

---

### Step 1 — Genome + GRN: the cell decides how it moves

**Exit:** a per-cell genome in the **Option B layout** (§3.3 — capacity arrays
for weights, biases, node/connection active masks, gene IDs, node roles, sized to
`G_max`) builds the recurrent GRN of §3.2. Each cell also carries an
**expression-state vector** (one `[0,1]` level per gene), **double-buffered**
(read current, write next, swap — invariant #4) and **reset at birth** (§3.3).
Each tick: clamp the input genes from what already exists (local light
`current_sun_intensity`, depth `y`, own energy), update every active non-input
gene with the leaky-integrated sigmoid rule (§3.4–§3.5) over its **active**
connections, then read the **motility** output gene(s) as a thrust folded into
the Verlet `(ax, ay)` accumulation. The input and output gene slots (motility,
photosynthesis, divide, mate, …) are reserved and permanently typed; internal
genes and connections may be active or not.

Also at the end of this step: a **cell inspector** — click a cell to open a panel
showing its info (energy, position, `sex`/genome summary) **and a live view of
its GRN** that renders each gene as a node **lit at an intensity equal to its
current expression level**, updating every tick. This is the debug tool that
makes the rest of the project legible — you watch the network *think*.

**Build guide (conceptual order — you decide the code shape):**

1. **Pick `G_max`** and the slot layout — reserved input slots, reserved output
   slots, a reserved block of **positional-identity internal slots** (§3.12 —
   inactive until step 11), and the rest free internal (§3.6: e.g. ~3–4 inputs,
   output slots for the §2 channels, ~3–4 `POS_ID` slots, ~6–10 free internal).
   Fixes all array sizes.
2. **Genome per cell** — `W` (`G_max²`) + biases + **per-gene `tau`** + node mask +
   connection mask + gene IDs + role tags; init with a *small* active topology,
   small weights, and `tau` in a sane range (e.g. a few × `dt`, floored at `dt`);
   `vector<Genome>` parallel to the SoA; hook into `remove_cell`.
3. **Expression per cell** — current + next buffers, length `G_max`; reset on
   birth.
4. **One tick of GRN** — clamp inputs → for each active non-input gene: weighted
   sum over active incoming connections (§3.4) → sigmoid, optionally scaled
   (§3.5) → leaky step toward target → write next buffer → swap. Inactive
   nodes/connections contribute nothing.
5. **Read motility outputs** → add to `ax`/`ay`; **remove or zero init
   velocities** so movement is visibly GRN-driven, not leftover drift.
6. **Debug sanity** — log one cell's input levels, one internal, motility output
   across ticks; confirm same genome, different light → different thrust.
7. **Cell inspector (visualization)** — picking: convert the mouse click to world
   space (you already have `Camera2D`) and select the nearest cell within its
   radius; track a `selected_cell` id. Panel: an ImGui window (the overlay exists)
   showing cell info **and** the GRN — draw active genes as nodes (grouped
   input / internal / output), each filled at brightness ∝ its **current
   expression level** so the network visibly lights up and pulses tick to tick;
   draw active connections (optionally tinted by weight sign). Read-only; the
   renderer/overlay still only *reads* `SimState` (invariant #10). Selection must
   survive `remove_cell` swap-and-pop (select by stable cell id, not array index,
   or clear on death).

**Clear when:** cells move because the **network computed thrust from real
inputs** — not from init velocities, not from a fixed bias; the *same* genome
produces different thrust in light vs dark because its inputs differ; expression
state visibly **resets at birth** and is never copied between cells; nothing
reads a hardcoded velocity anywhere. **And:** clicking a cell opens a panel with
its info and a live GRN view whose gene nodes brighten/dim with their expression
levels each tick — verify a gene you can reason about (e.g. the light input)
tracks the cell's surroundings in real time.

**Sit with:** which inputs to clamp first (absolute light is enough for
depth-seeking — light is monotonic in depth — so skip gradient sampling for now).
`G_max` and starting active topology (§3.6). **`tau` is per-gene and genome-encoded
from the start** (§3.3) — pick its init range and mutation step, and keep it
floored at `dt`. Add sigmoid scaling (§3.5) only if genes look saturated and inert. **Above all:
get the §3.3 layout right now — reserved I/O slots, active masks, and stable gene
IDs — because step 3 (mutation) and step 5 (sexual crossover) both build directly
on it.** Even though crossover isn't live yet, **assign gene IDs from the start**;
retrofitting them later is the rewrite you're avoiding.

---

### Step 2 — Light makes energy (the first thing worth controlling)

**Exit:** a **light-only** photosynthesis reaction — each tick a cell gains
energy ∝ its **`photosynthesis` output gene** × genome capacity ceiling × local
light (`current_sun_intensity`), against upkeep. The output-gene slot already
exists from step 1; here you wire its consumer. No grids, no gas: just the light
you already have. Light now affects survival, so *where the GRN swims* — and
*whether it chooses to photosynthesize* — finally has consequences.

**Clear when:** a cell parked in bright water banks energy and outlives one left
in the dark; varying the `photosynthesis` capacity scalar measurably changes
lifespan; a cell whose GRN climbs toward light survives longer than one that
sinks. Extinction becomes a *tunable balance* rather than a certainty — though
without reproduction the population still trends down.

**Sit with:** where upkeep sits relative to intake; whether respiration is a
cost term yet or waits for the gas cycle. This is the deliberate **light-only
cut** you chose — the CO₂/O₂ cycle is an *enrichment* (step 7), not a
prerequisite for photosynthetic ability to matter.

**Depends on:** step 1 (genome capacity); light is already in place.

---

### Step 3 — Division + mutation: evolution actually runs

**Exit:** the **`divide`** output gene's level is treated as a per-tick
probability (§3.8) — when energy permits and the per-cell RNG roll succeeds, the
cell divides **asexually**: parent halves its energy, a daughter appears at a
small offset. The daughter inherits the **Option B genome with mutation** — the
full operator set from §3.9: weight/bias perturbation **and structural mutation**
(toggle a connection, activate/deactivate an internal gene, assigning a fresh
**gene ID** to any newly activated gene). Its **expression state is born fresh,
not copied** (§3.1). The loop closes — the GRNs that bank the most energy leave
the most daughters, and network topology starts evolving immediately.

**Clear when:** at ~10× the population **does not wipe out**; over generations
you *see* behavior shift (cells drifting toward the lit band) because the
light-seeking GRNs are the ones reproducing; you can observe lineages with
**different active topologies** (some leaner, some with more internal genes); two
recent clones behave differently because working memory isn't inherited.
**Phototaxis here is your first evolved behavior — out of the GRN, not a coded
rule.**

**Sit with:** mutation rates are dials between a frozen population and noise that
drowns selection — and **structural** mutation rate is a *separate* dial from
weight `sigma` (topology changes are big, disruptive jumps; keep them rarer).
Does `divide` need an explicit energy gate on top of the probability? Is there a
small **upkeep cost per active internal gene/connection** so "brain size" trades
off against survival (§3.6)? Stability is a *system* property — intake, cost,
threshold, initial energy, mutation rates all interact.

**Depends on:** step 2. This is the first step where **selection** exists.
Sexual reproduction (step 5) reuses this step's gene IDs for crossover.

**Note:** step 3 division spawns a **free** daughter (no bond to parent). Bonded,
axis-aware, asymmetric **developmental division** — the growth mode that makes
positional identity meaningful — is **step 11**, after bonds (9) and morphogens
(10).

---

### Step 3V — Visual pass (raylib + GLSL)

*Numbered 3V so steps 4–14 keep their numbers.* Once evolution runs (step 3),
the sim is finally worth looking at — and *seeing* lineages spread is the
fastest feedback you'll have on whether selection works. Stays on **raylib +
GLSL** (decided): raylib already has shaders, render textures, and instancing;
the hard part is learning shaders, and GLSL transfers to any later backend.
The renderer stays a pure reader of `SimState` (invariant #10).

**Exit:** the dev renderer gains, in roughly this order:

1. **Lineage colour** — daughters inherit the parent's colour with a small
   random drift on division (step 3), so lineages read as colour families.
   (Not a genome hash: one mutation would jump the colour completely.)
2. **Colour-by toggle** — lineage / energy / photosynthesis output / motility
   output / age. Same cells, different lens.
3. **Water background** — one vertical gradient (replaces the 720 per-row
   rectangles), day/night tint with sunrise and sunset colours.
4. **Instanced cell rendering** — all cells in one batched draw call; the base
   for per-cell shading and for large N later.
5. **Cell look (fragment shader)** — soft radial gradient body, membrane
   outline, nucleus dot, brightness/pulse with energy.
6. **Motion** — fading trails; a small tail/flagellum opposite the thrust
   direction.
7. **Water life** — light rays / caustics from the surface, slowly drifting
   particles for depth and parallax.
8. **Post-processing** — scene drawn into a render texture, then bloom and
   vignette (and optional colour grading) over the whole screen.

**Clear when:** you can tell lineages apart at a glance and watch one take over
the lit band; colour-by-energy makes starving regions visible; all of the above
together holds 60 fps at the cell counts step 3 produces (check the in-app
profiler / Tracy — render cost should show as its own zone).

**Sit with:** what each visual *means* — prettiness that hides information is a
regression. Keep every effect toggleable. Instancing (4) before per-cell
shaders (5), or the draw-call count eats the frame.

**Learning path (shaders from zero):** *The Book of Shaders* (free, online) for
fragment-shader basics; Shadertoy to experiment live; raylib's
`examples/shaders/` for how raylib loads and feeds shaders (`LoadShader`,
`BeginShaderMode`, `SetShaderValue`, `RenderTexture2D`).

**Depends on:** step 3 (division → lineages worth colouring). Items 3, 4, 7, 8
don't strictly need step 3 and can be pulled earlier if you want a break from
sim work.

**Later visuals stay in §8:** procedural per-cell shader from channel
expression (needs steps 7/9), blob/metaball rendering for bonded clusters
(needs step 9), field rendering + LOD (needs step 6 / 12).

---

### Step 4 — Cells occupy space

**Exit:** neighbor lookup is `O(N)` via a spatial hash; cells can't freely
interpenetrate (soft repulsion); position genuinely competes for the lit band.
Local crowding can now be exposed as a **new GRN input** — the first additive
sense beyond the environment clock.

**Clear when:** dense regions pack/stack instead of overlapping points; two
coincident cells separate; at fast-forward you see cells jostling for surface
light, and — if you wire crowding into the GRN — evolving to avoid shaded
crowds. Add drag / small Brownian kicks if cells crystallize into a lattice.

**Sit with:** repulsion alone vs. drag + noise for an "aqueous" feel. This is
also where you **prove the column-append path**: adding the crowding input to
the GRN should touch only the network's input assembly and weight shape, nothing
downstream.

**Depends on:** step 1; strengthens 2–3 and everything after.

---

### Step 5 — Sexual reproduction (two sexes + crossover)

**Exit:** cells gain a heritable **`sex`** trait (§2 — a mating type, e.g.
male/female) and a **`mate`** GRN output (willingness to reproduce sexually).
When two contacting cells of compatible `sex`, both expressing `mate`, have
enough energy, they produce one offspring whose genome is built by **crossover**
of the two parents' genomes **aligned on gene ID** (§3.11), then mutated.
Offspring expression state is born fresh (§3.1). Asexual `divide` (step 3) still
exists — a lineage's mix of the two is itself under selection.

**Clear when:** sexual offspring appear that carry a **recombination** of both
parents' genes (not a clone of either); `sex`-incompatible pairs don't breed;
over a run you can see whether lineages favor asexual, sexual, or mixed
strategies. Gene-ID alignment means crossover combines *corresponding* genes, so
recombined offspring are usually viable rather than scrambled.

**Sit with:** how `sex` is determined (single bit vs small enum vs
genome-threshold) and which pairings are compatible. Who pays the energy cost.
The disjoint/excess-gene inheritance rule (from fitter parent vs random, §3.11).
Whether `mate` and `divide` share an energy budget. This is the step the §3.3
gene-ID layout was designed for — if step 1 skipped IDs, you'd be retrofitting
them now.

**Depends on:** step 4 (proximity/contact for mate-finding) and the gene IDs laid
down in steps 1 & 3. Independent of the field/metabolism enrichments.

---

### Step 6 — A field, not just particles

**Exit:** at least one scalar field lives on a spatial grid over the world,
receiving deposits, diffusing, and decaying each tick; the sim samples the local
value at any cell position. This is the shared substrate for the gas cycle
(step 7) and chemical signaling (step 10).

**Clear when:** the field evolves sensibly with zero cells present; with cells
depositing, structure appears and spreads; sampling at `(x, y)` is defined and
stable at the world edges.

**Sit with:** grid resolution vs world size; the double-buffer discipline
(invariant #4); whether the field lives on `Simulation` or `SimState`. Build it
reusable — both later consumers (gas, signaling) ride on it.

**Depends on:** nothing new; do it whenever the soup is stable enough to enrich.

---

### Step 7 — Atmosphere: photosynthesis becomes a cycle

**Exit:** CO₂ and O₂ fields on the step-6 infrastructure; the light-only
reaction from step 2 becomes **gas-limited** and **gas-emitting** —
photosynthesis draws CO₂ from the cell's local grid cell and **secretes its O₂
byproduct back into it**; respiration trades the other way (draws O₂, secretes
CO₂). Each cell both reads its reactant from, and deposits its byproduct into,
the same local grid cell. Both fields diffuse and decay toward baselines.

**Clear when:** a dense photosynthetic patch locally depletes CO₂ and
**self-limits**; respiration cost couples to local O₂; the carbon/oxygen loop is
visible in the field overlay. Medium-specific (air vs water) rules stay out —
that's Axis M.

**Sit with:** baselines, diffusion/decay rates, how hard CO₂ limits
photosynthesis. This is an *enrichment* of step 2's energy path — an added
limiting term, not a rewrite.

**Depends on:** steps 2 and 6.

---

### Step 8 — Heterotrophy

**Exit:** cells with high `phagocytosis` (a GRN output) gain energy from
neighbors in contact; predation is channel-driven, never a species flag. The
step-4 hash is load-bearing here.

**Clear when:** producer-like and predator-like strategies coexist in one run
without instant collapse; contact (not distance) gates eating; tune only after
step 3 persistence is solid.

**Depends on:** steps 4, 2 (and 7 if you want gas-limited predators), 3.

---

### Step 9 — Multicellularity without a multicell type

**Exit:** bonds form on collision between compatible cells (gated by
`adhesion_tag` compatibility × `openness`); bond springs integrate through the
same Verlet path as every other force; division can leave parent and daughter
bonded via a heritable `stay_bonded` trait (probability or genome scalar); bonds
break under stress; cell death rewrites every bond that referenced the moved cell.
`stay_bonded` is the **foundation for developmental growth** — without it, every
division produces a free floater and clusters cannot elongate by adding cells.

**Clear when:** connected components emerge, persist, and break on their own;
the cluster-size distribution is interesting to watch; clonal multicellularity
is a strategy selection can find; **no `Organism` struct owns truth.**

**Sit with:** rest length, stiffness-from-compatibility, and break thresholds
are the dials between "permanent crystal" and "everything falls apart." This is
where the single-cell ↔ multicellular spectrum actually lives. Full **segmented
growth** (axis, asymmetric division, positional identity) lands in step 11.

**Also here — rigidity limits eating (planned with the user, 2026-10-18).** Once
cells carry `rigidity` (the "cell wall" channel), it should cut both ways, as in
nature (bacteria and plant cells have walls and can't engulf):
- a **rigid eater** engulfs poorly — `phagocytosis` effectiveness × (1 − rigidity);
- a **rigid prey** is harder to eat — feeding rate on it × (1 − rigidity), so walls
  are also armour.
This makes "photosynthesize behind a wall" vs "stay soft and eat" a real trade-off.

**Depends on:** step 4 (collisions) and step 1 (genome).

---

### Step 10 — Signaling and differentiation: the GRN grows senses

**Exit:** the network from step 1 gains **chemical communication** — cells
`secrete` (a GRN output) into the step-6 fields and read neighbors' chemicals as
new GRN inputs (gated by `sensitivity`). Add a second chemical with different
diffusion/decay so activator/inhibitor (Turing) patterning is possible. This is
*not* introducing the GRN — it already runs; it's giving it senses and a voice.

**Clear when:** two cells with **identical genomes express differently** because
their local chemical context differs; behavior depends on sensed chemistry, not
just light and position; you can hand-set weights to produce a deliberate
pattern (a sanity check) before trusting evolution to find them. Differentiation
is most striking inside bonded clusters → the first **undifferentiated** body
plans (layered blobs, chemical stripes). **Segmented, axis-organized bodies**
are step 11.

**Depends on:** step 6 (fields); strongly benefits from step 9 (clusters).
Wiring secretion/sensing is, again, additive GRN I/O — no consumer changes.

---

### Step 11 — Positional identity & developmental growth

**Exit:** the reserved **positional-identity internal genes** (§3.12 —
`POS_ID_0 …`) are wired into the GRN with positional inputs and developmental
division rules so clonal clusters can **elongate into segmented, differentiated
bodies** rather than amorphous blobs. Concretely:

1. **Axis establishment.** Each connected cluster derives a **body axis** from
   cell-local signals — no cluster struct owns it. Simplest bootstrap: the
   **founder cell** (lowest `cell_id` in the component, or first to bond) breaks
   symmetry; axis coordinate for each cell = projection onto a direction defined
   by founder → centroid, bond-graph PCA, or a morphogen gradient (step 10).
   Expose axis position (and optionally polarity: anterior vs posterior) as new
   **GRN inputs**.
2. **Bonded division (`stay_bonded`).** When `divide` succeeds inside a cluster,
   parent and daughter form a **bond** (gated by `stay_bonded` genome trait /
   later GRN modulation). Daughter spawns at a small offset **along the local
   growth direction** (parent→daughter vector aligned with body axis or last
   bond), adding a cell to the chain/blob instead of a free floater.
3. **Asymmetric division.** Daughter inherits the same genome but lands in a
   **different positional context**: offset placement along the axis, distinct
   morphogen exposure (sample field at daughter spawn point; parent and daughter
   may see different chemical levels), and optionally a small **developmental-age**
   or **lineage-depth** scalar as a GRN input. Same genome + different inputs →
   different positional-identity attractors (§3.7).
4. **Positional-identity gene wiring.** Clamp morphogen + axis inputs; positional-
   identity genes integrate with **high `tau`**; their expression modulates §2
   channels (`rigidity`, `contract`, `adhesion_tag`, …) via `W`. Inspector shows
   `POS_ID_*` nodes lighting up differently along the cluster.

**Clear when:** a clonal cluster **grows by division** while staying connected;
cells at different positions along the axis **express different `POS_ID` patterns**
and channel profiles under the **same genome**; you can hand-tune one genome to
produce a visible **segment-like repeat** (sanity check) before trusting
evolution; without step 11 mechanics, the same genome in a blob stays a blob.

**Sit with:** how many `POS_ID` slots (`K`); axis definition (founder vs PCA vs
pure morphogen); whether `stay_bonded` is genome-only or GRN-modulated at step 11;
how strongly asymmetric placement shifts morphogen input vs axis input. This is
**post-abiogenesis morphogenesis** — not chemical origin-of-life, but real
**gene-based body organization** on top of the existing GRN.

**Depends on:** steps 9 (`stay_bonded`, bonds), 10 (morphogens for patterning
and asymmetric daughter context), and step 1 (reserved `POS_ID` slots + GRN).
Step 3 division must remain for bootstrap; step 11 **extends** it inside clusters.

---

### Step 12 — Scale and names

**Exit:** a derived cluster view over the bond graph (connected components +
per-cluster aggregates); rigid-body and sleeping-island fast paths; cluster
persistent IDs for notable bodies above a size threshold; a notable-organisms
history written to disk. The sim stays cell-authoritative throughout.

**Clear when:** cell count climbs an order of magnitude above today without
unusable frame times; you can point at "that big purple thing" and have it mean
one cluster across many ticks; the history directory accumulates snapshots
(this is the seed of future curation).

**Sit with:** the rigid fast path and sleeping islands are where the cell
budget goes from thousands to 10⁵–10⁶ on one CPU thread. Honor invariant #3
(per-cell RNG) here so parallelism stays mechanical later.

**Depends on:** step 9; benefits from step 11 (segmented clusters worth naming).

---

### Step 13 — World column (Axis M)

**Exit:** the tank becomes a side-view water column — surface at the top, floor
bounce at the bottom, a sharp air/water line, gravity + buoyancy, medium-
specific gas rules, aerial vs aquatic respiration, and desiccation modeled as
accelerated energy drain (no instant death on crossing the surface).

**Clear when:** organisms straddle the surface and survive or fail based on
channels and local medium — never an unlock tier; underwater-first stays the
default primordial mode; the renderer shows a sky band above the surface.

**Sit with:** horizontal "more world than the viewport" — camera pan, selectable
small/medium/large tank sizes, maybe a background, eventually toroidal wrap — is
a world-shape decision to make *when you arrive here*, not before. Keep the
reflecting box until then.

**Depends on:** multicellular ecology (steps 8–9), morphology (step 11), and
metabolism (steps 2 & 7). Deliberately deferred until then.

---

### Step 14 — Products beyond the dev sim (post-MVP)

**Exit:** curation tooling (browse the step-12 history, freeze organisms into a
species library on disk), an optional web viewer (websocket broadcast + canvas
client), and a public-mode runtime that seeds curated species alongside fresh
soup.

**Clear when:** you can freeze an interesting run artifact and replay or
broadcast it without forking the engine.

**Architectural prerequisites already designed in:** persistent cluster IDs
(step 12), portable snapshots (invariant #8), compound cell IDs (invariant #7).

---

## 7. Dependency map

```
[done: integration, renderer, energy/upkeep/death, day/night + depth]
        │
        ▼
   ┌──────────────────── CORE EVOLUTIONARY LOOP (build in series) ───────────────────┐
   │  1  genome + GRN → movement   ──►   2  light-only photosynthesis   ──►   3  asexual division + mutation  │
   │  (Option B: capped, evolvable     (where you swim matters)        (winners reproduce → PERSISTENCE,      │
   │   topology + gene IDs)                                              topology starts evolving)            │
   └─────────────────────────────────────────────────────────────────────────────────┘
        │                                   (then enrich — all additive)
        ├─ 3V visual pass: lineage colour, shaders, instancing, post-fx (raylib + GLSL)
        ├─ 4  spatial occupancy (+ crowding sense for the GRN)
        │        └─ 5  sexual reproduction (two sexes + gene-ID crossover)   [needs 4; uses IDs from 1 & 3]
        ├─ 6  diffusing field infrastructure
        │        └─ 7  CO₂/O₂ grids → photosynthesis becomes a gas-limited cycle
        │        └─ 10 signaling: GRN gains secretion + chemical senses → differentiation
        ├─ 8  phagocytosis (needs 4)
        └─ 9  adhesion / bonds + stay_bonded (needs 4)
                 └─ 10 morphogens (needs 6; benefits from 9)
                      └─ 11 positional identity + developmental growth
                           (POS_ID slots, axis, bonded/asymmetric division)
                           └─ 12  clusters & performance
                                    │
                                    ▼
                          13  world column (Axis M)
                                    │
                                    ▼
                          14  products (post-MVP)
```

---

## 8. Parallel track — dev renderer upgrades

The renderer stays a pure consumer of `SimState` (invariant #10), and upgrades
land progressively as the sim becomes worth photographing. The first batch
(lineage colour, gradient water, instancing, cell shader, trails, light rays,
particles, bloom/vignette) is **step 3V**. What remains here needs later steps:

- **Procedural per-cell shader** — paint each cell from its channel expression
  (chlorophyll-green for photosynthesis, spiky red for phagocytosis, hard edges
  for rigidity). Unlocks once cells carry channel expression (steps 1, 7, 9).
- **Field rendering + LOD** — merged organic blobs at low zoom, sprites zoomed
  in, automatic crossfade.
- **Blob / metaball rendering** for bonded clusters (needs step 9).
- **Multi-renderer coexistence** — dev raylib + future web + optional PNG dump
  all attach to one `Simulation`.

---

## Parallel track — readability (understanding what evolved)

The sim produces lineages and behaviours faster than anyone can read them. This
track makes "who is related, and what do they do?" answerable at a glance — for
you now and for future users (curation, public mode). All of it **reads** the sim;
none of it changes behaviour. Pick items up between roadmap steps.

- **R-1. Named clades.** Periodically cluster genomes (posthoc — the roadmap's
  "species are clustering, never an enum"). The top N clades get distinct,
  *stable* colours (a categorical palette, not a hue random walk) and a legend
  with counts. A clade keeps its colour/ID across re-clusterings by matching to
  the previous clustering. New lens: **clade**.
- **R-2. Family highlight.** Select a cell → its relatives light up, everyone else
  dims (slider: how far back to count as family — siblings → whole clade).
  Needs a heritable `parent_id` per cell plus a compact birth record (parent,
  tick) — cheap, and the seed of a phylogeny later.
- **R-3. Trait sliders.** Each cell (and each clade, averaged) shown as a set of
  sliders between two poles, **measured from behaviour** over a recent window,
  not read off weights. First set:
  - photosynthesis: *rarely* ↔ *flat out* (mean output)
  - light seeking: *ignores light* ↔ *follows the sun* (how depth tracks light)
  - activity: *drifter* ↔ *restless* (mean thrust)
  - reproduction: *slow* ↔ *prolific* (divisions per day)
  - crowd response: *packs in* ↔ *spreads out* (thrust vs crowding)
  - brain: *lean* ↔ *complex* (internal genes + connections)
  Lives in the inspector (per cell) and the clade legend (per clade).
- **R-4. Population dashboard.** A panel over time: stacked area of clade sizes
  (who's winning, when lineages split or die), plus trait-slider distributions
  for the whole population (histograms) so you can watch traits shift as
  selection works. Data sampled every N ticks into a ring buffer app-side.

Order suggestion: R-2 (needs only `parent_id`) → R-1 (clustering) → R-3 → R-4
(builds on clades + traits).

Later ideas, not planned: a phylogeny tree panel; colour from a genome
fingerprint; trait glyphs on the cell itself; a one-line hover card.

**Optional observability aside:** a one-key CSV snapshot (one row per cell) and
a throwaway Python scatter plotter become genuinely useful once energy-balance
and persistence tuning (steps 2–3, 7) gets fiddly. Not a gate — add it the first
time the overlay isn't enough.

---

## Parallel track — performance & OpenMP (learning from scratch)

The per-cell sense+GRN update is the natural parallel target: within one tick,
each cell's update is **independent** *if* expression state is double-buffered
(read this tick's buffer, write next tick's — already required by step 1 and
invariant #4). Pick this up when that loop is the bottleneck, or sooner if you
want to learn it on a small, safe loop. **Prerequisite:** double-buffered
expression state.

- **O-1. Learn the model first.** Fork-join, parallel regions, work-sharing
  (`#pragma omp parallel for`), data-sharing clauses (`shared` / `private` /
  `firstprivate`), `reduction`, and **data races**. *Done when* you can explain
  why two threads writing the same variable without synchronization is undefined
  behavior.
- **O-2. Build with OpenMP on.** Wire it into CMake (`find_package(OpenMP)`,
  link `OpenMP::OpenMP_CXX`; MSVC uses `/openmp`). *Done when* a trivial
  parallel-for prints from multiple threads.
- **O-3. Lock in a serial oracle.** Snapshot N-tick output for a fixed seed
  *before* parallelizing. This is your correctness reference for everything
  below.
- **O-4. Parallelize the read-only per-cell GRN update.** The innermost loop:
  each cell senses and steps its GRN, reading the current expression buffer and
  writing the next — pure per-cell, **no shared writes**, the safe first target.
  *Done when* results match the serial oracle and you measure a speedup.
- **O-5. Keep shared writes out of the parallel region.** Identify the writes
  that touch shared structures — spatial-grid insertion, division **and sexual
  reproduction** (both append to the SoA), pheromone/signal deposits — and handle
  them *outside* the parallel loop: a serial pass after the parallel sense/step,
  per-thread accumulation + merge, or atomics where genuinely needed. *Done when*
  a race check is clean and determinism still holds. (Option B's fixed-capacity
  genome arrays keep the per-cell GRN update rectangular, which is what makes the
  parallel region clean in the first place.)
- **O-6. Mind false sharing & scheduling.** Measure before tuning; try
  `schedule(static)` vs `dynamic`; avoid threads hammering adjacent cache lines.

**Determinism caveat:** parallel floating-point reductions can reorder additions
and break bit-exact determinism (invariant #6). Either keep reductions in stable
id-order (serial reduction) or relax the determinism check to a tolerance —
decide deliberately.

**Resources:** Tim Mattson, *Introduction to OpenMP* video series (free,
canonical beginner course) — *start here*; Mattson/He/Koniges, *The OpenMP
Common Core* (MIT Press); the *Hands-On Introduction to OpenMP* exercise set;
Microsoft Learn's OpenMP docs (you're on MSVC, `/openmp`); the spec at
openmp.org.

---

## Product track — a game on top of the engine (planned with the user, 2026-10-18)

The engine stays research-grade (deterministic, headless, census, balance checks);
a game layer sits on top. Not started — these are recorded so engine work keeps them
cheap. Order is a suggestion.

**Cheap now, expensive later (do alongside engine work):**
- **P-1. Save / load snapshots.** Whole-world save files (sim state + genomes + RNG
  position + params), portable per invariant #8. Players expect it; research needs it
  to resume and share runs.
- **P-2. Scenarios as data.** A scenario file = starting world (cells / seeded species),
  parameter overrides (the named registry behind `--set`), and optional goals. Same
  shape as `balance/targets.json`; also the natural Steam Workshop unit.
- **P-3. Keep sim and UI apart** (already true). The game UI is built fresh; the dev
  overlay stays for debugging.

**The game itself:**
- **P-4. Time-to-interesting under a minute** — seeded "living" starts (a saved,
  already-evolved world) or quick-start scenarios instead of 1000 random founders.
- **P-5. Player agency** — god tools (light, nutrients, toxins, catastrophes), breeding /
  curation (freeze a species, release it elsewhere — step 14), scenario goals
  ("evolve a predator in 200 days", "survive an ice age").
- **P-6. Readability as product** — the readability track (clades, family, trait sliders,
  dashboard) becomes the main UI; tutorial; plain-language tooltips (already in-world).
- **P-7. Sharing** — export / import creatures and worlds; Steam Workshop for scenarios.
- **P-8. Shipping basics** — settings, stability (crash reports), installer / packaging,
  Steamworks (achievements, Workshop, cloud saves), store page.

- **P-9. Player-designed life** (asked for by the user, 2026-10-18) — before a run, players
  set world parameters and **design founder genomes**: switch internal genes on, draw
  connections between genes in the network view, set weights / biases / tau, pick traits
  (size, photosynthesis capacity, sex), then seed the world with them and watch evolution
  take over (or lock mutation off for a pure "does my design work?" test).
  Already in place: the named parameter registry (`--set`, so world settings are data),
  the sparse genome JSON written by the census (a ready save format for designs), and the
  inspector's network graph (the natural editor surface). Needs: genome *loading*,
  an edit mode for the graph, validation (reserved input/output slots stay fixed; inputs
  have no regulators), and "starting population" entries in the scenario file (P-2).

**Licences:** raylib (zlib), Dear ImGui + ImPlot (MIT), Eigen (MPL2), Tracy (BSD) all
allow commercial release with attribution.

---

## Optional far-future track — Banzhaf ARN encoding (NOT planned)

Option B (§3.3/§3.9) already gives **evolvable, dynamic network size** from day
one, so this is not on the path. It's recorded only as the door you'd open if you
ever want **truly unbounded** genome length and free **gene duplication** beyond
`G_max`: a binary/bit-string genome where genes/connections emerge from
promoter/binding-site matching. The GRN dynamics (§3.2) would be untouched — only
the decoder changes.

- *Only consider if:* lineages are persistently pinned against `G_max` with
  useful behavior still improving, **and** raising `G_max` isn't enough.
- *Cost:* a real decoder to debug, and the clean fixed-function I/O contract gets
  fuzzier (output channels become reserved binding patterns, not fixed slots).

---

## 9. Deliberately not doing yet

- No `Organism` / `Body` struct *as a source of truth*. The derived cluster
  table (step 12) is encouraged; it never owns identity or genome.
- No species as a *simulation primitive*. Species-as-curation-artifact (a
  frozen genome on disk) is step 14. The live sim only ever sees cells and
  genomes.
- No predator/prey distinction. A cell whose metabolism digests other cells
  *is* a predator.
- No huge networks. Network size is **capped at `G_max`** (start ~12–16 genes)
  and evolves *within* that cap (§3.6). We search a tiny weight/topology space
  with mutation + crossover; we don't train models, and we don't allow unbounded
  growth (that's the optional Banzhaf path, not planned).
- No GPU. Eigen on CPU until single-thread N stops being interesting — step 12
  is what defers that day.

---

## 10. Post-MVP (acknowledged, not built)

Real, but out of scope for the steps above. Listed so today's choices don't
preclude them:

- **Curation & species library** — browse step-12 history, freeze organisms
  (founder genomes + full snapshots), tag and save to a library directory.
- **Public-mode runtime** — same binary, different mode; load library, seed
  curated species, keep a primordial spawn rate. Early public worlds stay
  underwater-only.
- **Network / platform layer** — server-thread driver, binary websocket fan-out
  to many viewers, per-client viewport + LOD, ephemeral chat, snapshot/restore.
- **Native packaging** — standalone build with the dev renderer embedded, no
  network code (keeps the Steam path open).
- **Parallelism (single machine)** — multi-thread per-cell systems once
  invariant #3 (per-cell RNG) is in place; sleeping islands parallelize
  trivially.
- **Distribution (multi-machine)** — shard the world into regions with halo
  exchange; compound cell IDs (#7) and portable snapshots (#8) are the
  prerequisites, already designed in.
