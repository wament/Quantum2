# RESULT: D3d -- the record's split and forced-action signal, with the save/load round-trip and a migration

PHASE D3d, ORDER 10. Scope: `include/GameRecord.hpp`, `include/Serialization.hpp`, `src/Game.cpp`,
`tests/test_game_record_roundtrip.cpp`, `tests/fixtures/record_pre_split.json`, `CMakeLists.txt`,
this report. The manifest's `src/GameRecord.cpp` does not exist (GameRecord.hpp is header-only);
`src/PlayerProfile.cpp` writes no DeviationRecord field; `src/StatsDashboard.cpp`/`src/BasicStrategy.cpp`
stay byte-identical. All three dropped-file notes in the task brief were confirmed against the tree.

SCHEMA: DeviationRecord fields, old and new, in order -- `playerValue:int, dealerUpValue:int, wasSoft:bool, wasPair:bool, pairValue:int, actionTaken:char, correctAction:char, bet:int, won:bool` (the nine, unchanged in name, order and type) then the two APPENDED fields `isSplit:bool = false, forcedAction:bool = false`. JSON keys, same order: `playerValue, dealerUpValue, wasSoft, wasPair, pairValue, actionTaken, correctAction, bet, won, isSplit, forcedAction`. The two `char` fields ride as one-character STRINGS (`std::string(1, s.actionTaken)`), read back as strings and `.front()` when non-empty -- the existing fixture convention (`tests/fixtures/leak_impossible.json`), so a hand-written or pre-item file keeps loading. READ RULE: every key is read with `j.value(key, default)` using the struct's own default, so an absent key loads the default and an unknown extra key is simply not read and cannot throw. MIGRATION RULE: a record or a shoe serialized before this item has neither new key and loads with `isSplit = false, forcedAction = false`, losing no existing value; `RoundRecord`, `HandOutcome` and `ShoeRecord` gained no field, so a saved shoe's bytes are unchanged and the profile (`to_json(PlayerStats&)`) still writes no deviations key.

## What changed (file:line)

- `include/GameRecord.hpp:26-31` -- appended `bool isSplit = false;` and `bool forcedAction = false;` after `won` (`:30`, `:31`). The nine fields above keep their names, order and types. The token `forcedAction` is a real field declaration, not a comment (postcheck 1 greps this file; the comment above the fields deliberately does not contain that token).
- `include/Serialization.hpp:146-190` -- added `to_json(json&, const DeviationRecord&)` (`:152`) and `from_json(const json&, DeviationRecord&)` (`:171`) next to the `HandOutcome` hooks. Nine keys in struct order, then `isSplit`, then `forcedAction`, all written unconditionally; reads use `j.value(key, default)`. `to_json(PlayerStats&)` untouched.
- `src/Game.cpp:2050-2051` -- inside `Game::logStrategyDeviation` (the ONE live writer), after the nine fields are set: `record.isSplit = hand.isSplit();` and `record.forcedAction = (hand.isSplitAce() && !hand.splitAceNeedsMoreCards()) || playerValue == 21 || hand.isBust();` -- the three causes, each naming its site: the split-ace forced stand (hit refused `src/Game.cpp:1768-1775`, double refused `:1823-1828`), the engine's auto-finish at 21 (`:1785-1788`, `src/RoundEngine.cpp:143`), and a finished bust hand.
- `tests/test_game_record_roundtrip.cpp` (new, 385 lines) -- five cases, all names starting `Record:split:`.
- `CMakeLists.txt:323-326` -- registered the new TU in the explicit source list (no glob).
- `tests/fixtures/record_pre_split.json` (new, checked in, not generated at test time) -- a `record` object with EXACTLY the nine keys (no `isSplit`, no `forcedAction`, actions as one-character strings) plus a `shoe` object in the exact pre-item `ShoeRecord` wire shape (all six `RoundRecord` keys via `j.at()`, every required `HandOutcome` key).

## Red first, then green

Red state at HEAD (the point-in-time proof, not `! test -f`):

    $ git cat-file -e HEAD:include/GameRecord.hpp && git show HEAD:include/GameRecord.hpp | grep -c 'isSplit\|forcedAction'
    0                      # neither token exists in the record at HEAD
    $ git cat-file -e HEAD:tests/fixtures/record_pre_split.json
    fatal: path 'tests/fixtures/record_pre_split.json' exists on disk, but not in 'HEAD'   # no pre-item fixture to migrate from
    $ ctest --test-dir build -R "Record:split:" 2>&1 | tail -6
    No tests were found!!!        # the TU did not compile, so -R matched nothing

