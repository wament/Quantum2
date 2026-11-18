# TASK: A5 — build the per-screen layout-overlap seam and the state-field-reset sweep (tests only, plus the two defects they catch)

## Files in scope
- `tests/test_hud_layout.cpp`
- `tests/test_presentation_layout.cpp`
- `tests/test_state_resets.cpp`
- `CMakeLists.txt`
- `include/ReplayLayout.hpp`
- `src/SessionLifecycle.cpp`
- `include/Game.hpp`
- `.summaries/0.5/NEXT_STEPS.md`
- `.summaries/0.5/context_concise.md`

## Read first
- `tests/test_presentation_layout.cpp` lines 1-56, 120-180 — the seam shape to extend: `worldSizes()`, `textRect`/`footerRect` helpers, and the two existing U3 no-overlap cases
- `include/PresentationLayout.hpp` lines 194-343 — `ListLayout`, `achievementListLayout`, `gameRulesLayout`, and the shared predicates `rectsOverlap` / `rectInside` / `rowRect` the new cases must use
- `include/GameRenderer.hpp` lines 18-60, 100-160 — `mainMenuItems()`/`mainMenuRowYAt`/`mainMenuHintYAt`, `dailySummaryRows()`/`dailySummaryRowYAt`, `kDailyHistoryVisibleRows`/`dailyHistoryRowYAt` (the Menu + Daily geometry, read-only)
- `include/ReplayLayout.hpp` lines 1-122 (whole) — `Geometry` + `geometryFor`: the Replay rects the overlap case asserts, and the file the panel-band fix goes in
- `src/ReplayView.cpp` lines 120-145, 283-300, 480-500 — the three sites that CONSUME `panelH` / `scrollTrackH` / `sliderBounds`; read only, this file is not writable
- `include/ChartPrimitives.hpp` lines 20-70 — `chart::Frame` + `chart::frame()`, the Progress-tab rects (read only)
- `src/StatsDashboard.cpp` lines 485-500, 550-565 — the two `chart::frame(...)` fraction calls and the hint line at `h - 24.f` that the Progress overlap case mirrors
- `include/HUD.hpp` lines 60-135 — `leftPanelBounds`/`rightPanelBounds`/`bottomPanelBounds`, `chartPaneBounds`, `graphScopeIsSessionForTest`, `setAllGraphScope`
- `include/HUDState.hpp` lines 1-101 (whole) — the 41 fields the reset sweep enumerates, with their defaults and their documented reset contract
- `src/Game.cpp` lines 575-600, 826-965 — `cycleGraphView()` (the only writer of `graphView`), `resetShoeAnalytics()`, and `updateHUDState()` + the six `sync*` writers
- `src/RoundEngine.cpp` lines 1-35 — the timer ticks and the `pendingAchievementName` clear (the reset paths for the timer/toast fields)
- `src/HandEvaluator.cpp` lines 230-262 — `playerSummaries` / `summaryTimer` write-and-clear path
- `src/SessionLifecycle.cpp` lines 195-240 — `beginExclusiveSession()` (the single B25 clear site) and the head of `startNewGame()`; the `graphView` reset goes here
- `include/Game.hpp` lines 130-210, 440-460, 655-690 — the `*ForTest()` accessor block (incl. `graphViewForTest`, `hudStateForTest`), the friend list, `startNewGame()`/`resetShoeAnalytics()` declarations
- `tests/test_support.hpp` lines 145-180 — `test_support::IsolatedHome` (B17), required by any test that drives a real `Game`
- `tests/test_hud_layout.cpp` lines 1-58, 148-192 — the font helper and the existing panel/pane cases the Game overlap case extends
- `CMakeLists.txt` lines 139-235 — the explicit test source list (no glob); `tests/test_state_resets.cpp` must be added there
- `.summaries/0.5/NEXT_STEPS.md` lines 241-260 — the A5 section to strike
- `.summaries/0.5/context_concise.md` lines 196-240 — §5 rules 5/7/8 + the two 0.4-earned rules the seams encode
- Read NOTHING outside this list. Never open `.summaries/0.4/CONTEXT.md`, `.summaries/0.4/IDEAS.md`, `.summaries/0.4/LEDGER.md`, `.summaries/0.4/first_handoff.md` (forbidden reads), and never read `context_concise.md` whole.

