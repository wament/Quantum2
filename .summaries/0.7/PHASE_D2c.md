# PHASE D2c -- Lab run history: a log of run summaries and an aggregate, behind an opt-in switch (answer D2a-1)

PHASE: D2c. GOAL: a HISTORY of Lab run summaries (never the action tree) plus an AGGREGATE, behind a "keep run history" switch, OFF by default. DEPENDS_ON: D2a, D0b. Exemplar: `.summaries/0.6/PHASE_C2a.md`.
THE GROUND TRUTH (measured 2026-11-28; the operator chose "durable behind an opt-in toggle, default OFF"): the Lab write gate stays FALSE, always, and TWO gates compose -- `Player::isPersistable()` (`include/Player.hpp:106-111` (the two compose; the seam must never mirror it)) and `Game::persistsProgress()` (`include/Game.hpp:447-448`, member `:865`); the Lab sets it false before anything runs (`src/InputHandler.cpp:337`), so the history CANNOT go through `Player::saveProfile()`, which returns early with the gate false (`src/Player.cpp:85-98`). THEREFORE the history is a SECOND FILE. Measured: the app writes exactly ONE file -- the only `std::ofstream` in `src/*.cpp` is `src/PlayerProfile.cpp:238`. The app rule is ONE `$HOME` logic: `getSavePath()` (`src/Player.cpp:14-26`), exposed as `Player::savePath()` (`:28-30`). EXTEND it, do not fork it. The profile is 1,936,532 B: the history needs a CAP.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. never count tests as the gate.
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: the `SimLabSurface` row table and `simlab::Phase` are append-only. NO new `AppMode`, NO new `MenuOption`.
- THE LAB WRITE GATE STAYS FALSE, ALWAYS: `persistsProgress()` and `isPersistable()` are the ONLY write predicates -- no third, no flip, no mirror.
- ONE `$HOME` logic: extend `getSavePath()` / `Player::savePath()` (`src/Player.cpp:14-30`); no second resolver, no hard-coded path, never touch `~/.local/share/blackjack/saves/` in a test, NO per-test `$HOME` guard.
- SUMMARIES ONLY: the action tree, per-hand records and the convergence series are NOT serialized -- that is the size the operator refused.
- WORLD UNITS, never window pixels; the switch and the aggregate rows resolve BY NAME from `--print-layout` at 1280x720 and 1024x640. ASCII only into sf::Text.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (at c815905). The floor COUNTS tests; the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 7
ITEM: D2c
TITLE: Lab run history -- a capped summary log and an aggregate, behind an opt-in switch (OFF)
GOAL: Add a HISTORY of run summaries -- never the action tree -- plus an AGGREGATE over the retained runs (mean net, spread, min, max, count), behind a "keep run history" switch built on D0b, OFF by default. The Lab write gate stays FALSE always: the history is a SECOND FILE, not a `saveProfile()` write.
SCOPE:
  - src/Game.cpp
  - include/Game.hpp
  - src/SimLabSurface.cpp
  - include/SimLabSurface.hpp
  - src/Player.cpp
  - src/PlayerProfile.cpp
  - src/InputHandler.cpp
  - src/GameRenderer.cpp
  - tests/test_lab_history.cpp
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D2c.md
DO_NOT_TOUCH:
  - src/StatsDashboard.cpp
  - src/Replay.cpp
  - src/StrategyTrainer.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 5400  # large round: a new file, a resolver, an aggregate, a switch