Green after the round:

    $ ctest --test-dir build -R "Record:split:" --output-on-failure
    100% tests passed, 0 tests failed out of 5

Test count: **736 before** (the manifest's count at `ad46a25`; `ctest --test-dir build -N | grep -c "Test *#"` on the pre-round tree) -> **741 after** (736 + the five new cases). The floor 686 at `c815905` is the harness's, not chased by editing tests.

## Exact commands and exit codes

    $ cmake --build build -j12 > /tmp/b.log 2>&1; tail -3 /tmp/b.log
    [100%] Built target Blackjack2Tests            # exit 0
    $ ctest --test-dir build -R "Record:split:" --output-on-failure > /tmp/g2.log 2>&1
    100% tests passed, 0 tests failed out of 5     # exit 0
    $ ctest --test-dir build -j12 --output=none > /tmp/tf.log 2>&1   # full suite, run in the background
    exit=0; 741 test lines, 741 "Passed", 0 FAILED/SEGFAULT/Exception
    $ ctest --test-dir build -N | grep -c "Test *#"
    741
    $ git diff --stat src/StatsDashboard.cpp include/StatsDashboard.hpp src/BasicStrategy.cpp
    (no output)                                    # no leak policy landed

## The serialized record, before and after the round-trip

The named case prints both sides; they are byte-identical, and the test asserts `again == j`:

    D3d-evidence] before the round-trip (the record as the writer built it): {"actionTaken":"S","bet":100,"correctAction":"D","dealerUpValue":6,"forcedAction":true,"isSplit":true,"pairValue":0,"playerValue":17,"wasPair":false,"wasSoft":true,"won":false}
    D3d-evidence] after the round-trip (must be byte-identical to the first): {"actionTaken":"S","bet":100,"correctAction":"D","dealerUpValue":6,"forcedAction":true,"isSplit":true,"pairValue":0,"playerValue":17,"wasPair":false,"wasSoft":true,"won":false}

The nine-field record as the new schema writes it (the two new keys appended, false):

    D3d-evidence] a nine-field record, serialized by the new schema: {"actionTaken":"H","bet":100,"correctAction":"S","dealerUpValue":10,"forcedAction":false,"isSplit":false,"pairValue":0,"playerValue":16,"wasPair":false,"wasSoft":false,"won":true}

What the live writer produced, read off `game.testPlayer(0).getStats().recentDeviations.back()`:

    D3d-evidence] the record the writer produced for the split-ace forced stand: {"actionTaken":"S","bet":10,"correctAction":"D","dealerUpValue":6,"forcedAction":true,"isSplit":true,"pairValue":0,"playerValue":17,"wasPair":false,"wasSoft":true,"won":false}
    D3d-evidence] the record the writer produced for an ordinary 16-vs-10 hit: {"actionTaken":"H","bet":10,"correctAction":"R","dealerUpValue":10,"forcedAction":false,"isSplit":false,"pairValue":0,"playerValue":16,"wasPair":false,"wasSoft":false,"won":false}

## OPEN_DECISIONS -- both answered, with the choice and its consequence

**(a) `forcedAction` is ONE bool, not a cause enum.** Its meaning is exactly "the engine left the
player no legal alternative at that moment" -- the split-ace forced stand, the auto-finish at 21, or
a finished bust hand. Consequence: D3c's rule can skip forced plays with one field test, and the
cause stays DERIVABLE from the record it already carries (`isSplit` + `wasSoft` + `playerValue == 21`),
which is what D3c's wording rule needs for `split A,A -> 21, stand (forced)`. If D3c ever needs a
cause the record cannot express, that is a NEW APPENDED field, never a renumbering -- the two fields
here are the last two, so appending a third keeps every save written before this item readable.

**(b) The flags ride on `DeviationRecord` only.** `RoundRecord`, `HandOutcome` and `ShoeRecord` gain
no field. Consequence: a saved shoe's bytes are unchanged (proved: the fixture's shoe survives
`PlayerProfile::save`/`load` at `test_support::temp_path("record","pre_split")` with its rounds, hands,
seed, deck count and bankroll intact), and the profile stays untouched. What is NOT readable from the
shoe is a leak row's per-hand parent-pair provenance (`split 7,7 -> hand 1: 15 vs 9`): D3c reads
`rec.isSplit` / `rec.pairValue`, and a per-hand parent field on the record is a named follow-up, not
this round.

