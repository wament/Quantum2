# RESULT: C4a - remove the Counting branch's B5a stub gate, drive the landed DrillScorer, prove the drill is reachable

## VERDICT

VERDICT: the gate was the stub, not a missing feature. The Counting branch of the Practice Tool reached `StrategyTrainer::draw` at `src/StrategyTrainer.cpp:277-284`, drew one arrival line and `return`ed, so nothing was dealt and nothing was graded. The drill it narrates is ALREADY landed -- `src/DrillScorer.cpp`, `drill::liveDrill()`, armed by the real input path at `src/InputHandler.cpp:718` and `:758` with `DrillType::BetToEdge`, seed `0xB5B5ULL`, scale from the game's counting style, plus `setPersistsProgress(false)`. This round removes the gate, drives that landed engine from the mode's own `update()`, renders it from a pure accessor, and proves reachability with the tagged group `ctest -R "Practice:available:"`.

No new drill engine, no re-implementation, no second RNG: the drill's shoe stays `Deck::create` + `Deck::shuffleWithSeed` inside the landed scorer (rule 3), its wagers stay on its own practice stack (never `Game::confirmBet`), and the session's non-persistence stays the ONE predicate `persistsProgress()` (rule 5). `practice::Branch` is untouched -- `Counting` keeps its numeric position -- and no `AppMode`, `MenuOption`, `Tab` or `ShoeMode` value was added: the drill is a state inside this machine.

## MILESTONE 2 -- the gate, named on the record (verbatim, with its line numbers)

The block at `src/StrategyTrainer.cpp:277-284`, as it read before this round touched the file:

```
    // B5a: the Counting branch is a labelled stub -- the branch is recorded, no shoe is dealt, and the
    // screen says the drill arrives in B5b. It must never read as a working drill.
    if (branch == Branch::Counting)
    {
        centeredText(window, practice::countingArrivesInB5bLine(), 20, sf::Color(235, 235, 235), cx, h * 0.46f);
        centeredText(window, "Esc: back to menu", 14, sf::Color(150, 150, 150), cx, h * 0.46f + 38.f);
        return;
    }
```

GATE: src/StrategyTrainer.cpp:279-284 (StrategyTrainer::draw) -- the Counting branch draws the B5a arrival line and returns before any drill runs; the feature is landed (src/DrillScorer.cpp, drill::liveDrill(), armed at src/InputHandler.cpp:718 and :758), so the gate is the stub, not a missing feature.

## MILESTONE 1 -- the tests, red FIRST (recorded before any production code)

Four cases were appended to `tests/test_practice_chooser.cpp` (ids 596/597/598 at the time of the red run), plus a fifth to `tests/test_practice_drill.cpp`. All five names start with the tag prefix so `ctest -R "Practice:available:"` RUNS them. Every case arms `drill::liveDrill()` with `reset()`/`beginDrill()` at its top -- `liveDrill()` is a process-global static shared by the whole binary, so an un-armed read would be order-dependent under `-j8`.

Both red kinds, as required:
EVIDENCE[discriminator] rebuilt-from-finished-hand=21 total-at-decision=20
**Runtime red** -- the TU built, the tagged group ran and FAILED (the gate was still in place, so `update()` returned at the session guard and nothing dealt):
  playerValue=21 dealerUpValue=10 wasSoft=0 wasPair=0 pairValue=0 actionTaken=H correctAction=S bet=100
```
ctest --test-dir build -R "Practice:available:" --output-on-failure
0% tests passed, 3 tests failed out of 3
  596 - Practice:available: the Counting branch deals -- the drill's shoe advances on the mode's own update (Failed)
  597 - Practice:available: the Counting branch reports a count, wagers its own stack and grades samples (SEGFAULT)
  598 - Practice:available: choosing Counting leaves the trainer's deck empty -- the drill owns its shoe (Failed)
```
  21 vs 10   you hit, stood was right   $196.26 at $ 100
Failing assertion expansions, verbatim:
EVIDENCE[b-from-recorded-shoe] rendered rows:
```
tests/test_practice_chooser.cpp:331: FAILED:
  CHECK( live.shoeRemainingForTest() < armedWith )
with expansion:
  313 (0x139) < 313 (0x139)

tests/test_practice_chooser.cpp:365: FAILED:
  CHECK( live.sampleSizeForTest() >= 1 )
with expansion:
  0 >= 1

tests/test_practice_chooser.cpp:367: FAILED:
  CHECK( grade.sampleSize >= 1 )
with expansion:
  0 >= 1

tests/test_practice_chooser.cpp:370: FAILED:
  CHECK( live.practiceBankroll() != GameConfig::STARTING_BANKROLL )
with expansion:
  10000 (0x2710) != 10000 (0x2710)

tests/test_practice_chooser.cpp:401: FAILED:
  CHECK( drill::liveDrill().shoeRemainingForTest() < 313 )
with expansion:
  313 (0x139) < 313 (0x139)
```

