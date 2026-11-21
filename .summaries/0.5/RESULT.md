# RESULT — B5b repair chunk (HUD.cpp compile break)

## What this chunk changed

One file, one defect: `src/HUD.cpp` — the B5b mask edits inside `HUD::update()` left
three statements malformed, which cascaded into 31 compile errors because `update()`
never closed (`error: expected '}' at end of input` at line 911, then every later
`HUD::` member function reported as "a function-definition is not allowed here").

- `src/HUD.cpp:293` — restored the closing `}` of the `if (m_stdDevBox)` block. The
  blanked-value ternary itself was fine; only the brace was eaten, so `if (m_longWinBox)`
  parsed as a statement inside that block.
- `src/HUD.cpp:297` — completed the truncated `m_longWinBox->setValue(...)` ternary: the
  `hudState.longestWinningStreak > 0` condition had no true-branch, so `?:` had a
  `std::string` on one side and a `bool` on the other (`error: operands to '?:' have
  different types`). Restored to the pre-existing shape — `std::to_string(hudState.longestWinningStreak)`
  when the streak is positive, `"-"` otherwise — with the B5b `!showAnalytics ? std::string()`
  outer branch kept.
- `src/HUD.cpp:301` — the same truncation and same fix for `m_longLossBox` /
  `hudState.longestLosingStreak`.

No other file was touched by this chunk. `src/GameRenderer.cpp` untouched; no new
render path; `StatBox` still has no `setVisible` — "hidden" remains blanked value text
with the title intact, so the layout does not move.

## Measured, before and after

- `git rev-parse --short HEAD` → `c509676` (matches the planner's measurement).
- Before this chunk: the gate `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure`
  failed at compile — `Blackjack2` and `Blackjack2Tests` both died on `src/HUD.cpp.o`,
  so **0 tests ran**.
- After: `ctest --test-dir build -j8 --output-on-failure` → `100% tests passed, 0 tests failed out of 553`.
  Test count is unchanged at **553**, i.e. at the tree's number and above the 508 floor.
- Exact command run and its exit code:
  `cmake --build build -j8 > /tmp/b.log 2>&1; tail -20 /tmp/b.log` → build reached
  `[100%] Linking CXX executable Blackjack2Tests`, exit 0.
  `ctest --test-dir build -j8 --output-on-failure > /tmp/t.log 2>&1; grep -E 'Failed|tests passed|FAILED' /tmp/t.log`
  → `100% tests passed, 0 tests failed out of 553`, `EXIT=0`.
- `/tmp/t.log` contains 0 occurrences of `Corrupt profile`, and the developer's real
  profile is untouched: `md5sum ~/.local/share/blackjack/saves/player_profile.json` →
  `ac722a6ae5db5ebbde28fac94239fb09`, identical to the planner's measurement.

## Still red / deliberately not done by this chunk

Plainly stated, so the next round does not have to rediscover it:

- `tests/test_drill_scorer.cpp` and `tests/test_practice_drill.cpp` exist on disk but are
  **not registered in `CMakeLists.txt`** (`grep -n 'drill' CMakeLists.txt` → no match; the
  test source list is explicit, not a glob). They are therefore not compiled and contribute
  nothing to the 553 — they are not coverage. Registering both TUs, and adding
  `src/DrillScorer.cpp` to the `Blackjack2` and `Blackjack2Tests` source lists, is still open.
  The command the operator should run to see that gap: `grep -n 'drill' CMakeLists.txt`.
- `.summaries/0.5/NEXT_STEPS.md` and `.summaries/0.4/IDEAS.md` were not edited by this chunk
  (doc strike-through for B5b and marking `#8` Built are still owed).
- `git status --porcelain` is not empty at the end — it is left dirty on purpose. This chunk
  ran no git command; the dirty tree is the evidence of the edit, and the DRIVER commits a
  round it has measured.

## The two open decisions (recorded here as the standing brief requires)

1. **Undefined correlation.** `DrillScorer` returns a struct carrying `correlation` **plus**
   a named `correlationDefined` flag. An all-bets-identical series returns
   `correlation = 0.0` with `correlationDefined == false` — never NaN, never 1.0. A 1.0 would
   tell a flat bettor they bet the count perfectly, which is the exact lie the drill exists
   to prevent.
2. **The mask's group names**, as shipped in `include/HUDState.hpp` (`enum class FieldGroup`,
   `hudmask::hasGroup`, `HUDState::visibleFields` defaulting to `hudmask::allGroups()`):
   `Money` (bankroll, currentBet, playerBankrolls, side-bet fields, kellyFraction),
   `Count` (runningCount, trueCount, trueCountHighlighted, countingStyleName, countingBoxLabel),
   `Cards` (cardsRemaining, decksRemaining, currentShoe, currentShoeId),
   `Advisor` (basicStrategyHint, advisorFeedback),
   `Analytics` (shoeAnalytics, sessionAnalytics, analyticsStdDev, longestWinningStreak,
   longestLosingStreak, edgePercent, bankrollSeries, edgeSeries),
   `Streak` (streak, streakIsWin), `Overlays` (playerSummaries, summaryTimer,
   pendingAchievementName, achievementToastTimer). The group is the only unit a caller can
   address — no single-field bits are exposed. A later round extends the mask by adding to
   these names, not by inventing fields.