## Decisions I had to make without asking (headless round)

1. **The fixture's `trueCount` is written as `-0.2`, not `-0.2f`.** `RoundRecord::trueCount` is a
   `float`, and `j.at("trueCount").get_to(r.trueCount)` accepts a JSON number; a literal `f` suffix is
   not valid JSON, so the file would not parse. The value is exact in the double-to-float read.
2. **The profile half of the migration case feeds the round through `addRoundRecord` before
   `addShoeRecord`.** `PlayerProfile::addCareerShoe` (src/PlayerProfile.cpp:125) OVERWRITES
   `shoe.rounds` with the profile's in-progress `currentHistory`, so handing it a shoe that already
   carries rounds writes an empty shoe -- that is the engine's behavior, not a bug I may paper over.
   The test now asserts both halves separately: the round is IN the written file, and it comes back
   through `PlayerProfile::load`.
3. **The ordinary case asserts `correctAction == 'R'`, not the manifest's `'S'`.** The manifest names
   S for hard 16 vs 10, and the HARD table does say S (`src/BasicStrategy.cpp:29`). But
   `Game::logStrategyDeviation` calls the LEGACY `getRecommendedAction` overload
   (`src/BasicStrategy.cpp:91`), which delegates with `GameRules{}` defaults -- and the default rules
   enable late surrender, whose table offers R for 16 vs 10 (`src/BasicStrategy.cpp:135`). So the
   record the engine writes names R. `setGameRulesForTest` cannot change that call site: the legacy
   overload ignores the live ruleset. The flags this item ships do not depend on which action the book
   names, and the case still proves what it was written to prove -- `isSplit == false, forcedAction
   == false` for an ordinary play. **This is a real discrepancy for D3c to know about**: the live
   advisor and the rules-aware advisor disagree on 15/16 vs 9/T/A because the writer never passes the
   ruleset. Not this item's to fix (BasicStrategy.cpp is out of scope, and the reader already uses
   the rules-aware overload).
4. **The split-ace case drives the real engine, not a hand-built record.** Deal A,A vs 6 -> `game.split()`
   -> `test_support::tickFrame(game)` (RoundEngine gives each ace its one permitted card and auto-finishes
   it) -> `game.stand()` on hand 0, soft 17 vs 6. The record read back carries `isSplit = true, forcedAction
   = true`. The split play's own record is NOT flagged -- `logStrategyDeviation('P')` at `src/Game.cpp:1902`
   fires before `setSplit(true, ...)` at `:1914`/`:1926`, and that record carries `wasPair`/`pairValue`.
   `isSplit` means "this play was made ON a hand produced by a split", which is the meaning the name
   carries and the meaning D3c's wording rule needs.

## Still red / carried over

- Nothing in this item is red: all four RED postchecks are green (PC1 `grep -q forcedAction include/GameRecord.hpp`,
  PC2 `-R "Record:split:"` reports 100% tests passed, PC3 the fixture exists, PC4 the `SCHEMA:` line --
  that one is checked AFTER the harness appends this fragment into root `RESULT.md`; I never wrote root
  `RESULT.md`).
- The command the operator should run for the suite verdict (this round's own run, exit 0):
  `ctest --test-dir build -j12 --output=none > /tmp/tf.log 2>&1; grep -c 'Test *#' /tmp/tf.log; grep -c 'Passed' /tmp/tf.log`
  -> 741 / 741. A full-suite leg does not fit the tool's 30s wall (test #637 is the 1,000,000-hand
  benchmark, "Bench, not gate"), so it was run in the background and only the verdict lines were read.
- Carry over: D3c (ORDER 11) should read `rec.forcedAction` / `rec.isSplit` in `forcedActionSkipped`
  instead of re-deriving from `Hand`. `src/StatsDashboard.cpp:845-855` still fills the nine fields only --
  the two new ones keep their struct defaults there, which is correct for this item and byte-identical
  after it.
- `git status` is left dirty on purpose: `M CMakeLists.txt`, `M include/GameRecord.hpp`, `M include/Serialization.hpp`,
  `M src/Game.cpp`, `?? tests/test_game_record_roundtrip.cpp`, `?? tests/fixtures/record_pre_split.json`.
  Nothing was committed; the driver commits a round it has measured.
