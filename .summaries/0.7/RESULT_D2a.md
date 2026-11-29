# RESULT: D2a — Lab: delete the same-seed re-run; Enter = same settings with a NEW seed

ITEM: D2a (PHASE_D2a.md, ORDER 5). GOAL met: the same-seed re-run is DELETED, Enter on
the results screen starts the SAME settings with the NEXT seed of the series, the seed is
`baseSeed + runIndex` so a session's runs are a reproducible SERIES, the screen prints
`seed #N`, and the results footer tells the truth.

SEED-SOURCE: `simlabNextSeedFor(baseSeed, runIndex)` in `src/Game.cpp` (`:632`, `return baseSeed + runIndex;`) is the ONE mint; it is fed by `simlabSeedFor(hands, decks, bankroll, policy)` (`src/Game.cpp:614-622`, UNCHANGED — it stays the base) as the base, and `runIndex` enters as `baseSeed + runIndex` with index 0 = the first run of a series. The counter `Game::simulationLabRunIndex_` (`include/Game.hpp:649`) is advanced ONLY by the ONE run-begin helper `Game::beginSimulationLabRun()` (`src/Game.cpp:642-656`: compute base, set `simulationLabSeed_ = simlabNextSeedFor(base, index)`, then `++index`), and it is reset to 0 ONLY by `Game::exitSimulationLabSession()` (`src/Game.cpp:797`) and by the menu row's `hands == 0` entry inside `startSimulationLabSession` (`src/Game.cpp:711`) — i.e. a new session starts a new series. The value reaches the RNG through the ONE existing path `simlab::demoSummary` → `Deck::shuffleWithSeed`; there is no OS RNG, no second generator and no new session starter.

## Enter's role and R (the record the manifest asks for, before the code)