---

# B5b — the build round (fixing the gate failure at `e2e1949`)

**Opening measurements (re-measured, not copied from the planner):** `git rev-parse --short HEAD` =
`e2e1949` (matches the planner). The developer's real profile md5 before and after the whole round:
`ac722a6ae5db5ebbde28fac94239fb09` — **unchanged**. The suite could **not run** at the round's start:
`cmake --build build -j8` failed with 102 `error:` lines and 0 tests ran, so no `-N` count was readable
then (the planner measured 553 at `e2e1949`; the existing `build/` dir had the two new TUs already
registered, which is why the first readable count after the header fixes was 575).

**Test count before → after:** the gate command (`cmake --build build -j8 && ctest --test-dir build
-j8 --output-on-failure`) failed at **0 tests run** (build red) → **576/576 green**, exit 0. The
planner's floor of 508 and its measured 553 are both exceeded (576 > 553 > 508); the suite never went
below the count the round started at.

## What was red, and what fixed it

The gate failure was a **build** failure, not a test failure: 102 compiler errors across four files.
Each fix is one defect, named by function:

1. **`include/HUDState.hpp` — `applyFieldMask` declared before the struct it takes.** The forward
   declaration sat above `struct HUDState`, so `HUDState&` named an undeclared type and every TU
   including the header cascaded (the `Constants.hpp:155 std::size_t` errors were the same cascade:
   `Constants.hpp` has no includes of its own and was reached through the broken header). Fix: keep
   the `fieldMask`/`allFieldsMask` forward declarations (the in-class default for `visibleFields`
   needs `allFieldsMask` declared first) and **drop the `applyFieldMask` declaration from above the
   struct** — it is defined below it, where the type exists. Verified with a one-line TU
   (`g++ -fsyntax-only -include HUDState.hpp`) before touching anything else.
2. **`include/DrillScorer.hpp` — the `DrillType` enum got mangled.** The `using practice::CountScale;`
   / `using practice::countScaleLabel;` declarations were spliced **inside** the `enum class DrillType`
   body, so `BetToEdge` was never an enumerator and `CountScale` was never introduced. Fix: close the
   enum with its three enumerators (`RunningCount, TrueCount, BetToEdge`) and put the two using-declarations
   after it.
3. **`include/DrillScorer.hpp` — a second `countScaleLabel`.** The module declared
   `using practice::countScaleLabel;` **and** defined its own `inline std::string countScaleLabel(CountScale)`
   — "conflicts with a previous declaration". Fix: **delete the duplicate definition**; the label lives in
   `include/PracticeChooser.hpp` (the module that owns strings, rule 7) and the using-declaration makes
   `drill::countScaleLabel` and `practice::countScaleLabel` the same function, so the screen and the test
   cannot drift apart.
4. **`include/DrillScorer.hpp` — include order.** `Constants.hpp` carries no includes of its own, so
   `std::size_t` in its history caps needs `<cstddef>` first. The app's convention (see `src/HUD.cpp`) is
   std headers before project headers; the drill header had them after. Fix: move the std block above the
   project block.
