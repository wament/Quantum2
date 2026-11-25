# TASK: C4a — the Counting branch's B5a stub gate in `StrategyTrainer::draw` hides a landed drill: remove it, drive the landed `DrillScorer`, prove the drill is reachable

## Files in scope
- `src/StrategyTrainer.cpp`
- `include/StrategyTrainer.hpp`
- `include/PracticeChooser.hpp`
- `include/DrillScorer.hpp`
- `src/DrillScorer.cpp`
- `tests/test_practice_chooser.cpp`
- `tests/test_practice_drill.cpp`
- `RESULT.md` (repo root — POSTCHECK 4 greps `RESULT.md` at the repo root, cwd is the repo, so the `GATE:` line must be in the root file; it is tracked, so declare it)
- `.summaries/0.6/RESULT.md` (the handoff artifact — write the same report there; exempt from `scope_respected`, and the C1b commit `055c3cd` wrote both)

Everything else is off-limits. **`CMakeLists.txt` is DROPPED from the manifest's SCOPE**: both TUs are already registered (`tests/test_practice_chooser.cpp` at `CMakeLists.txt:289`, `tests/test_practice_drill.cpp` at `:293`) and this round adds no new TU, so the file is never written — and `scope_complete` FAILS a declared literal file that is never changed. Read `CMakeLists.txt:285-296` to confirm registration; write nothing there. `include/Deck.hpp`, `include/BasicStrategy.hpp`, `include/Constants.hpp`, `include/InputHandler.hpp`, `tests/test_support.hpp` are read-only references, not scope.

## Read first
Read ONLY these ranges, in this order. Verified state at `e54e6c3`: suite discovers **651** tests (`ctest --test-dir build -N | tail -2`); `grep -c countingArrivesInB5bLine src/StrategyTrainer.cpp` → **1**; `grep -c DrillScorer src/StrategyTrainer.cpp` → **0**; `ctest --test-dir build -R "Practice:available:"` → `No tests were found!!!`. The gate is real and the drill is landed.

