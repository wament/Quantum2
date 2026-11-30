# RESULT: D3c — leak rows never flag a forced action and never accuse a split hand

## FORCED-RULES: the three rules, each naming the signal it reads

FORCED-RULES: the filter is `statsdashboard::forcedActionSkipped(const Hand& atPlay, char played, bool splitAceHand)`, declared at `include/StatsDashboard.hpp:73`, defined at `src/StatsDashboard.cpp:934-941`, and CALLED at `src/StatsDashboard.cpp:862` inside the reader's play walk, immediately after the splittability guard at `src/StatsDashboard.cpp:856` — per PLAY, never per hand. It returns true for exactly three rules:

- **Rule (i) — a play recorded at 21**: `atPlay.getValue() == 21`. Signal: `Hand::getValue()` (`include/Hand.hpp:17`), read at the cards the hand held AT THAT PLAY. The engine auto-finishes the hand the moment it reaches 21 — `src/Game.cpp:1823-1827` (`else if (hand.getValue() == 21) { hand.setFinished(true); }` inside `Game::hit`, `src/Game.cpp:1795`), and the auto-finish at 21 is the third site the D3d comment names. A play recorded at 21 was never offered, so it describes no choice.
- **Rule (ii) — a stand on a split ace that already received its one card**: `splitAceHand && played == 'S'`. Signals: `Hand::isSplitAce()` (`include/Hand.hpp:22`) and `Hand::splitAceNeedsMoreCards()` (`include/Hand.hpp:24`) — the engine's own test at `src/Game.cpp:1804-1811` (`if (hand.isSplitAce() && !hand.splitAceNeedsMoreCards())` pushes `"S"`, `hand.setFinished(true)`, and returns), and `Game::doubleDown()` refuses the double the chart wants there, so the recommended `'D'` names no option either. `splitAceHand` is derived by the caller at `src/StatsDashboard.cpp:802-803` from the record — this hand's first card is an ace AND the reconstructed `splitPartner` (`src/StatsDashboard.cpp:779-788`) is an ace — because the pair the player faced is only in the record: `Game::split()` moves the pair's second card into the new hand.
- **Rule (iii) — a play recorded on a bust hand**: `atPlay.isBust()`. Signal: `Hand::isBust()` (`include/Hand.hpp:20`), the same question the engine asks at `src/Game.cpp:1818-1822` (`if (hand.isBust()) { hand.setFinished(true); }`). The hand was already finished; the recorded play describes no choice.

**The D3d signal, and why the reader derives instead of reads**: D3d LANDED. `DeviationRecord::isSplit` and `DeviationRecord::forcedAction` are at `include/GameRecord.hpp:30-31`, stamped at `src/Game.cpp:2086-2087` (`record.isSplit = hand.isSplit();` / `record.forcedAction = (hand.isSplitAce() && !hand.splitAceNeedsMoreCards()) || playerValue == 21 || hand.isBust();`). The prior patch's "D3d has not landed / nine fields" comments are now FALSE and were replaced in both scope files (`include/StatsDashboard.hpp:61-73`, `src/StatsDashboard.cpp:913-941`, `src/StatsDashboard.cpp:790-803`). The reader still derives the same three rules because it walks `ShoeRecord`/`HandOutcome` (`include/GameRecord.hpp:142-159`) — `HandOutcome` carries cards, actions, wager, payout, won, surrendered, insurance, playerIndex, playerName, side-bet fields, and NO forced/split flag. `include/GameRecord.hpp` is untouched; a cause the signal cannot express is a named follow-up, never a widening of D3d.

## What changed (file:line)

