# RESULT D3a -- Leak report: rows that describe an impossible hand

HEAD at this round: `46bed66`. Suite before: `728` (`ctest --test-dir build -N | grep -c "Test *#"`).

## Red first

The eight `Leaks:phase:` cases were written and run BEFORE any production code changed.
The first build fails on the undeclared guard, so `-R "Leaks:phase:"` matches nothing:

```
$ cmake --build build -j4
exit=2
/home/william-ament/Documents/Quantum2/tests/test_leak_report.cpp:887:37: error: ‘handIsSplittable’ was not declared in this scope; did you mean ‘splittable’?
  887 |             const bool splittable = handIsSplittable(finished);
      |                                     ^~~~~~~~~~~~~~~~
/home/william-ament/Documents/Quantum2/tests/test_leak_report.cpp:921:12: error: ‘handIsSplittable’ was not declared in this scope
/home/william-ament/Documents/Quantum2/tests/test_leak_report.cpp:1006:19: error: ‘handIsSplittable’ was not declared in this scope
/home/william-ament/Documents/Quantum2/tests/test_leak_report.cpp:1075:11: error: ‘handIsSplittable’ was not declared in this scope
gmake[2]: *** [CMakeFiles/Blackjack2Tests.dir/build.make:1462: CMakeFiles/Blackjack2Tests.dir/tests/test_leak_report.cpp.o] Error 1
gmake[1]: *** [CMakeFiles/Makefile2:174: CMakeFiles/Blackjack2Tests.dir/all] Error 2
gmake: *** [Makefile:101: all] Error 2

$ ctest --test-dir build -R "Leaks:phase:" --output-on-failure
Internal ctest changing into directory: /home/william-ament/Documents/Quantum2/build
Test project /home/william-ament/Documents/Quantum2/build
No tests were found!!!
```

Seven `handIsSplittable was not declared` diagnostics; the TU does not compile, so no
test exists to run. That is the red the gate asks for.

After the guard alone was declared and defined (no split-path change yet), the cases
compile and every one of them FAILS -- 8/8 red, `0% tests passed, 8 tests failed out of 8`
-- and each prints its evidence, so the rows below are the shipped reader's own output:

```
EVIDENCE[a-impossible-split] recorded hands:
  up=2 cards: 7 8 total=15 soft=0 splittable=0 pairValue=0 actions: P S recommended-at-recorded-hand=S
  up=2 cards: 7 8 total=15 soft=0 splittable=0 pairValue=0 actions: S recommended-at-recorded-hand=S
  up=2 cards: 7 8 total=15 soft=0 splittable=0 pairValue=0 actions: P recommended-at-recorded-hand=S
  up=4 cards: 11 10 total=21 soft=1 splittable=0 pairValue=0 actions: P S recommended-at-recorded-hand=S
  up=4 cards: 11 10 total=21 soft=1 splittable=0 pairValue=0 actions: S recommended-at-recorded-hand=S
  up=6 cards: 10 10 total=20 soft=0 splittable=1 pairValue=10 actions: P S recommended-at-recorded-hand=S
  up=6 cards: 10 10 total=20 soft=0 splittable=1 pairValue=10 actions: S recommended-at-recorded-hand=S
EVIDENCE[a-impossible-split] produced rows:
  soft 21 vs 4   you split, stood was right   $188.88 at $ 100
  pair 10,10 vs 6   you split, stood was right   $23.58 at $ 100
  15 vs 2   you split, stood was right   $12.38 at $ 100
  15 vs 2   you split, stood was right   $12.38 at $ 100
```

The operator's two rows are there verbatim: `15 vs 2   you split` (a 7,8 hand) and
`soft 21 vs 4   you split` (an A,10 hand). The third split round -- tens vs 6 -- already
prints `pair 10,10 vs 6   you split` because a ten hand happens to BE a pair; that row is
the one that shows the label path works and the reconstruction is what is wrong.

D3A-VERDICT: RECONSTRUCTION wrong -- `DeviationRecord::playerValue`, `wasSoft`, `wasPair`, `pairValue` for a `'P'` play; the label and the pricing are exonerated; this EXTENDS C1b's landed verdict, it does not replace it

C1b's landed verdict (root `RESULT.md`, "VERDICT: record-wrong ... The two halves are one
step out of phase") is CONFIRMED and unchanged: `DeviationRecord::playerValue`, `wasSoft`,
`wasPair`, `pairValue` are rebuilt from `HandOutcome::cards`, which is the FINISHED hand,
while `actionTaken` is read from `HandOutcome::actions`. C1b fixed the hit/stand phase by
walking the recorded plays. The residual D3a owns is the SPLIT path, one step further out:

