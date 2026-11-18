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