- `include/StatsDashboard.hpp:61-73` — the `forcedActionSkipped` declaration inside the `statsdashboard` namespace block, next to `handIsSplittable` (`:53`) and `leakSourceExcluded` (`:59`); the comment states the D3d signal's real location and why the reader derives.
- `src/StatsDashboard.cpp:790-803` — `splitAceHand` derived from the record (this hand's first card + the reconstructed `splitPartner`), right after the sibling-pair reconstruction.
- `src/StatsDashboard.cpp:862-863` — the per-play call: `if (forcedActionSkipped(hand, played, splitAceHand)) continue;`, placed AFTER the splittability guard at `:856` and BEFORE the advisor call, so the walk still advances (a filtered play does not end the hand).
- `src/StatsDashboard.cpp:913-941` — the definition of `forcedActionSkipped`, the sibling of `handIsSplittable` (`:900`) and `leakSourceExcluded` (`:908`), inside `namespace statsdashboard`.
- `src/StatsDashboard.cpp:959-966` — `pairLabel(int)`: 11 renders as `A`, every other pair its own blackjack value. ASCII only.
- `src/StatsDashboard.cpp:970-990` — the provenance label in `appendSituationLabel`: `actionTaken == 'P'` renders `split N,N -> T vs D` (pair BEFORE the total it became); a pair-flagged play that is NOT a split keeps its existing `pair N,N (T) vs D` bytes. `formatLeakRows` (`src/StatsDashboard.cpp:1025`) stays the ONE builder; no second formatter, no new `ActionEV::Leak` field.
- `tests/test_leak_report.cpp:1864-2225` — the D3c block: the fixture reader (`forcedFixturePath` `:1885`, `readForcedShoe` `:1891`), the five per-round selectors, `shoeWithTheBustHand` (`:1974`), and the five `[Leaks][forced]` cases (`:1994`, `:2034`, `:2068`, `:2097`, `:2175`).
- `tests/test_leak_report.cpp:1002` and `:1134` — the two D3a row-byte assertions updated from `pair 10,10 (20) vs 6` to the provenance form `split 10,10 -> 20 vs 6`.
- `tests/fixtures/leak_forced.json` — new, restored verbatim from the cache copy (73 lines, four rounds; `cmp` against the cache copy is byte-identical).

## Restore commands used, and what was repaired

```
git apply --3way --include='tests/test_leak_report.cpp' /home/william-ament/.cache/hetero_phase/halted/D3c-20261129-142841/work.patch
cp -a /home/william-ament/.cache/hetero_phase/halted/D3c-20261129-142841/untracked/tests/fixtures/leak_forced.json tests/fixtures/leak_forced.json
```

`git apply --3way` on the whole patch fails here (D3b's `leakSourceExcluded` and D3d's record stamping moved the context), so the test TU was restored first and alone. The `--3way` merge left three conflict regions in `tests/test_leak_report.cpp`; all were resolved by KEEPING BOTH SIDES — D3b's `npcShoeWithDeviatingSeats`/`continuationShoeWithTheLeak`/`tournamentShoeWithTheLeak` helpers and its `} // namespace` + `[Leaks][source]` cases stay, and D3c's fixture readers/selectors/cases were appended after them. `grep -n '<<<<<<<\|>>>>>>>' src/StatsDashboard.cpp include/StatsDashboard.hpp tests/test_leak_report.cpp` prints NOTHING (the two remaining `=======` hits are D3b's banner comment, not markers).

Repaired after the merge: the third conflict's tail was deleted on the wrong side, so the last D3c TEST_CASE was missing — it was re-spliced from the patch (lines 158-522 of `work.patch`, the `+`-prefixed block) and the closing `}` of the D3b case restored. One stray `<<<<<<< ours` inside `npcShoeWithDeviatingSeats` was deleted. The file went 1860 → 2225 lines, 36 → 41 `TEST_CASE(`.

## The rows, verbatim — BEFORE (red) and AFTER (green)

FIRST_RED_TEST = `Leaks:forced: a split ace that received a card books no leak for its forced stand` (`[Leaks][forced]`). It was red twice over: first the TU did not compile (`error: 'forcedActionSkipped' is not a member of 'statsdashboard'`, 15 errors), and once it compiled the ledger still priced the forced stand.

Before — `ctest --test-dir build -R "Leaks:forced:" --output-on-failure` → `40% tests passed, 3 tests failed out of 5` (638, 641, 642 Failed; 639, 640 already green):

```
EVIDENCE[a-forced-ace-stand] produced rows:
  soft 17 vs 6   you stood, doubled was right   $24.44 at $ 100
EVIDENCE[d-unforced-split-vs-9] produced rows:
  pair 7,7 (14) vs 9   you split, hit was right   $14.67 at $ 100
  15 vs 9   you stood, hit was right   $7.16 at $ 100
EVIDENCE[e-16-vs-10] produced rows:
  16 vs 10   you hit, surrendered was right   $3.98 at $ 100
EVIDENCE[f-provenance-across-the-shoe] produced rows:
  pair 10,10 (20) vs 6   you hit, stood was right   $155.76 at $ 100
  soft 17 vs 6   you stood, doubled was right   $24.44 at $ 100
  pair 7,7 (14) vs 9   you split, hit was right   $14.67 at $ 100
  15 vs 9   you stood, hit was right   $7.16 at $ 100
  16 vs 10   you hit, surrendered was right   $3.98 at $ 100
```

The accusing row this item exists to remove is `soft 17 vs 6   you stood, doubled was right   $24.44 at $ 100` — a stand the engine pushed for the player (`src/Game.cpp:1804-1811`) and a double the engine refuses (`Game::doubleDown`), priced against a chart cell that offers no such option.

Cases 639 (`b-stand-at-21`) and 640 (`c-bust-hand`) printed no evidence in the red run because they were already green: rules (i) and (iii) remove no row there — the chart already returns `'S'` at 21 (default `src/BasicStrategy.cpp:164`, `playerValue >= 17 ? 'S'`) and at a bust 25, so `played == correct` and no deviation was booked. They are guards the engine needs, not row-removers; rule (ii) is the one that removes a row.

After — `./build/Blackjack2Tests "[Leaks][forced]" -s` → `All tests passed (87 assertions in 5 test cases)`; `ctest --test-dir build -R "Leaks:forced:"` → `100% tests passed, 0 tests failed out of 5`:

```
EVIDENCE[a-forced-ace-stand] produced rows:
  (no rows — the ledger is empty; the split was correct-by-chart, PAIRS row 0 is all 'Y', and its stand is forced)
EVIDENCE[b-stand-at-21] produced rows:
  pair 10,10 (20) vs 6   you hit, stood was right   $155.76 at $ 100
EVIDENCE[c-bust-hand] produced rows:
  16 vs 6   you hit, stood was right   $27.72 at $ 100
EVIDENCE[d-unforced-split-vs-9] produced rows:
  split 7,7 -> 14 vs 9   you split, hit was right   $14.67 at $ 100
  15 vs 9   you stood, hit was right   $7.16 at $ 100
EVIDENCE[e-16-vs-10] produced rows:
  16 vs 10   you hit, surrendered was right   $3.98 at $ 100
EVIDENCE[f-provenance-across-the-shoe] produced rows:
  pair 10,10 (20) vs 6   you hit, stood was right   $155.76 at $ 100
  split 7,7 -> 14 vs 9   you split, hit was right   $14.67 at $ 100
  15 vs 9   you stood, hit was right   $7.16 at $ 100
  16 vs 10   you hit, surrendered was right   $3.98 at $ 100
```

The forced row is gone (`soft 17 vs 6` appears in no after-row; no row names `21 vs`), the split row now names the pair it was priced at (`split 7,7 -> 14 vs 9`), and the post-split half keeps its own un-labelled `15 vs 9` bytes — no row attributes a split to a post-split hand.

## The ledger is NOT silenced (milestone 6)

Case (e) `Leaks:forced: an unforced deviation still books exactly one row` books all three genuine leaks: the 7,7-vs-9 split (`split 7,7 -> 14 vs 9   you split, hit was right   $14.67 at $ 100`), its 15-vs-9 child (`15 vs 9   you stood, hit was right   $7.16 at $ 100`), and the 16-vs-10 leak (`16 vs 10   you hit, surrendered was right   $3.98 at $ 100`). `REQUIRE(ledger.size() == 2u)` / `REQUIRE(rows.size() == 2u)` for the 7,7 round and `== 1u` for the 16-vs-10 round both pass. The whole fixture shoe still books 4 rows and `ranked.size() >= 3u`.

## Test count before and after

- Before this round (tree at `4d94149`): **787** tests; `tests/test_leak_report.cpp` had 36 `TEST_CASE(`.
- After: **792** tests (`ctest --test-dir build -N | grep -c "Test *#"` → 792), 41 `TEST_CASE(` — the five `[Leaks][forced]` cases.
- Full suite: `ctest --test-dir build -j21 --output-on-failure` → `100% tests passed, 0 tests failed out of 792`, `Total Test time (real) = 612.97 sec`, exit code **0**.
- The 686 floor is the harness's, measured at `c815905`; never the coder's to chase.

## The exact commands run and their exit codes

```
cmake --build build --target Blackjack2Tests -j4            # red attempt 1: exit 2 (15 errors, 'forcedActionSkipped' is not a member of 'statsdashboard')
cmake --build build --target Blackjack2Tests -j4            # red attempt 2: exit 0 (compiles; filter declared+defined, not yet called)
ctest --test-dir build -R "Leaks:forced:" --output-on-failure   # RED: exit 8, "40% tests passed, 3 tests failed out of 5"
cmake --build build --target Blackjack2Tests -j4            # after the filter+label: exit 0
ctest --test-dir build -R "Leaks:forced:" --output-on-failure   # GREEN: exit 0, "100% tests passed, 0 tests failed out of 5"
./build/Blackjack2Tests "[Leaks][forced]" -s               # exit 0, "All tests passed (87 assertions in 5 test cases)"
cmake --build build -j4                                    # exit 0 (full build, both targets)
ctest --test-dir build -j21 --output-on-failure            # exit 0, "100% tests passed, 0 tests failed out of 792"
ctest --test-dir build -N | grep -c "Test *#"              # 792
```

## The four gates

```
grep -q forcedActionSkipped src/StatsDashboard.cpp                                        # OK (call at :862, definition at :934 — not a comment)
ctest --test-dir build -R "Leaks:forced:" 2>&1 | tail -4 | grep -q "100% tests passed"  # OK
test -f tests/fixtures/leak_forced.json                                                 # OK
grep -q "^FORCED-RULES:" .summaries/0.7/RESULT_D3c.md                                   # OK (the line above)
```

The harness's own postcheck greps root `RESULT.md` for `^FORCED-RULES:`; this round writes ONLY this file per the manifest's scope, so the operator's proof command is `grep -q "^FORCED-RULES:" .summaries/0.7/RESULT_D3c.md` — the harness folds this file into root `RESULT.md`, and nothing was written to root `RESULT.md` by hand.

## OPEN_DECISIONS

**(a) Any produced row that is correct-by-chart yet reads as an accusation.** None exists, and that is a property of the code, not a hope: the reader books a row only inside `if (value >= 4 && played != '\0' && correct != '\0' && played != correct)` (`src/StatsDashboard.cpp:866`), so every produced row contradicts the chart by construction. What DOES read as an accusation to a human while the chart agrees with it is the label, and the label is what this round fixes: before, `pair 7,7 (14) vs 9   you split, hit was right` reads as "you had a 14 and you split" — a split attributed to a post-split hand — while the chart row that priced it is PAIRS row 4 (`/* 7,7 */` at `src/BasicStrategy.cpp:70`) reached because `src/BasicStrategy.cpp:129` maps `row = 11 - pairValue` → 4, at `dealerIdx = 7` (dealer 9) = `'N'`, falling through to HARD row 14 (`src/BasicStrategy.cpp:25`) at `dealerIdx = 7` = `'H'`. After, the same row reads `split 7,7 -> 14 vs 9   you split, hit was right`, naming the pair the player faced and the total the chart graded it at. Two other rows were checked against the shipped tables and are genuine leaks, not wordings: `16 vs 10   you hit, surrendered was right` comes from SURRENDER row 16 (`src/BasicStrategy.cpp:89`, `{' ',' ',' ',' ',' ',' ',' ','R','R','R'}`) at `dealerIdx = 8` = `'R'`, reached because the default `GameRules` enable surrender (`src/BasicStrategy.cpp:147-153`) — the hand-built B1b deviation that carries `'S'` is not a chart read; and `16 vs 6   you hit, stood was right` comes from HARD row 16 (`src/BasicStrategy.cpp:29`) at `dealerIdx = 4` = `'S'`. The `pair 10,10 (20) vs 6   you hit, stood was right` row is a pair-flagged play that is NOT a split (the `'H'` at a 20 made of two tens; PAIRS row 1 is all `'N'` at `src/BasicStrategy.cpp:64`, and the hard default at 20 is `'S'` at `src/BasicStrategy.cpp:164`), so it keeps the existing `pair N,N (T) vs D` bytes — other tests read them, and the guardrail says the chart is not negotiable.

**(b) Any cause of a forced action D3d's signal cannot express — named follow-up, never a widening of D3d.** D3d's `forcedAction` is stamped at the moment the deviation is logged (`src/Game.cpp:2087`), so it is correct on the LIVE path. The leak reader never sees it: it rebuilds from `ShoeRecord`/`HandOutcome` (`include/GameRecord.hpp:142-159`), and `HandOutcome` has no `isSplit`/`forcedAction` field — the flags stop at `DeviationRecord`, which is not serialized (`src/PlayerProfile.cpp:206` keeps the trackers in memory only). So from a recorded shoe the split-ace forced stand is only inferable from cards: this hand's first card plus the sibling's first card, which works for an initial split but not for a re-split or a hand whose sibling was dealt a different first card. **Follow-up (named, not done here): carry `isSplit`/`forcedAction` onto `HandOutcome`/`RoundRecord` so the from-shoes reader reads the signal instead of re-deriving it from cards.** A second cause the signal cannot express at all: a hand finished by the RoundEngine's auto-finish at 21 (`RoundEngine.cpp:143`, cited in D3d's own comment at `src/Game.cpp:2084`) never passes through `Game::hit`, so a play recorded there is stamped from a hand whose `getValue()`/`isBust()` test is the engine's, not the record's — the reader's rule (i) covers it because it re-prices the recorded cards, but the record itself cannot say so.

## Provenance label — the half NOT built this round (follow-up)

The operator's full example, `split 7,7 -> hand 1: 15 vs 2, stood`, needs a hand index on the row. `ActionEV::Leak` (`include/ActionEV.hpp:57-70`) has `dollars, playerValue, dealerUpValue, wasSoft, wasPair, pairValue, actionTaken, correctAction, stake, plays` — no hand index — and `ActionEV.hpp` is out of scope this round, so the `hand N` child-index half is NOT built. This round ships the pair-before-total provenance only (`split 7,7 -> 14 vs 9`, `split A,A -> 21` with pairValue 11 rendering as `A`, never `11`), ASCII only, and every row survives `PresentationLayout::truncateLeakRow` un-cut at `leakLayout(1600.f, 900.f, 12).rowBandWidth` (asserted in case 642). **Follow-up: add a hand index to `ActionEV::Leak` to render the operator's full parent+child form.**

## Manifest amendment

`TIMEOUT 3600 → 5400` in `.summaries/0.7/PHASE_D3c.md`: both prior legs overran (3943 s and 4802 s), and the report is exactly what gets lost when a leg overruns — the prior leg's code was good (gate True, 736→741, 4/5 postchecks green) and it FAILED only on `scope_complete` because `.summaries/0.7/RESULT_D3c.md` was declared and never written. This round wrote the report as a deliverable, not an afterthought. `.summaries/0.7/PHASE_D3c.md` is not in this round's scope list, so the operator applies the amendment.

## Still red / not done

- Nothing red. Full suite green at 792/792, exit 0; the five `[Leaks][forced]` cases went red first (3 of 5 red, plus a non-compiling TU) and are green.

## Tree

`git status --porcelain` shows only the five scope files plus the three `.summaries/0.7/*` files the driver owns (`LEDGER.md`, `PHASE_LEDGER.md`, `TASK.md`): `M include/StatsDashboard.hpp`, `M src/StatsDashboard.cpp`, `UU tests/test_leak_report.cpp` (the `UU` is `git apply --3way`'s conflict marker state — the file has no markers left in it and `git diff --numstat` reports 367/2; no git mutation was run to clear it), `?? tests/fixtures/leak_forced.json`. Nothing committed; the harness commits. `src/BasicStrategy.cpp`, `include/BasicStrategy.hpp`, `include/GameRecord.hpp`, `include/ActionEV.hpp`, `src/ActionEV.cpp`, `CMakeLists.txt`, `src/Game.cpp`, `src/GameRenderer.cpp`, `src/InputHandler.cpp` and `tools/visual_check/check_leak_legibility.py` are byte-identical.