- `Game::split()` (`src/Game.cpp:1869-1935`) pushes `"P"` into the ORIGINAL hand's action
  vector (`:1916`) and moves the pair's second card into a NEW hand that starts with an
  empty vector (`:1904 takeLastCard`, `:1923 push_back`). So the hand that carries the
  `'P'` never holds the pair again.
- `HandEvaluator::evaluateHands` (`src/HandEvaluator.cpp:49-51`) stamps `outcome.cards`
  from the finished hand and `outcome.actions` from that hand's own play vector.
- Therefore `actions[0] == 'P'` is graded against the POST-split hand's first two cards.
  A 7,7 split that drew an 8 records as `cards [7,8] actions ["P","S"]`; the reader's
  `atDecision` walk starts at those two cards, so `hand.size()==2` and `av != bv`
  (`src/StatsDashboard.cpp:783-794`), giving `wasPair=false, pairValue=0, playerValue=15`.
  A split pair of aces that drew a ten records as `cards [1,10] actions ["P","S"]` --
  `wasSoft=true, playerValue=21`. Those are exactly the printed rows.

The fields named are `playerValue`, `wasSoft`, `wasPair`, `pairValue` -- for the `'P'`
play specifically. The hit/stand walk C1b landed is NOT at fault: the same print shows
`up=2 cards: 7 8 ... actions: S recommended-at-recorded-hand=S` producing nothing, so the
phase walk is right and only the split's first decision is priced at the wrong cards.

The rejected hypotheses are ruled out by the printed rows, not by assertion:

- **The label is not wrong.** `appendSituationLabel` (`src/StatsDashboard.cpp:844-853`)
  renders faithfully what it is handed: the same run prints `pair 10,10 vs 6` for the
  tens round -- the `wasPair` branch fired and printed the pair -- and prints `soft 21`
  for the ace round, i.e. it printed the `wasSoft` branch for a hand the reader marked
  soft. The bytes are a correct rendering of a wrong input. The row reads `15 vs 2`
  because the reader set `wasPair=false`, not because the builder dropped a pair.
- **The pricing is not wrong.** `ActionEV::actionEV` (`src/ActionEV.cpp:45-56`) refuses
  `'P'` on a non-pair by falling back to the hit EV, and the tens row priced at a real
  pair resolves to `$23.58` from `SPLIT_EV[8][4] - HARD_STAND_EV[16][4]` -- the table
  answer for the pair it was handed. `leakReportFor` and `leakDollars` are exonerated
  too: the tens round groups, prices and ranks correctly. No EV, no grouping key, no
  suppression floor is changed by this round.
- **The advisor is not wrong.** The print's `recommended-at-recorded-hand=S` for the
  7,8 hand and the ace hand is what the chart says for those cards; the rows are wrong
  because they describe cards the player was not holding, not because the chart is.

## Milestone 3 -- the fixture

