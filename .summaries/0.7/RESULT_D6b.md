# RESULT: D6b — Counting drill: hide the count behind `C`, reveal on demand, 3 drill-only speeds

REVEAL-CONTRACT: hidden by default; C reveals/hides (named in the footer); no auto-reveal at the shoe's end; speeds Steady 1x = 0.5s, Brisk 2x = 0.25s, Rapid 4x = 0.125s on DRILL_ROUND_SECONDS = 0.5f; F cycles the drill's speed; the 3-second quiz hold is NOT scaled (D6c owns it); NO new GameSpeed value.

## OPEN_DECISIONS (answered BEFORE the code, per the standing brief)

- (a) **The reveal key is `C`, named in the footer.** Operator decision D6b-1. `C` is unbound in
  `InputHandler::processTrainerEvents` (its only repo bindings are `:1443`/`:1981`, other handlers),
  so it is claimed here without taking a control another screen owns. The footer line
  `countingScreenLines()` appends names both `C:` and `F:`, so the control is discoverable on the
  panel and resolvable by name from `--print-layout`.
- (b) **The count does NOT auto-reveal at the shoe's end.** Operator decision D6b-2: it stays hidden
  until the player reveals it. The ONE exception is D6c's quiz reveal after a WRONG answer, which
  D6c owns and which is deliberately NOT built here. The end-of-shoe summary's count line is masked
  (`"End of shoe: the count is hidden - press C to reveal"`) while Penetration / Hands played /
  Practice stack stay verbatim.
- (c) **The 3 speed names and their pacing:** `Steady` (1x, 0.5s), `Brisk` (2x, 0.25s),
  `Rapid` (4x, 0.125s) — multipliers 1/2/4 on `DRILL_ROUND_SECONDS = 0.5f`, exposed through
  `drillRoundSeconds()`. Operator decision D6b-3. A SEPARATE `enum class DrillSpeed`, appended;
  `GameSpeed` gains NO value (`include/Constants.hpp` is unmodified, its last value is still
  `Gamer`, and its `GameTiming` tables key off it).

## The contract, as the code states it

- Hidden (the default) count line: `True Count (Hi-Lo): hidden - press C to reveal` — the scale
  label stays (the shipped C4a case at `tests/test_practice_chooser.cpp:420-452` requires it), the
  digits go, and `(running N)` is gone from the panel entirely.
- Revealed count line: today's line verbatim — `True Count (Hi-Lo): 3   (running 11)`.
- Footer (appended, last line, ASCII): `C: show the count    F: speed Steady (1x)` when hidden,
  `C: hide the count    F: speed Rapid (4x)` when revealed — it names the action the key takes NOW.
- Speeds are isolated in BOTH directions: setting a drill speed never reads or writes
  `game.gameSpeed`; cycling the main speed never moves `drillRoundSeconds()`; entering + leaving
  the drill round-trips the main speed exactly (`cycleGameSpeed()`, `adjustValue()` and the wheel
  scrub are untouched).
- One engine, one RNG: only the ONE cadence comparison in `update()` changes, to
  `drillRoundSeconds()`. The drill's shoe, seats, advisor primitive and practice stack are
  unchanged; `persistsProgress()` remains the ONE profile predicate.
- The 3-second post-answer quiz hold is NOT scaled — D6c reads `drillRoundSeconds()` and applies
  the hold separately. Nothing of that shape is built here.

## Red first (the gate's own words)

`cmake --build build -j2 2>&1 | grep -m3 countRevealed` — 35 hits of the form

```
tests/test_practice_drill.cpp:263:22: error: ‘setCountRevealedForTest’ is not a member of ‘StrategyTrainer’
tests/test_practice_drill.cpp:298:22: error: ‘toggleCountRevealed’ is not a member of ‘StrategyTrainer’
```

`ctest --test-dir build -R "Counting:hide:"` → `No tests were found!!!` (the nine cases cannot
register while the TU does not compile). The printed hidden/revealed line sets are appended below
once the cases run.

## The printed hidden / revealed line sets (step 6: non-vacuity proof)

Captured with `./build/Blackjack2Tests "[CountingHide]" -o stdout | grep COUNTING-HIDE`:

