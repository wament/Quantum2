# TASK: D2c — restore the preserved Lab run-history attempt, prove it red-first, and finish its report (one item only)

## Files in scope
- tests/test_lab_history.cpp
- include/SimLabHistory.hpp
- src/SimLabHistory.cpp
- src/Player.cpp
- include/Player.hpp
- include/Game.hpp
- src/Game.cpp
- include/SimLabSurface.hpp
- src/SimLabSurface.cpp
- src/ValueControl.cpp
- src/InputHandler.cpp
- src/GameRenderer.cpp
- CMakeLists.txt
- .summaries/0.7/RESULT_D2c.md

**DROPPED from the manifest's SCOPE**
- src/PlayerProfile.cpp — this round must NOT change it. Its single `std::ofstream` at `src/PlayerProfile.cpp:238` is one of the two the count postcheck demands; the history's writer is the new TU `src/SimLabHistory.cpp`. Editing the profile writer would move the very file the invariant protects.

## Read first
Line numbers below are for the tree **after** the restore in step 1–2. Before the patch lands, the same code sits ~15 lines earlier in `include/Game.hpp`, ~30 in `src/Game.cpp`, ~30 in `src/InputHandler.cpp`, ~55 in `src/SimLabSurface.cpp`, ~10 in `src/Player.cpp` — when a range looks off, locate by **function name**, not by number.
- .summaries/0.7/PHASE_D2c.md lines 1-68 — this item's manifest: HARD_RULES, milestones, FIRST_RED_TEST, POSTCHECK, DONE_WHEN
- /home/william-ament/.cache/hetero_phase/halted/D2c-20261129-050919/MANIFEST.txt lines 1-18 — the preserved attempt: what it achieved and the exact restore commands
- tests/test_lab_history.cpp lines 1-545 — the 7 tagged cases you must take red then green; every assertion is the operator's invariant
- include/SimLabHistory.hpp whole — the pure record, aggregate, cap (`kHistoryCap = 200`), serialize/load/save contract
- src/SimLabHistory.cpp whole — the SECOND writer (the one new `std::ofstream`), atomic tmp+rename, the cap trim
- src/Player.cpp lines 1-115 — the ONE resolver `getSavePath()` :14-26, `savePath()` :28-30, the appended `labHistoryPath()`, and `saveProfile()`'s early return
- include/Player.hpp lines 92-125 — the appended `static std::string labHistoryPath();` and `isPersistable()`
- include/Game.hpp lines 350-385, 440-462, 630-690 — the Lab method block, `persistsProgress()` (the ONLY write predicate), the Lab members and `*ForTest()` declarations
- src/Game.cpp lines 655-750, 825-875, 940-990 — `completeSimulationLabRun()` (the ONE append site), entry/exit (the ONE file read, cached), the History transitions, the switch accessors
- include/SimLabSurface.hpp lines 1-95, 120-190 — `simlab::Phase` (append-only), `RunSummary`, the appended history row API, `rowGeometry()`
- src/SimLabSurface.cpp lines 125-205, 250-300 — `resultsFooter()`, the appended `aggregateRows`/`historyRows`/`historyFooter`, the appended geometry slots
- src/ValueControl.cpp lines 180-235 — the authored `keep_run_history` Spec (D0b's 2-value stepper, `Scope::Lab`, default OFF)
- include/ValueControl.hpp lines 20-60 — `Spec`'s fields and the `Scope` enum, so the switch is data and not logic
- src/InputHandler.cpp lines 25-45, 295-415 — the Lab's click/key paths, the gate at :337, the History transitions; the Results/Running paths must stay byte-identical
- src/GameRenderer.cpp lines 2225-2290 — `drawSimulationLab()`'s History branch, world units only
- CMakeLists.txt lines 132-145, 212-225, 312-330 — the three registration sites (app list, test-binary production list, test TU)
- .summaries/0.7/RESULT_D2c.md whole — the report you complete: the `HISTORY-FILE:` lines and both open-decision answers are already written; the "Measured evidence" block is empty

Estimated ranged read ≈ 99,200 chars ≈ 24,800 tokens. Read NOTHING else. Never open `include/nlohmann/json.hpp`, `.summaries/0.4/CONTEXT.md`, `.summaries/0.6/METRICS.jsonl`, `.summaries/0.7/LEDGER.md`, `.summaries/0.7/METRICS.jsonl`, `RESULT.md` (root).

## Do exactly
1. **Write the failing test FIRST and confirm it is red.** The test TU exists in the preserved copy — restore ONLY it, and register ONLY it:
   - `cp -a /home/william-ament/.cache/hetero_phase/halted/D2c-20261129-050919/untracked/tests/test_lab_history.cpp tests/test_lab_history.cpp`
   - hand-add `tests/test_lab_history.cpp` to the `add_executable(Blackjack2Tests …)` test list (near line 320, after `tests/test_dashboard_profits_scroll.cpp`).
   - `cmake --build build -j4` → confirm **RED**: `fatal error: SimLabHistory.hpp: No such file or directory`, and `ctest --test-dir build -R "SimLab:history:"` prints `No tests were found!!!`. Name the red test ids in the report: `SimLab:history: OFF (the default) writes nothing -- profile bytes unchanged and the history file absent`, `SimLab:history: ON writes exactly one summary row with the profile bytes unchanged and BOTH gates false`, `SimLab:history: a row is a SUMMARY -- serialized size bounded, no per-hand action payload`, `SimLab:history: the aggregate equals mean net, spread, min, max, count over the retained runs`, `SimLab:history: the cap holds -- run cap+10, retained == cap, and the count is on screen`, `SimLab:history: the switch resolves BY NAME from the layout dump at 1280x720 and 1024x640`, `SimLab:history: the history screen is an appended simlab::Phase::History value reached from Results and the Results rows are byte-identical` (tags `[SimLab][History][D2c]`). Paste that red output into `.summaries/0.7/RESULT_D2c.md` under "Red first".
2. **Restore the implementation** (milestone 1's code, not a rewrite — the prior leg's postchecks were ALL green; it died to orchestrator exit -15, not to a defect):
   - `git apply --exclude=RESULT.md --exclude=CMakeLists.txt /home/william-ament/.cache/hetero_phase/halted/D2c-20261129-050919/work.patch`
   - `cp -a /home/william-ament/.cache/hetero_phase/halted/D2c-20261129-050919/untracked/include/SimLabHistory.hpp include/SimLabHistory.hpp`
   - `cp -a /home/william-ament/.cache/hetero_phase/halted/D2c-20261129-050919/untracked/src/SimLabHistory.cpp src/SimLabHistory.cpp`
   - hand-add `src/SimLabHistory.cpp` to BOTH source lists (app `target_sources` near :137, test binary's production list near :217) — the patch's CMakeLists hunks are excluded on purpose, so you write those three lines yourself.
   - `cmake --build build -j4` → clean.
3. **Run the tagged cases** — `ctest --test-dir build -R "SimLab:history:" --output-on-failure` — and paste the printed numbers into the report's "Measured evidence" block: the OFF/ON profile byte counts, the history file's size in each state, the serialized row bytes (the < 4 KB bound), the aggregate's count/meanNet/spread/minNet/maxNet, and the cap run's `ran`/`retained`.
4. **Milestones 3–5, verify by measurement, not by reading:** `grep -n 'std::ofstream' src/*.cpp` prints exactly 2 lines (`src/PlayerProfile.cpp:238`, `src/SimLabHistory.cpp`); `grep -n labHistoryPath src/Player.cpp` non-empty; `grep -n 'getenv("HOME")' src/SimLabHistory.cpp` empty (ONE resolver, no fork); the size-bound case proves the action tree is not serialized.
5. **Milestone 2 + the open decisions:** confirm `.summaries/0.7/RESULT_D2c.md` carries the four `^HISTORY-FILE:` lines at column 0 (resolver file:line, file name, cap, aggregate fields) and both answers — (a) the aggregate is on its OWN appended `Phase::History` screen reached from Results, (b) the history does NOT survive a profile reset, and the hand-reset recipe in `.summaries/0.7/PHASE_LEDGER.md:24-32` already names both files (verify with `ls ~/.local/share/blackjack/saves/` in an isolated `$HOME`; do NOT edit that file).
6. **Re-run the full suite:** `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure`, then `ctest --test-dir build -N | grep -c "Test *#"` (baseline 721; the restored attempt registers 728). Then a clean configure into a fresh dir: `cmake -B /tmp/bj_d2c -S . && cmake --build /tmp/bj_d2c -j4` exits 0. Record every number in the report.
7. **Commit** with the manifest's message: `feat(D2c): Lab run history behind an opt-in switch, as a second file`. Leave `git status --porcelain` clean apart from the harness's own `.summaries/0.7/{LEDGER,METRICS,TASK,PHASE_LEDGER}` files.

## Acceptance
- The 7 `SimLab:history:` cases went red first (compile failure + `No tests were found!!!`, pasted) and are green: `ctest --test-dir build -R "SimLab:history:"` → `100% tests passed`.
- OFF (the default) writes NOTHING: profile bytes unchanged AND the history file absent or byte-identical. ON writes EXACTLY one summary row with the profile bytes unchanged and `persistsProgress() == false` AND `isPersistable() == false` — in both states.
- A row is a SUMMARY: serialized size < 4 KB, no per-hand action payload, no action tree, no convergence series.
- The aggregate equals mean net, spread, min, max, count over the RETAINED runs; run cap+10 → retained == 200, and the retained count is on screen.
- The switch resolves BY NAME from the layout dump at 1280x720 and 1024x640, is `Scope::Lab`, 0-1 step 1 default 0, and is the ONLY Lab control (one flag, no per-detail flags).
- The screen is the appended `simlab::Phase::History` value reached from Results; the 12 Results rows are byte-identical; no new `AppMode`, `MenuOption`, `Tab` or `ShoeMode` value.
- ONE `$HOME` logic: `labHistoryPath()` derives from `getSavePath()`; no second resolver, no hard-coded path; `src/*.cpp` holds exactly two `std::ofstream`.
- `grep -q "^HISTORY-FILE:" RESULT.md` passes after the harness folds `.summaries/0.7/RESULT_D2c.md` in — so write the fragment, never root `RESULT.md`.
- Suite at or above the starting count and `>= 686` (floor at c815905, measured by the harness, never by you); clean fresh-dir configure+build exits 0; the developer's real profile md5 unchanged across the suite.

## Guardrails
- Rule 0: a check with no red state is no check. The 4 RED checks are the gate; the floor check COUNTS tests and is green at baseline — never treat it as the gate (trap 32).
- THE LAB WRITE GATE STAYS FALSE, ALWAYS. `persistsProgress()` and `isPersistable()` are the ONLY write predicates: no third predicate, no flip, no mirror, and the history never goes through `Player::saveProfile()`.
- ONE `$HOME` logic: extend `getSavePath()` / `Player::savePath()`. No second resolver, no literal path, never touch `~/.local/share/blackjack/saves/` in a test, NO per-test `$HOME` guard — `test_support::IsolatedHome` only (B17).
- APPEND, never INSERT: `simlab::Phase` and `simlab::rowGeometry()` are append-only; every range bound names the LAST enum value.
- SUMMARIES ONLY. No action tree, no per-hand records, no convergence series in the file. Cap 200, aggregate over the retained runs, retained count printed.
- World units, never window pixels; ASCII only into `sf::Text`; the switch resolves by name at 1280x720 and 1024x640, not 1600x900.
- Token discipline for the greps: never write the literal `labHistoryPath` in a `src/Player.cpp` comment, and never write the literal `std::ofstream` in a comment in any `src/*.cpp` — the count check must equal 2, not 3.
- The suite is an explicit source list, not a glob: an unregistered TU looks like coverage and is nothing.
- Do NOT run the MANIFEST.txt line `rm -rf /home/william-ament/.cache/hetero_phase/halted/D2c-20261129-050919` — that copy is the only preserved evidence.
- Do NOT `git apply` the patch unfiltered: its `RESULT.md` hunk rewrites the ONE shared root report. Do NOT edit root `RESULT.md` at all.
- Do NOT rebuild, rewrite, reformat or "tidy" the restored code, and do not start any other Part A / Part B item.

## Do NOT touch
- src/StatsDashboard.cpp
- src/Replay.cpp
- src/StrategyTrainer.cpp
- include/nlohmann/json.hpp
- .summaries/0.4/CONTEXT.md
- .summaries/0.6/LEDGER.md
- .summaries/0.6/METRICS.jsonl
- RESULT.md
- src/PlayerProfile.cpp
- .summaries/0.7/PHASE_LEDGER.md
- .summaries/0.7/LEDGER.md
- .summaries/0.7/METRICS.jsonl

## Carry over
- The prior leg (halted D2c-20261129-050919) scored FAIL on `orchestrator exit -15; no new record in METRICS.jsonl` — ALL 6 postchecks were True and tests went 721→728. The code was never at fault; this round's job is restore + verify + report.
- Measured today at HEAD `fcd43b0`: suite 721, `std::ofstream` count 1, `labHistoryPath` absent, `History` absent from `include/SimLabSurface.hpp`, root `RESULT.md` has no `HISTORY-FILE:` line, `ctest -R "SimLab:history:"` → `No tests were found!!!`. The operator's note that the `-R` check is "already green" does NOT match the tree — the halted work was never restored, so it is RED and must be made green.
- `git apply --check --exclude=RESULT.md --exclude=CMakeLists.txt <work.patch>` was verified clean against this tree at `fcd43b0`; if it stops applying, report the conflict rather than hand-merging the patch.
- The history file is `simlab_history.json`, a sibling of `player_profile.json` under the same `saves/` dir; the hand-reset recipe (`.summaries/0.7/PHASE_LEDGER.md:24-32`) already covers both — verify with `ls` and record it, do not edit the ledger.
- Open decisions are ANSWERED in the report and must stay: (a) the aggregate lives on its OWN appended `Phase::History` screen reached from Results, not in the Results rows; (b) the history does NOT survive a profile reset.
- The Results footer (`src/GameRenderer.cpp:2333`, "results are not saved") is untouched by this item; if it needs rewording now that a history exists, that is a separate item — record it, do not do it here.
- D2a's open decision (what Enter does on Results) is preserved: Enter on Results still starts a new-seed run; H opens History, H/Enter returns, Escape from History goes to Results.
- TIMEOUT 5400 is adequate: the prior leg used 3,280 s and the full suite is ~12 s serial.
- Next round's floor is this round's count (728 expected), not 686; the floor is measured at c815905 by the harness, never by the coder.
