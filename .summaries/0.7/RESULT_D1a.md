
# RESULT: D1a - Profits tab: scroll the full history, rescale to the visible window, label the graph

## The vanishing cause (the line the acceptance layer greps)

VANISH-CAUSE: sub-pixel bars -- `src/StatsDashboard.cpp:1254` (`barW = (w * 0.76f) / std::max<std::size_t>(1, c.perRoundProfit.size())`, then `std::max(1.f, barW - 1.f)` at `:1258`): at 600 rounds the slot is 1.621 world-units wide at 1280x720 and 1.297 at 1024x640, so every bar is drawn as a 1 px hairline with a 0.62 px / 0.30 px gap between them -- 38.3% / 22.9% of the row is gap, which is the "segments where the line disappears". Range compression at `src/StatsDashboard.cpp:1219-1221` (the curve is scaled to the min/max of the ENTIRE `computed_.bankrollSeries`) compounds it -- the whole-series span is 607 chips over a 208.8 / 185.6 world-unit plot = 0.344 / 0.306 px per chip, so consecutive samples move 0.69 / 0.61 px, under one pixel row -- but the measured gap between drawn BAR slots is the larger of the two, so sub-pixel bars is the named cause. It is NOT a real data gap: the series has 600 samples with no holes, and `feed()` (`src/StatsDashboard.cpp:109-121`) pushes one sample per round unconditionally.

Measured at the two sizes the acceptance layer names (fixture: 600 rounds, alternating +11/-9 nets, whole-series bankroll span 607 chips):

| size | bar slot | drawn bar | gap between bars | whole-series span | visible page (pane/4) | visible span | px/chip whole | px/chip visible |
|---|---|---|---|---|---|---|---|---|
| 1280x720 | 1.621 | 1.000 | 0.621 (38.3%) | 607 chips / 208.8 units | 243 samples | 251 chips | 0.3440 | 0.8319 |
| 1024x640 | 1.297 | 1.000 | 0.297 (22.9%) | 607 chips / 185.6 units | 194 samples | 201 chips | 0.3058 | 0.9234 |

The visible window is 41.4% / 33.1% of the whole-series span, so a y axis scaled to the VISIBLE window recovers 2.4x / 3.0x the resolution the whole-series scale gives.

## RED-FIRST EVIDENCE (both red kinds, measured)

`$ ctest --test-dir build -R "Profits:scroll:" 2>&1 | tail -4`

    Internal ctest changing into directory: /home/william-ament/Documents/Quantum2/build
    Test project /home/william-ament/Documents/Quantum2/build
    No tests were found!!!

`$ cmake --build build -j8 2>&1 | tail -25` -- the compile failure names the missing accessor:

    tests/test_dashboard_profits_scroll.cpp:90:31: error: 'ProfitsWindow' in 'class StatsDashboard' does not name a type
    tests/test_dashboard_profits_scroll.cpp:118:31: error: 'ProfitsWindow' in 'class StatsDashboard' does not name a type
    gmake[2]: *** [.../tests/test_dashboard_profits_scroll.cpp.o] Error 1

The whole-series and visible-window ranges printed side by side when (b) is red come from the `INFO(...)` block in the second case (same numbers as the table above).

## OPEN DECISIONS, as implemented (the OPERATOR DECISION line is binding)

- **D1a-1** = (b): wheel up = NEWER, ONE SCREEN PER NOTCH, rate-limited by reusing the `scrollCooldown_` pattern (`src/InputHandler.cpp:1429-1438`, decayed once per frame at `:603`); the new handler declares `constexpr float profitsScrollRateLimitSeconds = 0.15f;` beside it, mirroring `gameRulesScrollRateLimitSeconds` (`:1416`). The keyboard control is **PageUp/PageDown** (up = newer, down = older) -- Left/Right already cycle tabs (`:921-928`) and are NOT re-pointed. The hint line prints `Wheel / PageUp-PageDown: scroll rounds`.
- **D1a-2** = (a): the per-round bars **scroll with the window** and the y axis **rescales to the visible window**. The bars' own max-abs is recomputed from the visible slice, so a small page is not scaled against a shoe-wide extreme.
- **D1a-3** = (b): the title is **24 world units**, bold via `setStyle(sf::Text::Bold)` on the variable face (`FontManager::get()`) -- NOT a second font asset. 24 matches `PresentationLayout::kProgressTitleHeight` (`include/PresentationLayout.hpp:865`), so D8b inherits one title height.
- **R2-5** = (a): KEEP BOTH wheel directions -- chart up = newer, replay shoe list up = earlier (`src/Replay.cpp:913-924`). Not unified; `src/Replay.cpp` is not opened.
- **Axis unit**: **chips** for both series (`src/StatsDashboard.cpp:311,329,373,483` are the panel's currency). The `$` form at `:668`/`:1518` is the leak report's dollars and is not used on the curve. D8b inherits this.

## What changed

(filled in at the end of the leg)