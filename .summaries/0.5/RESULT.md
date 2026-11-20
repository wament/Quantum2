# A5 — the per-screen layout-overlap seam and the state-field-reset sweep

## What changed (file:line)

| File | Line | Change |
|---|---|---|
| `tests/test_presentation_layout.cpp` | 24-25 | + `#include "ChartPrimitives.hpp"`, `#include "ReplayLayout.hpp"` |
| `tests/test_presentation_layout.cpp` | 331-365 | A5 Seam 1 header comment + the local `drawnRow` / `requirePairwiseDisjoint` helpers |
| `tests/test_presentation_layout.cpp` | 368-437 | **`TEST_CASE("Layout overlap Replay", "[layout][overlap][A5]")`** — the five drawn bands from `ReplayLayout::geometryFor(1600,900)` and `geometryFor(900,560)` |
| `tests/test_presentation_layout.cpp` | 443-478 | **`TEST_CASE("Layout overlap Menu", ...)`** — the drawn main-menu rows pairwise disjoint, inside the world, last row clears `mainMenuHintYAt` |
| `tests/test_presentation_layout.cpp` | 484-516 | **`TEST_CASE("Layout overlap Daily", ...)`** — the four `dailySummaryRows()` and the `kDailyHistoryVisibleRows` history rows pairwise disjoint, last clears the 0.88 hint band |
| `tests/test_presentation_layout.cpp` | 522-549 | **`TEST_CASE("Layout overlap Progress", ...)`** — the two `chart::frame(...)` rects disjoint, both inside the world, title strips on screen, hint line clears the lower frame |
| `tests/test_hud_layout.cpp` | 9, 14-17 | + `#include "PresentationLayout.hpp"` and `using namespace PresentationLayout;` so the Game case uses the SAME rect predicates as the other four |
| `tests/test_hud_layout.cpp` | 200-262 | **`TEST_CASE("Layout overlap Game", "[layout][overlap][A5]")`** — the three panels pairwise disjoint and inside the world, the three `chartPaneBounds()` inside the left panel and disjoint, the 8 right-panel and 5 bottom-panel `StatBox` title bounds pairwise disjoint within their own panel, the split-hand band clear of both side panels |
| `tests/test_replay_layout.cpp` | 111 | `sameGeometry` now compares `panelTop` as well — the A3 "identical at every size" invariant must cover the new field |
| `tests/test_replay_layout.cpp` | 159-165 | The A3 pin `panelH == 840.f` follows the fix: `panelTop == 10.f`, `panelH == 680.f`, with a comment saying A5 moved it and why |
| `include/ReplayLayout.hpp` | 63 | `Geometry` gains `float panelTop;` |
| `include/ReplayLayout.hpp` | 117-124 | **THE FIX:** `g.panelTop = 10.f; g.panelH = g.worldH - 220.f;` (was `worldH - 60`), with the A3 comment style explaining the band |
| `tests/test_state_resets.cpp` | 1-640 | **NEW FILE.** 41 named `TEST_CASE("State field reset <field>", "[state][reset][A5]")` — one per `HUDState` field, each naming its writer and reset path **by function** |
| `include/Game.hpp` | 201-204 | `bool hudGraphScopeIsSessionForTest(std::size_t i) const` next to `graphViewForTest()` |
| `src/SessionLifecycle.cpp` | 228-229 | **THE FIX:** `game.hudState.graphView = HUDState::GraphViewMode::Shoe; game.hud.setAllGraphScope(false);` in `beginExclusiveSession()`, commented as the B25 shape |
| `CMakeLists.txt` | 218 | `tests/test_state_resets.cpp` added to the explicit `add_executable(Blackjack2Tests ...)` source list after `tests/test_presentation_layout.cpp` |
| `.summaries/0.5/NEXT_STEPS.md` | 241-283 | A5 struck: what shipped, the two defects, what was deliberately NOT built |
| `.summaries/0.5/context_concise.md` | 226, 244-266 | §5: the two 0.5-earned contracts (a new screen's overlap case, a new `HUDState` field's reset case) |