## Do exactly
1. **Write the failing tests FIRST and confirm they are red.** Two named cases, nothing else:
   - `TEST_CASE("Layout overlap Replay", "[layout][overlap][A5]")` in `tests/test_presentation_layout.cpp`. Build the PLAYING-screen rects from `ReplayLayout::geometryFor(1600.f, 900.f)` and `geometryFor(900.f, 560.f)`: the analysis panel band `(panelX, 10.f, 260.f, panelH)` (the rect `src/ReplayView.cpp:294-296` draws), the slider track `(sliderLeft, sliderTop, sliderW, sliderH)`, the control bar band `(60.f, controlsTop, barW, 30.f)`, the scroll track `(kListRightX + 8.f, kRowTopStart, 10.f, scrollTrackH)`, and the history row band `(kListLeftX, kRowTopStart, kListRightX - kListLeftX, scrollTrackH)`. Assert every pair is disjoint via `PresentationLayout::rectsOverlap`, at both sizes. **It is red today and the reason is real:** `geometryFor` sets `panelH = worldH - 60.f = 840` and the panel is drawn from y = 10, so its band runs to world y 850 — it crosses the slider track (y 750–766) and the control bar (y 840). Name that in `RESULT.md`.
   - `TEST_CASE("State field reset graphView", "[state][reset][A5]")` in the new `tests/test_state_resets.cpp`. Under `test_support::IsolatedHome`, `Game game(true); game.startNewGame();` then `game.cycleGraphView()` and require `game.graphViewForTest() == HUDState::GraphViewMode::Session` (the write happened), then `game.startNewGame()` again and require it is back to `Shoe`. **Red today:** `Game::cycleGraphView()` (src/Game.cpp:583) is the only writer and no reset path clears it — `resetShoeAnalytics()` deliberately leaves it, and `beginExclusiveSession()` (src/SessionLifecycle.cpp:203-219) does not name it.
   Run `cmake --build build -j8 && ctest --test-dir build -R 'Layout overlap Replay|State field reset' --output-on-failure`, capture both red outputs into `RESULT.md`, and keep them there.
