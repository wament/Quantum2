# TASK: D3b — prove the leak ledger prices ONLY the human's Regular career hands, name the mode gate as a testable predicate, and enumerate every writer into the record it reads

## Files in scope
- tests/test_leak_report.cpp
- include/StatsDashboard.hpp
- src/StatsDashboard.cpp
- .summaries/0.7/RESULT_D3b.md

**DROPPED from the manifest's SCOPE**
- src/SessionLifecycle.cpp — this item adds proof, not a second filter. Milestone 4 says the structural exclusions stay exactly where they are and milestone 3 says any UNGATED writer becomes its OWN item, so this round writes no commit path, no `beginExclusiveSession()` line and no mode stamp. It is READ ONLY (the feed site, the narrow commits, the trainer entry).
- include/SessionLifecycle.hpp — same reason: no session entry point, commit signature or flag changes here; the header is read to name the writers, not edited.
- src/PlayerProfile.cpp — the `addShoeRecord` router is one of the two walls being PROVEN; touching it moves the thing under test. Read only.
- tests/test_session_lifecycle.cpp — every session-driven case lives in the leak TU under the one tag `Leaks:source:` (one ledger, one gate). Its `[Game][SessionLifecycle][Persistence]` cases already pin the narrow commits; duplicating them is a second home for the same proof and a second file the round must change.
- CMakeLists.txt — no new test TU: `tests/test_leak_report.cpp` is already registered at `CMakeLists.txt:278`, and `catch_discover_tests(Blackjack2Tests)` (`:359`) turns every new `TEST_CASE` name into a ctest test on rebuild. Declaring it demands a no-op edit.
- (the manifest listed no other files; the four files above are the only drops)

