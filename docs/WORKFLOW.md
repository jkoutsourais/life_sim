# Workflow — how a step gets built

Every step on the [ROADMAP](../ROADMAP.md) (and every side task big enough to
matter) goes through the same loop. The point: **we agree on what "done" means
before any code exists, and "done" is something a machine checks.**

## The loop

1. **Define together.** Talk through the step: what gets added, and which
   design choices are open. Each choice is presented as numbered options with
   tradeoffs and a recommendation; you pick.
2. **Write the gate spec.** Copy [the template](#gate-spec-template) to
   `docs/gates/NN-short-name.md`. It lists the addition, the decisions made,
   and the **gate tests**: each one named, with what it proves.
3. **Tests first.** Add the gate tests to `backend/tests/`. They should compile
   and **fail** (or not exist yet as behavior) — that proves they test something.
4. **Implement** until the gate tests pass.
5. **Green everywhere.** The *whole* suite passes locally (`ctest`) **and** in CI
   (GitHub Actions, Linux + Windows). Not just the new tests.
6. **Manual checks.** Some gates have things only eyes can verify (e.g. "the
   light node brightens in the inspector"). They're listed in the spec under
   *Manual checks* and ticked off by running the app.
7. **Sign off.** Mark the spec `Status: passed`, update the README progress
   list, commit.

## Enforcement

- **Pre-push hook** (`.githooks/pre-push`): builds app + tests and runs the
  whole suite; a failure blocks the push. Enable once per clone:
  `git config core.hooksPath .githooks`. It checks the working tree, so commit
  or stash stray edits first. Don't bypass it with `--no-verify`.
- **CI** re-runs the suite on Linux + Windows after every push as a backstop.

## Rules

- **A gate is passed only when all its tests exist and the entire suite is
  green.** No moving to the next step on a red suite.
- **Never weaken or delete a gate test to make it pass.** If a test turns out to
  be wrong, change the spec together first, then the test.
- **One step at a time.** Don't start the next gate's code while the current
  one is open.
- **Bugs get a regression test** before (or with) the fix.

## Repo layout

```
README.md            overview, build, controls, progress
ROADMAP.md           design reference + the numbered steps
docs/
  WORKFLOW.md        this file
  gates/             one spec per step: addition + gate tests + status
  STEP1_BUILD_PLAN.md
.github/workflows/   CI: build + test on Linux and Windows
.githooks/           pre-push gate (build + full suite)
tools/               perf_report.py (bench JSON -> summary + charts) + its tests
backend/
  CMakeLists.txt     life_sim_core (lib), life_sim (app), life_sim_bench, tests
  src/sim/           the simulation — no graphics, no raylib
  src/app/           raylib/ImGui dev app; reads sim state, never writes it
  src/inspect/       inspector logic the app draws (graphics-free, tested)
  src/look/          colour lenses + water tint (graphics-free, tested)
  tests/             GoogleTest suite, one file per area
  bench/             life_sim_bench: headless timings + growth exponents -> JSON
```

`src/sim` is built as its own library precisely so tests and CI never need a
window, and so the sim *can't* depend on the renderer (invariant #10).

## Commands

From `backend/`:

```bat
cmake --preset default          :: configure (once, or after CMakeLists changes)
cmake --build --preset default  :: build app + tests
ctest --preset default          :: run the suite
build\life_sim.exe              :: run the app
cmake --preset release && cmake --build --preset release   :: Release build in build-release/
build-release\life_sim.exe --cells 50000                  :: the app at scale
build-release\life_sim_bench.exe                          :: timings + growth exponents (1k..128k cells)
```

## Test conventions

- One file per area: `test_genome`, `test_grn`, `test_physics`,
  `test_lifecycle`, `test_rng`, `test_determinism`, … New areas get a new file
  (add it to `backend/tests/CMakeLists.txt`).
- `TEST(Area, WhatMustBeTrue)` — the name reads as the claim being proven.
- Build tiny hand-made worlds with `tests/test_helpers.h` (`make_blank_genome`,
  `connect`, `add_test_cell`) rather than relying on random init, so a test
  checks one behavior and its expected value can be worked out by hand.
- Whole-sim tests (`Simulation` + `tick_once`) stay small — the suite should run
  in seconds in a Debug build.

## Gate spec template

```markdown
# Gate NN — <name>

Status: defining | in progress | passed
Roadmap: step N (link)

## Addition
What gets built, in a few sentences.

## Decisions
- <choice>: <option picked> — why. (Alternatives considered.)

## Gate tests
| Test | Proves |
|------|--------|
| `Area.WhatMustBeTrue` | … |

## Manual checks
- [ ] <something you verify by running the app>

## Notes
Anything deferred, surprising, or to revisit.
```
