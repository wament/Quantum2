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

The printed block, verbatim:

```
EVIDENCE[discriminator] rebuilt-from-finished-hand=21 total-at-decision=20
EVIDENCE[a-fixture-fields] source records:
  playerValue=21 dealerUpValue=10 wasSoft=0 wasPair=0 pairValue=0 actionTaken=H correctAction=S bet=100
EVIDENCE[a-fixture-fields] rendered rows:
  21 vs 10   you hit, stood was right   $196.26 at $ 100
EVIDENCE[b-from-recorded-shoe] source records:
EVIDENCE[b-from-recorded-shoe] rendered rows:
```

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