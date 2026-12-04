# TASK: R5 — restore the preserved key-dispatch table, put the pre-gate rows back ABOVE the auto-play gate, and land the KEY-SUBSET record

## Files in scope
- `src/InputHandler.cpp` — the felt's key block: restore the table, then fix the one ordering defect
- `include/GameKeyDispatch.hpp` — the pure table header (created by the restore, delivered this round)
- `tests/r5/test_key_dispatch.cpp` — the 7-case red-first TU (created by the restore, delivered this round)
- `tests/r5/**` — the directory entry, declared so the untracked-dir porcelain line `?? tests/r5/` is in scope (the prior round FAILed `scope_respected` with exactly `['tests/r5/']` because only the depth-2 file was declared)
- `CMakeLists.txt` — the TU registration (already in the restored hunk; delivered)
- `.summaries/refactor1/RESULT_R5.md` — this round's report; write it HERE. The harness folds it into root `RESULT.md` after the leg and before the postchecks, so the `KEY-SUBSET:` grep on root `RESULT.md` works. Do NOT write root `RESULT.md`.

Nothing is dropped from the manifest's SCOPE: both `PHASE_R5.md` SCOPE entries (`src/InputHandler.cpp`, `.summaries/refactor1/RESULT_R5.md`) are delivered, plus four files this round discovers it must write.

## Read first
Read NOTHING outside this list. Total ranged reading ≈ 77,000 chars ≈ 19,000 tokens, under the 25,000-token project rule. Every read below is a RANGE: use `sed -n 'A,Bp'` / `read_files` with `start_line`/`end_line`. `grep -c`, `grep -q`, `wc -l`, `git diff --numstat` are free (they print no file bytes).
- `/home/william-ament/.cache/hetero_phase/halted/R5-20261204-182406/MANIFEST.txt` whole (1,867 B) — the prior attempt's record: verdict, postcheck states, the touched list, and the restore commands
- `/home/william-ament/.cache/hetero_phase/halted/R5-20261204-182406/work.patch` lines 252-541 (14,903 B) — the ONLY code hunks (CMakeLists.txt + src/InputHandler.cpp); this is the work you are repairing, including the two `NON-VACUITY BREAK` lines that made the suite red
- `/home/william-ament/.cache/hetero_phase/halted/R5-20261204-182406/untracked/include/GameKeyDispatch.hpp` whole (4,841 B) — the table header, already written and compiling
- `/home/william-ament/.cache/hetero_phase/halted/R5-20261204-182406/untracked/tests/r5/test_key_dispatch.cpp` whole (21,359 B) — the 7 cases: 6 `Input:R5:` + 1 `Menu:R5:`, i.e. the two group gates
- `src/InputHandler.cpp` **BY RANGE ONLY** (file 104,933 B — NEVER open whole): lines 1893-2163 (11,958 B) — `processGameEvents` end to end: the R guard, the Escape/G pre-gate branches, the `GameTiming::isAutoPlaying` gate at :1977, the `activePlayerIndex != 0` gate at :1980, the three round-state switches, the Y guard, and `processPauseEvents`' own Escape at :2141
- `src/InputHandler.cpp` lines 36-46 (612 B) — the include block and `InputHandler::InputHandler(Game&)`, where the restored table is built
- `src/InputHandler.cpp` lines 517-544 (1,018 B) — `activatePauseOption`: the pause screen's Resume row, so the tabled Escape is provably the felt's own entry action
- `include/InputHandler.hpp` lines 1-60 (3,734 B) — the class head, public per-mode handlers, the `*ForTest()` convention
- `include/InputHandler.hpp` lines 140-166 (1,802 B) — `processGameEvents` is PRIVATE at :162; the table glue must add no member here
- `include/Game.hpp` **BY RANGE ONLY** (file 75,382 B — NEVER open whole): lines 41-70 (1,201 B) — `MenuOption`, append-never-insert
- `include/Game.hpp` lines 141-200 (3,216 B) — `RoundState`/`GameState`, `startTestRound`, `testHand`, `testPlayer`, `setRoundStateForTest`, `setActivePlayerIndexForTest`
- `include/Game.hpp` lines 240-300 (4,909 B) — `graphViewForTest`, `graphScopeIsSessionForTest`, `setGameSpeedForTest`, `menuSelectionForTest`, `getAppModeForTest`
- `include/Game.hpp` lines 415-435 (1,019 B) — `hit/stand/doubleDown/split/surrender` (public: the tabled PlayerTurn actions)
- `include/Game.hpp` lines 630-650 (1,038 B) — `friend class InputHandler` and the private `appMode` (why the `run` bodies live in the .cpp)
- `include/Game.hpp` lines 760-785 (1,341 B) — `hudState`, `menuSelection`, `pauseSelection` (no accessor), `gameSpeed`
- `include/ValueControl.hpp` lines 1-60 (3,246 B) — the house style for a pure table header (data-only Spec, key as `int`, no `Game&`)
- `include/GameRenderer.hpp` lines 30-80 (3,000 B) — `mainMenuItems()`: the 12-row table the `Menu:R5` case pins
- `tests/test_support.hpp` lines 60-100 (1,881 B) — `test_support::seed_deck`
- `tests/test_support.hpp` lines 140-185 (2,162 B) — `test_support::IsolatedHome` (B17)
- `CMakeLists.txt` lines 245-262 (631 B) — the explicit test source list: the registration point the restored hunk uses
- `.summaries/refactor1/RESULT_R3.md` lines 1-40 (1,852 B) — the report format this sprint grades: the verbatim RED-first transcript and the `LINES-DELTA:` record line
- Do NOT open: `src/InputHandler.cpp` whole, `include/Game.hpp` whole, `include/nlohmann/json.hpp` (~230k tok, HTTP 400), `.summaries/0.4/CONTEXT.md` (HARD forbidden read, dies HTTP 400), `NEXT_STEPS.md`, `IDEAS.md`, `critiques.md`, `FINDINGS.md`, `DECISIONS.md`, `PHASE_R5.md`, `LEDGER.md`, `PHASE_LEDGER.md`, `METRICS.jsonl`, `NIGHT_REPORT_*.md`, root `RESULT.md`, anything under `build/`, and no scratch files under `/tmp` (the prior round opened `/tmp/f1.cpp`…`/tmp/f14.cpp` and FAILed `reads_from_read_list`)

