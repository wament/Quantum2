# PHASE D2a -- Simulation Lab: a new seed on every re-run (critiques.md:4)

PHASE: D2a. GOAL: pressing Enter on the Lab's results screen runs a NEW shoe, not the same one again, while keeping a run reproducible by the seed it prints. DEPENDS_ON: none. Exemplar: `.summaries/0.5/PHASE_B4.md`.
THE GROUND TRUTH: the seed is a PURE function of the setup. `simlabSeedFor(hands, decks, bankroll, policy)` at `src/Game.cpp:614-622` folds the four setup numbers into one value, and `src/Game.cpp:660` stamps it into `simulationLabSeed_` at every start. So the same setup ALWAYS yields the same shoe: `simlab::demoSummary` is deterministic (`src/SimLabSurface.cpp:239`, `shoe.shuffleWithSeed(seed)` at `:254`, and multi-shoe runs use `shuffleWithSeed(seed + 1u + shoes)` at `:309`). The results screen's Enter re-runs exactly that seed: `src/InputHandler.cpp:319-342` calls `startSimulationLabSession(...)` with the surviving setup, and its comment records C2a's decision -- "the results screen's Enter re-runs the SAME seeded run, in place". The seed rides with the result (`src/SimLabSurface.cpp:56` `formatSeed`, `:84` the "seed" row, `:105` `seedLine`). The operator now wants the opposite default: a fresh seed per re-run.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. Never count tests as the gate.
- Point-in-time claims are `git cat-file -e <sha>:<path>`, NEVER `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4; coder window 131,072 tok (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: `simlab::Phase`'s values and `SimLabSurface`'s row table are append-only. `MenuOption`'s and `AppMode`'s last values key the renderer's dispatch -- append only, and this item needs NO new mode.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`. The Lab's ONLY seed source is `simlabSeedFor` / its successor -- no OS RNG, no second seed source, no new RNG. A session that must not touch the profile uses the ONE predicate `persistsProgress()`.
- WORLD UNITS, never window pixels: legibility asserted at 1280x720 and 1024x640, not 1600x900. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No $HOME guard per test.
- A POSTCHECK that greps a file for a token: that token must NOT be written in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (measured by the harness at c815905, 2026-11-28). The floor is the harness's, NOT a number the coder writes. The floor COUNTS tests; the `-R "<tag>"` check is what RUNS them (trap 32).

```step0
ORDER: 4
ITEM: D2a
TITLE: Simulation Lab -- Enter runs a NEW seed; the printed seed stays reproducible
GOAL: Make the results screen's Enter draw a NEW seed and run that, so repeated runs sample the rules instead of replaying one shoe. Keep reproducibility honest: the seed that produced the shown result stays printed on screen, and a named second key re-runs THAT seed. Name the new-seed entry point so a headless test can call it, and route the re-run through the ONE session starter.
SCOPE:
  - src/Game.cpp
  - include/Game.hpp
  - src/InputHandler.cpp
  - src/SimLabSurface.cpp
  - include/SimLabSurface.hpp
  - tests/test_sim_lab_surface.cpp
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D2a.md
DO_NOT_TOUCH:
  - src/GameRenderer.cpp
  - src/StatsDashboard.cpp
  - src/Replay.cpp
  - src/StrategyTrainer.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 3600  # medium round: one seam, one key, one test group
READ_BUDGET: src/Game.cpp BY RANGE ONLY (file 27,522 tok): grep -n 'simlabSeedFor|startSimulationLabSession|simulationLabSeed_' then +/-40, three times ~= 1,200 tok (anchors :614 :660). include/Game.hpp BY RANGE ONLY (file 17,134 tok): grep -n 'simulationLab' then +/-25, twice ~= 600 tok. src/InputHandler.cpp BY RANGE ONLY (file 20,641 tok): grep -n 'SimulationLab|Phase::Results' then +/-40, twice ~= 900 tok (anchor :319). src/SimLabSurface.cpp whole (4,781). include/SimLabSurface.hpp whole (2,304). tests/test_sim_lab_surface.cpp BY RANGE ONLY (file 9,286 tok): grep -n 'TEST_CASE' then +/-15, twice ~= 900 tok. NEVER open src/GameRenderer.cpp (28,825), src/Game.cpp whole, src/InputHandler.cpp whole, include/nlohmann/json.hpp (~229,993 tok -- BIGGER THAN THE CODER'S WHOLE WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl. Estimated read 10,485 tok.
FIRST_RED_TEST: tests/test_sim_lab_surface.cpp, red first, tagged `SimLab:seed:`. Headless, seeded, no window: (a) start a run, capture its seed, fire the re-run entry point, and assert the NEW run's seed DIFFERS from the first -- today this is red because `simlabSeedFor` is a pure function of an unchanged setup, so the seeds are equal; (b) assert the repeat path reproduces the captured seed EXACTLY and the same summary numbers (hands, net, max drawdown) -- determinism is protected, not removed; (c) assert the setup survives a re-run (hands is not zeroed: `exitSimulationLabSession()` zeroes it, so the re-run must not use it); (d) assert the Lab session makes NO profile write, via the ONE predicate `persistsProgress()`. Print both seeds into .summaries/0.7/RESULT_D2a.md when (a) is red.
MILESTONES:
  - 1. The test is red and prints the two identical seeds.
  - 2. .summaries/0.7/RESULT_D2a.md carries a `SEED-SOURCE:` line naming the one function that now mints a seed and how the repeat path reaches it.
  - 3. ONE seed source and ONE RNG still: no OS RNG, no second generator, no new session starter.
  - 4. The seed line on screen shows the seed of the result being shown, never the next run's.
  - 5. POSTCHECK 1 greps Game.cpp for `simlabRerunSeedFor`: do not write that token in a comment there.
OPEN_DECISIONS: Record in RESULT_D2a.md (a) which key repeats the current seed (the operator asked for a new seed per re-run and named no repeat key), and (b) how a new seed is minted -- a counter over runs of the same setup, so a session's runs are reproducible as a series, versus a monotonic draw. Record both with reasons.
POSTCHECK:
  # RED TODAY: Game.cpp has no named re-run seed entry point (grep -n simlabRerunSeedFor src/Game.cpp is empty)
  - bash -c 'grep -q simlabRerunSeedFor src/Game.cpp && echo "the new-seed re-run is a named, testable entry point"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "SimLab:seed:" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the seed cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "SimLab:seed:" tests/test_sim_lab_surface.cpp && echo "the cases are tagged and named"'
  # RED TODAY: RESULT.md carries no SEED-SOURCE: line
  - bash -c 'grep -q "^SEED-SOURCE:" RESULT.md && echo "the seed source is on the record"'
  # FLOOR, not the feature gate: it counts tests, green at baseline (trap 32); the gate is the -R check. Floor measured at c815905, never written by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the identical seeds, and are green; a re-run draws a different seed; the repeat path reproduces the exact seed and the exact summary; the setup survives; no profile write; ONE seed source remains. Write the report at `.summaries/0.7/RESULT_D2a.md` -- the harness folds it into root RESULT.md before the postchecks. Do NOT rewrite root RESULT.md: a round that rewrites it erases its predecessors (0.6: C4a destroyed C2a's and C3b's).
COMMIT: feat(D2a): Simulation Lab draws a new seed per re-run, with the printed seed repeatable
```