2. **Fix the Replay panel band, in the header only.** In `include/ReplayLayout.hpp::geometryFor`, add `float panelTop;` to `Geometry` (set to `10.f`, the value `src/ReplayView.cpp` hard-codes today) and change `panelH` so the drawn band stops above the slider: `g.panelH = g.worldH - 220.f;` (band 10 → 690, clearing `sliderTop` 750 and `controlsTop` 840). Keep the A3 comment style and say why in a comment. Do NOT edit `src/ReplayView.cpp` — it reads `g.panelH`, so the drawn rect follows the header. `drawAnalysisOverlay`'s content ends near world y 480, so 680 units of panel is ample.
3. **Seam 1, the rest of the screens** — one case per screen, each named exactly `"Layout overlap <screen>"` so the postcheck regex selects them, each looping over **1600x900 AND 900x560**:
   - `"Layout overlap Menu"` (in `test_presentation_layout.cpp`): the drawn main-menu rows from `mainMenuRowYAt(i, worldH)` as `rowRect(cx, y, 500.f, 12.f)` — assert pairwise disjoint, and assert the last row clears `mainMenuHintYAt(worldH)`; assert the whole set lies inside the world.
   - `"Layout overlap Daily"` (same file): the four `dailySummaryRows()` at `dailySummaryRowYAt(i, worldH)` pairwise disjoint and inside the world; and the `kDailyHistoryVisibleRows` history rows at `dailyHistoryRowYAt(i, worldH)` pairwise disjoint, with the last one clearing the hint band at `0.88f * worldH`.
   - `"Layout overlap Progress"` (same file): `chart::frame(world, 0.12f, 0.88f, 0.28f, 0.55f)` vs `chart::frame(world, 0.12f, 0.88f, 0.66f, 0.90f)` disjoint, both inside the world, the top frame's title strip (`top - 26.f`) on screen, and the hint line at `worldH - 24.f` clearing the bottom frame. The fractions are literals in the test mirroring `src/StatsDashboard.cpp:491,557` — say so in a comment; that duplication is deliberate and is the seam's contract.
   - `"Layout overlap Game"` (in `tests/test_hud_layout.cpp`): `HUD hud; hud.initialize(testFont());` then the panel set `{leftPanelBounds, rightPanelBounds, bottomPanelBounds}` pairwise disjoint, each `rectInside` the 1600x900 world, the three `chartPaneBounds()` pairwise disjoint and inside the left panel, the 8 right-panel and 5 bottom-panel `StatBox` title bounds pairwise disjoint within their own panel, and the split-hand band (`Constants::HANDS_LEFT_MARGIN` / `HANDS_RIGHT_MARGIN`) clear of both side panels.
   - **Honesty rule for the 900x560 half:** the HUD and Replay lay out in the FIXED 1600x900 world (`ReplayLayout::geometryFor` normalises any positive size to it; `src/HUD.cpp:30-43` authors from `Constants::WINDOW_*`), so their rects are size-independent by construction — assert the invariant at both sizes and comment that the 900x560 pass proves invariance, not reflow. Menu / Daily / Progress ARE resolution-parameterised, so 900x560 is a genuine reflow there.
   - **Trap:** do NOT assert on the hover bands. `hoveredMainRowAt` uses `RowBand{y, 30.f, 250.f}` on a 40-unit pitch and `hoveredDailyHistoryRowAt` uses half-height 22 on a 30.8-unit pitch at 560 — the bands overlap **by design** and `hitTestRowBand` resolves by nearest centre. Assert on the drawn rects.
