# PHASE D2a -- Simulation Lab: a new seed on every re-run (critiques.md:4)

PHASE: D2a. GOAL: **R** runs a NEW seed, the same-seed re-run is DELETED, and a session's runs form a reproducible series. DEPENDS_ON: none. REDEFINE per answers D2a-1/D2a-2 (`.summaries/0.7/DECISIONS_07.md`). Exemplar: `.summaries/0.5/PHASE_B4.md`.
THE GROUND TRUTH: the seed is a PURE function of the setup. `simlabSeedFor(hands, decks, bankroll, policy)` (`src/Game.cpp:614-622`) folds the four setup numbers into one value, stamped into `simulationLabSeed_` at every start (`:660`). So the same setup ALWAYS yields the same shoe: `simlab::demoSummary` is deterministic (`src/SimLabSurface.cpp:239`, `shoe.shuffleWithSeed(seed)` at `:254`, multi-shoe `shuffleWithSeed(seed + 1u + shoes)` at `:309`). Enter re-runs exactly that seed: `src/InputHandler.cpp:319-342` calls `startSimulationLabSession(...)` with the surviving setup (C2a's comment: "the results screen's Enter re-runs the SAME seeded run, in place"), and BOTH Enter and Space fire it (`:331-342`). The seed rides with the result (`src/SimLabSurface.cpp:56` `formatSeed`, `:84` the "seed" row, `:105` `seedLine`), and the footer PROMISES it: `src/GameRenderer.cpp:2333` renders "Enter: re-run same seed   Esc: main menu   results are not saved". The operator's decision is the opposite: a fresh seed per re-run, and NO same-seed re-run at all.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. never count tests as the gate.
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: `simlab::Phase` and the `SimLabSurface` row table are append-only. This item needs NO new `AppMode` or `MenuOption`.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`. The Lab's ONLY seed source is `simlabSeedFor` / its successor -- no OS RNG, no second source, no new RNG. `persistsProgress()` is the ONE write predicate.
- WORLD UNITS, never window pixels; asserted at 1280x720 and 1024x640. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No $HOME guard per test.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (measured by the harness at c815905, 2026-11-28). The floor is the harness's, NOT a number the coder writes. The floor COUNTS tests; the `-R "<tag>"` check is what RUNS them (trap 32).

```step0
ORDER: 5
ITEM: D2a
TITLE: Lab -- R runs a NEW seed; the same-seed re-run is DELETED
GOAL: The operator's decision, not the coder's: the same-seed re-run is REMOVED, and **R** becomes "same settings, NEW seed". Mint the seed as `baseSeed + runIndex` so a session's runs are a reproducible SERIES (run #3 is re-derivable), print `seed #N`, and rewrite the results footer -- it promises "re-run same seed" today and must stop. Enter's new role is an OPEN_DECISION: do not invent one.
SCOPE:
  - src/Game.cpp
  - include/Game.hpp
  - src/InputHandler.cpp
  - src/SimLabSurface.cpp
  - include/SimLabSurface.hpp
  - src/GameRenderer.cpp
  - tests/test_sim_lab_surface.cpp
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D2a.md
DO_NOT_TOUCH:
  - src/StatsDashboard.cpp
  - src/Replay.cpp
  - src/StrategyTrainer.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 4200  # medium round: key + seed series + footer
READ_BUDGET: src/Game.cpp RANGE (27,522 tok): grep -n 'simlabSeedFor|startSimulationLabSession|simulationLabSeed_' +/-40 x3 ~= 1,200. src/InputHandler.cpp RANGE (20,641 tok): grep -n 'SimulationLab|Phase::Results' +/-40 x2 ~= 900 (anchor :319). src/SimLabSurface.cpp whole (6,410 tok). include/SimLabSurface.hpp whole (2,829 tok). src/GameRenderer.cpp BY RANGE ONLY (28,825): grep -n 're-run same seed' +/-20 x1 ~= 300 (anchor :2333). tests/test_sim_lab_surface.cpp BY RANGE ONLY (13,100): grep -n 'TEST_CASE' +/-15 x1. NEVER open src/GameRenderer.cpp, src/Game.cpp, src/InputHandler.cpp, include/nlohmann/json.hpp (~229,993 tok -- BIGGER THAN THE CODER'S WHOLE WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl Estimated read 9,671 tok.
FIRST_RED_TEST: tests/test_sim_lab_surface.cpp, red first, tagged `SimLab:seed:`. Headless, seeded, no window: (a) start a run, capture its seed, fire the ENTER re-run path (the named entry point `simlabRerunSeedFor`), and assert the NEW run's seed DIFFERS from the first -- today red, because `simlabSeedFor` is a pure function of an unchanged setup, so the seeds are equal; (b) the SERIES is reproducible: run 3 times, capture s0,s1,s2, reset, run 3 again, assert the second triple EQUALS the first -- the counter, not a draw, is what makes a run re-derivable; (c) assert the same seed reproduces the same summary numbers (hands, net, max drawdown) -- determinism is protected, not removed; (d) the setup survives a re-run (hands is not zeroed: `exitSimulationLabSession()` zeroes it, so the re-run must not use it); (e) the footer no longer contains "same seed" -- today it does, at `src/GameRenderer.cpp:2333`; (f) assert the Lab session makes NO profile write, via the ONE predicate `persistsProgress()`. Print both seeds into .summaries/0.7/RESULT_D2a.md when (a) is red.
MILESTONES:
  - 1. Red, printing the two identical seeds.
  - 2. RESULT_D2a.md carries a `SEED-SOURCE:` line naming the one function that mints the seed and how `runIndex` enters it.
  - 3. ONE seed source and ONE RNG still: no OS RNG, no second generator, no new session starter.
  - 4. The same-seed re-run is GONE: no key, no branch, no dead path, and the footer matches what the keys do.
  - 5. The seed line shows the seed AND run number of the result shown, never the next run's.
  - 6. POSTCHECK 1 greps Game.cpp for `simlabNextSeedFor`, POSTCHECK 3 greps GameRenderer.cpp for "same seed": never write those tokens in a comment.
OPEN_DECISIONS: Record in RESULT_D2a.md what **Enter** does on the results screen now (today Enter AND Space both re-run, `src/InputHandler.cpp:331-342`): back to Setup, open the run history (D2c), or nothing. The operator has not chosen -- leave it unbound and record it; do NOT pick. OPERATOR DECISION (2026-11-28): Answer 1 + D2a-1 + D2a-2 = (a)+(c): DELETE the same-seed re-run (src/InputHandler.cpp:331-342). Enter = the SAME settings with a NEW seed. The seed is seed + runIndex and the screen prints 'seed #N'. R is NOT bound in the Lab (nothing left for it to do). Rewrite the footer at src/GameRenderer.cpp:2333. Red test (b) becomes: the counter reproduces run #3 EXACTLY. Settings stay editable on simlab::Phase::Setup; Enter from Results does NOT return to Setup.
POSTCHECK:
  # RED TODAY: grep -n simlabNextSeedFor src/Game.cpp is empty
  - bash -c 'grep -q simlabNextSeedFor src/Game.cpp && echo "the new-seed re-run is a named, testable entry point"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "SimLab:seed:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the seed cases are GREEN, not merely registered"'
  # RED TODAY: the footer promises a re-run the item deletes
  - bash -c '! grep -q "same seed" src/GameRenderer.cpp && echo "the footer no longer promises the deleted key"'
  # RED TODAY: RESULT.md carries no SEED-SOURCE: line
  - bash -c 'grep -q "^SEED-SOURCE:" RESULT.md && echo "the seed source is on the record"'
  # FLOOR, not the gate: it counts tests, green at baseline (trap 32). Floor measured at c815905, never by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the identical seeds, and are green; R draws a different seed; the 3-run series reproduces exactly; the same seed reproduces the same summary; the setup survives; the same-seed path is deleted and the footer tells the truth; no profile write; ONE seed source. Write the report at `.summaries/0.7/RESULT_D2a.md`; the harness folds it into root RESULT.md. Do NOT rewrite root RESULT.md (0.6: C4a erased C2a's and C3b's).
COMMIT: feat(D2a): Lab runs a new seed per R, as a reproducible series
DRIVER: verify
```