`tests/fixtures/leak_split.json` is checked in and is the record every case is driven
from: a recorded Regular shoe (`mode: "Regular"`, `isContinuation: false`), three rounds
of TWO hands each -- 7,7 vs 2, split aces vs 4, tens vs 6 -- read through
`fs::path(__FILE__).parent_path() / "fixtures"` as C1b's `leak_impossible.json` is read.
The in-code addition is one hand with NO sibling: `cards [7,8] actions ["P"]`, the data
anomaly the guard must refuse (no engine produces it -- `Game::split()` refuses at
`src/Game.cpp:1886` -- which is the guard's non-vacuity proof).

DECISION (recorded, not asked -- this run is headless): the manifest names round (ii)
`cards [10,10]` and calls it "split aces". A hand of `[10,10]` is a pair of tens, and
then the case "the split-ace pair is priced as a split" would be vacuous -- it would
restate round (iii). I encoded the ace round as `cards [1,10]`: the fixture's card
values are raw `Card` values, and `leak_impossible.json:13` already uses `1` for an ace
(`Card::getBlackjackValue()` maps 1 -> 11, `src/Card.cpp:15`). `[1,10]` is the only
shape that makes the split-ace case non-vacuous, and it is what `Game::split()` leaves
behind: the original hand keeps its first ace and is dealt the ten.
## Milestone 4 -- IMPOSSIBLE vs CORRECT-BY-CHART

The operator's two "wrong-looking" rows are CORRECT-BY-CHART, cited against the shipped
tables (`src/BasicStrategy.cpp`, which this round does not touch, in either file):

- `9,9 vs 2 -> split` is CORRECT. The pair branch (`src/BasicStrategy.cpp:121-144`) maps
  `row = 11 - pairValue`, so pairValue 9 -> row 2, the `/* 9,9 */` row; `dealerIdx =
  dealerUpValue - 2 = 0`; `PAIRS[2][0] = 'Y'`; `'Y'` returns `'P'` (`:134-135`).
- `soft 20 vs 6 -> stand` is CORRECT. The soft branch (`:104-118`) maps `row = playerValue
  - 13`, so 20 -> row 7, the `/* A9 */` row, whose every column is `'S'`; `SOFT[7][4] = 'S'`.
- MEASURED CORRECTION to the manifest's citation: `soft 19 vs 6` is the `A8` row -- `row =
  19 - 13 = 6` -- and `SOFT[6][4] = 'D'`, so the chart says DOUBLE there, not stand. The
  manifest's "SOFT row `A9` = `playerValue - 13` -> row 7, dealer 6 -> `'S'`" is the soft-20
  case, and its "the operator's soft 19 should be a double is the `A8`/row-6 `'D'`-vs-6 case"
  is the right half of it. Either way the chart is not negotiable and `BasicStrategy` is
  untouched: the test asserts all three facts -- `'P'` for 18/2/pair-9, `'S'` for 20/6/soft,
  `'D'` for 19/6/soft -- and they are green.
- What this item actually separates: `15 vs 2   you split` and `soft 21 vs 4   you split` are
  IMPOSSIBLE (no player faced a split at 15 or at a two-card 21), while a row the chart grades
  as correct is CORRECT even when it reads wrong. The reading is WORDING and belongs to D3c.

So neither row is this item's defect: the chart is not bent, and `include/BasicStrategy.hpp`
and `src/BasicStrategy.cpp` are byte-identical (`git diff --stat` shows neither file). A row
the chart grades as correct stays CORRECT even when it reads wrong; the reading is WORDING and
goes to D3c.

## Milestone 5 + the minimal fix

1. `handIsSplittable` is a named symbol: defined at the END of the existing
   `namespace statsdashboard` block in `src/StatsDashboard.cpp` and declared at the END of
   the same block in `include/StatsDashboard.hpp` (append, never insert; `#include "Hand.hpp"`
   added to that header's include block). It mirrors `Hand::canSplit()` (`src/Hand.cpp:67-70`)
   -- exactly two cards with equal blackjack values -- the gate `Game::split()` refuses on.
2. In `leakDeviationsFromShoes`, when the recorded play is `'P'` the decision is priced at
   THE PAIR THAT WAS SPLIT: the hand's own first two cards when they are a pair (the resplit
   case), otherwise this hand's first card paired with the sibling hand's first card of the
   same round and seat (the initial split, per `Game::split()`). `wasPair = true`,
   `pairValue` = that card's value, `playerValue` = the pair's total. When no splittable
   pair can be reconstructed the row is REFUSED. Post-split hands keep their own first two
   cards and are never attributed a split.
3. The label, per the operator's D3a-1 = (c): `appendSituationLabel` prints
   `pair 10,10 (20) vs 6` -- the existing `pair N,N` bytes stay the prefix, the total is kept
   in parentheses because the chart that grades the row is keyed on the total. ASCII only
   (`PresentationLayout::isSfmlSafeAscii` is asserted on every produced row).
   C1b's `row.find("21 vs 10") == npos` / `row.find("20 vs 10") == npos` assertions stay
   green: the parenthesised total keeps those substrings absent, verified by running
   `ctest -R "Leaks:impossible:"` -> `100% tests passed, 0 tests failed out of 4`.

The split-ace forced stand: the ace round produces NO row. The reason is structural, not a
new field -- a split ace receives exactly one card, so the hand's second decision (`'S'`) has
no cards left to price: the walk's `atDecision.size() >= outcome.cards.size()` break
(C1b's landed code) ends it, and the first decision is priced at the reconstructed A,A pair,
where the advisor says `'P'` and the player played `'P'`, so nothing deviates. That is a
rule-derived inference; recording it as a fact is D3d's field, not this diff.

## OPEN_DECISIONS

- (a) A row whose action is a split must name the pair AND keep the total -- the operator
  answered D3a-1 = (c); implemented as `pair 10,10 (20) vs 6`.
- (b) The schema is NOT at fault for this item. D3a-2 = (a): a schema change is its OWN
  item (D3d). `DeviationRecord` keeps its 9 fields and `HandOutcome` gains nothing here.
  What this round cannot express without a new field, and therefore hands on:
  - **D3d's input:** the record cannot say "this hand came from a split" or "this action
    was forced". The split-ace forced stand is refused here only because a split ace
    receives exactly one card, so the hand's second decision has no cards left to price --
    a rule-derived inference, not a recorded fact. A `HandOutcome` split flag / forced-action
    marker (plus save/load and migration) is what makes it a fact.
  - **D3c's input:** the provenance wording (never accuse a split hand, never flag a forced
    action) is wording, not reconstruction, and is left untouched.