## Do exactly
0. **Measure the state and put it in the report before writing code** (the operator's green/red split is stale; these are the measured numbers at the clean baseline `03f9eda`, tree dirty only in the two harness-owned ledger files):
   - `ctest --test-dir build -N | tail -1` → **860**; the floor check is **GREEN** (860 ≥ 860).
   - `ctest --test-dir build -E "Bench|Slow" --output-on-failure 2>&1 | tail -4` → **`100% tests passed, 0 tests failed out of 858`** → the full-suite check is **GREEN at baseline**. The operator listed it RED because the halted round left broken code in the tree; the tree was reset. So this round must **keep** it green, not rebuild it.
   - `ctest --test-dir build -R "Input:" -E "Bench|Slow"` → **`No tests were found!!!`** → RED. `ctest --test-dir build -R "Menu:" -E "Bench|Slow"` → **`No tests were found!!!`** → RED (the operator listed Menu: green; it is red at this baseline — `grep -rn 'TEST_CASE("Menu' tests/` and `grep -rn 'TEST_CASE("Input:' tests/` both return 0 hits, so both group gates match zero tests today).
   - `grep -q "^KEY-SUBSET:" RESULT.md` → exit 1 → RED.
   Record all five verbatim. The round's job: make **Input:, Menu:, KEY-SUBSET:** green and **keep full suite + floor** green. All five must be green at the end.
1. **FIRST RED TEST — id `Input:R5: the auto-play gate still gates the tabled action keys`.** Confirm it is red NOW, two ways, and paste both into the report:
   - group gate: `bash -c 'ctest --test-dir build -R "Input:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "input cases green"'` → exit 1, no output (the case does not exist yet).
   - record: `bash -c 'grep -q "^KEY-SUBSET:" RESULT.md && echo "the tabled key subset is on the record"'` → exit 1.
2. **Restore the preserved attempt — the safe subset only.** The full `work.patch` does NOT apply (measured: its `.summaries/refactor1/LEDGER.md` hunk fails, `patch does not apply`); the two code hunks DO (measured `git apply --check --include=... --include=...` → exit 0). Run exactly:
   ```
   git apply --include=CMakeLists.txt --include=src/InputHandler.cpp /home/william-ament/.cache/hetero_phase/halted/R5-20261204-182406/work.patch
   cp -a /home/william-ament/.cache/hetero_phase/halted/R5-20261204-182406/untracked/include/GameKeyDispatch.hpp include/GameKeyDispatch.hpp
   cp -a /home/william-ament/.cache/hetero_phase/halted/R5-20261204-182406/untracked/tests/r5/test_key_dispatch.cpp tests/r5/test_key_dispatch.cpp
   ```
   Do NOT run the `git apply` of the whole patch, and do NOT run the `rm -rf` RESTORE line — that deletes the harness's own record of the halt. Do NOT touch `.summaries/refactor1/LEDGER.md`, `METRICS.jsonl` or `TASK.md`.
3. **Prove the restored state red (milestone 1).** `cmake --build build -j9` once, then `ctest --test-dir build -R "Input:" -E "Bench|Slow" --output-on-failure`. Expect **3 failures** — `Input:R5: Escape on the felt enters the pause screen`, `Input:R5: G cycles the graph view at every round state and under auto-play`, `Input:R5: the auto-play gate still gates the tabled action keys` — and expect `Menu:R5: the main-menu cycle is unchanged by the key table` to pass. Paste the failing names verbatim into the report. The cause is in the restored diff: the prior coder moved the pre-gate block BELOW the auto-play gate and left two `NON-VACUITY BREAK` comment lines in place, so under `GameSpeed::AutoPlay` the handler `return`s before Escape and G can act. That break is the non-vacuity proof; it must be reverted, not kept.
4. **Milestone 2 — the minimal repair, and nothing else.** In `processGameEvents`, delete the two `NON-VACUITY BREAK` comment lines and move the pre-gate table lookup back to where the Escape and G branches lived, i.e. immediately after the `R` branch and **before** the auto-play gate, so the region reads:
   ```cpp
           // R5 (refactor1): the table's two pre-gate rows -- Escape and G -- resolve HERE, above
           // the auto-play gate and above the non-human-seat return, exactly where the two
           // `if (key->code == ...)` branches they replace lived: neither is an action you take
           // with the hand, so pausing and viewing a graph work at any round state, under
           // auto-play, and from an NPC seat. The table's row order IS the source order.
           if (const gamekey::Entry* entry = gamekey::lookup(gamekey::kNoRoundState, static_cast<int>(key->code)))
           {
               entry->run(game);
           }

           // In auto-play mode (AutoPlay or refresh-rate Gamer), player cannot take actions (except R and Escape handled above)
           if (GameTiming::isAutoPlaying(game.gameSpeed))
               return;
   ```
   Change nothing else in the restored diff: the three round-state lookups, the retained `Left/Z/X/V` and `I` cases, the `R`/`Y` guards, the header, the TU and the CMake hunk stay byte-identical. No new test case, no new public signature, no enum, no serialization shape.
5. **Milestone 3 — the full suite.** `cmake --build build -j9 && ctest --test-dir build -j8 -E "Bench|Slow" --output-on-failure`. Expect `100% tests passed` and `ctest --test-dir build -N | tail -1` → **867** (860 + the 7 new cases). Then run the two group gates and the record grep. Do not reconfigure, do not delete `build/`, do not commit (the driver commits; a coder commit FAILs `head_unchanged`).
6. **Milestone 4 — write `.summaries/refactor1/RESULT_R5.md`** in the `RESULT_R3.md` format, containing: the step-0 baseline transcript; the step-1 red transcript; the step-3 red names; the green transcripts; the restored-vs-repaired diff summary; the manifest amendment you made and why (TIMEOUT 5400 → 7200, SCOPE widened from 2 files to 6, `tests/r5/**` added for the untracked-dir porcelain line); and these two record lines, each at the START of its own line, no leading spaces, no backticks, no bold:
   ```
   KEY-SUBSET: tabled = Escape, G (pre-gate) | PlaceBets{Up,Down,Right} | OfferInsurance{Up,Down,Left,Right} | PlayerTurn{H,S,D,P} = 13 rows / 11 keys; retained as code = R, Y, PlaceBets{Left,Z,X,V}, PlayerTurn{I}
   LINES-DELTA: <measured `git diff --numstat` total for src/InputHandler.cpp + include/GameKeyDispatch.hpp + tests/r5/test_key_dispatch.cpp + CMakeLists.txt, added minus removed>
   ```
   `KEY-SUBSET:` is the postcheck token; a bolded, indented or backticked version FAILs the grep.

## Acceptance
- The pure (key → single action) subset is tabled (13 rows / 11 keys); every state-guarded branch (`R`, `Y`, `PlaceBets{Left,Z,X,V}`, `PlayerTurn{I}`) is unchanged code; the public handler reads table-lookup-then-retained-code.
- `bash -c 'ctest --test-dir build -E "Bench|Slow" --output-on-failure 2>&1 | tail -4 | grep -q "100% tests passed" && echo "full suite green"'` → green (green at baseline; it must stay green).
- `bash -c 'ctest --test-dir build -R "Input:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "input cases green"'` → green (red at baseline: zero matching tests).
- `bash -c 'ctest --test-dir build -R "Menu:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "menu-nav cases green"'` → green (red at baseline: zero matching tests).
- `bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); test "$n" -ge 860 && echo "floor ok"'` → green, and the count is ≥ 860 (expect 867).
- `bash -c 'grep -q "^KEY-SUBSET:" RESULT.md && echo "the tabled key subset is on the record"'` → green, via the harness folding `.summaries/refactor1/RESULT_R5.md` into root `RESULT.md`.
- Non-vacuity: the 3 autoplay/pre-gate cases went red with the restored break and green after the repair — a table that reordered the keys keeps them red, so the group gate cannot pass on a reordered handler.
- Net line delta recorded in `LINES-DELTA:`; `git status --porcelain` shows only the six in-scope files plus the two pre-existing harness ledgers.

## Guardrails
- One item only: R5. No other Part A / Part B item, no "while I'm here" change, no comment sweep (that is R6's).
- Every key's observable behaviour identical, **including the order of evaluation** when two keys share a guard; the table's row order is the source order (Escape before G, both above the auto-play gate).
- The state-guarded branches stay code; do not widen `gamekey::Entry` with a predicate to force them into the table.
- No public signature, enum, data shape or serialization change; `AppMode`/`RoundState`/`MenuOption`/`ShoeOption` append-never-insert; no new `InputHandler` member (`include/InputHandler.hpp` is off-limits, the test TU opens the private handler with its existing `#define private public` door).
- Headless tests only: `Game(true)` + `test_support::IsolatedHome` + `*ForTest()` accessors; no display, no audio device, no filesystem outside the isolated temp `$HOME`; never touch the developer's real profile.
- ASCII only in any string reaching the logger or `sf::Text`.
- The suite is an explicit source list, not a glob — the TU is registered by the restored CMake hunk; verify it is registered, because an unregistered TU looks like coverage and is nothing.
- Keep the suite green; never finish with a lower test count than 860. Do not commit; the driver commits.
- `read_budget` is a project rule: ≤ 25,000 tokens of ranged reading. The prior round spent 82,520 tokens (66 files, `src/InputHandler.cpp` and `include/Game.hpp` read WHOLE) and hard-FAILed.
- Write nothing outside the six declared files; no scratch files under `/tmp`.

## Do NOT touch
- include/nlohmann/json.hpp
- any tests/*.cpp assertions
- any public signature / enum / serialization shape
- include/InputHandler.hpp
- include/Game.hpp
- include/HUDState.hpp
- include/Player.hpp
- include/Hand.hpp
- include/Constants.hpp
- src/Game.cpp
- src/GameRenderer.cpp
- include/GameRenderer.hpp
- include/LayoutDump.hpp
- tests/test_input_return_to_main_menu.cpp
- tests/test_menu_navigation.cpp
- tests/test_support.hpp
- tests/test_analytics.cpp
- tests/test_state_resets.cpp
- tools/visual_check/
- RESULT.md
- .summaries/refactor1/PHASE_R5.md
- .summaries/refactor1/LEDGER.md
- .summaries/refactor1/PHASE_LEDGER.md
- .summaries/refactor1/METRICS.jsonl
- .summaries/refactor1/TASK.md
- .summaries/0.4/CONTEXT.md

## Carry over
- R5 runs LAST and is the highest-risk pass in the sprint (DECISIONS.md Q5=a, 2026-12-03); R6's comment sweep runs after it and re-authors comments over this final shape — the new `gamekey` header's comments are R6's to rewrite.
- `ctest -R "Input:"` and `ctest -R "Menu:"` matched ZERO tests before this round; both group gates exist only because `tests/r5/test_key_dispatch.cpp` names cases with those prefixes — keep the prefixes if the file is ever moved.
- Declare the test directory as `tests/r5/**`, not `tests/r5/`: `_norm_path` strips a trailing slash, so `tests/r5/` parses to `tests/r5` and the porcelain line `?? tests/r5/` reads as an out-of-scope edit (that exact FAIL is in the prior round's record).
- `Game::pauseSelection` has no `*ForTest()` accessor, so pause-entry is asserted through the `AppMode` change alone; adding the accessor is an `include/Game.hpp` edit, deliberately out of R5's scope.
- The "18 branches" figure counts `if |else |key->code` lines inside `processGameEvents`, not top-level key branches (there are 7); cite the function, not the line, in anything written down — the line numbers move the moment the table lands.
- The manifest's TIMEOUT 5400 is too small for a build + full-suite leg on this box (the prior leg hit the wall at 10,106 s and died mid-write, `no_run_result`); the operator should raise it to 7200 and the coder should build twice at most.
- The prior attempt's `LINES-DELTA` for `src/InputHandler.cpp` alone was +169/−51; the manifest's −80..−120 estimate is void under the partial-table rule, and `NEXT_STEPS.md`'s R5 row should be struck with that note.