5. **`src/DrillScorer.cpp` — `Constants::GameConfig`.** `GameConfig` is a **sibling** of `Constants` in
   `include/Constants.hpp` (`Constants` closes at `} // namespace Constants`, `GameConfig` opens after it);
   `src/Player.cpp` spells it `GameConfig::STARTING_BANKROLL`. Fix: same spelling in the drill, and in the
   two test TUs that used the nested spelling.
6. **`tests/test_drill_scorer.cpp` / `tests/test_practice_drill.cpp` — chained comparisons inside
   `CHECK`/`REQUIRE`.** Catch2's `catch_decomposer.hpp` static_asserts on `a < b && c < d` and on
   `x == true || x == false`. Fix: parenthesise the compound condition (one operand), with a comment
   naming why.
7. **`tests/test_practice_drill.cpp` — `PracticeTool`'s reference member.** `InputHandler& input;`
   initialised from `game` in the ctor-init list cannot bind (the ctor takes `Game&`, and the member order
   made the declaration come after its use). Fix: `input` is a **value** member declared before the ctor,
   constructed in place from the `Game` — the test still reaches the real production entry
   (`InputHandler::openPracticeToolForTest`).
8. **`src/DrillScorer.cpp` — `placeWager`'s clamp order.** The test's contract is that a stack thinner
   than the table minimum still bets the minimum (the drill must always be able to place something; its
   stack is not a career resource that can be exhausted). The old code raised to the minimum first, then
   clamped to the stack, so a 5-chip stack bet 0. Fix: clamp to `MAXIMUM_BET`, then to the stack, then
   re-raise to `MINIMUM_BET` as the floor of the whole thing.
9. **`src/DrillScorer.cpp` — `reset()` leaked `drillBest`.** The test is named "drillBest is per drill
   type and never leaks across a reset"; `reset()` cleared the series but not `best_`, so a previous run's
   1.0 read back as this run's best. Fix: `best_.fill(0.0)` in `reset()`. A session-wide best across
   drills would need a separate accessor — deliberately **not** built this round (rule 6).
10. **`src/InputHandler.cpp` — the gate was never restored.** TASK step 5 requires the practice session's
    `setPersistsProgress(false)` be **restored in `InputHandler::returnToMainMenu`**; nothing did it, so
    `CHECK(game.persistsProgress())` after Escape was red. Fix: `returnToMainMenu` re-opens the gate
    (`game.setPersistsProgress(true)`) after `persistOnExit()` has already run, so the practice run's own
    exit write is still suppressed and only the NEXT session re-opens. Checked against the other users of
    the gate: `DecisionFork.cpp` and `ShoeImport.cpp` set it through their own paths, never through this
    one, and `SessionLifecycle::beginExclusiveSession()` still restores it for every table-building entry —
    `tests/test_persists_progress.cpp`, `tests/test_replay_fork_mode.cpp` and `tests/test_shoe_import.cpp`
    stayed green.
11. **`tests/test_practice_drill.cpp` — the read-out was never populated.** `CHECK(game.hudStateForTest().bankroll
    == careerBankroll)` compared a never-refreshed `HUDState` (0) against the seat's number. Fix: call
    `game.updateHUDStateForTest()` first — the same shape the mask case in the same file already uses —
    and additionally assert `visibleFields == allFieldsMask()` on the Game's own state, i.e. that the mask
    is a property of the drill's display copy, never of the Game's.