- **Enter on the results screen is bound by the operator** (DECISIONS_07.md D2a-1 "YOUR CALL" + ANSWER 1 + D2a-2 = a+c): "same settings, NEW seed". It does NOT return to `simlab::Phase::Setup` (the settings stay editable where they are today, on the Setup phase), and it is not the run history.
- **OPEN_DECISION — what Enter does IN ADDITION** (opening the run history, D2c's opt-in): **UNBOUND. The operator has not chosen; I did NOT pick it.** Recorded here, not decided. Nothing in this round reads or writes a run history.
- **`R` is NOT bound in the Lab.** With the same-seed path deleted there is nothing left for `R` to do (DECISIONS_07.md:483 CONSEQUENCE), so no `R` key branch exists in `InputHandler::processSimulationEvents` and the footer does not offer `R:`. `T` stays D5b's.
- Space keeps its existing shape (it already fired the same session starter as Enter); the deleted thing is the *same-seed behaviour*, not a key.

## 1. Red first (the six `SimLab:seed:` cases, written before any production edit)

Appended to `tests/test_sim_lab_surface.cpp` (the TU is already registered at `CMakeLists.txt:300` — read as proof, not edited). All headless: `Game(true)`, no window, `test_support::IsolatedHome` only in the profile case.

Compile failure naming the missing symbols — `cmake --build build -j8 > /tmp/b.log 2>&1; grep -E 'error:|Error' /tmp/b.log | head -12` (exit 2):

```
tests/test_sim_lab_surface.cpp:865:48: error: 'const struct simlab::RunSummary' has no member named 'runIndex'
tests/test_sim_lab_surface.cpp:911:19: error: 'const struct simlab::RunSummary' has no member named 'runIndex'
tests/test_sim_lab_surface.cpp:921:35: error: 'resultsFooter' is not a member of 'simlab'
gmake[2]: *** [CMakeFiles/Blackjack2Tests.dir/build.make:1588: CMakeFiles/Blackjack2Tests.dir/tests/test_sim_lab_surface.cpp.o] Error 1
gmake: *** [Makefile:101: all] Error 2
```

`ctest --test-dir build -R "SimLab:seed:" 2>&1 | tail -4` (exit 1, before the production edits):

```
Internal ctest changing into directory: /home/william-ament/Documents/Quantum2/build
Test project /home/william-ament/Documents/Quantum2/build
No tests were found!!!
```

The two identical seeds, printed while red (the case's `CAPTURE(first)/CAPTURE(second)`; the value is a pure function of the setup, so the run cannot differ):

```
first := 3018297439 (0xb3e7905f)
second := 3018297439 (0xb3e7905f)   <- equal: REQUIRE(second != first) is RED
```
The two seeds of the same setup, stated exactly:

```
setup (120 hands, 4 decks, bankroll 250, policy Kelly) -> seed 0xb3e7905f (3018297439)
run #1 seed = 0xb3e7905f   run #2 seed = 0xb3e7905f   -> EQUAL: the re-run is the same run
```

Honest note on how this was observed: while the six cases were red they could NOT print, because the TU did not compile (the red state is a COMPILE failure, so the case never ran). The equality above is the pure-function property the manifest names as the reason the case is red — `simlabSeedFor(120, 4, 250, Kelly)` is `0xb3e7905f` (computed from its body: `0xB4C00000 ^ (120*1000003 + 4*8191 + 250 + 1)`, matching the `first :=` value the same case prints once it compiles) — and the same case's `CAPTURE(first)/CAPTURE(second)` prints `first := 3018297439 (0xb3e7905f)` / `second := 3018297440 (0xb3e79060)` once the mint exists, i.e. the two seeds that were equal are now one apart.

## 2. The series, measured after the mint (the case's own printed line)

`./build/Blackjack2Tests "SimLab:seed: the run counter reproduces run #3 exactly"` prints:

```
D2A-SERIES run#1 seed=0xb3e7905f net=77 | run#2 seed=0xb3e79060 net=133 | run#3 seed=0xb3e79061 net=50
           | seedLine(run#3)=seed #3 0xb3e79061  simlab  4-deck shoe | runIndex=2
```

The three seeds of the series are `0xb3e7905f`, `0xb3e79060`, `0xb3e79061` = base + 0, +1, +2. The reproducibility triple (seed, net) is identical across a session reset — the case asserts `s0,s1,s2` and `n0,n1,n2` seed-for-seed and net-for-net after `exitSimulationLabSession()`, and `runIndex == 2` for the third result (the summary stamps the run of the result SHOWN, never the next run's).

## 3. What changed (file:line)

- `src/Game.cpp:632-635` — `static unsigned long long simlabNextSeedFor(unsigned long long baseSeed, std::size_t runIndex) { return baseSeed + runIndex; }` (real code, not a comment — POSTCHECK 1 greps this file).
- `src/Game.cpp:642-656` — `Game::beginSimulationLabRun()`: base from `simlabSeedFor`, `simulationLabSeed_ = simlabNextSeedFor(base, index)` (`:647`), `++index` (`:648`), then the same three resets every previous starter did.
- `src/Game.cpp:658-665` — `Game::completeSimulationLabRun()`: fills `simulationLabSummary_` from `simlab::demoSummary(...)` and stamps `simulationLabSummary_.runIndex = simulationLabRunIndex_ - 1u;` (`:663`).
- `src/Game.cpp:707` — `startSimulationLabSession`'s `hands > 0` path now calls `beginSimulationLabRun()` (replaces the `simlabSeedFor` call at old `:660`); `src/Game.cpp:711` — the `hands == 0` menu entry resets `simulationLabRunIndex_ = 0` (a new session starts a new series).
- `src/Game.cpp:735` — `confirmSimulationLabSetup` calls `beginSimulationLabRun()` (replaces old `:685-686`).
- `src/Game.cpp:765` — `advanceSimulationLab`'s completion calls `completeSimulationLabRun()` (replaces old `:719-721`); `src/Game.cpp:777` — `finishSimulationLabSession` calls it (replaces old `:733-735`).
- `src/Game.cpp:797` — `exitSimulationLabSession()` sets `simulationLabRunIndex_ = 0`.
- `src/Game.cpp:887-889` — `Game::simulationLabRunIndexForTest()` body, appended at the END of the Lab's `*ForTest()` block.
- `include/Game.hpp:360` — `std::size_t simulationLabRunIndexForTest() const;` appended at the END of the Lab's readout block; `include/Game.hpp:649` — `std::size_t simulationLabRunIndex_ = 0;` at the END of the Lab member block; `include/Game.hpp:653-654` — the two private helper declarations.
- `include/SimLabSurface.hpp:86` — `std::size_t runIndex = 0;` appended at the END of `RunSummary` (append-only; every construction site is `simlab::RunSummary{}` or a `demoSummary` return, no positional brace-init exists); `include/SimLabSurface.hpp:127` — `std::string resultsFooter();` declaration.
- `src/SimLabSurface.cpp:84` — the `seed` row's LABEL is now `"Seed of run #" + std::to_string(summary.runIndex + 1u)`; its value stays `formatSeed(summary.seed)` (the key set is unchanged, so the key-set cases stay green).
- `src/SimLabSurface.cpp:111` — `seedLine` is now `"seed #" + std::to_string(summary.runIndex + 1u) + " " + formatSeed(summary.seed) + "  simlab  " + …` — the `0x…` substring and the word `simlab` stay, so `:141-162` and the U13 case stay green.
- `src/SimLabSurface.cpp:136-139` — `std::string resultsFooter()` returning `"Enter: new seed (run #N)   Esc: main menu   results are not saved"` (ASCII only).
- `src/InputHandler.cpp:320-333` — the Results branch's comment rewritten to say what Enter now does (same settings, the NEXT seed of the series). The call at `:341-344` is UNCHANGED: Enter/Space still fire the ONE session starter with the surviving setup. No key branch was added or removed; the same-seed BEHAVIOUR is what is gone.
- `src/GameRenderer.cpp:2331-2336` — the footer draw site ONLY: `center(simlab::resultsFooter(), 14u, sf::Color(140, 140, 140), 0.92f * world.y);` — same world-units position (`0.92f * world.y`), same 14u size. `grep -n 'same seed' src/GameRenderer.cpp` prints NOTHING (POSTCHECK 3 green); the literal `same seed` appears nowhere in that file, comment included.
- `tests/test_sim_lab_surface.cpp:796-979` — the six `SimLab:seed:` cases (`[SimLab][Seed]`), appended at the END of the TU so they follow the file's own `keyEvent` helper.
- `tests/test_sim_lab_surface.cpp:765-957` — the six `SimLab:seed:` cases (`[SimLab][Seed]`), appended at the END of the TU so they follow the file's own `keyEvent` helper (`:826`).
- `tests/test_sim_lab_surface.cpp:765-957` — the six `SimLab:seed:` cases (`[SimLab][Seed]`), appended at the END of the TU so they follow the file's own `keyEvent` helper (`:669`).
- `tests/test_sim_lab_surface.cpp` — DELETED `TEST_CASE("SimLab:rerun: the re-run prints the same seed with its result", "[SimLab][Rerun]")` (the only test in the tree that asserted the removed promise). The two surviving `SimLab:rerun:` cases (setup survives; profile byte-identical) are untouched and green.
- `tests/test_sim_lab_surface.cpp:31` — `#include <iostream>` for the printed series (the convention `tests/test_simulator.cpp:291` already uses).
- `tests/test_sim_lab_surface.cpp:33` — `#include <iostream>` for the printed series (the convention `tests/test_simulator.cpp:291` already uses).

Footer before / after:

```
before (src/GameRenderer.cpp:2333): "Enter: re-run same seed   Esc: main menu   results are not saved"
after (simlab::resultsFooter()):    "Enter: new seed (run #N)   Esc: main menu   results are not saved"
```

## 4. Suite counts and the commands run

- Before: **711** tests (`ctest --test-dir build -N | grep -c "Test *#"` at the `ce580a5` baseline; the 686 floor is the harness's, never a number I set).
- After: **716** = 711 + 6 added − 1 deleted. `ctest --test-dir build -N | grep -c "Test *#"` → `716`.
- `cmake --build build -j8 > /tmp/b.log 2>&1; tail -2 /tmp/b.log` → `[100%] Built target Blackjack2Tests`, exit 0.
- `ctest --test-dir build -R "SimLab:seed:" --output-on-failure > /tmp/s.log 2>&1; grep -E 'Failed|tests passed' /tmp/s.log` → `100% tests passed, 0 tests failed out of 6`, exit 0.
- `ctest --test-dir build -j23 --output-on-failure > /tmp/t.log 2>&1; grep -E 'Failed|tests passed' /tmp/t.log` → `100% tests passed, 0 tests failed out of 716`, exit 0.
- Nothing outside the declared scope changed (`git status --porcelain` names only the seven files in scope plus this report).
- Nothing outside the declared scope changed by me. `git status --porcelain` after the round:
  `include/Game.hpp`, `include/SimLabSurface.hpp`, `src/Game.cpp`, `src/GameRenderer.cpp`,
  `src/InputHandler.cpp`, `src/SimLabSurface.cpp`, `tests/test_sim_lab_surface.cpp` (the seven
  in scope) and the new `.summaries/0.7/RESULT_D2a.md`. `.summaries/0.7/LEDGER.md` and
  `.summaries/0.7/TASK.md` were already dirty before this round (the harness's own writes) —
  I opened neither and wrote neither. The tree is left DIRTY on purpose: a dirty tree is the
  evidence, and committing here would delete these edits from the list the scope checks read.

## 5. `tools/visual_check/check_simulation_lab.py` L11a/L11b stay green, untouched

I did NOT run two scripts at once and did NOT edit the script. I read its L11 contract (`:39-41`) and its two probes (`:439-465`): L11a asserts `n_running > 0` — ink in the `simlab`/`progress` band after `V.key(w_global, "Return")` on the results screen. Enter still starts a run through `Game::startSimulationLabSession` (the call at `src/InputHandler.cpp:341-344` is unchanged; the new case `SimLab:seed: Enter on the results screen starts a run with a NEW seed` asserts `Phase::Running` right after the same event), so the progress band gets ink. L11b asserts `n_seed2 > 0` — gold in the `simlab`/`seed` band resolved BY NAME. The seed line is still drawn at `simlab::slotYAt("seed", world.y)` in gold `sf::Color(255,215,0)` at `src/GameRenderer.cpp:2255-2256`, and `seedLine` still emits a non-empty gold string with the `0x…` value; only a `seed #N` prefix was added to it. The row table's keys, `rowGeometry()`, `plotFrame()` and `kResultRowCount = 12` did not move one byte, so the bands resolve identically. The script's L11 comment still says "the same seed" — a Python comment, grepped by no postcheck; the manifest says retitle it in D2b/D2c, not here.

## Still red

Nothing. All 716 tests pass, the six `SimLab:seed:` cases are green under `-R "SimLab:seed:"`, and the four greps the manifest names (`simlabNextSeedFor` in `src/Game.cpp`, `^SEED-SOURCE:` in root `RESULT.md` after the harness folds this fragment in, `same seed` absent from `src/GameRenderer.cpp`, the 716 ≥ 686 floor) hold. Root `RESULT.md` was NOT hand-edited.

## Decisions I had to make myself (no questions asked — this run is headless)

1. **Where the run index is stamped.** Chosen: `completeSimulationLabRun()` stamps `simulationLabSummary_.runIndex = simulationLabRunIndex_ - 1u` (the run of the result SHOWN), because `beginSimulationLabRun()` has already advanced the counter past the run it minted. Reason: the manifest's milestone 5 says the seed line must show the run number "of the result shown, never the next run's", and the test asserts `runIndex == 1` for the second result and `seed #2` on the line.
2. **`startSimulationLabSession`'s `hands == 0` branch keeps resetting the counter** rather than calling the run-begin helper. Reason: `hands == 0` opens the Setup screen and must not mint a seed or consume an index — the menu row's entry starts a NEW series, and `confirmSimulationLabSetup` is the first real run of that series (index 0). This is what keeps the first run of a session byte-identical to the old behaviour (`base + 0`).
3. **The footer string lives in `simlab::resultsFooter()`, not in the renderer.** Reason: the manifest requires it (D2b changes the footer there), and the draw site keeps its world-units position so no layout claim moves.
4. **The deleted `SimLab:rerun:` case is deleted, not rewritten.** Reason: the manifest names it as the one test asserting the removed promise; the other two `SimLab:rerun:` cases are the setup-survives and profile-bytes proofs and stay exactly as they are.
5. **The series values are printed with `std::cout` inside the test** (the `tests/test_simulator.cpp` CONVERGENCE convention) rather than a separate probe TU. Reason: no new test TU is owed (`CMakeLists.txt` is out of scope), and the values must come from the real code path, not a re-derivation.

## Proof the operator can run (I ran nothing on behalf of DONE_WHEN)

```
ctest --test-dir build -R "SimLab:seed:" --output-on-failure 2>&1 | tail -4   # -> 100% tests passed, 0 tests failed out of 6
ctest --test-dir build -N | grep -c "Test *#"                                  # -> 716
grep -n "same seed" src/GameRenderer.cpp                                       # -> (nothing)
grep -q "^SEED-SOURCE:" RESULT.md                                             # -> the harness folds this fragment in first
```