## Read first
Locate code by **function name**, not line — the manifest's citations have drifted. Measured at HEAD `e069ec4`: the reader is `statsdashboard::leakDeviationsFromShoes` at `src/StatsDashboard.cpp:727-870` with its exclusions at `:734` (mode), `:736` (continuation), `:751` (seat); `handIsSplittable` at `:877`; the namespace closes at `:881`; `setLeakData` `:883`, `setLeakShoes` `:889`; `shoesForSource` `:79-91`; `leakModeLabel()` `:1324`. The ledger's ONLY feed site is `game.statsDashboard->setLeakShoes(longHistory, …)` in `src/SessionLifecycle.cpp:206` (career vector only, never `progress.daily` / `progress.tournament`).
- .summaries/0.7/PHASE_D3b.md lines 1-64 — this item's manifest: HARD_RULES, SCOPE, FIRST_RED_TEST, the 5 milestones, POSTCHECK, DONE_WHEN, the OPERATOR DECISION line
- .summaries/0.5/ideas/03-leak-report-pricing-your-mistakes-in-dolla.md lines 61-72 — the idea's Headless test surface + Edge cases: the "no Daily / no Tournament / no practice / no NPC" ask in the author's words
- .summaries/0.5/ideas/_rules.md lines 27-45 — rules 3-5 (one RNG through `Deck::shuffleWithSeed`; **a surface reading shoe history must say which mode**; `persistsProgress()` is the ONE write predicate)
- src/StatsDashboard.cpp lines 725-760 — the reader's header comment and its three structural exclusions: the gate to be NAMED, not added
- src/StatsDashboard.cpp lines 870-895 — `handIsSplittable`, the namespace close, `setLeakData`/`setLeakShoes`: the append point for the predicate and what feeds the ledger
- src/StatsDashboard.cpp lines 76-95 — `shoesForSource`: the ONE source→vector map the Progress tab uses (Career / Daily / Tournament)
- src/StatsDashboard.cpp lines 1320-1332 — `leakModeLabel()`: the panel already says "Regular shoes only"; the proof backs the words
- include/StatsDashboard.hpp lines 36-56 — the `namespace statsdashboard` block (append point for the declaration) and `Tab` (append-only, last value `Leaks`)
- include/StatsDashboard.hpp lines 242-258 — the Leaks tab's API: `setLeakShoes`, `leakRows`
- include/StatsDashboard.hpp lines 314-326 — the `*ForTest()` accessors a test TU may call (`leakRowsForTest`, `leakModeLabelForTest`)
- include/HistoryBrowser.hpp lines 12-45 — `historybrowser::Source` + `label()`: the picker's axis the OPEN_DECISION is about (Career / Daily / Tournament / Shared)
- src/SessionLifecycle.cpp lines 10-40 — `startTrainerSession` (no `beginExclusiveSession()`, no gate) and `startTournamentSession`'s `beginExclusiveSession()`: writers #1 and #2
- src/SessionLifecycle.cpp lines 195-250 — `startStatsSession`'s feed (the ONE site that hands the ledger its record) and `beginExclusiveSession()`: the single place that restores `persistsProgress_ = true` (B25)
- src/SessionLifecycle.cpp lines 385-400 — `startDailySession`'s opening: `beginExclusiveSession()` on an ephemeral seat
- src/SessionLifecycle.cpp lines 460-485 — `startImportedSession`: the guest's `setPersistsProgress(setup.persistsProgress)` + `setup.recordMode`
- src/SessionLifecycle.cpp lines 530-571 — `commitDailyResult` / `commitTournamentShoe`: the two narrow commits, each routing on the record's mode
- src/PlayerProfile.cpp lines 88-135 — `addShoeRecord`'s router (Daily / Tournament / Multiplayer / **Imported → nothing** / Regular) and `addCareerShoe` → `longHistory`: the record the ledger reads
- include/PlayerProfile.hpp lines 85-100 — the router's contract and `addRoundRecord`/`addShoeRecord` declarations
- include/GameRecord.hpp lines 179-215 — `ShoeMode` (Regular / DailyChallenge / Tournament / Multiplayer / Imported) and `ShoeRecord` (`mode`, `isContinuation`, `shuffleSeed`): the fields the writer table names
- include/Game.hpp lines 290-310 — the ReplayFork contract + `setRecordedShoesForTest`: the headless seam a fork test injects shoes into
- include/Game.hpp lines 455-470 — `persistsProgress()` / `setPersistsProgress()`: the ONE predicate's declaration
- include/Game.hpp lines 540-560 — `startImportedShoe` + `importedActive()`: the guest's public entry
- include/ShoeImport.hpp lines 25-60 — `Setup{ recordMode = Imported, persistsProgress = false }` and `prepare()`: the guest's two gates
- include/DrillScorer.hpp lines 85-112 — `DrillScorer::beginDrill` / `dealRound`: the drill owns its own shoe, so it has no writer into the record
- include/DrillScorer.hpp lines 168-180 — `drill::liveDrill()`: the module-scope accessor the drill cases use
- src/Game.cpp lines 270-312 — `persistOnExit` → `bookShoeProgress`: the ONE booking path, gated by `persistsProgress_` before it touches the profile
- src/HandEvaluator.cpp lines 295-312 — the round-settle append (`addRoundRecord`) gated by `game.persistsProgress()`: the history-path half of the gate
- src/InputHandler.cpp lines 45-65 — `returnToMainMenu`: `persistOnExit()` then the gate restore — the exit every mode shares
- src/InputHandler.cpp lines 790-805 — the Practice Tool chooser's Enter handler: `game.startTrainerSession()` for the branch that runs one
- src/DecisionFork.cpp lines 230-250 — the fork's own `Game(true)` + `setPersistsProgress(false)`: the ONE gate, not a fork-specific conditional
- src/Simulator.cpp lines 380-400 — the Lab's per-run `setPersistsProgress(false)` before anything runs
- src/Replay.cpp lines 262-292 — the shared-shoe import path: parses to `mode = Imported`, lands in the ephemeral `sharedShoes`, writes no profile
- src/ShoeShare.cpp lines 340-356 — THE STAMP: a paste's own `mode` is never read; `Imported` reaches no history list
- tests/test_leak_report.cpp lines 1-115 — the TU's includes, its hand-built deviation/shoe builders (`regularShoeWithTheLeak`, `dailyShoeWithTheLeak`) and `printEvidence`: the shape the new cases extend
- tests/test_leak_report.cpp lines 189-218 — "the leak ledger is derived from recorded shoes": the existing proof this item joins
- tests/test_leak_report.cpp lines 918-946 — D3a's `Leaks:phase:` case: the tag/naming convention and the direct `statsdashboard::` call style to copy
- tests/test_support.hpp lines 60-128 — `make_card`, `seed_deck`, `start_round`, `settleRound`, `temp_path`: the shared drivers (header-only, `test_support::`)
- tests/test_support.hpp lines 140-200 — `IsolatedHome` and `profilePath()`: the hermetic home every live-`Game` case needs
- tests/test_persists_progress.cpp lines 55-122 — `neutral_shoe`, `drive_rounds`, `seat_persisting_human`, `read_whole_file`, `profile_shoe_records`: the exact helpers every session case copies
- tests/test_persists_progress.cpp lines 123-162 — the byte-identical driver with the phase-3 reversibility tail: the pattern to mirror
- tests/test_persists_progress.cpp lines 180-232 — "the run pollutes no history in the seat's profile" + "the shoe boundary books no shoe": the in-memory half of the proof
- tests/test_practice_drill.cpp lines 55-90 — `seat_persisting_human`, `drive_rounds`, `read_whole_file` in this TU: reuse, do not re-invent
- tests/test_practice_drill.cpp lines 88-113 — `keyEvent` and the `PracticeTool` struct (real entry via `InputHandler::openPracticeToolForTest()`): the drill's headless chooser
- tests/test_practice_drill.cpp lines 114-142 — the Counting-branch byte-identical case: phases 1-2 of a real drill session, including `drill::liveDrill().beginDrill(...)`
- tests/test_replay_fork_mode.cpp lines 30-60 — `neutral_shoe`, `drive_rounds`, `read_whole_file`, `make_study_shoe`: the seeded-shoe builders to reuse
- tests/test_replay_fork_mode.cpp lines 276-325 — "a full fork visit leaves the saved profile byte-identical": the fork visit driven headlessly, with its reversibility tail
- tests/test_simulator.cpp lines 399-437 — the Lab's byte-identical case: `sim::Simulator().runAll(config)` + phase 3, the shape to mirror
- tests/test_shoe_import.cpp lines 150-200 — the guest-shoe router proof (`addShoeRecord` + byte-identical + non-vacuity tail): the exact shape of a "reaches NO list" case
- tests/test_shoe_import.cpp lines 225-280 — the wiring TU's helpers: `neutral_shoe`, `drive_rounds`, `seat_persisting_human`, `guest_setup()` (`shoecode::encode(sample())` → `shoeimport::prepare`)
- tests/test_tournament_mode.cpp lines 193-262 — "a stage shoe is recorded on the career file and never touches career stats": the seeded career profile + `finishTournamentShoeForTest` + the `getLongHistory()` invariant
- tests/test_daily_challenge.cpp lines 476-512 — the Daily session through the real path + the every-save-point case: `startDailySession`, `persistOnExit`, `saveWriteCount == 0`
- tests/test_session_lifecycle.cpp lines 100-145 — "a tournament does not overwrite the saved career profile": the narrow-commit proof this item cites, not duplicates
- CMakeLists.txt lines 274-282 — confirm `tests/test_leak_report.cpp` is registered and no registration edit is needed