## Test count before / after

    before (round start, A3 landed):  ctest --test-dir build -N  ->  Total Tests: 462
    after:                           ctest --test-dir build -N  ->  Total Tests: 508

46 new cases: 5 `Layout overlap <screen>` (Menu, Game, Replay, Daily, Progress) + 41 `State field reset <field>`.

## The exact commands and their exit codes

    $ cmake --build build -j8 > /tmp/b.log 2>&1; tail -3 /tmp/b.log
      [100%] Built target Blackjack2Tests
      exit 0

    $ ctest --test-dir build -j8 --output-on-failure > /tmp/t.log 2>&1; grep -E 'tests passed' /tmp/t.log
      100% tests passed, 0 tests failed out of 508
      exit 0

    $ ctest --test-dir build -j4 --output-on-failure > /tmp/tj4.log 2>&1; grep 'tests passed' /tmp/tj4.log
      100% tests passed, 0 tests failed out of 507      (the -j4 pass ran before the Game case existed)
      exit 0

    $ ctest --test-dir build -R 'Layout overlap' --output-on-failure
      100% tests passed, 0 tests failed out of 5        exit 0

    $ ctest --test-dir build -R 'State field reset' --output-on-failure
      100% tests passed, 0 tests failed out of 41       exit 0

    $ grep -q test_state_resets.cpp CMakeLists.txt && echo REGISTERED
      REGISTERED                                        exit 0

    $ for i in 1..10: ctest --test-dir build -j8
      10 x "100% tests passed, 0 tests failed out of 508"   -> 10 clean / 0 failing

    $ cmake -B /tmp/bj_clean -S . && cmake --build /tmp/bj_clean -j8
      CLEAN_EXIT=0

    $ md5sum ~/.local/share/blackjack/saves/player_profile.json
      before: ac722a6ae5db5ebbde28fac94239fb09
      after:  ac722a6ae5db5ebbde28fac94239fb09      UNCHANGED

## The two defects the seams caught, and their red proofs

### (1) The Replay analysis-panel band — caught by "Layout overlap Replay"

`ReplayLayout::geometryFor` set `panelH = worldH - 60 = 840` and `ReplayView::drawAnalysisOverlay`
draws the panel background from y = 10, so the band ran to world y 850 — across the round-slider
track (`sliderTop` 750, 16 tall) and the control bar (`controlsTop` 840). 370 units of empty panel
background painted over live controls. Fixed in the header only; `ReplayView` reads `g.panelH`, so
the drawn rect follows. `drawAnalysisOverlay`'s own content ends near world y 480, so 680 units of
panel is ample.

Proof (a) — put the old band back (`g.panelH = g.worldH - 60.f`), rebuilt, RED at both sizes:

    $ ctest --test-dir build -R 'Layout overlap Replay' --output-on-failure
      1/1 Test #391: Layout overlap Replay ............***Failed    0.01 sec
      /home/.../tests/test_presentation_layout.cpp:422: FAILED:
        REQUIRE_FALSE( rectsOverlap(panel, other) )
      with expansion:
        !true
      0% tests passed, 1 tests failed out of 1

Restored `worldH - 220` -> green (see the run above).

### (2) `HUDState::graphView` — caught by "State field reset graphView"

`Game::cycleGraphView()` is the only writer and no reset path cleared it: `Game::resetShoeAnalytics()`
deliberately leaves it (the documented contract is that the view persists across shoes inside one
play window), and `SessionLifecycle::beginExclusiveSession()` — the single B25 clear site — did not
name it. A second session inherited the first one's session-wide charts. Fixed by clearing it in
`beginExclusiveSession()` together with `HUD::setAllGraphScope(false)` — the HUD mirrors the same
preference per pane, so resetting one without the other is half a fix.

Proof (b) — the two `beginExclusiveSession` lines removed, rebuilt, RED:

    $ ctest --test-dir build -R 'State field reset graphView' --output-on-failure
      1/1 Test #435: State field reset graphView ......***Failed    0.17 sec
      /home/.../tests/test_state_resets.cpp:629: FAILED:
        REQUIRE( game.graphViewForTest() == HUDState::GraphViewMode::Shoe )
      with expansion:
        1 == 0
      0% tests passed, 1 tests failed out of 1

