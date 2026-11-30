# TASK: D3b — prove the leak ledger prices Regular career hands only, and enumerate every writer into the record it reads
## Files in scope
- `src/StatsDashboard.cpp`
- `include/StatsDashboard.hpp`
- `tests/test_leak_report.cpp`
- `.summaries/0.7/RESULT_D3b.md`

**DROPPED from the manifest's SCOPE**
- `src/SessionLifecycle.cpp` — audit round: the two narrow commits and `startStatsSession`'s `setLeakShoes` feed stay byte-identical; this item adds proof, not a second filter, so nothing writes here.
- `include/SessionLifecycle.hpp` — no declaration changes; the session entry points are read, not edited.
- `src/PlayerProfile.cpp` — `addShoeRecord()`'s router IS the exclusion mechanism; changing it would be the second filter the item forbids.
- `tests/test_session_lifecycle.cpp` — every new case lives under the `Leaks:source:` tag in `tests/test_leak_report.cpp`; no lifecycle case is needed, and a declared file nobody edits fails `scope_complete`.
- `CMakeLists.txt` — `tests/test_leak_report.cpp` is already registered (line 280); no new translation unit, so no line is added.

## Read first
Ranged reading only. Measured total ≈ 21,700 tokens (chars/4, 86,960 chars). The coder window is 131,072 (~126,241 usable) and re-sends every byte on every iteration — the 25,000-token cap is a project rule, not a fraction of the window; a bigger window enlarges a reading round, it does not fix one.
- `.summaries/0.7/PHASE_D3b.md` lines 16-63 -- this item's Step 0 block: milestones, FIRST_RED_TEST, OPEN_DECISIONS (the operator's answer is already recorded), DONE_WHEN.
- `/home/william-ament/.cache/hetero_phase/halted/D3b-20261129-090523/work.patch` whole (3,272 chars) -- the preserved prior attempt: the `leakSourceExcluded` declaration, its definition, and the reader's skip site. Verified: `git apply --check` passes at HEAD `9d2218d`, both full and with `--exclude=tests/test_leak_report.cpp`.
- `src/StatsDashboard.cpp` lines 76-92 -- `shoesForSource()`: the Progress tab's Career/Daily/Tournament picker, i.e. the asymmetry the operator decision is about.
- `src/StatsDashboard.cpp` lines 712-760 -- `leakDeviationsFromShoes()` and its three structural exclusions (`mode != Regular` at :734, `isContinuation` at :736, `playerIndex != 0` at :751). :734 is the ONE line the predicate replaces.
- `src/StatsDashboard.cpp` lines 862-895 -- `handIsSplittable()` (the D3a precedent for a named, testable predicate: declaration in the header, definition at the end of the namespace), then `setLeakData` / `setLeakShoes`.
- `include/StatsDashboard.hpp` lines 31-58 -- the `namespace statsdashboard` block where `leakSourceExcluded` is declared, next to `handIsSplittable`.
- `include/GameRecord.hpp` lines 186-216 -- `ShoeMode` (Regular / DailyChallenge / Tournament / Multiplayer / Imported) and `ShoeRecord`'s `mode` / `isContinuation` fields.
- `src/PlayerProfile.cpp` lines 90-140 -- `addShoeRecord()` the router (Imported → NOTHING) and `addCareerShoe()` (fills `rounds` from `currentHistory`); the writer the ledger reads.
- `src/SessionLifecycle.cpp` lines 525-571 -- the two narrow commits, each routing on `record.mode`; the model for the Daily and Tournament cases.
- `src/Game.cpp` lines 270-320 -- `persistOnExit()`, `saveProgress()`, `bookShoeProgress()`: the ONE booking path, gated by `persistsProgress_`.
- `src/Game.cpp` lines 1288-1312 -- where `currentShoeRecord.mode = ShoeMode::Regular` is stamped at the shared shoe boundary.
- `include/Game.hpp` lines 160-235 -- `setDeck`, `startTestRound`, `testPlayer`, `nextRoundForTest`, `finishDailyShoeForTest`, `startNewShoeWithSeedForTest`.
- `include/Game.hpp` lines 320-345 -- the Lab session API (`startSimulationLabSession`, `finishSimulationLabSession`, `exitSimulationLabSession`).
- `include/Game.hpp` lines 460-540 -- `persistsProgress()` / `setPersistsProgress()`, `persistOnExit()`, `bookShoeProgress()`, `commitDailyResult()`, the session starters.
- `include/Game.hpp` lines 565-590 -- `startImportedShoe(const shoeimport::Setup&)` and the guest contract.
- `include/PlayerProfile.hpp` lines 18-136 -- the ctor, `load`/`save`, `addShoeRecord`, `addRoundRecord`, `getLongHistory`, `getDailyShoes`, `getTournamentShoes`.
- `include/ShoeImport.hpp` lines 25-60 -- `shoeimport::Setup` (`recordMode = Imported`, `persistsProgress = false`) — the struct a guest case builds.
- `include/ShoeShare.hpp` lines 20-80 -- `textFor()`, `parse()`, `ShareResult`, and the note that a parsed record is stamped `Imported` on arrival (the replay/shared-shoe path).
- `include/DrillScorer.hpp` lines 80-135 -- `beginDrill`, `shoeRemaining`, `dealShoeRoundsForTest`, `liveDrill()`.
- `include/DecisionFork.hpp` lines 40-110 -- `fork::DecisionFork(shoe, roundIndex, handIndex, action, rules)`, `ok()`, `refusal()`.
- `include/DailyChallenge.hpp` lines 130-150 -- `Daily::DailyResult` (dateKey / net / practice) for the Daily commit.
- `include/BetPolicy.hpp` lines 36-48 -- `BetPolicyId::Flat` for the Lab call.
- `tests/test_leak_report.cpp` lines 1-115 -- the TU's includes and the `hitSixteenVsTen` / `regularShoeWithTheLeak()` / `dailyShoeWithTheLeak()` fixtures. Reuse them; append the new cases at EOF (the file ends at line 1153).
- `tests/test_leak_report.cpp` lines 189-232 -- the existing "derived from recorded shoes" case: the `setLeakShoes` + `leakDeviationsFromShoes` idiom and the Daily-is-excluded assertion.
- `tests/test_support.hpp` lines 60-195 -- `make_card`, `seed_deck`, `start_round`, `settleRound`, `IsolatedHome` and `profilePath()` (the shared HOME guard; never add a per-test one).
- `tests/test_persists_progress.cpp` lines 30-130 -- the driver idiom: `neutral_shoe`, `drive_rounds`, `seat_persisting_human`, `read_whole_file`, and the byte-identical shape.
- `tests/test_practice_drill.cpp` lines 105-190 -- the drill's real entry path: `PracticeTool` (`InputHandler` + `openPracticeToolForTest` + `processTrainerEvents(Down/Enter)`), `drill::liveDrill().beginDrill(...)`, `dealShoeRoundsForTest`, `game.persistOnExit()`, and the post-boundary re-seed.
- `tests/test_lab_history.cpp` lines 190-245 -- the Lab idiom: `setPersistable(false)`, `startSimulationLabSession(120,4,BetPolicyId::Flat,250)`, `finishSimulationLabSession()`, `exitSimulationLabSession()`, both gates false, profile bytes unchanged.
- `tests/test_shoe_import.cpp` lines 150-200 -- the guest routing proof: build a Regular record, clone it as `Imported`, `addShoeRecord` → career size unchanged, file byte-identical, and the non-vacuity tail.
- `tests/test_shoe_share.cpp` lines 142-160 -- the replay/shared-shoe proof shape: `shoeshare::parse(shoeshare::textFor(record))` → `mode == Imported` → `addShoeRecord` → every list empty.
- `tests/test_daily_challenge.cpp` lines 122-146 and 385-412 -- `makeResult(dateKey, net, practice)` and the isolation assertion (booking a Daily touches nothing but Daily fields).
- `tests/test_decision_fork.cpp` lines 390-440 -- `fork::DecisionFork study(shoe, 0, 0, 'H', rules)` over a Daily / plain shoe, and the byte-identical fork case.
- **NEVER open** whole: `include/nlohmann/json.hpp` (~230,000 tok, HTTP 400 — larger than the coder's whole window), `src/GameRenderer.cpp` whole, `src/Game.cpp` whole, `src/InputHandler.cpp` whole, `src/StrategyTrainer.cpp` whole, `src/StatsDashboard.cpp` whole, `tests/test_leak_report.cpp` whole, `include/Game.hpp` whole, `include/Replay.hpp` whole, any `CONTEXT.md`, `NEXT_STEPS.md`, `IDEAS.md`, `LEDGER.md`, `METRICS.jsonl`, and anything under `build/` (including `*_tests.cmake`).

## Do exactly
1. **Write the failing test FIRST and confirm it is red.** Append to `tests/test_leak_report.cpp` twelve cases, each named with the literal prefix `Leaks:source:` (that is what `ctest -R` matches) and tagged `[Leaks][source]`. Add the includes the live cases need (`Game.hpp`, `GameRules.hpp`, `PlayerProfile.hpp`, `InputHandler.hpp`, `PracticeChooser.hpp`, `DrillScorer.hpp`, `ShoeImport.hpp`, `ShoeShare.hpp`, `DecisionFork.hpp`, `DailyChallenge.hpp`, `BetPolicy.hpp`, `test_support.hpp`) next to the existing ones.
   1. `Leaks:source: leakSourceExcluded is the reader's mode gate and is true for every mode but Regular` — asserts `statsdashboard::leakSourceExcluded(ShoeMode::DailyChallenge/Tournament/Multiplayer/Imported) == true` and `(ShoeMode::Regular) == false`. **This is the named FIRST_RED_TEST.**
   2. `Leaks:source: the per-session table -- rows appear only for Regular career play` — drives every session below, prints one line per session as `SESSION[<name>] career_shoes=<n> leak_rows=<m>`, asserts `leak_rows > 0` for Regular and `== 0` for every other session.
   3. `Leaks:source: a Daily shoe routes to dailyShoes and prices zero leak rows` — `PlayerProfile::addShoeRecord(dailyShoeWithTheLeak())` → `getDailyShoes()` +1, `getLongHistory()` +0, 0 rows; plus `game.commitDailyResult(makeResult("2026-11-12", 500), dailyShoeWithTheLeak())` under `IsolatedHome` → the career file gains no shoe.
   4. `Leaks:source: a tournament shoe routes to tournamentShoes and prices zero leak rows`
   5. `Leaks:source: the Strategy-Trainer drill writes no career shoe and prices zero leak rows` — the real chooser path from `tests/test_practice_drill.cpp:105-190` (Counting branch arms `drill::liveDrill()` and sets `persistsProgress(false)`), `dealShoeRoundsForTest(20)`, then `game.persistOnExit()` → career bytes unchanged, 0 rows.
   6. `Leaks:source: the Decision Fork writes no career shoe and prices zero leak rows` — `fork::DecisionFork study(regularShoeWithTheLeak(), 0, 0, 'H', rules)` under `IsolatedHome` after real career play → career bytes unchanged, 0 rows.
   7. `Leaks:source: a shoe-code guest writes no career shoe and prices zero leak rows` — build `shoeimport::Setup` (decks 6, a seed, `shoeCardCount = 6*52+1`, players 1, a starting stack), `game.startImportedShoe(setup)`, drive rounds, `game.persistOnExit()` → career gains 0, 0 rows.
   8. `Leaks:source: a shared/replay shoe is stamped Imported and prices zero leak rows` — `shoeshare::parse(shoeshare::textFor(regularShoeWithTheLeak()))` → assert `parsed.record.mode == ShoeMode::Imported` → `addShoeRecord` → every list unchanged, 0 rows.
   9. `Leaks:source: a Simulation Lab run writes no career shoe and prices zero leak rows` — the `tests/test_lab_history.cpp:190-245` idiom → career bytes unchanged, 0 rows.
   10. `Leaks:source: NPC seats never appear -- a 5-seat shoe where only seats 1-4 deviate yields zero rows` — clone `regularShoeWithTheLeak()`'s hand into `playerIndex` 1..4 and give seat 0 a correct play → 0 rows.
   11. `Leaks:source: a continuation shoe yields zero rows`
   12. `Leaks:source: the same hand routed as Regular prices exactly one row` — the INCLUDED proof, and the non-vacuity tail for cases 3-11.
   Case 1 references `statsdashboard::leakSourceExcluded`, which does not exist, so the TU will not compile and `ctest --test-dir build -R "Leaks:source:"` prints `No tests were found!!!`. Build, capture the compiler error naming `leakSourceExcluded` and the `ctest -R` "No tests were found" output, and paste both into `.summaries/0.7/RESULT_D3b.md` as the red-first evidence. Do not weaken case 1 to make it compile.
2. **Add the predicate (milestone 4: proof, not a second filter).** Restore the preserved attempt's source hunks only:
   `git apply --exclude=tests/test_leak_report.cpp /home/william-ament/.cache/hetero_phase/halted/D3b-20261129-090523/work.patch`
   That declares `bool leakSourceExcluded(ShoeMode mode);` in `namespace statsdashboard` (`include/StatsDashboard.hpp`), defines it in `src/StatsDashboard.cpp` as `return mode != ShoeMode::Regular;`, and replaces the reader's `if (shoe.mode != ShoeMode::Regular)` with `if (statsdashboard::leakSourceExcluded(shoe.mode))`. If the patch will not apply, write those three hunks by hand. **The exclusions at `:736` (`isContinuation`) and `:751` (`playerIndex != 0`) stay exactly as they are.** No new filter, no new skip, no new gate, no second "should this save?" predicate — `Game::persistsProgress()` remains the ONE write predicate; `leakSourceExcluded` is a reader-side mode gate.
3. **Re-run the tagged cases** and get them green: `cmake --build build -j4 && ctest --test-dir build -R "Leaks:source:" --output-on-failure` → `100% tests passed, 0 tests failed out of 12`. Capture the printed `SESSION[...]` table.
4. **Write the report** at `.summaries/0.7/RESULT_D3b.md` (NOT root `RESULT.md`): the red-first evidence, the per-session `SESSION[...] career_shoes=... leak_rows=...` table, the suite count, and at column 0 a line exactly `WRITERS:` followed by one bullet per writer, each marked EXCLUDED / INCLUDED / UNGATED, naming the function (not the line):
   - `Game::bookShoeProgress()` → `PlayerProfile::addShoeRecord` — **INCLUDED** (the ONE booking path; gated by `persistsProgress()`).
   - `Game::persistOnExit()` and the shoe-boundary sites in `src/Game.cpp` (mid-shoe reshuffle, end-of-shoe) — **INCLUDED** (they call the same path).
   - `PlayerProfile::addCareerShoe()` — **INCLUDED** (the career append; fills `rounds` from `currentHistory`).
   - `PlayerProfile::addRoundRecord()` (the round-level writer into `currentHistory`) — **INCLUDED for Regular**, gated by `persistsProgress()` for every other session.
   - `Game::startNewShoeWith()` / `SessionLifecycle::startNewGame()`'s `mode = Regular` stamp — **INCLUDED** (the only producer of career shoes).
   - `PlayerProfile::addShoeRecord()` the router — **EXCLUDED** by structure: DailyChallenge → `dailyShoes`, Tournament → `tournamentShoes`, Multiplayer → its own vector, Imported → NOTHING.
   - `SessionLifecycle::commitDailyResult()` — **EXCLUDED** (routes on `mode == DailyChallenge`).
   - `SessionLifecycle::commitTournamentShoe()` — **EXCLUDED** (routes on `mode == Tournament`).
   - `SessionLifecycle::startDailySession()`'s `career.beginDailyShoe(...)` write — **EXCLUDED** (Daily fields, never `longHistory`).
   - `SessionLifecycle::startTournamentSession()` / `startDailySession()` / `startImportedSession()` mode stamps — **EXCLUDED**.
   - `shoeshare::parse()`'s mode stamp — **EXCLUDED** (forces `Imported`; the paste's own mode is never read).
   - `Replay::importSharedShoeFromClipboard()` — **EXCLUDED** (pushes into the ephemeral `sharedShoes` list, never a profile).
   - Strategy-Trainer drill / Counting branch (`drill::liveDrill()`, armed in `InputHandler::processTrainerEvents`) — **EXCLUDED** (owns its shoe and practice stack, never `Game::confirmBet`, session sets `persistsProgress(false)`, restored by `returnToMainMenu`).
   - Decision Fork (`src/DecisionFork.cpp`'s own `Game` with `setPersistsProgress(false)`) — **EXCLUDED**.
   - Simulation Lab (`Game::startSimulationLabSession`'s gate + its own opt-in history file) — **EXCLUDED** (never the career record).
   - `SessionLifecycle::rememberTableSettings()` / `applySavedTableSettings()` — **EXCLUDED** (rules/preferences on the profile, not the record).
   - `PlayerProfile::addShoeRecord()`'s public career branch — **UNGATED**: it is public and fires on `mode == Regular` with no session gate, so any caller that stamps a Regular record lands in the ledger. No production session does this today (the mode is stamped where the shoe is created) and the cases above prove it. Record it as a follow-up item; do not fix it here.
5. **Milestone 3 — record the UNGATED writer as its OWN item** in the report's `OPEN_DECISIONS` block. Do not widen this item to fix it.
6. **Answer the open decision in the report** (operator decision 2026-11-28, D3b-1 = (a)): leak rows come from **Regular career play ONLY**; a drill deviation is a lesson, not a leak. State plainly that the Progress tab's picker offers Career / Daily / Tournament (`shoesForSource`) while the Leaks tab reads the career ledger only, that this asymmetry is the intent, and name the UNGATED writer above as the follow-up item.
7. **Re-run the full suite**: `cmake --build build -j4 && ctest --test-dir build --output-on-failure`, then `ctest --test-dir build -N | grep -c "Test *#"` (775 at HEAD `9d2218d`; it must not go down). Then run the four gate checks verbatim:
   - `grep -q leakSourceExcluded src/StatsDashboard.cpp`
   - `ctest --test-dir build -R "Leaks:source:" 2>&1 | tail -4 | grep -q "100% tests passed"`
   - `grep -q "Leaks:source:" tests/test_leak_report.cpp`
   - `grep -q "^WRITERS:" RESULT.md` — this one only passes after the harness folds `.summaries/0.7/RESULT_D3b.md` into root `RESULT.md`; write the fragment, never the root file.

## Acceptance
- The twelve `Leaks:source:` cases went **red first** (a compiler error naming `leakSourceExcluded`, and `ctest -R` matching nothing), printed the per-session table, and are green: `100% tests passed, 0 tests failed out of 12`.
- Leak rows appear **only** for the Regular human hands; Daily, Tournament, the drill, the Decision Fork, a shoe-code guest, a shared/replay shoe and a Lab run each produce **zero** rows and **zero** career shoes.
- The 5-seat shoe where only seats 1-4 deviate yields **zero** rows; the continuation shoe yields **zero** rows.
- `.summaries/0.7/RESULT_D3b.md` carries a `WRITERS:` line at column 0 enumerating every writer into the record with its EXCLUDED / INCLUDED / UNGATED verdict, and no UNGATED writer was silently fixed here.
- The structural exclusions at `src/StatsDashboard.cpp:734` / `:736` / `:751` are unchanged in behaviour — `:734` is now the named predicate, nothing more.
- Suite at or above its starting count (775 → ~787 expected); the floor 686 at `c815905` is the harness's number and is never written by the coder.
- `git status --porcelain` shows only the four scope files.
- Commit message: `test(D3b): leak ledger proven Regular-human-only; every writer enumerated`.

## Guardrails
- One item only: D3b. No D3c/D3d work, no "while I'm here" changes, no second Part A/B item.
- `Game::persistsProgress()` stays the ONE write predicate; `leakSourceExcluded` is a reader-side mode gate, not a write gate, and not a second filter.
- Append, never insert: no new `ShoeMode`, no new `Tab` (`Leaks` is the last), no new `MenuOption`, no new `AppMode`, no schema change, no new `DeviationRecord`/`HandOutcome` field.
- One engine, one RNG: headless `Game(true)`, seeded shoes through the existing seams; no parallel engine, no second RNG.
- Any test driving a real `Game`/`Player` runs under `test_support::IsolatedHome`; **never** touch `~/.local/share/blackjack/saves/`; never add a per-test HOME guard. A test that crosses a shoe boundary re-seeds the deck afterwards (B18/B20).
- ASCII only in any string. Nothing is drawn by this round, so no layout work and no visual script.
- Do NOT write the token `leakSourceExcluded` in a comment in `src/StatsDashboard.cpp` — a postcheck greps that file for it, and a comment would make the check certify nothing.
- Read by range only, per the list above; the two prior legs died on `read_budget` / `whole_file_reads` after reading the source files whole.
- Do NOT rewrite root `RESULT.md`; write `.summaries/0.7/RESULT_D3b.md` and let the harness fold it.
- Do not delete, narrow or reword a POSTCHECK or DO_NOT_TOUCH entry; do not touch `.summaries/0.4/`, `.summaries/0.6/LEDGER.md` or `METRICS.jsonl`.
- Test IDs are provenance, not addresses — locate tests by name, get counts from `ctest -N`.
- Leave the tree clean of anything outside the four scope files.

## Do NOT touch
- src/GameRenderer.cpp
- src/Game.cpp
- src/InputHandler.cpp
- src/StrategyTrainer.cpp
- include/nlohmann/json.hpp
- .summaries/0.4/CONTEXT.md
- .summaries/0.6/LEDGER.md
- .summaries/0.6/METRICS.jsonl

## Carry over
- Suite measured at **775** at HEAD `9d2218d` (floor 686 at `c815905`); the floor is the harness's, never the coder's. `ctest -R "Leaks:source:"` prints `No tests were found!!!` today.
- The preserved attempt's `work.patch` applies clean at HEAD (verified with `git apply --check`); its test-TU hunk is includes only, so apply it with `--exclude=tests/test_leak_report.cpp` **after** the red test is written.
- Both prior legs ran 5,282 s and 3,167 s against `TIMEOUT: 3600` and ran out of budget before writing the report; the operator should raise this item's TIMEOUT to 5400 (the planner is read-only and cannot amend the manifest).
- Both prior legs failed `scope_complete` (declared files that were never written) and `read_budget` — this TASK.md drops five manifest scope files and ranges every read.
- Follow-up items this round hands on, in order: (1) the UNGATED public `PlayerProfile::addShoeRecord()` career branch (writer-side gate, its own item); (2) D3c — never flag a forced action, never accuse a split hand; (3) D3d — the record's split / forced-action signal plus save/load migration.
- The Progress tab's Career/Daily/Tournament picker (`shoesForSource`, `src/StatsDashboard.cpp:79-91`) and the Leaks tab's career-only ledger are the operator's answer (a); if a future item ever offers leaks per source, it must reuse `HistoryBrowser` and name the mode, not add a second source model.
