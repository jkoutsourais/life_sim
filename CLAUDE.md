# life_sim — notes for Claude

- Follow [docs/WORKFLOW.md](docs/WORKFLOW.md): every step is co-defined with the
  user (addition + gate tests, written to `docs/gates/NN-*.md`) before code; a
  gate passes only when the whole suite is green locally and in CI.
- Go one step at a time. Present design choices as numbered options with
  tradeoffs and a recommendation. Explain fully but concisely.
- The user writes most code themselves; implement only when asked.
- `backend/src/sim` must never include raylib/ImGui (invariant #10 in ROADMAP §4).
  `backend/bench` links only the sim core too.
- New timed systems go in `ProfileSystem` (`profile.h`) and get a
  `PROFILE_SYSTEM` block; sub-parts name their parent and sit right after it.
- Any new per-cell field in `SimState` must also go in `for_each_field`
  (`sim_state.h`); `FieldRegistry.EveryPerCellVectorIsRegistered` enforces it.
- A pre-push hook (`.githooks/pre-push`, enabled via `core.hooksPath`) blocks
  pushes on a red suite. Never use `--no-verify`. Pushes that close a gate (or say
  `[balance]`, or `LIFE_SIM_BALANCE=1`) also run the 5-min balance check
  (`tools/balance_check.py`, targets in `balance/targets.json`) and block on failure.
- Build/test from `backend/`: `cmake --build --preset default` then
  `ctest --preset default`.
- **UI text describes the world, never the project.** No roadmap steps, gates,
  "not wired yet", "reserved for later" or "will become" in any user-visible string
  (tooltips, labels, gene descriptions). Say what something does *now*, in-world
  (e.g. "has no effect: there's no oxygen in this water"). Code comments may refer to steps.