4. **Seam 2, the full sweep** in `tests/test_state_resets.cpp`: one `TEST_CASE("State field reset <field>", "[state][reset][A5]")` per field, all 41 fields of `HUDState`, driven through `Game(true)` + `IsolatedHome` + `startNewGame()` + `updateHUDStateForTest()` / `advanceTurnState()` / `hudStateForTest()`. Classify each field in a comment naming the **function** (not the line):
   - *per-frame synced* (bankroll, currentBet, playerBankrolls, runningCount, trueCount, trueCountHighlighted, countingStyleName, countingBoxLabel, cardsRemaining, soundVolume, musicVolume, soundMuted, isDealerTurn, basicStrategyHint, advisorFeedback, sideBetKind, sideBetWager, sideBetPayout, hasSideBet, shoeAnalytics, sessionAnalytics, currentShoe, currentShoeId, shoeAnalytics-derived: analyticsStdDev, longestWinningStreak, longestLosingStreak, streak, streakIsWin, bankrollSeries, edgeSeries, edgePercent): poison the field, call `updateHUDStateForTest()`, assert it returns to the value derived from live state — i.e. it is not sticky.
   - *self-expiring timers* (summaryTimer, achievementToastTimer, afterHandTimer, afterShoeTimer): arm it, tick via `advanceTurnState(dt)` past its lifetime, assert it reaches 0.
   - *cleared with its partner* (playerSummaries → cleared in `HandEvaluator`'s settlement path; pendingAchievementName → cleared by `RoundEngine::tick` when its timer expires): arm, tick/settle, assert empty.
   - *dead — no writer anywhere* (`kellyFraction`, `riskSliderDragging`, `decksRemaining`): the case asserts the field sits at its default after a driven session and its name carries the suffix `(dead: no writer)` so a future writer forces a reset path. Say plainly in the case comment that this case is a placeholder, not a proof.
   - *the leak* (`graphView`): the case from step 1.
   - `Game::updateHUDState()` reads `players[0]` unguarded (`syncBettingAndSideBet`, src/Game.cpp:842-844) — a bare `Game(true)` with no seat **crashes**. Always `startNewGame()` under `IsolatedHome` first.
5. **Fix the leak.** In `src/SessionLifecycle.cpp::beginExclusiveSession()` (the single B25 clear site, called by every table-building entry point), add `game.hudState.graphView = HUDState::GraphViewMode::Shoe;` and `game.hud.setAllGraphScope(false);` — the HUD mirrors the same preference per pane, and resetting one without the other is half a fix. Comment it as the B25 shape. Do NOT reset `graphView` in `resetShoeAnalytics()`: the documented contract is that it persists across shoes inside one play window (src/Game.cpp:963). Add one accessor to `include/Game.hpp` next to `graphViewForTest()` (line 200): `bool hudGraphScopeIsSessionForTest(std::size_t i) const { return hud.graphScopeIsSessionForTest(i); }`, and extend the `graphView` case to assert all three panes are back to per-shoe after a new session.
6. **Register the new file.** Add `tests/test_state_resets.cpp` to the `add_executable(Blackjack2Tests ...)` source list in `CMakeLists.txt` (after `tests/test_presentation_layout.cpp`). An unregistered Catch2 TU runs zero tests.
7. **Prove both seams non-vacuous, and record it in `RESULT.md`.** (a) `git stash push -- include/ReplayLayout.hpp` → `"Layout overlap Replay"` goes RED at both sizes → `git stash pop` → green. (b) Delete the two `beginExclusiveSession` lines → `"State field reset graphView"` goes RED → restore → green. (c) Break one Menu/Daily rect pair by temporarily editing a production constant (e.g. `dailyHistoryRowYAt`'s `0.055f` → `0.02f`), watch `"Layout overlap Daily"` RED, then `git checkout -- include/GameRenderer.hpp`. A check that has only ever reported 0 is indistinguishable from one pointed at empty space.
8. **Re-run the full suite:** `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure`, then `ctest --test-dir build -N | tail -1`. Also `cmake -B /tmp/bj_clean -S . && cmake --build /tmp/bj_clean -j8` exits 0, and a 10x `-j8` soak is 10 clean / 0 failing. Record the developer profile md5 (`~/.local/share/blackjack/saves/player_profile.json`) before and after the suite — it must be unchanged.
9. **Docs in the same commit:** strike A5 in `.summaries/0.5/NEXT_STEPS.md` (lines 241-260) — record what shipped, the two defects the seams caught (Replay panel band; `graphView`), and what was deliberately NOT built (no B1 surface, no `StatsLayout` extraction, no per-test HOME guard). Add the two seams to `.summaries/0.5/context_concise.md` §5 as contracts: the shape a new screen must satisfy (a named `"Layout overlap <screen>"` case at 1600x900 and 900x560, drawn rects not hover bands, world units only) and the shape a new `HUDState` field must satisfy (a named `"State field reset <field>"` case, with the three classifications).

## Acceptance
- A `Layout overlap <screen>` case exists for **Menu, Game, Replay, Daily, Progress**, each asserting no pair of drawn rects overlaps at **both 1600x900 and 900x560**.
- The state-field sweep runs as a **test** (not a grep) with one named `State field reset <field>` case per `HUDState` field, each naming its writer and its reset path by **function**.
- `tests/test_state_resets.cpp` is registered in `CMakeLists.txt`; `grep -q "test_state_resets.cpp" CMakeLists.txt` succeeds.
- `ctest --test-dir build -N` reports **more than 461** (it is 462 at round start — A3 landed), and the full suite is green at `-j4` and `-j8`, 10x soak 10 clean / 0 failing, clean fresh-dir configure exits 0, profile md5 unchanged.
- `ctest --test-dir build -R 'Layout overlap'` and `-R 'State field reset'` both pass.
- Both seams have been **shown red** with the thing they check broken, and the red output is in `RESULT.md`.
- The two defects the seams caught are fixed: the Replay analysis-panel band clears the slider and control bar; `graphView` returns to `Shoe` on every session entry (with the HUD's three pane scopes).
- `git status --porcelain` is empty apart from the orchestrator's own `LEDGER.md`/`TASK.md`; `.summaries/0.4` prints nothing.

## Guardrails
- **One item.** A5 only. Build **no** Leak Report (B1) surface, no Decision Fork, no A3/A4/A9 work, no "while I'm here" change — a feature built inside a fresh seam makes a red run name two suspects.
- Headless only: `Game(true)`, `*ForTest()` accessors, no display, no audio device, no filesystem outside the isolated temp `$HOME`. Any test driving a real `Game`/`Player` runs under `test_support::IsolatedHome` (B17). **Never add a per-test HOME guard** — the process-scope guard already covers it.
- Layout is in **world units**; never `window.getSize()`, never absolute pixels. Window pixels and world units coincide only at 1600x900.
- Every new test file is registered in `CMakeLists.txt`'s explicit source list (no glob). Every new check is proven non-vacuous.
- ASCII only for any string reaching `sf::Text`.
- `AppMode`, `ShoeMode`, `MenuOption`, `Tab`: **append, never insert**, and every range bound names the last value. No new enum value is needed here — do not add one.
- Do not touch the developer's real profile; check the run log for `Corrupt profile … relocated` before trusting a result.
- Do not invent a number: get counts from `ctest -N`, HEAD from `git rev-parse --short HEAD`, md5 from `md5sum`.
- Do not delete `ChartPrimitives` (it has no live consumer and stays) and do not touch `.clineignore`.
- Name the **function**, not the line, in anything you write into the docs.

## Do NOT touch
- `.summaries/0.4/CONTEXT.md`
- `.summaries/0.4/first_handoff.md`
- `.summaries/0.4/LEDGER.md`
- `.summaries/0.4/IDEAS.md`
- `.summaries/0.4/hist_proof.cpp`
- `main.cpp`
- `src/Replay.cpp`
- `src/ReplayView.cpp`
- `include/ChartPrimitives.hpp`
- `tests/test_logger.cpp`
- Also off-limits (not declared writable): `src/Game.cpp`, `src/HUD.cpp`, `src/GameRenderer.cpp`, `src/StatsDashboard.cpp`, `include/PresentationLayout.hpp`, `include/HUDState.hpp`, `include/HUD.hpp`, `include/GameRenderer.hpp`, `include/Constants.hpp`, `.summaries/0.5/LEDGER.md`, `.clineignore`.

## Carry over
- Suite at round start is **462** (A3 landed at `f73039a`), not 461 — the postcheck's `> 461` floor is met by any A5 growth; report the real number.
- Seam 1 caught a live defect: `ReplayLayout::geometryFor`'s `panelH` (worldH − 60) put the analysis panel's drawn band across the round slider (y 750) and the control bar (y 840). A5 fixes it in the header; B2/A2 draw their panes into that band and must read `panelTop`/`panelH`, not new literals.
- Seam 2 caught `HUDState::graphView`: written only by `Game::cycleGraphView()`, cleared by nothing until A5 added the clear in `SessionLifecycle::beginExclusiveSession()`. The HUD's three per-pane scope flags are reset with it.
- Three `HUDState` fields are **dead** (no writer): `kellyFraction`, `riskSliderDragging`, `decksRemaining`. Their sweep cases are placeholders, not proofs — the first round that writes one owes a real reset path.
- The Progress overlap case mirrors `src/StatsDashboard.cpp`'s chart fractions as literals; if the dashboard's fractions move, that case must be updated. Extracting a `StatsLayout` header is the cheap follow-up (rule 7) and is deliberately not built here.
- Hover bands overlap **by design** (`hitTestRowBand` picks the nearest centre) — the overlap seam asserts on drawn rects. Any future overlap seam must keep that distinction or it will report false positives on the menu.
- `Game::updateHUDState()` reads `players[0]`/`players[0].hands[0]` unguarded, so every reset-sweep case must `startNewGame()` under `IsolatedHome` first.
- B1 (#3 Leak Report) is now unblocked: it writes its screen against `"Layout overlap <screen>"` and, if it adds a `HUDState` field, against `"State field reset <field>"`.