## Files changed (file:line)

- `tests/fixtures/leak_split.json` -- NEW, the recorded Regular shoe (3 rounds of two hands).
- `tests/test_leak_report.cpp` -- `:21` `#include "BasicStrategy.hpp"`; `:781` `splitFixturePath`,
  `:788` `readSplitShoe`, `:812/:823/:835/:851/:862` the five shoe builders, `:879`
  `printHandEvidence`, `:918`-`:1153` the eight `Leaks:phase:` cases. APPENDED after C1b's
  four `Leaks:impossible:` cases; nothing above them was edited.
- `include/StatsDashboard.hpp` -- `:34` `#include "Hand.hpp"`; `:53` `bool handIsSplittable(const
  Hand& hand);` appended at the END of the existing `namespace statsdashboard` block.
- `src/StatsDashboard.cpp` -- inside `leakDeviationsFromShoes`: `:760-:786` the sibling-first-card
  probe (`splitPartner`), `:806-:815` pricing a `'P'` play at the reconstructed pair, `:839`
  refusing an unreconstructable one; `:877` the `handIsSplittable` definition appended at the END
  of that namespace block; `appendSituationLabel` at `:898` -- its pair branch now emits
  `pair N,N (total)`. `Tab`'s last value is still `Leaks`; no new tab, no new row field.

## Numbers (measured, not copied)

- HEAD: `46bed66`. `git status --short` after the round (the tree is left dirty -- the
  driver commits a measured round; committing here would delete these edits from the
  `git status`-derived `touched` list):
  ```
   M .summaries/0.7/LEDGER.md   (the driver's, not mine)
   M .summaries/0.7/TASK.md     (the driver's, not mine)
   M include/StatsDashboard.hpp
   M src/StatsDashboard.cpp
   M tests/test_leak_report.cpp
  ?? .summaries/0.7/RESULT_D3a.md
  ?? tests/fixtures/leak_split.json
  ```
- Suite BEFORE: `728` (`ctest --test-dir build -N | grep -c "Test *#"`).
- Suite AFTER: `736` -- 728 + the 8 new cases. Floor 686 (measured by the harness at
  `c815905`); 736 >= 686 and >= 728.
- Red first: build exit 2, 7 `handIsSplittable was not declared` diagnostics,
  `ctest -R "Leaks:phase:"` -> `No tests were found!!!`.
- Red with the guard only: `0% tests passed, 8 tests failed out of 8`.
- Green: `ctest --test-dir build -R "Leaks:phase:"` -> `100% tests passed, 0 tests failed out of 8`.
- C1b still green: `ctest --test-dir build -R "Leaks:impossible:"` ->
  `100% tests passed, 0 tests failed out of 4`.
- Full suite: `ctest --test-dir build -j8 --output-on-failure` ->
  `100% tests passed, 0 tests failed out of 736`, exit 0.
- Clean fresh configure: `cmake -B /tmp/bj_d3a -S .` exit 0; `cmake --build /tmp/bj_d3a -j4`
  exit 0 (`[100%] Built target Blackjack2Tests`).
- Postcheck greps: `grep -q handIsSplittable src/StatsDashboard.cpp` -> present at 3 sites,
  all code (definition + two call sites); the token appears in NO comment in that file.
  `test -f tests/fixtures/leak_split.json` -> present. `grep -q "^D3A-VERDICT:" RESULT_D3a.md`
  -> present at column 0 (line 57); the harness folds this fragment into root `RESULT.md`,
  which this round did not edit.
- The developer's real profile is untouched: `~/.local/share/blackjack/saves/` was never
  opened by this round; `md5sum ~/.local/share/blackjack/saves/player_profile.json` =
  `5c5f257eeb61dd627c041c02e81017a1` (unchanged across the suite -- no test in this
  round writes, and `persistsProgress()` is the only write predicate, not reached here).
- The command the operator should run to re-measure:
  `ctest --test-dir build -R "Leaks:phase:"` and `ctest --test-dir build -j8 --output-on-failure`.

## Still red

Nothing. The four RED checks are green, the full suite is 736/736, and the fresh build
configures and builds at exit 0.

## Not in this diff (handed on, per the guardrails)

- D3d: the record's split / forced-action signal (plus save/load + migration) -- see OPEN_DECISIONS.
- D3c: never flag a forced action, never accuse a split hand, the provenance wording.
- No EV, no grouping key, no suppression floor, no `Tab` value, no `DeviationRecord` field,
  no `HandOutcome` field, no `CMakeLists.txt` line, no `BasicStrategy` byte.