- `include/PracticeChooser.hpp` **whole** (186 lines, ~1,942 tok) — `Branch` :21-26 (last value `BasicStrategy`, append-only), `CountScale` :34-38, `chooserRows()` :56-60, `branchLabel` :132-141, `countScaleLabel` :147-155, `rowSubtext` :159-167, **`countingArrivesInB5bLine` :169-174 — the string you delete**
- `include/StrategyTrainer.hpp` **whole** (175 lines, ~2,566 tok) — `using Branch = practice::Branch` :59, `openChooser/chooseBranch/moveChooserRow` :64-74, `update` :97, the `*ForTest()` block :104-126 (`sessionActiveForTest`, `remainingCardsForTest` are the B5a contract), private state :150-176 (where your drill cadence members go)
- `src/StrategyTrainer.cpp` lines **1-60** — includes + `centeredText` (the draw helper you reuse); **218-340** — `update()` :221-233 (the `if (!active || !timed) return;` guard that starves the drill) and `draw()` :240-340, **with the gate at :277-284**; **420-458** — `chooserRowRects`/`chooserIndexAt`, the world-unit shape to copy
- `include/DrillScorer.hpp` **whole** (167 lines, ~2,135 tok) — the landed drill's API: `beginDrill` :88, `recordRound` :92, `score` :95, `placeWager` :99, `practiceBankroll` :103, the `*ForTest()` read-outs :114-122, `liveDrill()` :167
- `src/DrillScorer.cpp` lines **1-56** and **107-203** (~1,250 tok) — `liveDrill()` :15-18, `reset/beginDrill` :20-49 (the shoe is `Deck::create` + `shuffleWithSeed`, rule 3), `placeWager` :107-124, `trueCountForTest` :164-172, `dealCardForTest/dealShoeRoundsForTest` :184-202 (the `*ForTest` names you must not call from production — add production names beside them)
- `tests/test_practice_chooser.cpp` lines **1-81** (fixtures: `keyEvent`, `ChooserUp`), **147-178** (the B5a deck-isolation case: `remainingCardsForTest() == 0` at :161 and :177, and the arrival-string ASCII `CHECK` at **:165** — one of the two references you replace), **272-296** (the ASCII label list, arrival-string reference at **:282**); append point is the end of file
- `tests/test_practice_drill.cpp` lines **1-112** (includes, `drill_shoe`, `seat_persisting_human`, `drive_rounds`, `keyEvent`, `PracticeTool`), **114-195** (the byte-identical-profile recipe to copy), **339-375** (the input-path case + the Escape/persist-restore assertion)
- `src/InputHandler.cpp` lines **60-120** and **686-775** — **READ ONLY, DO NOT EDIT**: `openPracticeToolForTest` :66-69, the drill read-outs :705-717, and the two arm sites :709-725 (click) / :753-763 (keyboard) — the drill is ALREADY armed with `DrillType::BetToEdge`, seed `0xB5B5ULL`, scale from the game's counting style, plus `setPersistsProgress(false)`
- `include/InputHandler.hpp` lines **29-57** (~567 tok) — the `practice*ForTest()` declarations you drive the path with
- `tests/test_support.hpp` lines **60-130** and **148-190** (~1,282 tok) — `make_card`, `seed_deck`, `settleRound`, `IsolatedHome` + `profilePath()`
- `include/Constants.hpp` lines **220-240** and **325-335** (~394 tok) — `AUTO_SAVE_EVERY_HANDS`, `MINIMUM_BET`, `MAXIMUM_BET`, `GameConfig::STARTING_BANKROLL`
- `include/Deck.hpp` lines **1-46** (~525 tok) — `create/shuffleWithSeed/size`; a 6-deck shoe is **313** cards (cut card, :38-40) — that is the number `shoeRemainingForTest()` starts at
- `include/BasicStrategy.hpp` lines **40-62** (~381 tok) — `calculateRekoBet`, `updateCount`, `computeTrueCount` (the ideal-bet source the existing drill tests use)
- `tests/test_session_lifecycle.cpp` lines **35-50** (~262 tok) — the `game.setAppModeForTest(AppMode::StrategyTrainer); game.update(1.5f);` recipe that drives the mode's own updater headlessly
- `.summaries/0.5/ideas/08-practice-tool-counting-or-basic-strategy.md` lines **52-59, 75-76, 108-125, 141-152** (~756 tok) — the drill's intended screen, the three sub-drills as ONE mechanism, and the open questions you must answer
- `.summaries/0.5/ideas/_rules.md` **whole** (80 lines, ~1,598 tok) — the eight rules every change inherits
- **NEVER open**: `include/nlohmann/json.hpp` (~56k tok, larger than the usable window → HTTP 400), `include/Game.hpp` whole (16,703 tok — your test TU may `#include "Game.hpp"` and compile against it; never open it), `src/GameRenderer.cpp` (27,599 tok), `src/InputHandler.cpp` whole, `src/Game.cpp`, `src/StatsDashboard.cpp`, `.summaries/0.4/CONTEXT.md`, `.summaries/0.4/IDEAS.md`, `.summaries/0.5/NEXT_STEPS.md`, `.summaries/0.5/LEDGER.md`, `.summaries/0.6/LEDGER.md`, `.summaries/0.6/PHASE_LEDGER.md`, anything under `build/` (including `*_tests.cmake`)
- Budget: the ranges above total **~22,700 tokens** (~91,000 chars). The cap is 25,000 tok — a project rule, not a fraction of the window; every byte is re-sent on every iteration.