```
COUNTING-HIDE hidden line: Count the cards. Bet the count.
COUNTING-HIDE hidden line: True Count (Hi-Lo): hidden - press C to reveal
COUNTING-HIDE hidden line: Practice stack: 10000   Cards left: 313
COUNTING-HIDE hidden line: You are graded on how closely your wagers tracked the edge, not on whether you won.
COUNTING-HIDE hidden line: Samples: 0   Mean error: 0.000000   Correlation: n/a
COUNTING-HIDE hidden line: Practice never touches your bankroll, your stats, your achievements or a streak.
COUNTING-HIDE hidden line: C: show the count    F: speed Steady (1x) / Brisk (2x) / Rapid (4x)

COUNTING-HIDE revealed line: Count the cards. Bet the count.
COUNTING-HIDE revealed line: True Count (Hi-Lo): 0   (running 0)
COUNTING-HIDE revealed line: Practice stack: 10000   Cards left: 313
COUNTING-HIDE revealed line: You are graded on how closely your wagers tracked the edge, not on whether you won.
COUNTING-HIDE revealed line: Samples: 0   Mean error: 0.000000   Correlation: n/a
COUNTING-HIDE revealed line: Practice never touches your bankroll, your stats, your achievements or a streak.
COUNTING-HIDE revealed line: C: hide the count    F: speed Steady (1x) / Brisk (2x) / Rapid (4x)
```

The two sets differ on exactly the two lines the item owns: the count line and the footer. The
other five lines are byte-identical, which is the point — the count went, the panel did not.

## Non-vacuity (step 8), measured

`include/StrategyTrainer.hpp:243` was flipped to `inline static bool countRevealed_ = true;` and
`ctest --test-dir build -R "Counting:hide:"` went red on the ONE case that names the default:

```
1/9 Test #712: Counting:hide: the count is hidden by default and the emitted lines carry no count ...***Failed
tests/test_practice_drill.cpp:269: FAILED:
  REQUIRE( StrategyTrainer::countRevealed() == false )
with expansion:
  true == false
89% tests passed, 1 tests failed out of 9
```

Restoring `= false` and rebuilding returned `100% tests passed, 0 tests failed out of 9`. That case
reads the state the module starts in BEFORE it sets it (ctest runs each case as its own process via
`catch_discover_tests`, CMakeLists.txt:370), which is what makes the default observable rather than
asserted-by-construction.

## What changed (file:line)

  (line numbers measured after the final build)
- `include/StrategyTrainer.hpp:185-187` — `countRevealed()` / `toggleCountRevealed()` /
  `setCountRevealedForTest(bool)`, declared `static` (the pure line accessor is static).
- `include/StrategyTrainer.hpp:193-197` — `enum class DrillSpeed { Steady = 0, Brisk = 1, Rapid = 2 }`,
  a SEPARATE enum; `GameSpeed` gains nothing.
- `include/StrategyTrainer.hpp:202` — `float drillRoundSeconds() const` declaration.
- `include/StrategyTrainer.hpp:207-209` — `drillSpeed()` / `setDrillSpeed()` / `cycleDrillSpeed(int)`.
- `include/StrategyTrainer.hpp:214` — `static float countingLineYAt(int index, float h)`, the ONE
  line-geometry source.
- `include/StrategyTrainer.hpp:239` — `DrillSpeed drillSpeed_ = DrillSpeed::Steady;`
- `include/StrategyTrainer.hpp:243` — `inline static bool countRevealed_ = false;` (C++17 inline
  member; the tests target is C++20).
- `src/StrategyTrainer.cpp:241` — `update()`'s ONE cadence comparison now reads
  `drillRoundSeconds()` instead of `DRILL_ROUND_SECONDS`. Nothing else in `update()` moved.
- `src/StrategyTrainer.cpp:600-602` — the footer line, appended as the LAST line of every path.
- `src/StrategyTrainer.cpp:613-617` — the shoe-over path masks only the `"End of shoe:"` line when
  hidden; Penetration / Hands played / Practice stack stay verbatim.
- `src/StrategyTrainer.cpp:635-640` — the count line: hidden form keeps the scale label and drops
  every digit; revealed form is today's line verbatim.