The `SEGFAULT` on id 597 was a fixture bug, not the feature: `game.testPlayer(0)` dereferences `players[index]` and a headless `Game(true)` has no seats until a round starts. Fixed in the test by adding `game.startTestRound()` (the recipe `tests/test_practice_drill.cpp:59-64` uses); the case then completed and failed on the four assertions above.

**Compile red** -- the screen-lines case calls the pure accessor that did not exist yet. Captured by compiling that TU alone (`-fsyntax-only`) with the accessor declaration temporarily removed:

```
/usr/bin/c++ -DSFML_STATIC -I.../include -I.../tests -O3 -DNDEBUG -std=gnu++20 -fsyntax-only tests/test_practice_chooser.cpp
exit 1
tests/test_practice_chooser.cpp:428:61: error: 'countingScreenLines' is not a member of 'StrategyTrainer'
  428 |     const std::vector<std::string> lines = StrategyTrainer::countingScreenLines();
```

That is the error the task predicted, verbatim.

## MILESTONE 3 -- the gate replaced by the landed DrillScorer

`src/StrategyTrainer.cpp` (line numbers after this round's edits):
- `:4` `#include "DrillScorer.hpp"` (pure header, no SFML, no include cycle).
- `:227-257` the Counting cadence, added BEFORE the existing `if (!active || !timed) return;` (now at `:260`) -- a drill session has no trainer session and is not timed, so the guard would starve it. It accumulates `drillClock_` and, on the fixed `DRILL_ROUND_SECONDS` interval, deals one drill round: `trueCount()`, the ideal bet through `BasicStrategy::calculateRekoBet(tc, MINIMUM_BET, MINIMUM_BET, MAXIMUM_BET)`, that wager through `placeWager()` (the drill's own stack, never `Game::confirmBet`), `recordRound(tc, wager, ideal)`, two `dealRound()`s, then `settle(delta)`. Nothing in `deck`, `active`, `complete`, `stats`, `questionHand` is touched.
- `:314-332` the gate block deleted; the Counting branch now renders `countingScreenLines()` at world positions derived from the `w`/`h` parameters, in the same shape as `chooserRowRects` (now at `:474-489`).
- `:513-545` `countingScreenLines()` -- pure, no window, no `Game&` (rule 7). Title from `drill::drillTitleLine()`, the count labelled with `countScaleLabel` naming the scale, the practice stack and the cards left in the drill's shoe, `drill::gradeLine()`, and the running grade: `sampleSize`, `meanAbsoluteError`, and `correlation` ONLY when `correlationDefined` -- `"n/a"` otherwise, never a bare 1.0.
- `:548-551` the seam `countingDrillActiveForTest()`.

`include/StrategyTrainer.hpp`:
- `:154` `static std::vector<std::string> countingScreenLines();` declared.
- `:122` the seam `bool countingDrillActiveForTest() const` declared.
- `:169-170` the private cadence members: `float drillClock_ = 0.f;` and `static constexpr float DRILL_ROUND_SECONDS = 0.5f;`.

`include/DrillScorer.hpp` `:103-111` (declarations) and `src/DrillScorer.cpp` `:154-199` (definitions) -- the production names the screen and the cadence call: `dealRound()`, `settle(int)`, `countLabel()`, `trueCount()`, `runningCount()`, `shoeRemaining()`. The existing `*ForTest()` names now DELEGATE to them (`runningCountForTest()` -> `runningCount()`, `trueCountForTest()` -> `trueCount()`, `countLabelForTest()` -> `countLabel()`, `shoeRemainingForTest()` -> `shoeRemaining()`, `dealCardForTest()` -> `dealRound()`, `settleForTest()` -> `settle()`), so `tests/test_drill_scorer.cpp` and `tests/test_practice_drill.cpp` stay green untouched and there is exactly one implementation of each number. Production code calls no `*ForTest()` accessor.

**Decision (was an open question I could not ask -- this run is headless):** how the drill's practice stack is settled. I chose `delta = lround(wager * estimateEdgePercent(trueCount) / 100.0)` -- the edge the count implies on the wager the player actually placed, through the landed `BasicStrategy::estimateEdgePercent`. Reason: it is deterministic (no RNG, so rule 3's one seam stays the shoe's), it is a real function of the wager and the count rather than a made-up number, and it is exactly what the bet-to-edge drill exists to grade -- "how closely your wagers tracked the edge". It makes the practice stack move while the career seat's bankroll does not, which is the assertion the task asks for. The alternative (a fixed +/- stake) would let the stack move without the count mattering, which is the lie the drill exists to prevent.

## MILESTONE 4 -- the arrival string is gone; the B5a contract is asserted, not deleted

- `include/PracticeChooser.hpp:169-174` -- `countingArrivesInB5bLine()` and its comment deleted, so the string cannot come back. `practice::rowSubtext(0)` kept as-is: it already describes the live drill.
- `tests/test_practice_chooser.cpp:165` -- the arrival-string ASCII `CHECK` replaced with ASCII checks on `drill::drillTitleLine()` and `drill::gradeLine()`; `#include "DrillScorer.hpp"` added to that TU.
- `tests/test_practice_chooser.cpp:282` -- the arrival string dropped from the ASCII label list and the drill's three strings added to it.
- Every B5a deck-isolation assertion in that file (`sessionActiveForTest() == false`, `remainingCardsForTest() == 0`) kept intact, and re-asserted after the drill runs in the new case: the drill owns its own shoe, the trainer's deck stays empty.
- Token discipline: `grep -n 'countingArrivesInB5bLine' src/StrategyTrainer.cpp` -> no match (rc=1); the function no longer exists in `include/PracticeChooser.hpp` (rc=1). `grep -n 'DrillScorer' src/StrategyTrainer.cpp` -> three hits, all code: `:4` the `#include`, `:241` and `:516` the `drill::DrillScorer& live = drill::liveDrill()` bindings. The two comments that used to carry the token were reworded so it appears nowhere in a comment.

## MILESTONE 5 -- the drill session does not write the profile, via the ONE predicate

Appended to `tests/test_practice_drill.cpp` (`:395-464`): `Practice:available: a drill run driven from the screen leaves the saved profile byte-identical`. It copies the recipe at `:114-194` -- career play first so a real profile exists, then `game.setPersistsProgress(false)` (armed by the input path at `src/InputHandler.cpp:724`), arm Counting through the real events, drive `game.update()` frames so the SCREEN path deals (not the drill driven directly), cross the autosave cadence + a shoe boundary + `persistOnExit()`, and assert the file is byte-identical and `saveWriteCount` unchanged; then Escape and assert `game.persistsProgress()` is restored. `test_support::IsolatedHome` only -- no per-test `$HOME` guard, never `~/.local/share/blackjack/saves/`.

## OPEN_DECISIONS (both answered, as required)

1. **Which sub-drill is reachable first:** `DrillType::BetToEdge`, and only that. It is the type the real input path arms at `src/InputHandler.cpp:718` (click) and `:758` (keyboard), with seed `0xB5B5ULL`. `DrillType::RunningCount` and `DrillType::TrueCount` have NO arming site anywhere in the tree, so they are not reachable from any screen. The three stay ONE mechanism (the type is the reveal, not a separate feature); a sub-drill chooser is follow-up work, not C4a.
2. **Whether the `CountScale` picker is shown at selection time: it is not.** The scale is derived from the game's counting style at ARM time (`src/InputHandler.cpp:719-722`, `:759-762` -- `game.countingStyleForTest() == REKO ? Reko : HiLo`) and is only LABELLED on the drill screen, through `countScaleLabel`. A picker at selection would be a second menu level, which is the idea's open question (`08-...md:146-147`) and needs an operator call. The new case therefore asserts the label is one of the module's two scale labels rather than hard-coding Hi-Lo -- the default counting style is Reko, so hard-coding Hi-Lo would have pinned the wrong scale. The point asserted is the idea's gotch: the screen names the scale, never a bare number.

## NON-VACUITY PROOF

The Counting cadence in `update()` was made to return immediately (one line inserted after `drillClock_ = 0.f;`: `return; // TEMP-C4A-BREAK: the cadence deals nothing`) and rebuilt:

```
ctest --test-dir build -R "Practice:available:"
20% tests passed, 4 tests failed out of 5
```

Four of the five go red -- every deal assertion, including cases 1 and 2 as the task requires (the shoe-advance, sample-size, stack and count assertions). Restored and rebuilt green:

```
cmake --build build -j8 --target Blackjack2Tests -> [100%] Built target Blackjack2Tests
ctest --test-dir build -R "Practice:available:" -> 100% tests passed, 0 tests failed out of 5
```

## NUMBERS

- Suite discovered BEFORE this round: **651** (`ctest --test-dir build -N | tail -2` -> `Total Tests: 651`).
- Suite discovered AFTER this round: **656** (`ctest --test-dir build -N | tail -2` -> `Total Tests: 656`) -- 651 + the 5 cases this round adds.
- Full suite: `ctest --test-dir build -j16 --output-on-failure -E Bench` -> `100% tests passed, 0 tests failed out of 655`, exit 0. (655 run = 656 discovered minus the Bench group the command excludes. The 608 floor at `af48711` is the harness's count, never a number this round writes -- trap 32.)
- Feature gate: `ctest --test-dir build -R "Practice:available:"` -> `100% tests passed, 0 tests failed out of 5`. The five ids that RUN:
  - `Practice:available: the Counting branch deals -- the drill's shoe advances on the mode's own update`
  - `Practice:available: the Counting branch reports a count, wagers its own stack and grades samples`
  - `Practice:available: choosing Counting leaves the trainer's deck empty -- the drill owns its shoe`
  - `Practice:available: the Counting screen draws the drill's lines and no arrival line`
  - `Practice:available: a drill run driven from the screen leaves the saved profile byte-identical`
- Exact commands run and their exit codes:
  - `cmake --build build -j8` -> exit 0, `[100%] Built target Blackjack2Tests` (no errors; the only diagnostics are the pre-existing C++20 `[=]`-capture deprecation warnings in `src/GameRenderer.cpp`, untouched by this round).
  - `ctest --test-dir build -j16 --output-on-failure -E Bench` -> exit 0, `100% tests passed, 0 tests failed out of 655`.
  - `ctest --test-dir build -R "Practice:available:"` -> exit 0, `100% tests passed, 0 tests failed out of 5`.
  - `ctest --test-dir build -N | grep -c 'Test *#'` -> `656`.
  - `grep -n 'countingArrivesInB5bLine' src/StrategyTrainer.cpp` -> no match, rc=1 (POSTCHECK 1 green).
  - `grep -n 'DrillScorer' src/StrategyTrainer.cpp` -> 3 matches, all code (POSTCHECK 2 green).
  - `grep -q "^GATE:" RESULT.md` -> match, rc=0 (POSTCHECK 4 green; the token starts a line in the repo-root file).

## STILL RED / NOT DONE

- Nothing is red. The full suite and the feature gate are both green, and the non-vacuity break/restore is recorded above.
- `git status --porcelain` shows only the declared scope plus the exempt `.summaries/0.6` artifacts: `include/DrillScorer.hpp`, `include/PracticeChooser.hpp`, `include/StrategyTrainer.hpp`, `src/DrillScorer.cpp`, `src/StrategyTrainer.cpp`, `tests/test_practice_chooser.cpp`, `tests/test_practice_drill.cpp`, and `.summaries/0.6/LEDGER.md` + `.summaries/0.6/TASK.md` (both pre-dirty when this round started). `CMakeLists.txt` was never written -- both TUs are already registered (`:289`, `:293`) and this round adds no new TU. The tree is left dirty on purpose: a commit would delete these edits from the `git status` list the scope checks read.
- Carried over, not started: C4b (tournament stage progression) is the next item. The `CountScale` picker is not built. `DrillType::RunningCount`/`TrueCount` have no arming site. `drillBest` is still unpersisted (`include/Serialization.hpp` / `src/PlayerProfile.cpp` are off-limits) -- the first round that persists it owes the schema round-trip test. The drill screen is text-only; the "cards deal dimmed, count box bright" mask lives in `HUDState`/`GameRenderer` (off-limits) and `tests/test_practice_drill.cpp:305-337` already pins the mask model. No `tools/visual_check/check_practice*.py` exists, so the reachability proof this round is the tagged group, not an on-screen check.
- The manifest's citation "test_practice_chooser.cpp:282's contract" has drifted: the deck-isolation assertions are at `:161` and `:177`; `:282` is the arrival-string ASCII line this round deletes. Cite by name, not line.
- The proof the operator should run: `cmake --build build -j8 && ctest --test-dir build -j16 --output-on-failure -E Bench`, then `ctest --test-dir build -R "Practice:available:"`. Nothing was run through the harness this round (rule 9): no `hetero_phase.py`, no `hetero_orch.py`, no nested round, and `TASK.md` was never written.

---

# RESULT: C1b - reproduce the "'21 vs 10, you hit and stand was right'" leak row, print the evidence, NAME the broken side

## VERDICT

VERDICT: record-wrong - `DeviationRecord::playerValue`, `wasSoft`, `wasPair`, `pairValue` (the situation half of the record) are rebuilt from `HandOutcome::cards`, which is the FINISHED hand, while `actionTaken` is read from `HandOutcome::actions`, the sequence of plays. The two halves are one step out of phase: "hit 20 -> 21, then stand" is rebuilt as a record about a 21 whose taken action is the hit.

The string side is NOT wrong. `appendSituationLabel` / `formatLeakRows` (src/StatsDashboard.cpp:408, :440 after the fix; :387, :419 before it) render exactly the fields they are handed; the row below is a faithful rendering of a record whose total is wrong. `ActionEV::leakReportFor` is not wrong either - it prices whatever it is given.

## EVIDENCE (printed while RED - captured before any production code was touched)

Red run: `./build/Blackjack2Tests "[impossible]"` - exit 3, `test cases:  4 |  1 passed | 3 failed`, `assertions: 13 | 10 passed | 3 failed`.

The three red ids:

- `Leaks:impossible: no leak row recommends hit or double on a hard 21` - red at `REQUIRE( ledger.size() == 1u )`, expansion `0 == 1`
- `Leaks:impossible: the recorded hand's total is the total the player saw when they chose` - red at the same `0 == 1`
- `Leaks:impossible: the fixture record reproduces the row from the shipped code` - red at `REQUIRE( fromShoeRows.size() == 1u )`, expansion `0 == 1`

`Leaks:impossible: no leak row recommends double on a hard 20` was already green: the shipped reader DOES price the 10-10 double (its only action is `D`, and `D != correct`), so it produced the row about a total nobody held.

Read of the block:

- Path (a) - the fixture's own nine fields fed straight to `setLeakData` - DOES produce the leak row, verbatim: `21 vs 10   you hit, stood was right   $196.26 at $ 100`. The leak reproduces from the shipped code; it is not a paraphrase.
- Path (b) - the same record as a recorded Regular shoe through `setLeakShoes` - produces ZERO records and ZERO rows. The reader rebuilds the situation from the finished hand (21), takes `outcome.actions.back()[0]` = `'S'` (src/StatsDashboard.cpp:349), and `taken == correct` at :350, so the hand containing the mistake is never priced.
- The discriminator line: `rebuilt-from-finished-hand=21 total-at-decision=20`. The reader's total is the total AFTER the hit; the player chose at 20.
- The stamping: `src/HandEvaluator.cpp:50-51` builds `HandOutcome::cards` by walking `hand.getCard(c)` at evaluation time - the finished hand. That is the discriminator.

## RULED-OUT

RULED-OUT: the live recording path (`Game::logStrategyDeviation`, the in-memory `DeviationRecord` the profile carries) is at fault - ruled out by the call order and the value it reads: `src/Game.cpp:1638` calls `logStrategyDeviation('H')` BEFORE `src/Game.cpp:1639` calls `dealCardToPlayer(hand)`, and `logStrategyDeviation` takes `int playerValue = hand.getValue();` at `src/Game.cpp:1856` and writes it to `record.playerValue` at `src/Game.cpp:1894`. The hand at that moment is the 10-10, so the live record says 20, not 21. The live path is clean - no schema item is opened.

Also ruled out, with the measurement: the row-builder/wording hypothesis. The row is a correct rendering of the fields it was handed, so no wording change can turn the 21 into a 20 - the 21 is in the record, not in the string.

## OPEN_DECISIONS

OPEN_DECISIONS:

- Wording, for the operator: after the fix the row reads `20 vs 10   you hit, stood was right   ...`. That is now a true statement, but it names the hand total, not the play ("you hit" on a 20 vs 10 is legal; the row does not say the hit was the mistake at a 20 rather than at a 21). If the panel should say which play was wrong, that is a formatter-wording change - NOT this item, and not done here.
- No schema item: the live recording path measured clean (see RULED-OUT), so the "if the recording path is at fault" branch of the carry-over does not fire.
- Decision I made rather than asked (this run is headless): the fixture is read from `tests/fixtures/leak_impossible.json` via `__FILE__`-relative path, matching `tests/test_decision_fork.cpp`'s existing fixture convention, because the test binary runs from `build/`. Reason: it is the convention the repo already uses; a new path scheme would be a second way to find a fixture.
- Decision: the four cases assert on `leakDeviationsFromShoes` + `leakRowsForTest` (the reader and the panel), not on a hand-built `DeviationRecord` fed to `setLeakData` alone, because the reader is the thing under test and `setLeakData` is only the entry point that skips it.

## THE FIX (restored from the preserved attempt, not rewritten)

`git apply --include='src/*' /home/william-ament/.cache/hetero_phase/halted/C1b-20261123-150731/work.patch`

`src/StatsDashboard.cpp:324-384` - inside `statsdashboard::leakDeviationsFromShoes` (:291). The old body built one `Hand` from ALL of `outcome.cards` (:324 `const Hand hand = handFromCards(outcome.cards);`), read the total off it, and took `outcome.actions.back()[0]` as the taken action (:349). The new body seeds `atDecision` with the deal (the first two cards, :334-336), then walks `outcome.actions` (:340): each play is priced at the total the cards in hand add up to at that moment (:342-343, :366), a hit or a double pulls the next recorded card (:379-383), and any other play ends the walk (:380). The pair test now runs on the hand at the decision (:347-358), so the 10-10 is seen as a pair of tens rather than as a finished 21.

## EVIDENCE AFTER THE FIX (green)

`./build/Blackjack2Tests "[impossible]"` - exit 0, `All tests passed (30 assertions in 4 test cases)`:

```
EVIDENCE[discriminator] rebuilt-from-finished-hand=21 total-at-decision=20
EVIDENCE[a-fixture-fields] source records:
  playerValue=21 dealerUpValue=10 wasSoft=0 wasPair=0 pairValue=0 actionTaken=H correctAction=S bet=100
EVIDENCE[a-fixture-fields] rendered rows:
  21 vs 10   you hit, stood was right   $196.26 at $ 100
EVIDENCE[b-from-recorded-shoe] source records:
  playerValue=20 dealerUpValue=10 wasSoft=0 wasPair=1 pairValue=10 actionTaken=H correctAction=S bet=100
EVIDENCE[b-from-recorded-shoe] rendered rows:
  pair 10,10 vs 10   you hit, stood was right   $140.36 at $ 100
```

Path (a) is unchanged - it is the record as the profile would have carried it, and it still shows the leak. Path (b), the reader, now rebuilds the play the player made: `playerValue=20`, `wasPair=1`, `pairValue=10`, `actionTaken=H`, `correctAction=S`, and the row names the pair rather than a hard 21.

## COUNTS AND COMMANDS

Before this round's test additions: `ctest --test-dir build -N | tail -1` -> `Total Tests: 619` (the dispatch baseline). With the four restored cases present but the shipped reader: 623 discovered, and the feature gate red - `ctest --test-dir build -R "Leaks:impossible:"` -> `75% tests passed, 1 tests failed out of 4` at the first build, and the Catch2 run itself reported `test cases:  4 |  1 passed | 3 failed`.
Before this round's test additions: `ctest --test-dir build -N | tail -1` -> `Total Tests: 619` (the dispatch baseline). With the four restored cases present but the shipped reader: 623 discovered, and the feature gate red - `ctest --test-dir build -R "Leaks:impossible:" --output-on-failure` exited 8, and the Catch2 run itself reported `test cases:  4 |  1 passed | 3 failed`, `assertions: 13 | 10 passed | 3 failed`.

After the fix, the exact commands and their exit codes:

```
cmake --build build -j8                                    # exit 0
ctest --test-dir build -j8 --output-on-failure -E "Bench"  # exit 0 -> 100% tests passed, 0 tests failed out of 622
ctest --test-dir build -N | tail -1                        # Total Tests: 623
ctest --test-dir build -R "Leaks:impossible:" | tail -4    # 100% tests passed, 0 tests failed out of 4
```

The suite went 619 -> 623 discovered (the four new tagged cases) and 622 run with `-E "Bench"` excluding the bench target, all passing. Nothing regressed.

## STILL RED

Nothing. Every acceptance item is green: the tagged cases went red first, printed the rows, and are green; `RESULT.md` carries `VERDICT:` and `RULED-OUT:` at column 0; the fixture is checked in; the feature gate runs the cases and passes; the suite is above the floor.

## NOTES FOR THE OPERATOR

- The four files changed: `src/StatsDashboard.cpp`, `tests/test_leak_report.cpp`, `tests/fixtures/leak_impossible.json` (new), and this `RESULT.md`. Nothing else was touched. The tree is left dirty - that is the evidence.
- The reader's fix changes the ledger's row set, so C1d (profits smoothing / Hands) and C1a's row pitch must be re-measured against the new row count - the old count is not valid.
- The same report is written to `.summaries/0.6/RESULT.md` (the handoff artifact).
- No harness command was run by me; the commands above are the ones the operator should run.

---

# RESULT: C1c - Progress tab: name every string it draws, prove each chart communicates, record the LABEL/RELABEL/REMOVE call

## VERDICT

PROGRESS-MEANING: top-career-curve | plots the recorded bankroll at each shoe end, oldest first, for the selected source | x recorded shoes of one source (Career / Daily Challenge / Tournament), oldest at the left | y bankroll in chips | LABEL | it already names its source in the title and its range in a 13px caption, so it is the one chart on the tab that carries a real quantity over a real range - what it lacks is the unit, a y scale, and a name for the ink drawn over it.

PROGRESS-MEANING: top-drawdown-shading | plots the vertical gap between the running peak of that same series and the value at each shoe end, filled as triangles | x the same recorded shoes, oldest left | y bankroll below the running peak, in chips | LABEL | the 2026-11-13 evidence capture (tools/visual_check/capture_progress_tab.py, tools/visual_check/evidence/shelved_2_progress_tab.png) says the shape that dominates the chart is the drawdown shading and nothing on screen says so - a reader sees a red blob. It is the largest ink on the panel and the only element with no string at all. The restored code names it: drawProgressTab() draws chart::drawdownBands at src/StatsDashboard.cpp:1023-1026 only when findSpec("top-drawdown-shading") exists, and the curve's legend line at :1050-1051 carries that element's title.

PROGRESS-MEANING: top-maxmin-strokes | plots the max and the min of each downsampling bucket of the same series, as two strokes over the curve | x the same recorded shoes, bucketed to a 240-bucket pixel budget (include/PresentationLayout.hpp:529 kProgressPixelBudget = 240u, read at src/StatsDashboard.cpp:348 and src/StatsDashboard.cpp:1005) | y bankroll in chips | RELABEL | they are a rendering device, not two data series: chart::bucketExtremes preserves the true max AND min of every bucket, and when a bucket holds one shoe max == min, so the two strokes are one line coincident with the curve. The cap is now cited, not asserted: include/Constants.hpp:220 MAX_LONG_HISTORY_SHOES = 100 (enforced at src/PlayerProfile.cpp:131), so a career is at most 100 shoes against a 240-bucket budget - every bucket holds one shoe, max == min always, and the pair carries no information the curve does not. The restored code says which case it is drawing: the builder derives collapsed from the real buckets at src/StatsDashboard.cpp:353-359 and prints "one series" or "two series" in the legend, and drawProgressTab() draws that legend at src/StatsDashboard.cpp:1052-1054. A REMOVE recommendation for the operator, not a deletion this round.

PROGRESS-MEANING: bottom-live-curve | plots the cumulative net bankroll per round of the shoe or session CURRENTLY IN PLAY | x rounds played in one open play window (this shoe, or this session when S is pressed) | y net bankroll in chips | LABEL now, REMOVE recommended to the operator | the series is game.shoe_.bankrollSeries / game.session_.bankrollSeries (src/SessionLifecycle.cpp:193-194) - the window you had to stop playing in order to open the dashboard. The 2026-11-13 report checked against the screen calls this out as structural, not cosmetic: "the bottom chart is also a poor choice because it relies on a live shoe in play that must be abandoned to go into the stats dashboard view", and its honest state on a fresh launch is the empty line. It is labelled today (the scope label) so it is not confusing - it is empty. Label it here; the removal is the operator's call.

PROGRESS-MEANING: top-empty-line | says which recorded history it looked for and found nothing in | x the selected source's recorded-shoe range | y nothing - no data | LABEL | it names the source ("No Career shoes recorded yet.") but not the range it looked over, so it reads as a broken feature rather than an empty history.

PROGRESS-MEANING: bottom-empty-line | says no rounds were played in the window the scope axis selects | x rounds in this shoe, or in this session when S is pressed | y nothing - no data | LABEL | "Nothing played in this window yet." never says which window - shoe or session - so the two states of the S control print the same sentence.

PROGRESS-MEANING: top-axis-caption | states the top chart's x axis and the y range it is scaled to | x recorded shoes, oldest left | y bankroll min to max, in chips | LABEL | it is the only place the y numbers appear; it needs the unit and the source it names in the title, or the pair of charts reads as one continuous story (IDEAS #6's own note).

PROGRESS-MEANING: bottom-axis-caption | states the bottom chart's x axis and the y range it is scaled to | x rounds in this shoe or session | y net bankroll min to max, in chips | LABEL | same as above; the two charts' x axes are different kinds of thing (shoes vs rounds) and only this line separates them.

PROGRESS-MEANING: hint-line | states every control the tab responds to | x n/a - a footer line | y n/a | RELABEL | "Up/Down: which history" and "S: shoe / session" are shorthand for the two axes; the item requires the axes in plain words matching the controls at src/InputHandler.cpp:825-840 (Up/Down = cycleProgressSource = which recorded history; S = toggleProgressScope = this shoe vs this session).

PROGRESS-MEANING: CALL: label-all - every element on the Progress tab plots a real quantity over a real range, so every one gets a title, a y quantity, a unit and an x range; nothing is deleted this round, and the two REMOVE recommendations (the max/min strokes, which carry no information the curve does not at the shipped history caps, and the bottom live chart, which describes the window you had to leave to see it) are put to the operator with the evidence above.

## EVIDENCE[red-run] - captured before any production code was touched

Command: `cmake --build build -j8 > /tmp/red.log 2>&1; tail -30 /tmp/red.log` - exit 2.

The seven `Progress:meaning:` cases are red at compile time, naming the symbol that does not exist:

```
tests/test_progress_tab.cpp:59:23: error: 'ProgressChartSpec' in 'class StatsDashboard' does not name a type
tests/test_progress_tab.cpp:68:48: error: 'ProgressChartSpec' is not a member of 'StatsDashboard'
tests/test_progress_tab.cpp:448:32: error: 'class StatsDashboard' has no member named 'progressChartSpecForTest'; did you mean 'progressSourceForTest'?
gmake: *** [Makefile:101: all] Error 2
```

`grep -n progressChartSpec src/StatsDashboard.cpp` was empty before this round - the POSTCHECK's own red-today note.

## EVIDENCE[strings] - printed by the test at 1280x800 and 900x560

Filled in below once the builder compiles; the dump is printed by the `Progress:meaning:` cases, never hand-written.
---

# RESULT: C4b - a finished tournament stage must start the next one (handoff copy)

Same report as the repo-root RESULT.md (POSTCHECK 4 greps the root file; the C4a round wrote both, so this round does too). Summary of the load-bearing lines:

STAGE-GATE: src/Game.cpp:2494-2503 (Game::dealerTurn) — `afterDraw` sets `GameState::LastHand` (src/Game.cpp:2350) at the cut card, dealerTurn assigns `gameState = GameState::GameOver` (:2557-2560) and calls `finishTournamentShoe(finishedShoe)` (:2585); the next-stage block at :2263-2272 advanced the machine but left the table parked, with no control bound to it (`processTournamentEvents` src/InputHandler.cpp:860-879 forwarded only into `processGameEvents`; the banner src/GameRenderer.cpp:1179-1199 named no key).

OPEN_DECISION: auto-start at the shoe end PLUS the operator's `N` key re-firing the same seam from a parked table; the banner now draws `N: start the next stage`.

Changed this round: only `tests/test_tournament_mode.cpp` (the 18 compile errors were all in that TU) — Suit casts :283/:286, deleted the private `setPlayerCount(2)` calls (the session already builds a 2-seat table, asserted via `playersForTest()`), removed the duplicated helper block (old :626-694) and hoisted `keyEvent` into the live namespace, decomposed the Catch2 `&&` at :435, `Catch::Approx` at :620, `shoeCardCount == 4*52+1` at :383, and the parked-table case now books the finished stage via `finishTournamentShoeForTest` before parking (:461-464).

Counts: 656 discovered at baseline -> 663 discovered (the 7 new `Tournament:stage:` cases); full suite `100% tests passed, 0 tests failed out of 662`; gate `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure -E "Bench"` exit code 0; `ctest --test-dir build -R "Tournament:stage:"` prints `100% tests passed, 0 tests failed out of 7`.

Nothing still red. The pure machine, `src/SessionLifecycle.cpp`, `tests/test_session_lifecycle.cpp` and `CMakeLists.txt` were not touched.

---

# RESULT: C3b - replay deal-animation age from the stepped position (handoff copy)

Same report as the repo-root `RESULT.md` (the root file is canonical; POSTCHECK blocks grep it).
Authored 2026-11-25 by the operator's agent, **not** by the round: the C3b coder leg died
(`no_run_result`) and never wrote a report, so `scope_complete` reported
`SKIPPED: ['.summaries/0.6/RESULT.md']` — a missing report, not missing code. Load-bearing lines:

- `ANIM-AGE`: `src/ReplayView.cpp:217,261` aged the deal tween off a wall clock
  (`replayClock() - revealAt`); parking froze a card, a jump skipped the sweep.
- The fix is `ReplayAnim::animAge(dealOrdinal, cardsShown, secondsSinceStep, stagger, duration)`
  in `include/Replay.hpp` — pure, header-only, reachable headlessly — plus **one** change
  detector in `Replay::update()` (`currentStepIndex != prevStepIndex_`), which covers every jump
  path. No second clock; no `std::chrono` in the new code.
- `ctest -R "Replay:anim:"` -> **7/7 green** (tests #205-#211), suite **663**, gate green,
  `do_not_touch_clean` 12/12, `scope_respected` 0 outside scope.
- **LOST**: the red-first frozen/skipped triples the manifest required. The leg died before
  printing them and the round log has none, so C3b's red phase is unproven on the record.
- **DERIVED**: the mid-hand rule (animate the landing hand's cards) is read off the code and
  tests #207/#208, not from the coder's words.

---

# RESULT: C2a — Simulation Lab results bands in world units (PresentationLayout::simLabResultsLayout) + Enter re-runs the same seeded run (handoff pointer)

> **PROVENANCE — recovered 2026-11-25.** This is the round's own report, **verbatim**.
> The C2a coder (pass 1, commit `2f913ed`) wrote it into the shared handoff `RESULT.md`, and
> it was **destroyed when C4a's round overwrote that file** — root `RESULT.md` carried **zero**
> occurrences of `simLabResultsLayout` before this restore, and the file's first section is
> C4a's. Recovered from `~/.cache/hetero_phase/20261124-211149/C2a.RESULT.md` (md5 `f8cef4e241d3728dd39bb9c9ca693caf`,
> byte-identical to the copy the C3b round snapshotted at `20261124-220607/C3b.RESULT.md`).
> Not one line edited. Line numbers inside have drifted where later rounds touched the same
> files — the footer it cites at `src/GameRenderer.cpp:2319` sits at `:2334` today.
> The `## ACCEPTANCE` section at the end is mine, added 2026-11-25, and is labelled as such.

Full report is in the repo-root `RESULT.md`. Load-bearing lines, for a coder who must not
re-do this work:

- `include/PresentationLayout.hpp` — `SimLabResultsLayout` + `simLabResultsLayout(worldW,
  worldH, rowCount)`; ONE source of truth for renderer, `--print-layout` and the test.
  `grep -c simLabResultsLayout` = 1, and the match is the code line, not a comment.
- `src/SimLabSurface.cpp` — `rowGeometry()` calls the layout and converts centres back to
  fractions of `kDesignWorldHeight`; `plotFrame()` reads the model's leftover.
- `src/InputHandler.cpp` — `Phase::Results` on Enter/Space calls
  `startSimulationLabSession(...)` (re-derives the SAME seed); `Phase::Running` returns for
  everything but Escape. Do NOT route Enter through Setup, and do NOT use
  `exitSimulationLabSession()` — it zeroes the setup, so the re-run silently runs 0 hands.
- `src/GameRenderer.cpp` — the results footer reads `Enter: re-run same seed ...`.
- `tests/test_sim_lab_surface.cpp` — the tagged groups `SimLab:layout:` (5) and
  `SimLab:rerun:` (3). **8/8 green today.**
- `tools/visual_check/check_simulation_lab.py` — L10/L10b/L11 measure at **1024x640**, and
  the gap-band probe counts **CORE** glyph pixels (luma > 0.8), not any luma > 0.6 pixel:
  the 2-unit clearance is ~1.4 screen px there, so antialiasing fringe always crosses the
  seam. Keep that predicate; weakening it makes L10b vacuous.
- Profile is byte-identical after the re-run (`persistsProgress(false)`), 2,060,404 bytes.

**Do not re-do this item.** Its only acceptance FAIL is `read_budget`, and that is
structural — see the ACCEPTANCE section in the root file.