Estimated ranged read ≈ 97,000 chars ≈ 24,250 tokens (cap 25,000 — a project rule, not a fraction of the window; a bigger window enlarges a reading round, it does not shrink it). Read NOTHING outside this list, and **never read a file whole** — the last round failed `whole_file_reads` and `read_budget`. Specifically never open: `include/nlohmann/json.hpp` (~229,993 tok, larger than the whole window → HTTP 400; it is already `#include`d in the leak TU, that is fine, do not read it), `src/StatsDashboard.cpp` whole (2,338 lines), `src/Game.cpp` whole, `src/InputHandler.cpp` whole, `src/GameRenderer.cpp`, `src/StrategyTrainer.cpp`, `src/ReplayView.cpp`, `.summaries/0.4/CONTEXT.md`, `.summaries/0.6/METRICS.jsonl`, `.summaries/0.7/LEDGER.md`, `.summaries/0.7/METRICS.jsonl`, root `RESULT.md` (184 KB).

## Do exactly
0. **Re-apply the preserved prior attempt, then stop reading.** The tree does NOT contain it: `git apply /home/william-ament/.cache/hetero_phase/halted/D3b-20261129-081231/work.patch` — it adds the live-`Game` include block to `tests/test_leak_report.cpp` (`Game.hpp`, `GameRules.hpp`, `Constants.hpp`, `Deck.hpp`, `Card.hpp`, `Player.hpp`, `InputHandler.hpp`, `PracticeChooser.hpp`, `DrillScorer.hpp`, `ShoeImport.hpp`, `ShoeShare.hpp`, `Simulator.hpp`, `Tournament.hpp`, `DailyChallenge.hpp`, `test_support.hpp`). That is the ONLY part of the prior attempt worth keeping: it wrote nothing else, so nothing that satisfies a green check exists to tidy. Confirm the include block is present, then proceed. Do not rebuild the prior attempt's work — it never got past the includes.
1. **Write the failing tests FIRST and confirm they are red.** Append to `tests/test_leak_report.cpp`; prefix every case name with `Leaks:source:` and give it the tags `[Leaks][source]`. The tag is unused today (measured at `e069ec4`: `grep -c 'Leaks:source:' tests/test_leak_report.cpp` = 0; `ctest --test-dir build -R "Leaks:source:"` prints `No tests were found!!!`). Name the cases exactly:
   - `Leaks:source: leakSourceExcluded is the reader's mode gate and names every non-Regular mode`
   - `Leaks:source: a Regular shoe yields rows for the human's deviated hands`
   - `Leaks:source: a Daily shoe yields zero leak rows`
   - `Leaks:source: a Tournament shoe yields zero leak rows`
   - `Leaks:source: a Strategy-Trainer drill session writes no career shoe and no leak row`
   - `Leaks:source: a Decision Fork visit writes no career shoe and no leak row`
   - `Leaks:source: a shoe-code guest session writes no career shoe and no leak row`
   - `Leaks:source: a replay visit writes no career shoe and no leak row`
   - `Leaks:source: a Simulation Lab run writes no career shoe and no leak row`
   - `Leaks:source: a 5-seat Regular shoe where only the NPC seats deviate yields zero rows`
   - `Leaks:source: the per-session table prints shoes-written and leak-rows per session`
   **RED, in two named parts, pasted verbatim into the report under "Red first":** (a) `cmake --build build -j4` fails to compile the TU with `… is not a member of 'statsdashboard'` for `statsdashboard::leakSourceExcluded` (the predicate does not exist yet); (b) `ctest --test-dir build -R "Leaks:source:" --output-on-failure` prints `No tests were found!!!`. The FIRST_RED_TEST is `Leaks:source: leakSourceExcluded is the reader's mode gate and names every non-Regular mode` — it is red because the symbol it asserts on is undeclared, and every case below is red because no case with that tag is registered.
   Drive each session through its **real session path**, headless and seeded, under `test_support::IsolatedHome` + `Game(true)`: career play via `seat_persisting_human` + `drive_rounds` + `persistOnExit`; Daily via `startDailySession("2026-11-12", false)` + driven rounds + `persistOnExit` (the shape at `tests/test_daily_challenge.cpp:476-512`); Tournament via `startTournamentSession(cfg)` + `finishTournamentShoeForTest(...)` (the shape at `tests/test_tournament_mode.cpp:193-262`); the drill via the `PracticeTool` chooser + `keyEvent` + `drill::liveDrill().beginDrill(...)` (the shape at `tests/test_practice_drill.cpp:114-142`); the fork via `setRecordedShoesForTest` + `enterReplayFork` + `update` + `exitReplayFork` (the shape at `tests/test_replay_fork_mode.cpp:276-325`); the guest via `shoeimport::prepare(shoecode::encode(sample()))` + `startImportedShoe(setup)` (the shape at `tests/test_shoe_import.cpp:225-280`); a replay via `shoeshare::parse` of a shared-shoe text landing in the ephemeral list, with no profile write; the Lab via `sim::Simulator().runAll(config)` (the shape at `tests/test_simulator.cpp:399-437`). Seed through `test_support::seed_deck` / `startNewShoeWithSeedForTest` / `Deck::shuffleWithSeed`; re-seed the deck after any case that crosses a shoe boundary (B18/B20). After each session read the record the ledger reads — the seat's career vector through `game.testPlayer(0).getProfile().getLongHistory()` (returns BY VALUE; never bind it to `const auto&`) — and run the reader both ways: `StatsDashboard::setLeakShoes(career, rules)` → `leakRowsForTest()`, and `statsdashboard::leakDeviationsFromShoes(career, rules)` directly. Assert: rows exist **only** for the Regular human hands; every non-Regular session adds **zero** shoes to the career vector, produces **zero** new rows, and leaves the saved profile **byte-identical** — each with the phase-3 reversibility tail (`setPersistsProgress(true)` + drive past `Constants::AUTO_SAVE_EVERY_HANDS` + the file CHANGES), so the check is not satisfiable by a game that never writes. The 5-seat case: seats 1-4 deviate, seat 0 does not → **zero** rows. Every case prints, through `std::cout`, one row of the per-session table: `TABLE[<session>] shoes_written_into_career=<n> leak_rows=<n>`.