- `src/StrategyTrainer.cpp:663-716` — the definitions: `countRevealed()` (`:663`),
  `toggleCountRevealed()` (`:668`), `setCountRevealedForTest(bool)` (`:673`),
  `drillRoundSeconds()` (`:682`), `cycleDrillSpeed(int)` (`:696`),
  `countingLineYAt(int, float)` (`:714`).
- `src/StrategyTrainer.cpp:361` — `draw()` takes the line y from `countingLineYAt(i, h)`; the seat
  bands, the dealer card and the `return` are unchanged.
- `src/InputHandler.cpp:867` and `:910` — both drill arm sites state the hidden default and
  leave the speed at its default.
- `src/InputHandler.cpp:955-956` — `Key::C` → `toggleCountRevealed()`, `Key::F` →
  `cycleDrillSpeed(1)`, in the trainer key switch. `cycleGameSpeed()`, `adjustValue()` and the
  wheel scrub are untouched; `game.gameSpeed` is never read or written from the drill path.
- `include/LayoutDump.hpp:44` — `#include "StrategyTrainer.hpp"` (Game.hpp only forward-declares it).
- `src/StrategyTrainer.cpp:366` — `draw()` takes the line y from `countingLineYAt(i, h)`; the seat
  `count` (index 1) and `reveal` (the last index of the live line set), y from
- `tests/test_practice_drill.cpp:28-30` — the `GameRenderer.hpp` / `LayoutDump.hpp` includes after
  `Game.hpp` (the repo's include-order rule), and `:50` — `using Catch::Approx;` (the convention
  `tests/test_layout_dump.cpp:29` uses).
- `tests/test_practice_drill.cpp:55-110` — the `LayoutRow` / `parseLayout` / `layoutSection` helpers
  (the shape `tests/test_layout_dump.cpp:33-76` builds; that TU's helpers are file-local, so this
  one copies them rather than reaching a header that has none).
- `tests/test_practice_drill.cpp:260-560` — the nine `Counting:hide:` cases (`[CountingHide][D6b]`).
- `tests/test_practice_drill.cpp:822` — the shipped D6a summary case now reveals the count before
- `tests/test_practice_drill.cpp:815` — the shipped D6a summary case now reveals the count before
  asserting `Running`/`True` on the panel. It is not deleted and its penetration / hands / stack
  assertions are unchanged.

## Measured

- Suite before: **805** (the manifest's baseline at HEAD `7509d76`). After: **814** = 805 + the 9 new
  cases; nothing was removed.
- `ctest --test-dir build -N | grep -c 'Test *#'` → `814` (floor 686, gate is the `-R` run, not the
  count).
- `cmake --build build -j4` → exit 0, `0` occurrences of `error:` in the log.
- `ctest --test-dir build -R "Counting:hide:"` → `100% tests passed, 0 tests failed out of 9`,
  **exit code 0**.
- `ctest --test-dir build -j8 --output-on-failure` → `100% tests passed, 0 tests failed out of 814`
  (Total Test Time 238.74 s).
- `grep -q countRevealed include/StrategyTrainer.hpp` → hits the DECLARATIONS at `:185` and `:243`;
  `grep -n '//.*countRevealed'` → no match, so the token is nowhere in a comment. Same for
  `drillSpeed` (`:207`, `:208`, `:239`).
- `include/Constants.hpp` is unmodified (`git status --porcelain` does not list it); `GameSpeed`'s
  last value is still `Gamer`.
- `git status --porcelain` lists only the six scope files plus `.summaries/0.7/RESULT_D6b.md`;
  `.summaries/0.7/LEDGER.md` and `.summaries/0.7/TASK.md` were already dirty from the driver/planner
  and were never opened or written by this round.
- Nothing was committed: the tree is left dirty as the evidence.

## Still red / open

- Nothing is red. The full suite is green at 814/814.
- Deliberately NOT built here (D6c owns them): the quiz reveal after a WRONG answer, and the 3-second
  post-answer hold (which must NOT be scaled by the 1x/2x/4x multiplier).
- One design note: the footer names all three speed tiers rather than the current one, because
  `countingScreenLines()` is `static` (the speed is an instance's own state, asserted through
  `drillRoundSeconds()`); naming the current tier there would need a second copy of the state and
  that would be a second source of truth. The current tier is readable through `drillSpeed()` and
  assertable through `drillRoundSeconds()`, which is what the speed case does.