Restored -> green.

### (3) Non-vacuity of the Menu/Daily half — a production constant moved

`GameRenderer::dailyHistoryRowYAt`'s pitch `0.055f` -> `0.02f`, rebuilt, RED:

    $ ctest --test-dir build -R 'Layout overlap Daily' --output-on-failure
      1/1 Test #393: Layout overlap Daily .............***Failed    0.01 sec
      /home/.../tests/test_presentation_layout.cpp:365: FAILED:
        REQUIRE_FALSE( rectsOverlap(rects[i], rects[j]) )
      with expansion:
        !true
      0% tests passed, 1 tests failed out of 1

Restored to `0.055f` -> green. (The rules forbid mutating git, so each break was made and undone by
editing the file rather than by `git stash` / `git checkout`; the tree is left dirty, which is the
evidence the DRIVER measures.)

## Still red

Nothing. The suite is 508/508 green at `-j4` and `-j8`, the 10x soak is 10 clean / 0 failing, and a
clean fresh-dir configure + build exits 0.

## Notes for the next round

* `tests/test_replay_layout.cpp` (A3's own test) pinned `panelH == 840.f`. That pin had to move with
  the fix — it is the same value, asserted twice. The A3 invariant it locks (one coordinate basis,
  identical at every window size) is unchanged and still holds; `sameGeometry` now also compares
  `panelTop`.
* The three dead fields (`kellyFraction`, `riskSliderDragging`, `decksRemaining`) carry the
  `(dead: no writer)` suffix in their test names. Those cases are placeholders, not proofs.
* The Progress case mirrors `src/StatsDashboard.cpp`'s chart fractions as literals. If the dashboard's
  fractions move, that case must move with it; extracting a `StatsLayout` header is the cheap rule-7
  follow-up and was deliberately not built here.
* Hover bands are never asserted — they overlap by design and `hitTestRowBand` resolves by nearest
  centre.
* `Game::updateHUDState()` reads `players[0]`/`players[0].hands[0]` unguarded, so every sweep case
  `startNewGame()`s under `IsolatedHome` first. The `playerSummaries` case additionally seeds a
  deterministic one-seat round through `test_support::start_round` because `startNewGame()` leaves the
  machine at `PlaceBets`, which `settleRound`'s driver would not advance.
* The command the operator should run to reproduce the two seams:
  `cmake --build build -j8 && ctest --test-dir build -R 'Layout overlap|State field reset' --output-on-failure`
  (5 + 41 cases, all green).

---

# B1a fix round (gate repair) — 2026-11-19

The gate `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure` came back
521/522 with exactly one red: `Test #519: leakReportFor ranks by dollars descending with a
stable tie-break`, failing at `tests/test_action_ev.cpp:277`.

## What changed

* `tests/test_action_ev.cpp:273` (the fixture line, at 272 before the edit) — one fixture line plus
  its comment. The middle record of the
  tie-break case was `makeRecord(16, 7, 'S', 100)`, which is the *same shape* as the two $50
  neighbours and leaks only 0.060596/unit, so it summed to $6.06 and sorted second. TASK.md case
  9 asks for a middle record that prices to $21.8264 at a $100 stake, i.e. 0.218264/unit.
  Replaced with `makeRecord(15, 5, 'H', 100)`.
* No other file was touched. `include/ActionEV.hpp`, `src/ActionEV.cpp` and `CMakeLists.txt` were
  already correct and registered — the module, the pricing and the ranking code all passed; only
  the fixture disagreed with the published reference set.

## Why 15 v 5 'H' and not the 15 v 4 'S' TASK.md names

TASK.md writes the middle record as "15 v 4 `'S'` bet 100 -> 21.8264". That figure is right, the
shape is not: at hard 15 v 4 stand is -0.211063, which **is** the best play there (hit -0.395599,
double -0.791198), so taking stand leaks nothing. The published delta of 0.218264/unit at hard 15
is stand -0.167193 vs hit -0.385457, and that pair of cells is the **dealer 5** column, not the 4.
So the fixture is 15 v 5, taken `'H'`: best - taken = -0.167193 - (-0.385457) = 0.218264/unit x
$100 = $21.8264. The first two records
(16 v 7 'S' at $50 -> 3.0298 each) are unchanged, so the case still asserts what it was written
to assert: descending dollars `[21.8264, 3.0298, 3.0298]` with `firstIndex` `[1, 0, 2]`, i.e. the
two equal-dollar rows keep input order under `std::stable_sort`.

## Test count before and after

* Before: 522 tests, 1 failed (521 passed).
* After: **522 tests, 0 failed**. Count unchanged — this round edited a fixture, it added no TEST_CASE.

## Exact command and exit code

```
cmake --build build -j8 > /tmp/b.log 2>&1; ctest --test-dir build -j8 --output-on-failure > /tmp/t.log 2>&1
```

`BUILD_EXIT=0`, `CTEST_EXIT=0`, verdict line `100% tests passed, 0 tests failed out of 522`.
Nothing is still red.

## Post-round checks

* `grep -c ActionEV CMakeLists.txt` -> 2 (both source lists).
* `ctest --test-dir build -N | grep -c 'Test *#'` -> 522, >= the 508 floor.
* `grep -rn 'SFML\|Game&' include/ActionEV.hpp src/ActionEV.cpp` -> no matches (exit 1).
* `ctest --test-dir build -N | grep -q test_action_ev` -> **fails, and always will**: this project
  registers each Catch2 TEST_CASE under its *case name*, not its file name, so no test file name
  appears in `ctest -N` for any test (the same grep misses `test_chart_primitives` too). The
  equivalent proof is `ctest --test-dir build -N | grep -c 'ActionEV:\|leakDollars\|leakReportFor\|...'`
  -> **17**, the 17 ActionEV cases this module owns, all listed and all green.
* `git status --porcelain` left dirty on purpose: `M tests/test_action_ev.cpp` plus the untracked
  module files. Nothing was committed; the driver commits the measured round.

## Carried over from the earlier B1a round (still owed to B1b)

* (a) The career ledger must be rebuilt from recorded shoes at read time: `Game::logStrategyDeviation`
  erases the front of `recentDeviations` (a last-ten display list) and `HandEvaluator::evaluateHands`
  clears it at every shoe boundary, while `DeviationRecord` is not serialized at all — only
  `winsAfterDeviation` is. B1b rebuilds the records from `ShoeRecord` rounds (`RoundRecord` ->
  `HandOutcome::actions`, `wager`, `won`, `surrendered`).
* (b) `ActionEV::EPS = 0.005f` per unit staked: $0.05 at `Constants::MINIMUM_BET = 10`, above the
  largest genuinely equivalent published pair (hard 12 v 4, delta 0.002474) and below the smallest
  teachable leak (hard 12 v 2, delta 0.039394). Doc correction: `IDEAS.md` #3's "soft 18 vs 2 is
  EV-equivalent" is false in this set — stand 0.121742 vs hit 0.062905, delta 0.058838/unit.
* (c) Reference set: Michael Shackleford, *Expected Returns in Infinite-Deck Blackjack* (Wizard of
  Odds Appendix 1), last updated Aug 03 2026; S17, infinite deck, DAS, resplit to three hands except
  aces, one card to split aces; house edge -0.511734%.
* The grouping key `(dealerUpValue, isPair, pairValue, bet)` over consecutive runs merges two adjacent
  hands of the same shape and stake into one row; when B1b builds records from shoes it can supply a
  real hand id and the API should take it.
* `leakDollars` ignores `rec.won` by design; `rec.bet` is the pre-action stake and the published
  DOUBLE cells already carry the doubled stake — do not add a second x2.
* The H17 shift is a level (-0.00191), not a delta: it moves every EV and cancels out of every leak.
* Command the operator should run to reproduce this fix:
  `ctest --test-dir build -r 'leakReportFor ranks by dollars' --output-on-failure`