2. **Milestone 1 — the red run's evidence.** Paste the two red outputs verbatim, and record that the per-session table's first printable run is the run in which the cases exist and are executed (the compile-failure red cannot print a table; say so plainly in the report rather than claiming a table you did not get). Print the table again in the green run.
3. **Milestone 2 — the writer enumeration, on the record.** `.summaries/0.7/RESULT_D3b.md` carries a line starting at **column 0** with `WRITERS:` followed by every writer into the record the ledger reads, each marked `EXCLUDED`, `INCLUDED` or `UNGATED`, each named by **function** (never a line number). Start from this enumeration, verify each against the source you read, and say in the report where the source disagrees:
   - `Game::bookShoeProgress` → `PlayerProfile::addShoeRecord` — the ONE booking path, gated by `persistsProgress()`
   - router `ShoeMode::Regular` → `addCareerShoe` → `longHistory` — **INCLUDED** (the only mode that reaches the ledger)
   - router `ShoeMode::DailyChallenge` → `addModeShoe(dailyShoes)` — **EXCLUDED** (router, and the reader's mode gate: two walls, not one)
   - router `ShoeMode::Tournament` → `addModeShoe(tournamentShoes)` — **EXCLUDED**
   - router `ShoeMode::Multiplayer` → `addModeShoe(multiplayerShoes)` — **EXCLUDED** (no producer today)
   - router `ShoeMode::Imported` → routed to NOTHING — **EXCLUDED**
   - `SessionLifecycle::commitDailyResult` (mode `DailyChallenge`) — **EXCLUDED**
   - `SessionLifecycle::commitTournamentShoe` (mode `Tournament`) — **EXCLUDED**
   - `HandEvaluator` round settle → `addRoundRecord` into `currentHistory`, gated by `persistsProgress()` — **EXCLUDED** for a non-persisting session; career's own rounds for a Regular seat
   - Strategy-Trainer **Counting** drill (`drill::liveDrill()`, its own shoe/stack, `setPersistsProgress(false)` at the chooser) — **EXCLUDED**
   - Strategy-Trainer **Basic-Strategy** branch (grades inside `StrategyTrainer`, which touches no `ShoeRecord` — `grep -n 'ShoeRecord\|addShoeRecord\|currentShoeRecord' src/StrategyTrainer.cpp` is empty) — **EXCLUDED** for its own hands
   - Decision Fork (its own `Game(true)` + `setPersistsProgress(false)`) — **EXCLUDED**
   - Simulation Lab (`Simulator`'s per-run `setPersistsProgress(false)`; the Lab's own history file is opt-in, never the career profile) — **EXCLUDED**
   - shoe-code guest (`shoeshare::parse` stamps `mode = Imported`; `startImportedSession` sets the gate; the router routes `Imported` to nothing) — **EXCLUDED**
   - Replay (reads the three recorded lists; a shared shoe lands in `Replay::sharedShoes`, ephemeral, never a profile write) — **EXCLUDED**
   - continuation shoes (`isContinuation`) and NPC seats (`playerIndex != 0`) — **EXCLUDED** by the reader
   - `SessionLifecycle::startTrainerSession` — the one table-less entry that calls **neither** `beginExclusiveSession()` **nor** `setPersistsProgress(false)` (verify against `src/SessionLifecycle.cpp:15-21`; the Counting drill's gate is set by the chooser in `InputHandler`, not by this entry). If the source supports it, mark it **UNGATED** and send it to step 4.
4. **Milestone 3 — every UNGATED writer is its OWN item.** Record each in `RESULT_D3b.md` under `OPEN_DECISIONS:` with the function that owns it and the fix it wants. **Fix none of them in this diff.** Two candidates to state plainly (verify first; record only what the source supports): (a) the drill's opt-out is session-wide, so a drill entered **mid-shoe** suppresses the surrounding in-progress career shoe's booking — a career-progress loss, not a leak; (b) the Practice Tool entry point skips `beginExclusiveSession()`, so it is the entry that does not clear the other session kinds (B25's shape, one field over).
5. **Milestone 4 — the structural exclusions stay exactly where they are.** In `src/StatsDashboard.cpp`, **name** the gate that is already there: append `bool leakSourceExcluded(ShoeMode mode);` to the existing `namespace statsdashboard` block in `include/StatsDashboard.hpp` (append at the end of the block, after `handIsSplittable`; `ShoeMode` is visible through `GameRecord.hpp`, already included), define it in the `.cpp` inside that block as "true for every mode except `ShoeMode::Regular`", and make the reader's existing `if (shoe.mode != ShoeMode::Regular) continue;` call it. This **renames the gate that exists — no second filter, no new condition, no new call site.** Do not touch the continuation skip, the `playerIndex != 0` skip, the split/pair reconstruction, `handIsSplittable`, `leakReportFor`, `leakDollars`, `actionEV`, `formatLeakRows`, `leakModeLabel`, `shoesForSource`, `setLeakData`/`setLeakShoes`, the router, the commits, `Game`, `HandEvaluator` or any drawing code.
6. **Milestone 5 — the OPEN_DECISION, answered in the report.** Under `OPEN_DECISIONS:` state the operator's binding answer (D3b-1 = (a), 2026-11-28): leak rows come from **Regular career play ONLY**; a drill deviation is a lesson, not a leak. Say explicitly that the Progress tab's Career / Daily / Tournament picker (`shoesForSource`, `historybrowser::Source`) is a **chart** axis and is deliberately NOT the leak ledger's axis — the Leaks tab reads the career ledger and names it on screen (`leakModeLabel`) — and that the asymmetry is the intent, not a defect. Name the UNGATED writers from step 4 as follow-up items.
7. **Re-run the full suite:** `cmake --build build -j4 && ctest --test-dir build --output-on-failure`, then `ctest --test-dir build -R "Leaks:source:"` (must print `100% tests passed`), and confirm `ctest --test-dir build -R "Leaks:phase:"` (8 cases today) and `ctest --test-dir build -R "Leaks:impossible:"` stay green. Then a clean configure into a fresh dir: `cmake -B /tmp/bj_d3b -S . && cmake --build /tmp/bj_d3b -j4` exits 0. Record every number, the red output, the per-session table, the writer verdicts and the OPEN_DECISIONS answers in `.summaries/0.7/RESULT_D3b.md` — **that file only**. Commit with the manifest's message: `test(D3b): leak ledger proven Regular-human-only; every writer enumerated`, and finish the round with the commit made and the tree clean (the prior round's `coder_finished_clean` failure was an unfinished leg, not a code defect).

## Acceptance
- The 11 `Leaks:source:` cases went **red first** — the compile failure on `statsdashboard::leakSourceExcluded` and `No tests were found!!!`, pasted verbatim — and are **green**: `ctest --test-dir build -R "Leaks:source:"` prints `100% tests passed`.
- The cases print the per-session table — Regular, Daily, Tournament, the drill, the fork, the shoe-code guest, a replay and a Lab run: shoes written into the career vector, and leak rows produced — and the table appears in the green run.
- Leak rows appear **only** for the human's Regular hands; Daily, Tournament, the drill, the fork, a guest, a replay and a Lab run each produce **zero** rows, add **zero** shoes to the career vector, and leave the saved profile **byte-identical**, each with the reversibility tail proving the gate is not a game that never writes.
- The 5-seat Regular shoe where seats 1-4 deviate and seat 0 does not yields **ZERO** rows.
- `grep -q leakSourceExcluded src/StatsDashboard.cpp` passes — the exclusion is a named, testable predicate, called by the reader and asserted directly by its own case (true for DailyChallenge / Tournament / Multiplayer / Imported, false for Regular).
- `grep -q "Leaks:source:" tests/test_leak_report.cpp` passes — the cases are tagged and named.
- `.summaries/0.7/RESULT_D3b.md` carries a `WRITERS:` line at **column 0** enumerating every writer into the record the ledger reads with its `EXCLUDED` / `INCLUDED` / `UNGATED` verdict; the harness folds that file into root `RESULT.md` before the postchecks, so `grep -q "^WRITERS:" RESULT.md` passes.
- No UNGATED writer was silently fixed here: each is recorded as its own item under `OPEN_DECISIONS:`; the continuation, seat and mode exclusions are where they were, and the only production change is the named predicate.
- The suite is at or above its starting count (**736** measured at `e069ec4`; the 11 new cases raise it) and `>= 686` (the floor at `c815905`, measured by the harness, never by you); the clean fresh-dir configure+build exits 0; the developer's real profile md5 (`5c5f257eeb61dd627c041c02e81017a1` at `e069ec4`) is unchanged across the suite.
- The report is written ONLY in `.summaries/0.7/RESULT_D3b.md`; root `RESULT.md` is not edited. The tree is clean at the end.

## Guardrails
- Rule 0: every check names its red state, and the four gates are red **today** (measured at `e069ec4`): `grep -c leakSourceExcluded src/StatsDashboard.cpp` = 0; `ctest --test-dir build -R "Leaks:source:"` → `No tests were found!!!`; `grep -c "Leaks:source:" tests/test_leak_report.cpp` = 0; `grep -c "^WRITERS:" RESULT.md` = 0. The fifth check (suite `>= 686`) is **already green** — it counts tests, it is the floor, not the gate (trap 32); do not "fix" it and do not lower the count.
- ONE item. No D3c, no D3d, no D3a re-litigation, no other Part A / Part B work, no "while I'm here" change. Write nothing outside the declared scope.
- **Add proof, not a second filter.** The structural exclusions (mode, continuation, seat) stay exactly where they are; naming the mode gate is the only production change. A writer that needs gating goes to `OPEN_DECISIONS:` as its own item.
- APPEND, never INSERT: `Tab`'s last value is `Leaks`, `ShoeMode`'s last value is `Imported` — no new tab, no new mode, no new record field, no schema change (that is D3d).
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed` / `startNewShoeWithSeedForTest`; `persistsProgress()` is the ONE write predicate — add no second "should this save?" test. ASCII only into `sf::Text`. NEVER touch `~/.local/share/blackjack/saves/`; add NO per-test `$HOME` guard (isolation is process-scope, plus `test_support::IsolatedHome`).
- Token discipline: the postcheck greps `src/StatsDashboard.cpp` for `leakSourceExcluded` — never write that token in a **comment** in that file (the definition and the call site are fine). Never write a line starting `WRITERS:` anywhere except `.summaries/0.7/RESULT_D3b.md`.
- The report is a fragment: never rewrite root `RESULT.md` (ONE shared file; 0.6's C4a round destroyed C2a's and C3b's reports, and C3b's red-first evidence is gone for good).
- The suite is an explicit source list, not a glob — `tests/test_leak_report.cpp` is already registered at `CMakeLists.txt:278`, so add no registration line.
- Ranged reads only, under the 25,000-token reading budget; a whole-file read of any file in the Read-first list is a gate failure, not a style note. Cite functions, not lines, in anything you write down. Do not invent a number: measure it (`ctest -N`, `git rev-parse --short HEAD`, `md5sum`).
- This round's manifest amendment (recorded here, and repeat it in the report): **TIMEOUT raised 3600 → 7200** — the prior leg ran 5,281 s against a 3,600 s budget and was cut off mid-suite; no POSTCHECK and no DO_NOT_TOUCH entry was removed or narrowed.

## Do NOT touch
- src/GameRenderer.cpp
- src/Game.cpp
- src/InputHandler.cpp
- src/StrategyTrainer.cpp
- include/nlohmann/json.hpp
- .summaries/0.4/CONTEXT.md
- .summaries/0.6/LEDGER.md
- .summaries/0.6/METRICS.jsonl
- RESULT.md
- .summaries/0.7/LEDGER.md
- .summaries/0.7/METRICS.jsonl
- .summaries/0.7/PHASE_LEDGER.md
- .summaries/0.7/PHASE_D3b.md
- src/SessionLifecycle.cpp
- include/SessionLifecycle.hpp
- src/PlayerProfile.cpp
- include/PlayerProfile.hpp
- src/HandEvaluator.cpp
- src/ShoeShare.cpp
- src/ShoeImport.cpp
- src/Simulator.cpp
- src/SimLabHistory.cpp
- src/DecisionFork.cpp
- src/Replay.cpp
- include/Game.hpp
- include/GameRecord.hpp
- include/HistoryBrowser.hpp
- include/ActionEV.hpp
- src/ActionEV.cpp
- include/DrillScorer.hpp
- tests/test_persists_progress.cpp
- tests/test_practice_drill.cpp
- tests/test_simulator.cpp
- tests/test_replay_fork_mode.cpp
- tests/test_shoe_import.cpp
- tests/test_session_lifecycle.cpp
- tests/test_tournament_mode.cpp
- tests/test_daily_challenge.cpp
- tests/test_support.hpp
- tests/fixtures/leak_impossible.json
- tests/fixtures/leak_split.json
- CMakeLists.txt

## Carry over
- Measured at HEAD `e069ec4` (2026-11-29): suite `736` (`ctest --test-dir build -N | grep -c "Test *#"`), floor `686` at `c815905` (the harness's, never yours); the four gates genuinely red (counts 0 / 0 / 0 and `No tests were found!!!`); `Leaks:phase:` runs 8 cases green; profile md5 `5c5f257eeb61dd627c041c02e81017a1`; `git status --porcelain` shows only `.summaries/0.7/{LEDGER,METRICS.jsonl,PHASE_LEDGER,TASK}` — the orchestrator writes those, not this round.
- The prior attempt (preserved at `/home/william-ament/.cache/hetero_phase/halted/D3b-20261129-081231`) contributed ONLY the include block; it touched 1 file, wrote no report, no predicate, no cases, and died on `scope_complete` (3 declared files SKIPPED), `read_budget`, `whole_file_reads`, `coder_finished_clean`. This round's cure for each: a 4-file scope with all 4 written, a ranged-only reading list, and a committed, finished leg.
- Mechanism confirmed against source: the ledger's ONLY input is `setLeakShoes(longHistory, …)` at `src/SessionLifecycle.cpp:206` — the career vector, never `progress.daily` / `progress.tournament`. Daily and Tournament are therefore excluded **twice**: the router keeps them out of `longHistory`, and the reader's mode gate is a second, independent wall. Prove both walls and say in the report that they are two walls, not one.
- The gates to prove, by function: drill `src/InputHandler.cpp:814` and `:854`; fork `src/DecisionFork.cpp:242`; Lab `src/Simulator.cpp:390`; guest `src/SessionLifecycle.cpp:479` + the stamp at `src/ShoeShare.cpp:349` + the router's `Imported → return` (`src/PlayerProfile.cpp:108`); trainer Basic-Strategy grades inside `StrategyTrainer` and touches no `ShoeRecord` (verified: the grep is empty).
- The asymmetry to verify before marking it UNGATED: `SessionLifecycle::startTrainerSession` (`src/SessionLifecycle.cpp:15-21`) calls neither `beginExclusiveSession()` nor `setPersistsProgress(false)`, unlike `startTournamentSession` (`:31`), `startDailySession` (`:393`) and `startImportedSession` (`:473`).
- `tests/test_leak_report.cpp` did not include `Game.hpp`, `InputHandler.hpp`, `test_support.hpp`, `DrillScorer.hpp`, `ShoeImport.hpp`, `Simulator.hpp` or `DecisionFork.hpp` before step 0; the preserved patch adds the first set. The TU links into the one Catch2 binary, so live-`Game` cases are fine there.
- Each of the four session TUs re-declares its own `neutral_shoe` / `drive_rounds` / `read_whole_file` in an anonymous namespace — copy that shape into the leak TU; do not export them from `tests/test_support.hpp` (that file is off-limits this round).
- Next round's floor is this round's count (736 + the new cases), not 686; the floor is measured at `c815905` by the harness, never by the coder.
- D3c (never flag a forced action, never accuse a split hand) and D3d (the record's split / forced-action signal + migration) are the follow-on items; anything this audit finds it cannot express without a new field goes in `RESULT_D3b.md` as their input, not into this diff.
