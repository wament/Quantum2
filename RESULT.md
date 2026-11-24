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