READ_BUDGET: src/Player.cpp whole (2,838 tok) -- resolver :14-26, savePath :28-30, early return :85-98. include/Player.hpp BY RANGE ONLY (1,675): grep -n 'isPersistable' +/-25 x1 ~= 250 (anchor :106-111). src/PlayerProfile.cpp BY RANGE ONLY (4,776): grep -n 'ofstream|rename|tmp' +/-30 x2 ~= 600 (: :233-248). include/SimLabSurface.hpp whole (2,829 tok) -- RunSummary :39-81. include/Game.hpp BY RANGE ONLY (17,134): grep -n 'persistsProgress|simulationLab' +/-25 x2 ~= 600. src/InputHandler.cpp BY RANGE ONLY (24,657): grep -n 'SimulationLab|persistsProgress' +/-30 x2 ~= 600 (anchor :337). the header D0b publishes -- read `.summaries/0.7/RESULT_D0b.md`'s CONTROL-SURFACE block (~700), then the header it names. NEVER open src/GameRenderer.cpp (28,825 tok), src/Game.cpp (27,522 tok), src/InputHandler.cpp, include/nlohmann/json.hpp (~229,993 tok: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl Estimated read 7,466 tok.
FIRST_RED_TEST: tests/test_lab_history.cpp, red first, tagged `SimLab:history:`. Headless, seeded, profile under the ONE predicate, history file under the resolver: (a) switch OFF (the DEFAULT): a Lab run writes NOTHING -- profile bytes unchanged AND the history file absent or byte-identical; (b) switch ON: profile bytes UNCHANGED, `persistsProgress() == false` AND `isPersistable() == false`, and the history file gains EXACTLY one row -- the invariant, made provable; (c) the row is a SUMMARY: serialized size bounded (< 4 KB), NO per-hand action payload; (d) the aggregate equals mean net, spread, min, max, count over the retained runs; (e) the CAP: run cap+10, assert retained == cap and the count is on screen; (f) the switch resolves BY NAME from `--print-layout` at 1280x720 and 1024x640. Print the OFF/ON byte counts into RESULT_D2c.md when (b) is red. (g) the surface is a NEW appended `simlab::Phase::History` value (`include/SimLabSurface.hpp:29-34`, append-only), reached from Results, and the Results rows are byte-identical -- the operator chose a separate screen, not a row block.
MILESTONES:
  - 1. Red, printing the byte counts.
  - 2. RESULT_D2c.md carries a `HISTORY-FILE:` line naming the resolver extended (file:line), the file name, the cap, and the aggregate fields.
  - 3. The profile bytes NEVER change from a Lab run, in either state.
  - 4. ONE `$HOME` logic survives: no second resolver, no hard-coded path.
  - 5. The action tree is NOT serialized -- the operator refused it, and the size bound is the proof.
  - 6. POSTCHECK 1 greps Player.cpp for `labHistoryPath`; POSTCHECK 3 counts `std::ofstream`: never write those tokens in a comment.
OPEN_DECISIONS: Record in RESULT_D2c.md (a) where the aggregate is shown -- the Lab results screen, or its own history screen -- and (b) whether the history survives a profile reset. The hand-reset recipe in PHASE_LEDGER.md must archive and clear this file too. OPERATOR DECISION (2026-11-28): Answers 2 and 3: durable history behind ONE opt-in toggle, 'keep run history', default OFF -- exactly one flag, no per-detail flags. The surface is a SEPARATE SCREEN appended to simlab::Phase (include/SimLabSurface.hpp:29-34, append-only), reached from Results -- NOT a new AppMode. Cap the file (last 200 runs), compute the aggregate over the retained runs, and print the retained count.
POSTCHECK:
  # RED TODAY: grep -n labHistoryPath src/Player.cpp is empty
  - bash -c 'grep -q labHistoryPath src/Player.cpp && echo "the history path extends the ONE resolver"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "SimLab:history:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the history cases are GREEN, not merely registered"'
  # RED TODAY: src/*.cpp writes exactly ONE file today; the history makes it two
  - bash -c 'test "$(grep -c std::ofstream src/*.cpp | awk -F: "{s+=\$2} END {print s}")" -eq 2 && echo "the history is a SECOND file, not a write inside saveProfile()"'
  # RED TODAY: grep -n History include/SimLabSurface.hpp is empty
  - bash -c 'grep -q History include/SimLabSurface.hpp && echo "the history screen is an APPENDED simlab::Phase value, not a new AppMode"'
  # RED TODAY: RESULT.md carries no HISTORY-FILE: line
  - bash -c 'grep -q "^HISTORY-FILE:" RESULT.md && echo "the file, the cap and the aggregate are on the record"'
  # FLOOR, not the gate: it counts tests, green at baseline (trap 32). Floor measured at c815905, never by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first and are green; OFF writes nothing; ON writes exactly one summary row with the profile bytes unchanged and BOTH gates false; the row is size-bounded with no action tree; the aggregate matches the retained runs; the cap holds; the switch resolves by name at both sizes; ONE $HOME logic; suite >= floor. Write the report at `.summaries/0.7/RESULT_D2c.md` -- the harness folds it into root RESULT.md. Do NOT rewrite root RESULT.md.
COMMIT: feat(D2c): Lab run history behind an opt-in switch, as a second file
DRIVER: verify
```