## Do exactly
1. **Write the failing tests FIRST and confirm they are red.** Append to `tests/test_practice_chooser.cpp` these cases, each name starting with the tag prefix so `ctest -R "Practice:available:"` RUNS them:
   - `Practice:available: the Counting branch deals -- the drill's shoe advances on the mode's own update`
   - `Practice:available: the Counting branch reports a count, wagers its own stack and grades samples`
   - `Practice:available: the Counting screen draws the drill's lines and no arrival line`
   - `Practice:available: choosing Counting leaves the trainer's deck empty -- the drill owns its shoe` (the B5a guard: green today, must stay green — assert it, delete nothing)
   Drive them headlessly through the **real** path: `test_support::IsolatedHome` → `Game game(true)` → `InputHandler input(game)` → `input.openPracticeToolForTest()` → `processTrainerEvents(keyEvent(Down))` → `processTrainerEvents(keyEvent(Enter))` (the shape at `tests/test_practice_drill.cpp:344-357`), then `game.setAppModeForTest(AppMode::StrategyTrainer); game.update(1.5f);` a few frames (the shape at `tests/test_session_lifecycle.cpp:44-49`). Assert: `drill::liveDrill().shoeRemainingForTest()` drops below the 313 it was armed with; `runningCountForTest()`/`trueCountForTest()` are reported; `sampleSizeForTest() >= 1` and `score().sampleSize >= 1`; `practiceBankroll()` moves while `game.testPlayer(0).getBankroll()` does not; the trainer's `sessionActiveForTest() == false` and `remainingCardsForTest() == 0` throughout. Call `drill::liveDrill().reset()` (or `beginDrill`) at the top of every case — `liveDrill()` is a process-global static shared by the whole binary, so a case that reads it without arming is order-dependent.
   **Red form, both kinds, recorded before any production code:** cases 1, 2 are **runtime red** (the TU builds, the tagged group runs and FAILS — today `update()` returns at `src/StrategyTrainer.cpp:223` and nothing deals); case 3 is **compile red** (it calls the new pure accessor `StrategyTrainer::countingScreenLines()`, which does not exist yet — `error: 'countingScreenLines' is not a member of 'StrategyTrainer'`). Record the exact compiler output, the failing assertion expansions, and the four test ids in `RESULT.md`. Build: `cmake --build build -j8` then `ctest --test-dir build -R "Practice:available:" 2>&1 | tail -8`.
2. **Milestone 2 — name the gate on the record.** Paste into `RESULT.md`, verbatim with its line numbers, the block at `src/StrategyTrainer.cpp:277-284` (the comment, `if (branch == Branch::Counting)`, the `centeredText(..., practice::countingArrivesInB5bLine(), ...)`, the `centeredText("Esc: back to menu", ...)`, and the `return;`), and give it a line that begins at column 0:
   `GATE: src/StrategyTrainer.cpp:279-284 (StrategyTrainer::draw) — the Counting branch draws the B5a arrival line and returns before any drill runs; the feature is landed (src/DrillScorer.cpp, drill::liveDrill(), armed at src/InputHandler.cpp:718 and :758), so the gate is the stub, not a missing feature.`
   POSTCHECK 4 is `grep -q "^GATE:" RESULT.md` — the token must start a line in the **repo-root** `RESULT.md`.
3. **Milestone 3 — replace the stub branch with the landed `DrillScorer`. No new drill engine, no re-implementation.** In `src/StrategyTrainer.cpp`: add `#include "DrillScorer.hpp"` (pure header, no SFML, no include cycle — `DrillScorer.hpp` pulls only `Constants/Deck/BasicStrategy/PracticeChooser`); delete the gate block at :277-284; in `draw()`, when `branch == Branch::Counting`, render the drill from `drill::liveDrill()` — the title `drill::drillTitleLine()`, the count value with `countScaleLabel` naming the scale, the practice stack, the cards left in the drill's shoe, `drill::gradeLine()`, the running grade (`sampleSize`, `meanAbsoluteError`, and `correlation` **only when `correlationDefined`** — print "n/a" otherwise, never a bare 1.0), and `practice::chooserHintLine()`-style "Esc: back to menu". All positions derived from the `w`/`h` parameters (world units, the `chooserRowRects` shape at :426-441), every string ASCII.
   In `update()` (:221-233), add the Counting cadence **before** the existing `if (!active || !timed) return;`: when `branch == Branch::Counting` and the drill's shoe is non-empty, accumulate a `drillClock_` and on a fixed round interval deal one drill round, compute the ideal bet with `BasicStrategy::calculateRekoBet(trueCount, Constants::MINIMUM_BET, Constants::MINIMUM_BET, Constants::MAXIMUM_BET)`, wager it through `placeWager()` (the drill's own stack — **never** `Game::confirmBet`), `recordRound(tc, wager, ideal)`, and settle the stack. Touch **nothing** in `deck`, `active`, `complete`, `stats`, `questionHand`.
   In `include/DrillScorer.hpp` + `src/DrillScorer.cpp`: add the **production** names the screen calls — `dealRound()`, `settle(int delta)`, `countLabel()`, `trueCount()`, `runningCount()`, `shoeRemaining()` — and make the existing `*ForTest()` names delegate to them, so `tests/test_drill_scorer.cpp` and `tests/test_practice_drill.cpp` stay green untouched. Production code must not call a `*ForTest()` accessor.
   In `include/StrategyTrainer.hpp`: add the private cadence members (`float drillClock_ = 0.f;` plus a named round-interval constant), the pure `static std::vector<std::string> countingScreenLines();` (declared in the header, defined in the .cpp, reading `liveDrill()` — no window, no `Game&`, rule 7), and one seam `bool countingDrillActiveForTest() const`. `draw()`'s Counting text must be built from `countingScreenLines()` so the screen and the test share one source of truth. **Append only**: do not reorder `practice::Branch` (`Counting` keeps its numeric position), do not add an `AppMode`, `MenuOption`, `Tab` or `ShoeMode` value — the drill is a state inside this machine.