12. **The A5 named reset case was owed and is now shipped** — `TEST_CASE("State field reset visibleFields",
    "[state][reset][A5]")` in `tests/test_state_resets.cpp`, classified like the `graphView` case (written
    by one path, cleared on session entry), naming its writer (`Game::updateHUDState` and its six `sync*`
    writers never assign the field; only a drill's display copy does) and its clear path
    (`SessionLifecycle::beginExclusiveSession`, the same site that names `graphView`), driven through a real
    `Game` under `test_support::IsolatedHome`. This is the 576th test.
13. **The drill's read-outs follow B5a's precedent** — `InputHandler::practiceDrillBankrollForTest` /
    `practiceDrillRoundsForTest` / `practiceDrillCountForTest` declared in `include/InputHandler.hpp` and
    defined in `src/InputHandler.cpp` over the one module-scope accessor `drill::liveDrill()`. `include/Game.hpp`
    grew nothing; `include/StrategyTrainer.hpp` is untouched.

## The two open decisions, answered

**(a) undefined correlation.** `DrillScorer::score()` returns a `drill::Score` carrying `correlation`
**plus** a named `correlationDefined` flag. An all-bets-identical series (zero variance, Pearson
denominator 0) returns **`correlation = 0.0` with `correlationDefined == false`** — never NaN (it reaches
a chart and a string), never 1.0 (a 1.0 tells a flat bettor they bet the count perfectly, the exact lie
this drill exists to prevent). Asserted by name: `TEST_CASE("DrillScorer: flat bets make correlation
undefined -- 0.0 with correlationDefined false, never 1.0", "[DrillScorer][B5b]")` (Test #556, green).

**(b) the mask's group names, shipped verbatim** in `include/HUDState.hpp` (`enum class FieldGroup` +
`std::uint32_t visibleFields` defaulting to all-visible + pure header-only `applyFieldMask`):
**Money** (bankroll, currentBet, playerBankrolls, hasSideBet/sideBetKind/sideBetWager/sideBetPayout,
kellyFraction) · **Count** (runningCount, trueCount, trueCountHighlighted, countingStyleName,
countingBoxLabel) · **Cards** (cardsRemaining, decksRemaining, currentShoe, currentShoeId) ·
**Advisor** (basicStrategyHint, advisorFeedback, isDealerTurn) · **Analytics** (shoeAnalytics,
sessionAnalytics, analyticsStdDev, longestWinningStreak, longestLosingStreak, edgePercent,
bankrollSeries, edgeSeries) · **Streak** (streak, streakIsWin) · **Overlays** (playerSummaries,
summaryTimer, pendingAchievementName, achievementToastTimer). The group is the smallest unit a caller
can address — no single-field bits are exposed, and a mask naming a bit no group owns addresses nothing.
Consumed **only** in `src/HUD.cpp`'s `update()`: a masked box gets an empty value text with its **title
intact**, so the layout does not move; no `StatBox::setVisible`, no second draw path, `src/GameRenderer.cpp`
untouched. `Game::syncCounting` is not gated, so the count stays computed and right with Money/Cards hidden.

## Red-first evidence

The two new TUs were red **before** this round's product-code fixes, with the red output recorded here
(from the round's first `cmake --build build -j8`, 102 `error:` lines, 0 tests run):

```
include/DrillScorer.hpp:55:5: error: expected identifier before ‘using’
include/DrillScorer.hpp:122:38: error: ‘BetToEdge’ is not a member of ‘drill::DrillType’
include/DrillScorer.hpp:142:40: error: ‘std::string drill::countScaleLabel’ conflicts with a previous declaration
src/DrillScorer.cpp:26:32: error: ‘Constants::GameConfig’ has not been declared
include/HUDState.hpp:50:28: error: ‘HUDState’ was not declared in this scope
tests/test_drill_scorer.cpp:338:51: error: ‘Constants::GameConfig’ has not been declared
tests/test_practice_drill.cpp:102:21: error: cannot bind non-const lvalue reference of type ‘InputHandler&’
tests/test_practice_drill.cpp:351:17: error: ‘class InputHandler’ has no member named ‘practiceDrillBankrollForTest’
catch_decomposer.hpp:207:44: error: static assertion failed: chained comparisons are not supported inside assertions
```

After the header fixes the build was green and four **test** cases were red by name, each fixed above
(items 8–12): `DrillScorer: drillBest is per drill type and never leaks across a reset`
(`1.0 == 0.0`), `DrillScorer: the drill wagers through its own stack…` (`1000 == 10`),
`practice drill: the practice bankroll is seeded fresh…` (`0 == 9990`),
`practice drill: the input path reaches the Counting branch…` (`CHECK(game.persistsProgress())` → false).

## Exact commands and exit codes

```
cmake --build build -j8 > /tmp/b.log 2>&1; tail -5 /tmp/b.log; grep -c 'error:' /tmp/b.log   # exit 2, 102 errors (the round's start)
cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure                     # exit 0, 576/576 passed
cmake --build build -j4 > /tmp/b4.log 2>&1                                                   # exit 0, 0 errors
cmake -B /tmp/bj_clean_b5b -S . && cmake --build /tmp/bj_clean_b5b -j8                        # exit 0, 0 errors
ctest --test-dir /tmp/bj_clean_b5b -j8 --output-on-failure                                    # exit 0, 576/576 passed
ctest --test-dir build -N | tail -1                                                           # Total Tests: 576
md5sum ~/.local/share/blackjack/saves/player_profile.json                                     # ac722a6ae5db5ebbde28fac94239fb09 (unchanged)
grep -rn "practice" tests/test_practice_drill.cpp | grep -qi "identical"                      # exit 0
grep -q tests/test_drill_scorer CMakeLists.txt && grep -q tests/test_practice_drill CMakeLists.txt  # exit 0
grep -rn 'Drill these' src include tools                                                      # no matches (the seam stays unbuilt)
```

No `Corrupt profile … relocated` appears in either run log. `tests/test_practice_chooser.cpp` is green
by name (7 cases) — choosing Counting still leaves `sessionActiveForTest() == false` and
`remainingCardsForTest() == 0` on the trainer's own deck, so the drill's shoe lives in the drill module.

## Deliberately NOT built (recorded, not skipped)

- **`drillBest` persistence (rule 6):** no profile field was added — `include/Serialization.hpp` and
  `src/PlayerProfile.cpp` are off-limits. `drillBest` stays in-memory in the pure drill module, per drill
  type, out of `PlayerStats`/`longHistory`/the Progress tab/achievements. The first round that persists it
  owes the schema round-trip test.
- **The three counting sub-drills** ship as **one** bet-to-edge drill with the mask built general; the
  group names above are the extension point.
- **The "Drill these" button:** needs B1's leak-report seam; a postcheck asserts the string is absent, and
  it is (verified above).
- **The drill screen's named `Layout overlap` case:** drawn-rect assertions need geometry accessors, which
  need `include/StrategyTrainer.hpp` in scope — owed to the round that widens it.
- **`AppMode` stays at 15 enumerators** — the counting branch is a state inside the tool (A9 #10).

## Still red / notes

- Nothing is red: the gate command exits 0 at 576/576, and the clean-directory build/test exits 0.
- The tree is left **dirty** on disk as the round's evidence (the driver commits a round it has measured;
  this round ran no git mutation). Files this round wrote: `include/HUDState.hpp`, `include/DrillScorer.hpp`,
  `src/DrillScorer.cpp`, `include/InputHandler.hpp`, `src/InputHandler.cpp`, `tests/test_drill_scorer.cpp`,
  `tests/test_practice_drill.cpp`, `tests/test_state_resets.cpp`, `.summaries/0.5/NEXT_STEPS.md`,
  `.summaries/0.4/IDEAS.md`, this file.
- Pre-existing junk on disk that this round did **not** touch and is not its doing: `r.cpp`, `s.cpp`, `u.cpp`,
  `v.cpp`, `tests/test_practice_drill.cpp.bak`.
- Commit message the driver should use: `feat(B5b): Practice Tool counting branch -- HUDState field groups,
  DrillScorer, practice bankroll, byte-identical profile for both branches`.
---

# B6a — repair chunk at `bd491e9` (the gate failure: `Challenge.hpp:189` duplicate `margin`)

## Opening report (measured, before any edit)

- `git rev-parse --short HEAD` -> `bd491e9` (unchanged by this chunk: no git mutation).
- `ctest --test-dir build -N | tail -1` -> **Total Tests: 561** at the start of this chunk. The
  block's measured baseline was **553** at `bd491e9`; the postcheck floor is **508**. This chunk
  neither started at 553 nor finished below its own start: it started at 561 (a prior B6a chunk had
  already registered the two test TUs) and finished at 561.
- The developer's real profile md5 before the suite:
  `efda5539ff4e4a7f3a6dc430c3b84c70  /home/william-ament/Documents/saves/player_profile.json`
  — identical after the suite. Nothing in this chunk writes a real profile; every schema test uses
  `test_support::IsolatedHome` / `test_support::temp_path`.
- The three A9 answers, as given, verbatim, not re-opened:
  - **#7** challenges do **NOT** pay out; cosmetic-only for v1, so **no economy enters scope and no
    reward field exists in the challenge module**.
  - **#8** constraint shoes **DO** feed the career aggregates and the Progress tab, **TAGGED** —
    hiding them makes career history silently incomplete; the tag keeps the charts honest (the
    alternative needs a filter on every chart).
  - **#9** exactly **ONE** challenge active at a time, so there is no choose-of-three screen.
- The pure module's shape: `Challenge` = a static table of `ChallengeDef` (Kind/Scope/target, no
  such field for an economy), a `Constraint` that is a `GameRules` **value** plus a `FieldMask` of
  which existing fields it overlays (`GameRules` is never widened), `completable()` as the
  (constraint, predicate) pair validator, and a predicate + `margin()` over the same
  `AchievementManager::HandEvent` the achievements consume. `ChallengeManager` mirrors
  `AchievementManager` (constructor-style table, per-shoe `ShoeAttempt`, a boundary hook that
  resolves then resets) and adds the one thing a challenge needs: `rulesForShoe()`, a COPY with
  only the flagged fields overlaid. The red test this chunk was handed: the gate command, whose
  extract was `include/Challenge.hpp:189:16: error: 'static int Challenge::margin(int, const
  ShoeAttempt&, const RecordFacts&, int)' cannot be overloaded with '...'` and five
  `Error 1` object files.

## What this chunk changed (file:line)

1. `include/Challenge.hpp:189` — **the gate failure itself.** `margin(...)` was declared twice
   (line 175 and line 189, the second copy carrying a duplicated doc comment). Deleted the second
   declaration; one declaration of `margin` remains (`include/Challenge.hpp:175`). Verified with
   `grep -n 'margin' include/Challenge.hpp` -> one declaration.
2. `include/Challenge.hpp:27` — added `#include "GameRecord.hpp"` (read-only include) so the
   boundary can name a booked `ShoeRecord`; `include/Challenge.hpp:190` — declared
   `static RecordFacts factsFromRecord(const ShoeRecord&)`, the one mapping from a booked record to
   the facts a predicate reads, so the mapping is not duplicated by callers.
3. `tests/test_challenge.cpp:155-156` — `const ShoeRecord short = ...` renamed
   `shortShoe`: `short` is a reserved word, so the TU did not compile
   (`error: expected unqualified-id before '=' token`).
4. `tests/test_challenge.cpp:226` — `Challenge::completable(0u, off)` ->
   `Challenge::completable(FieldMask{}, off)`: `FieldMask` is a scoped enum, so an `unsigned int`
   is not an implicit conversion (`error: invalid conversion from 'unsigned int' to 'FieldMask'`).
5. `src/Challenge.cpp` (new, 290 lines) — the table (ids 0-3, append-only, ASCII names/descriptions),
   `table()`/`find()`, `requiredAffordance()`, both `completable()` overloads, `predicateUnit()`,
   `recordRequirement()`, `factsFromRecord()` (reads a booked record's hands through `Hand`, the
   only place a natural/bust is decided), `predicate()`, `margin()`, `feed()`, `resetPerShoe()`.
   The table deliberately contains two un-completable pairs — id 1 (a predicate that needs
   surrender under `surrenderType = None`) and id 3 (a second split under `maxSplitHands` 2) — so
   the validation case has a real pair to reject rather than a hypothetical one.
6. `src/ChallengeManager.cpp` (new, 200 lines) — `arm()` (refuses an unknown id and a def that
   fails `completable()`), `disarm()`, `active()`, `rulesForShoe()` (copy + flagged-field overlay
   only), `recordHand()` x2 (accumulators only), `onShoeBooked()` (the ONLY place a streak moves;
   `isContinuation` -> `NotShoe`, moves nothing; `byHowMuch` from `Challenge::margin` over
   `RecordFacts` built from the record, so it survives the `resetPerShoe()` that follows),
   `met/currentStreak/bestStreak`, `persistProgressTo/loadProgressFrom/markMet/loadMetIds`.
7. `CMakeLists.txt:121-122` and `CMakeLists.txt:183-184` — `src/Challenge.cpp` and
   `src/ChallengeManager.cpp` appended to the `Blackjack2` and `Blackjack2Tests` production lists
   (after `src/DecisionFork.cpp` in each). `CMakeLists.txt:253-254` — the two test TUs were already
   registered by the prior chunk; verified present, not re-added.

Files already in scope that this chunk did NOT need to change (verified present and correct, so
left untouched): `include/GameRecord.hpp:226-227` (`underConstraint`/`constraintId`, additive
comment), `include/Serialization.hpp:188-189` write / `:229-230` read with `j.value(..., default)`,
`include/Serialization.hpp:257-266` (`ChallengeProgress` to/from json), `:423-424` write / `:482-483`
read with `jsonOrArray`, `include/PlayerProfile.hpp:66-67` (`challengesMetIds`, `challengeProgress`).

## Measured, before and after

- Test count **before**: 561 registered. **After**: 561 registered.
- Build: `cmake --build build -j8 > /tmp/b.log 2>&1; grep -E 'error:|Error [0-9]' /tmp/b.log` ->
  no matches, exit 0.
- Suite: `ctest --test-dir build -j8 --output-on-failure > /tmp/t.log 2>&1; grep -E 'Failed|tests
  passed' /tmp/t.log` -> `100% tests passed, 0 tests failed out of 561`, **exit code 0**.
- The gate command itself, `cmake --build build -j8 && ctest --test-dir build -j8
  --output-on-failure` -> exit code **0**.
- Clean configure (an incremental build hides a non-compiling header):
  `cmake -B /tmp/bj_clean_b6a -S . && cmake --build /tmp/bj_clean_b6a -j8` ->
  `/tmp/c2.log` has 0 error lines and 4 `Built target` lines.
- `ctest --test-dir build -R 'Challenge'` -> `100% tests passed, 0 tests failed out of 7` (the four
  named cases plus the schema/feed/streak-survives-reload cases).
- Guardrails measured: `grep -in 'payout|reward|currency|coins' include/Challenge.hpp
  include/ChallengeManager.hpp` -> no matches (so A9 #7 holds in comments too).
  `git diff --quiet -- include/Achievement.hpp src/Achievement.cpp tests/test_achievements.cpp
  include/GameRules.hpp` -> clean, so the twelve achievement definitions/ids/feed/persistence are
  byte-identical and `GameRules` is not widened. `ctest -R 'AchievementManager defines all 12'` ->
  `100% tests passed, 0 tests failed out of 1`, untouched.
- `git status --short` shows only the ten scope files (`CMakeLists.txt`,
  `include/GameRecord.hpp`, `include/PlayerProfile.hpp`, `include/Serialization.hpp`, and the six
  new `Challenge*` / `test_challenge*` files) plus the `.summaries/0.5/*` bookkeeping files this
  chunk writes by definition. The tree is left dirty — that is the evidence; no git mutation.

## The four non-vacuity breaks (each red, then restored)

Each break was applied to the file, rebuilt, and measured with
`ctest --test-dir build -R Challenge --output-on-failure`; the file was restored immediately after.

1. **Return the base rules by reference-effect** — `src/ChallengeManager.cpp:58`
   `const Constraint& c = def->constraint;` -> `const Constraint c;` (the constraint becomes a
   label that is never applied): `86% tests passed, 1 tests failed out of 7`, red on
   `ChallengeManager: rulesForShoe returns a COPY with the constraint applied and the base rules
   unchanged`.
2. **Advance the streak on a miss** — `++progress->current;` -> `progress->current = 0;` in the
   Met branch: `57% tests passed, 3 tests failed out of 7`, red on
   `onShoeBooked returns MET / MISSED(byHowMuch) exactly...`, `Challenge streak: a continuation
   shoe advances nothing and breaks nothing`, `Challenge streak: a mid-run streak survives a
   save/reload`.
3. **Let a continuation advance** — `if (armed_ < 0 || shoe.isContinuation)` -> `if (armed_ < 0)`:  
   `86% tests passed, 1 tests failed out of 7`, red on
   `Challenge streak: a continuation shoe advances nothing and breaks nothing`.
4. **Drop the pair validation** — `arm()`'s `if (!Challenge::completable(*def)) return false;` removed:
   `86% tests passed, 1 tests failed out of 7`, red on
   `ChallengeManager: an un-completable (constraint, predicate) pair is rejected at construction`.
- Restored: `100% tests passed, 0 tests failed out of 7`.

## Red-first evidence (this chunk's red, before the fix)

The module was already partly written when this chunk opened, so this chunk's red is a compile
break rather than missing headers (the missing-header red belongs to the earlier B6a chunk and is
recorded there). The red this chunk was handed, verbatim from the gate extract:

```
include/Challenge.hpp:189:16: error: 'static int Challenge::margin(int, const ShoeAttempt&, const RecordFacts&, int)'
  cannot be overloaded with 'static int Challenge::margin(int, const ShoeAttempt&, const RecordFacts&, int)'
gmake[2]: *** [.../build.make:202: CMakeFiles/Blackjack2.dir/src/Player.cpp.o] Error 1
gmake[2]: *** [.../build.make:76: CMakeFiles/Blackjack2.dir/main.cpp.o] Error 1
... five more object files, then gmake: *** [Makefile:101: all] Error 2
```

The two further reds found by re-running the build after that fix, in order:
`tests/test_challenge.cpp:155:28: error: expected unqualified-id before '=' token` (the reserved
word `short`) and `tests/test_challenge.cpp:226:34: error: invalid conversion from 'unsigned int'
to 'FieldMask'`; then, once the TUs compiled, a link red —
`undefined reference to Challenge::table()`, `Challenge::find(int)`,
`Challenge::completable(...)`, `ChallengeManager::arm(int)`, `ChallengeManager::onShoeBooked(...)`,
and the rest of the module — because the two `.cpp` files did not exist yet. All green after.

## Decisions taken (no question was asked — this run is headless)

- **How the boundary gets a booked shoe's facts**: `Challenge::factsFromRecord(const ShoeRecord&)`
  returns a `RecordFacts`, and `onShoeBooked()` is its only caller. Reason: the near-miss must be
  record-derived (milestone 5 / the B26 shape), so the mapping from a record to the facts a
  predicate reads belongs beside the predicate rather than being duplicated by every caller —
  otherwise `predicate()` and `margin()` could be handed facts one caller invented.
- **A natural / a bust read off a booked record**: `HandOutcome` states `won`/`surrendered` and its
  cards, but has no `busted`/`natural` flag, so `factsFromRecord()` reconstructs `Hand(hand.cards)`
  and asks `isBust()`/`isBlackjack()`. Reason: it reuses the project's own value model rather
  than inventing a second definition of "bust" inside the challenge module (rule 2: do not fork a
  definition). `Hand.hpp` is a read-only include; it is not edited.
- **`recordHand` has two overloads** (the one the achievements feed, and one that also takes
  `handsWonThisRound`): the challenge needs a per-round win count that `HandEvent` does not carry,
  and the feeder is the only place that knows both, so the count is passed in rather than
  re-derived from the feed. The one-argument form feeds 0 so an achievement-only feed cannot
  silently invent wins. B6b's feeder calls the two-argument form.
- **Streak state is keyed by id in a `std::vector<ChallengeProgress>`** rather than stored per def:
  only the armed challenge has a live attempt, but a streak a player once reached stays visible,
  and the same shape is what `persistProgressTo`/`loadProgressFrom` round-trips into
  `PlayerProfile::challengeProgress` — so a mid-run streak survives a save/reload without a second
  representation.
- **The table carries two un-completable pairs (ids 1 and 3)** rather than being all-completable:
  the named validation case asserts a real pair is rejected, and `arm(1)`/`arm(3)` refuse it, so
  the validator is exercised against the table instead of only against a hand-built constraint.
- **`NotShoe` also covers "nothing armed"** (`armed_ < 0`): booking a shoe with no challenge armed
  resolves nothing and moves nothing, which is the same contract as a continuation and keeps
  `onShoeBooked()` total rather than throwing or asserting.

## Still red / deliberately not done by this chunk

- B6b owns everything wired: the Achievements-screen second list, the shoe-boundary arming, the
  feeder that feeds **both** evaluators from the one `HandEvent` stream, the toast queue,
  `tools/visual_check/check_challenges.py`, the doc strike marking #7 Built, and the UI sentence
  `Challenges never run inside the Daily`. Nothing in this chunk touches a screen or a feeder, so
  `rulesForShoe()` is currently reached only by tests — that is B6b's, not a gap here.
- The `GameRenderer.cpp` `[=]`-implicit-`this` C++20 deprecation **warnings** in the gate extract
  are warnings, not errors, and `GameRenderer.cpp` is out of scope (Do NOT touch). They are
  pre-existing and unrelated to this chunk; the gate now exits 0 with them still printed.
- No harness command was run (`hetero_phase.py` / `hetero_orch.py`), no `TASK.md` was written, and
  no git mutation was made. The proof the operator should run is the gate command above:
  `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure` -> exit 0, 561/561.