4. **Milestone 4 — the arrival string is gone from the screen; the B5a contract is asserted, not deleted.** Delete `countingArrivesInB5bLine()` and its comment (`include/PracticeChooser.hpp:169-174`) so the string cannot come back, and fix the two references that break: `tests/test_practice_chooser.cpp:165` (replace with an ASCII check on `drill::drillTitleLine()` / `drill::gradeLine()`) and `:282` (drop it from the label list and add the drill's strings to it) — add `#include "DrillScorer.hpp"` to that TU. Keep `practice::rowSubtext(0)` as-is: it already describes the live drill. Keep every B5a assertion in `tests/test_practice_chooser.cpp:147-178` (`sessionActiveForTest() == false`, `remainingCardsForTest() == 0`) intact — the drill owns its own shoe, the trainer's deck stays empty.
5. **Milestone 5 — the drill session does not write the profile, via the ONE predicate.** Append to `tests/test_practice_drill.cpp` the case `Practice:available: a drill run driven from the screen leaves the saved profile byte-identical`, copying the recipe at :114-194: career play first so a real profile exists, `game.setPersistsProgress(false)` (armed by the input path at `src/InputHandler.cpp:724`), arm Counting through the real events, drive `game.update()` frames so the **screen path** deals, cross the autosave cadence + a shoe boundary + `persistOnExit()`, and assert the file is byte-identical and `saveWriteCount` unchanged; then Escape and assert `game.persistsProgress()` is restored. Use `test_support::IsolatedHome` only — **no per-test `$HOME` guard**, never `~/.local/share/blackjack/saves/`.
6. **Milestone 6 — the token discipline.** POSTCHECK 2 greps `src/StrategyTrainer.cpp` for `DrillScorer`: that token may appear there **only as code** (the `#include "DrillScorer.hpp"` line and the `drill::liveDrill()` calls), never in a comment. POSTCHECK 1 requires `countingArrivesInB5bLine` to appear **nowhere** in that file — delete the :277-278 comment that narrates the stub, do not reword it.
7. **Re-run the full suite and the gate.** `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure -E "Bench"`, then `ctest --test-dir build -N | grep -c "Test *#"` (baseline **651** discovered at `e54e6c3`), then `ctest --test-dir build -R "Practice:available:" 2>&1 | tail -4` and quote the `100% tests passed` line. Prove the probes non-vacuous: make the Counting cadence in `update()` return immediately (no deal) → cases 1-2 go red; restore and rebuild green. Record the numbers and the break/restore in `RESULT.md`, plus the two OPEN_DECISIONS answers: **which sub-drill is reachable first** (the armed type is `DrillType::BetToEdge` at `src/InputHandler.cpp:718`/`:758`; `RunningCount`/`TrueCount` have no arming site) and **whether the `CountScale` picker is shown at selection time** (it is not — the scale is derived from the game's counting style at arm time and only labelled on the drill screen; a picker is a second menu level, the idea's open question, not built).

## Acceptance
- The `Practice:available:` cases went **red first** (runtime red for the deal cases, compile red for the screen-lines case, both recorded with their ids), printed the gate, and are green: `ctest --test-dir build -R "Practice:available:"` prints `100% tests passed` — the cases RUN, not merely register.
- `RESULT.md` (repo root) carries a line starting `GATE:` naming `src/StrategyTrainer.cpp:279-284` and saying plainly that the feature is landed and the gate is the stub.
- The Counting branch **deals**: the drill's shoe advances from the mode's own `update()`, a count is reported, wagers go through the drill's own stack, and the grade has samples — all through the landed `DrillScorer`, with no new drill engine and no re-implementation.
- The arrival string is gone from the screen path: `! grep -q countingArrivesInB5bLine src/StrategyTrainer.cpp`, and the function no longer exists in `include/PracticeChooser.hpp`.
- `grep -q DrillScorer src/StrategyTrainer.cpp` succeeds and the token is code, not a comment.
- The B5a deck-isolation contract still passes: choosing Counting leaves the trainer's session inactive and its deck empty.
- The drill session leaves the saved profile **byte-identical** via `persistsProgress()`, and the gate is restored on Escape.
- Suite at or above the starting count (651 discovered; the 608 floor at `af48711` is the harness's, never a number you write), full gate exit 0, developer profile md5 unchanged, `git status --porcelain` shows only the declared scope plus the exempt `.summaries/0.6` artifacts.
- `RESULT.md` answers both OPEN_DECISIONS and records the non-vacuity proof.

## Guardrails
- Gates RUN their cases: the feature gate is `ctest -R "Practice:available:"` printing `100% tests passed`. The 608 floor COUNTS tests, is green at baseline by design, and is the harness's — never quote it as the feature (trap 32).
- One item only: C4a. Do not start C4b or any other Part A/B item; no "while I'm here" changes. Write nothing outside the declared scope.
- Do not remove, narrow or reword a POSTCHECK or a DO_NOT_TOUCH entry; a gate may only grow.
- ONE ENGINE, ONE RNG: the drill's shoe is `Deck::create` + `Deck::shuffleWithSeed` inside the landed scorer; no second RNG, no second engine, no new `Game`. A session that must not touch the profile uses the ONE predicate `persistsProgress()`.
- APPEND, never INSERT: `practice::Branch`'s last value is `BasicStrategy`; `Counting` keeps its numeric position. No new `AppMode`, `MenuOption`, `Tab`, `ShoeMode`.
- WORLD UNITS from the `w`/`h` parameters, never window pixels; ASCII only into `sf::Text` (U13).
- The `DrillScorer` token in `src/StrategyTrainer.cpp` is code, never a comment; `countingArrivesInB5bLine` appears nowhere in that file.
- Production code never calls a `*ForTest()` accessor; add the production name and let the test accessor delegate.
- Never touch `~/.local/share/blackjack/saves/`; `test_support::IsolatedHome` for anything touching a real `Game`/`Player`; no per-test `$HOME` guard; re-seed the deck after a shoe boundary (B18/B20).
- `liveDrill()` is a process-global static: every new case arms it (`reset()`/`beginDrill()`) before asserting, so the suite stays order-independent under `-j8`.
- Read budget: the ranges above, ~22,700 tok, is the whole read. A copy of a document is a second read of the same bytes and is billed.

## Do NOT touch
- src/GameRenderer.cpp
- src/InputHandler.cpp
- src/StatsDashboard.cpp
- include/Game.hpp
- src/PlayerProfile.cpp
- include/Serialization.hpp
- include/nlohmann/json.hpp
- .summaries/0.4/CONTEXT.md
- .summaries/0.5/NEXT_STEPS.md
- .summaries/0.5/LEDGER.md

## Carry over
- C4b (tournament stage progression, order 11) is the next item — do not start it; leave the tree clean.
- The `CountScale` picker is NOT built: the scale is derived from the game's counting style at arm time (`src/InputHandler.cpp:719-722`, `:759-762`) and only labelled on the drill screen; a picker at selection is a second menu level and needs an operator call.
- `DrillType::RunningCount` and `DrillType::TrueCount` have no arming site — only `BetToEdge` is reachable; a sub-drill chooser is follow-up work, not C4a.
- `drillBest` is still unpersisted (`include/Serialization.hpp` / `src/PlayerProfile.cpp` off-limits); the first round that persists it owes the schema round-trip test.
- The manifest's citation "test_practice_chooser.cpp:282's contract" has drifted: the deck-isolation assertions are at `:161` and `:177`; `:282` is the arrival-string ASCII line this round deletes. Cite by name, not line.
- The drill screen is text-only for now: the "cards deal dimmed, count box bright" mask lives in `HUDState`/`GameRenderer` (off-limits), and `tests/test_practice_drill.cpp:305-337` already pins the mask model.
- No `tools/visual_check/check_practice*.py` exists; an on-screen check for the drill is a follow-up. The reachability proof this round is the tagged group.
- Suite is **651** discovered at `e54e6c3` (build dir re-synced); the 608 floor at `af48711` is the harness's, never written by the coder.
