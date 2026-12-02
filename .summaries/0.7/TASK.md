# TASK: D8b — inventory every graph, score each against the five-point rubric, close the gaps through chart::axesLayout, land the graphRubricTitle seam

## Files in scope
- tests/test_graph_rubric.cpp
- src/StatsDashboard.cpp
- include/StatsDashboard.hpp
- src/SimLabSurface.cpp
- include/SimLabSurface.hpp
- src/GameRenderer.cpp
- src/HUD.cpp
- include/HUD.hpp
- CMakeLists.txt
- .summaries/0.7/GRAPH_AUDIT.md
- .summaries/0.7/RESULT_D8b.md

**DROPPED from the manifest's SCOPE**
- `tools/visual_check/check_graph_rubric.py` — no new on-screen script: the rubric's five points are geometry and strings, and the existing scripts already police the ink they name (`check_progress_legibility.py` P3/P4 asserts caption-band and legend-band ink; `check_simulation_lab.py` L4 asserts curve pixels in the plot band; `check_dashboard_profits.py` asserts the Profits furniture). A new script would need a row in `tools/visual_check/README.md`, which is not in scope, and no POSTCHECK names one.

## Read first
- `/home/william-ament/.cache/hetero_phase/halted/D8b-20261202-021628/untracked/tests/test_graph_rubric.cpp` whole (13,648 chars) — the prior attempt's red test; it is the scorecard, reuse it
- `/home/william-ament/.cache/hetero_phase/halted/D8b-20261202-021628/work.patch` lines 1-110 — the prior attempt's header hunks (HUD, SimLab, StatsDashboard declarations) worth keeping
- `.summaries/0.7/critiques.md` lines 27-32 — the operator's five points, verbatim
- `include/ChartPrimitives.hpp` lines 29-45 — `Frame`, `Range`
- `include/ChartPrimitives.hpp` lines 151-280 — D0a's published furniture: `Tick`, `axisTicks`, `autoTickCount`, `LabelSlot`, `AxisLabels`, `LegendEntry/Row`, `AxisLayout`, `axesLayout`
- `src/ChartPrimitives.cpp` lines 255-292 — `axisTicks`: empty for no data, ONE tick for flat, inclusive ends
- `src/ChartPrimitives.cpp` lines 495-530 — `axesLayout`: title strip → labels → inset plot → ticks → legend, in that order
- `include/StatsDashboard.hpp` lines 1-20 — includes; the header is headless-safe
- `include/StatsDashboard.hpp` lines 114-135 — `ProgressData` (career/daily/tournament shoes, shoe/session bankroll)
- `include/StatsDashboard.hpp` lines 140-150 — `ComputedStats::perRoundProfit`, `bankrollSeries`
- `include/StatsDashboard.hpp` lines 200-232 — `ProgressChartSpec` (id, title, yQuantity, unit, xRange, legend, plotsData)
- `include/StatsDashboard.hpp` lines 250-268 — `progressColors()`, `progressLegendEntries()`
- `include/StatsDashboard.hpp` lines 315-325 — `bankrollSeriesForTest()`, `progressChartSpecForTest()`
- `include/StatsDashboard.hpp` lines 420-460 — `ProfitsLabels`, `ProfitsGraphLayout`, `profitsGraphLayout()` — the pattern to copy
- `include/StatsDashboard.hpp` lines 515-545 — the private section; where the new public seam goes (append before `private:`)
- `src/StatsDashboard.cpp` lines 245-262 — `progressCareerSeries()`, `progressLiveSeries()`
- `src/StatsDashboard.cpp` lines 350-395 — the spec builder's top-curve row: title, yQuantity, unit "chips", xRange
- `src/StatsDashboard.cpp` lines 500-530 — the two `*-axis-caption` spec rows (the hand-placed captions' strings)
- `src/StatsDashboard.cpp` lines 620-645 — `topAxisCaption()`, `bottomAxisCaption()`, `progressHintText()`
- `src/StatsDashboard.cpp` lines 1490-1548 — `profitsVisibleWindow()`: the window, `yRange`, `yTicks`, `xTicks`
- `src/StatsDashboard.cpp` lines 1690-1762 — `profitsLabels()` + `profitsGraphLayout()`: the ONE `axesLayout` call, the model for every graph
- `src/StatsDashboard.cpp` lines 1955-1990 — the Progress panels' band model and `topFrame`
- `src/StatsDashboard.cpp` lines 2055-2075 — the top chart's hand-placed caption + legend draw sites (the defect)
- `src/StatsDashboard.cpp` lines 2143-2162 — the bottom chart's hand-placed caption + legend draw sites (the defect)
- `src/StatsDashboard.cpp` lines 2276-2284 — `drawOverviewTab()`: proves it is a row panel, not a graph
- `src/StatsDashboard.cpp` lines 2343-2350 — `drawHandsTab()`: same
- `src/StatsDashboard.cpp` lines 2415-2427 — end of file; where the registry lands
- `include/SimLabSurface.hpp` lines 1-20 — the surface's contract, window-free
- `include/SimLabSurface.hpp` lines 110-160 — `PlotFrame`, `plotFrame()`, `convergenceSeries()`, `bandSeries()`
- `include/SimLabSurface.hpp` lines 218-232 — end of file; where `PlotLabels` lands
- `src/SimLabSurface.cpp` lines 320-350 — `plotFrame()`: the Lab plot's fractions
- `src/GameRenderer.cpp` lines 2350-2427 — the Lab plot's draw site: the hand-placed bucket-max numbers (the defect)
- `include/PresentationLayout.hpp` lines 1150-1172 — `progressPanelLayout()`: the Progress panels' plot bands
- `include/HUD.hpp` lines 60-95 — `chartPaneBounds()`, the active-series accessors; where `chartRubric()` lands
- `src/HUD.cpp` lines 378-425 — the HUD chart constants, `leftPanelCharts()`, `plotArea()`, `drawChartFrame()` (hand-placed title)
- `src/HUD.cpp` lines 583-605 — `drawLineChart()`: `drawYAxis`/`drawXTicks` (hand-placed ticks)
- `src/HUD.cpp` lines 716-745 — `drawCharts()`: the three panes' titles and series
- `include/HUDState.hpp` lines 105-118 — `bankrollSeries`, `edgeSeries` (the HUD's plotted data)
- `tests/test_support.hpp` lines 55-90 — `make_card`
- `tests/test_support.hpp` lines 148-180 — `IsolatedHome`
- `tests/test_progress_tab.cpp` lines 30-60 — `shoeEndingAt()` / `dataWith()`: the Progress fixture to copy
- `tests/test_sim_lab_surface.cpp` lines 218-246 — the Lab series fixture (`demoSummary(0xB4C5EEDULL, 4000, BetPolicyId::Flat)`)
- `tests/test_hud_layout.cpp` lines 24-36 — `testFont()`; lines 328-355 — the `HUDState` fixture that feeds the panes
- `CMakeLists.txt` lines 330-336 — the end of the explicit test source list
- **Do NOT open** whole: `src/StatsDashboard.cpp` (117,806 chars), `src/GameRenderer.cpp` (120,445), `src/Game.cpp` (123,467), `src/HUD.cpp` (43,234), `src/ChartPrimitives.cpp` (26,840), `include/PresentationLayout.hpp` (67,487), `include/nlohmann/json.hpp` (919,975 — HTTP 400, kills the round), `.summaries/0.4/CONTEXT.md`, `.summaries/0.6/METRICS.jsonl`, `.summaries/0.7/LEDGER.md`, `RESULT.md` (445,107). Read them ONLY by the ranges above.
- **Do NOT read** `/home/william-ament/.cache/hetero_phase/halted/D8b-20261202-021628/work.patch` past line 110 — lines 213-470 are the prior attempt's broken `.cpp` (duplicate `progressTopAxes`, unbalanced braces, `id == nullptr`); copying them re-creates the gate-red round.

## Do exactly
1. **Write the failing test FIRST and confirm it is red.** Restore the prior attempt's TU: `cp /home/william-ament/.cache/hetero_phase/halted/D8b-20261202-021628/untracked/tests/test_graph_rubric.cpp tests/test_graph_rubric.cpp`, register it in `CMakeLists.txt` after `tests/test_game_record_roundtrip.cpp` (line 333), then `cmake --build build -j4`. It is **red because it does not compile**: `StatsDashboard::graphRubricTitle`, `graphRubricRegistry`, `simlab::plotLabels`, `HUD::chartRubric` do not exist. Test id to name in the report: **`Graphs:rubric: registry -- every registered graph declares a title, both axis labels with units, a tick set and a legend per series`**, tag `[Graphs:rubric:]`. Record the red output. Then apply the four edits below to the TU before continuing:
   - **a. Feed real data; no furniture fallback.** In every case, build the fixture as `test_support::IsolatedHome` + `Game game(true)` + `dashboard.feed(PlayerStats{}, longCareer(600))` **plus** `dashboard.setProgressData(d)` where `d.career` holds ≥12 `ShoeRecord`s with distinct `bankrollAtShoeEnd` (copy `shoeEndingAt()` from `tests/test_progress_tab.cpp:35-52`) and `d.shoeBankroll` / `d.sessionBankroll` hold ≥12 distinct cumulative values. That makes `progressCareerSeries()` and `progressLiveSeries()` non-empty and non-flat, so `axisTicks` returns a real set. **Delete `progressTopFurnitureSeries`/`progressBottomFurnitureSeries` from your plan** — reading `bankrollSeriesForTest()` for the Progress charts' scale is a second data set and breaks HARD_RULE 11 (ONE ENGINE: the audit reads the accessors the renderer reads).
   - **b. Compose the 10 entries in the test, not in the dashboard.** `dashboard.graphRubricRegistry(w,h)` returns the **6** dashboard-owned entries (`profits-curve`, `profits-bars`, `progress-top`, `progress-bottom`, `overview-rows`, `hands-rows`). The test appends `simlab::plotRubricEntry(summary, w, h)` (1) and `hud.chartRubric(w, h)` (3) to reach 10. Assert `reg.size() == 10u` on the composed list.
   - **c. The seam's coverage.** Assert `dashboard.graphRubricTitle(id) == e.title` for the 4 dashboard graphs only; for `lab-plot` and the three `hud-*` assert `e.title == e.axes.title.text` (the same one-call property, reached through each module's own accessor).
   - **d. The unit vocabulary.** `hasUnit()` accepts `{"chips","rounds","hands","percent","count","shoes"}` — `shoes` is the top Progress chart's real x quantity (its `xRange` string, `src/StatsDashboard.cpp:365`); record that widening in RESULT_D8b.md.
2. **Declare the seam and the registry in `include/StatsDashboard.hpp`** (append at line 545, before `private:`): `struct GraphRubricEntry { std::string id; bool isGraph = true; std::string exclusionReason; std::string title; std::string xLabel; std::string yLabel; std::string unit; std::vector<chart::LegendEntry> series; chart::Frame frame{}; std::vector<double> plotted; chart::AxisLayout axes{}; };`, `std::vector<GraphRubricEntry> graphRubricRegistry(float worldW, float worldH) const;`, `std::string graphRubricTitle(const std::string& graphId) const;`, `chart::AxisLayout progressTopAxes(float worldW, float worldH) const;`, `chart::AxisLayout progressBottomAxes(float worldW, float worldH) const;`.
3. **Define them once in `src/StatsDashboard.cpp`** (append at 2427). `progressTopAxes` / `progressBottomAxes`: read the strings from `progressChartSpec()` (title = `top-career-curve`'s `title`; x label = that row's `xRange`; y label = `"bankroll at shoe end, in chips"` top / `"net bankroll, in chips"` bottom), the plot from `PresentationLayout::progressPanelLayout(w, h, true|false, 4)` as `chart::Frame{w*0.12f, w*0.88f, L.plotTop, L.plotBottom}`, the series from `progressCareerSeries()` / `progressLiveSeries()`, the legend from `progressLegendEntries()` — and make **exactly one** `chart::axesLayout(...)` call per chart. `graphRubricTitle` walks the registry and returns the entry's title, `""` for an unknown id. `graphRubricRegistry` builds: `profits-curve` and `profits-bars` from `profitsGraphLayout()` + `profitsLabels()` (entry `series` = `l.series[0]` / `l.series[1]`, `plotted` = `profitsVisibleWindow(...).curveSamples` / `.barNets` widened to `double` — **both non-empty**, `frame` = `g.axes.plot`); `progress-top` / `progress-bottom` from the two new accessors; `overview-rows` and `hands-rows` with `isGraph = false` and a non-empty `exclusionReason` ("row panel: text rows from overviewRows(), no plotted series, no frame, no axes" / "row panel: text rows from handsRows(), no plotted series, no frame, no axes"), empty `plotted`, empty `series`. **Write `graphRubricTitle` as a real function definition in this file** — POSTCHECK 1 greps this file for that token, and a comment is not a definition.
4. **Replace the Progress tab's hand-placed furniture.** At `src/StatsDashboard.cpp:2064` and `:2151`, stop drawing the `*-axis-caption` strings; draw from `progressTopAxes()`/`progressBottomAxes()`: the title into `axes.title.box`, the y label into `axes.labels.y.box`, the x label into `axes.labels.x.box` **in the existing caption grey `kProgressCaptionText`** (that keeps `check_progress_legibility.py` P3 "top axis-caption ink" and P4 "caption grey absent from title slot" green), the ticks from `axes.yTicks`/`axes.xTicks`, and the legend rows from `axes.legend` (swatch + the spec's `legend` string). Leave the `ProgressChartSpec` rows themselves untouched — `tests/test_progress_tab.cpp` asserts them by id.
5. **Give the Lab plot its furniture.** Append `struct PlotLabels { std::string title, xText, yText, unit; std::vector<chart::LegendEntry> series; };`, `PlotLabels plotLabels();`, `struct RubricEntry {...}` and `RubricEntry plotRubricEntry(const RunSummary&, float worldW, float worldH);` to `include/SimLabSurface.hpp` (line 232, end), `#include "ChartPrimitives.hpp"` near line 23, and define them in `src/SimLabSurface.cpp` after `plotFrame()` (line 346): title `"Bankroll over the run - Simulation Lab"`, y `"bankroll, in chips"`, x `"hands played (oldest at the left)"`, unit `"chips"`, two legend entries — the curve in `sf::Color(120,220,170)` and the band in `sf::Color(200,90,90)` (the colours `src/GameRenderer.cpp:2381`/`:2390` draw in). In `src/GameRenderer.cpp` (2350-2427): build the frame from `simlab::plotFrame()` + `chart::frame(world, ...)`, call `chart::axesLayout` **once** with `simlab::plotLabels()`, draw the title/labels/ticks from the result, and **delete the hand-placed `chart::bucketExtremes` number loop (2404-2413)**. Draw the curve and the band into `axes.plot` so the ink stays inside the check's plot band.
6. **Give the three HUD panes title, axes and ticks (legend exempt).** Append to `include/HUD.hpp` (after `chartPaneBounds()`, line 87) `struct ChartRubricEntry { std::string id, title, xLabel, yLabel, unit; std::vector<double> plotted; chart::AxisLayout axes{}; };` and `std::vector<ChartRubricEntry> chartRubric(float worldW, float worldH) const;`, with `#include "ChartPrimitives.hpp"` after line 12. Define it in `src/HUD.cpp`: one `chart::axesLayout` call per pane over `leftPanelCharts()`/`plotArea()` in the HUD's own design world (`Constants::WINDOW_*`, never `window.getSize()` — `tests/test_hud_layout.cpp:206-210` asserts that invariance), ids `hud-bankroll` / `hud-edge` / `hud-bets`, titles `"Bankroll Curve"` / `"Edge Over Time"` / `"Bets Placed"` (session variants when the scope flag is set), y labels `"bankroll, in chips"` / `"player edge, in percent"` / `"wagers, in count"`, x labels `"rounds this shoe (oldest at the left)"` / `"rounds this shoe (oldest at the left)"` / `"wager size, in chips"`, `plotted` = `activeBankrollSeries()` / `activeEdgeSeries()` / `activeBetHistogram()` widened to `double`, **empty `series`** (the D0a-2 legend carve-out). Make `drawChartFrame()` (375-425) and `drawYAxis`/`drawXTicks` (583-605) read the title, labels and ticks from that layout — no second `sf::Text` for a title, no hand-placed tick.
7. **Re-run the full suite**: `cmake --build build -j4 && ctest --test-dir build --output-on-failure`, then `ctest --test-dir build -R "Graphs:rubric:" 2>&1 | tail -4` (must read `100% tests passed`), then `ctest --test-dir build -N | grep -c "Test *#"` (must be ≥ 686; the tree is at 851, so expect ~855). Prove the new cases non-vacuous: break one title to `""`, watch it go red, restore.
8. **Write `.summaries/0.7/GRAPH_AUDIT.md`**: one `GRAPH:` line per graph (8 lines, each starting at column 0 with `GRAPH:`) carrying `id`, anchor `file:line`, the five verdicts PASS/FIXED, the unit string chosen for each axis, and what was fixed vs left. Plus two `EXCLUDED:` lines for Overview and Hands with their reasons.
9. **Write `.summaries/0.7/RESULT_D8b.md`** (that file, NOT root `RESULT.md`). Its first line must start at column 0 with `RUBRIC-SEAM:` and name the ONE call every graph makes — `chart::axesLayout`, reached through `StatsDashboard::graphRubricTitle` / `graphRubricRegistry`, `simlab::plotRubricEntry`, `HUD::chartRubric`. Then answer the three open decisions: **(a)** each axis's unit string, per graph, with `chips` marked CONFIRMED (the tree's convention, `s.unit = "chips"` at `src/StatsDashboard.cpp:329`); **(b)** Hands and Overview declared NOT a graph, each with its stated reason; **(c)** the tick count at 1024x640 for every graph, measured, against D0a-1's rule (`round(axisLengthWorld/60)` clamped [3,7]). Record the red-first evidence (the compile failure and the test id), the `shoes` unit widening, and the HUD legend carve-out.

## Acceptance
- The tagged cases went red first (the TU did not compile), printed the per-graph scorecard, and are green: `ctest --test-dir build -R "Graphs:rubric:"` reports `100% tests passed`.
- `grep -q graphRubricTitle src/StatsDashboard.cpp` succeeds — it is a defined accessor, not a comment.
- `.summaries/0.7/GRAPH_AUDIT.md` carries ≥ 5 lines beginning `GRAPH:` (write 8).
- `grep -q "^RUBRIC-SEAM:" RESULT.md` succeeds after the harness folds in `.summaries/0.7/RESULT_D8b.md`.
- Every registered graph declares a non-empty title, both axis labels each naming a unit, a tick set of ≥ 3 finite unique evenly spaced values whose count equals `chart::autoTickCount` on the layout's own inset plot, a plotted series of ≥ 2 points inside that frame, and a legend with one row per series (HUD panes exempt from the legend only).
- Overview and Hands are in the registry with `isGraph == false` and a non-empty reason.
- No graph hand-places a title, axis label, tick or legend with its own `sf::Text`; every fix routes through one `chart::axesLayout` call.
- Suite ≥ 686 and green at `-j4`; the tree's existing `Progress:meaning:`, `SimLab:layout:`, `[HUD][Layout]`, `[HUD][U12]` cases stay green.

## Guardrails
- **One item.** D8b only. No other Part A/B item, nothing "while I'm here".
- **Reading budget is a project rule**: ≤ 18,694 tokens (~74k chars) of ranged reading. The list above is ~74.3k chars. Read nothing outside it; the two big `.cpp` files are range-only.
- **Gates RUN their cases** — never count tests as the gate. The floor (`-ge 686`) is the harness's, not yours; do not chase it.
- **Append, never insert**: `Tab`'s last value is `Leaks`; the registry is append-only; `chart::` is not extended (it is in DO NOT TOUCH).
- **ONE ENGINE, ONE RNG**: the audit reads the same accessors the renderer reads (`progressCareerSeries`, `progressLiveSeries`, `profitsVisibleWindow`, `simlab::convergenceSeries`, `HUD::active*Series`). No copied data set, no furniture-only fallback series.
- **WORLD UNITS, never window pixels**; furniture asserted at **1280x720 and 1024x640**, never at the 1600x900 design size (the one size a hand-placed panel fits). The HUD authors from `Constants::WINDOW_*` — keep it that way.
- **ASCII only** into `sf::Text` (U13).
- **NEVER touch `~/.local/share/blackjack/saves/`**; drive any real `Game` under `test_support::IsolatedHome`.
- **Do NOT rewrite root `RESULT.md`** — it is one shared file and prior rounds destroyed each other's reports. Write `.summaries/0.7/RESULT_D8b.md`; the harness folds it in.
- **Do NOT restore the prior patch wholesale.** `git apply` of `work.patch` re-imports the duplicate `progressTopAxes` definition, the unbalanced legend loop and the `id == nullptr` comparison — that is the gate-red round that halted. Keep its declarations (patch lines 1-110) and its test TU; rewrite its `.cpp` body.
- **Do NOT weaken a gate.** No test tagged `[Graphs:rubric:]` may be written to pass on an empty registry; the `reg.size() == 10u` and `yWant >= 3u` assertions stay.
- Leave `git status --porcelain` clean apart from the scoped files; commit as `audit(D8b): every graph scored and fixed against the five-point rubric`.

## Do NOT touch
- include/ChartPrimitives.hpp
- src/ChartPrimitives.cpp
- src/Replay.cpp
- src/StrategyTrainer.cpp
- include/nlohmann/json.hpp
- .summaries/0.4/CONTEXT.md
- .summaries/0.6/LEDGER.md
- .summaries/0.6/METRICS.jsonl
- RESULT.md (root — the harness writes it; you write `.summaries/0.7/RESULT_D8b.md`)
- tools/visual_check/README.md, tools/visual_check/check_progress_legibility.py, tools/visual_check/check_simulation_lab.py, tools/visual_check/check_dashboard_profits.py
- tests/test_progress_tab.cpp, tests/test_hud_layout.cpp, tests/test_sim_lab_surface.cpp, tests/test_layout_dump.cpp, include/LayoutDump.hpp, include/PresentationLayout.hpp, include/HUDState.hpp

## Carry over
- The prior attempt is preserved at `/home/william-ament/.cache/hetero_phase/halted/D8b-20261202-021628`; its test TU is good, its `src/StatsDashboard.cpp` body is not (duplicate `progressTopAxes`, unbalanced braces, `std::string == nullptr`, a 2-entry registry).
- `axesLayout` returns an EMPTY tick set when `hasData == false` and exactly ONE tick for a flat range — rubric points 3 and 4 are unreachable without fed data, which is why the fixture calls `setProgressData()` and not just `feed()`.
- `legendRows` always returns one row per entry (zero-area boxes when the gutter has no room), so `axes.legend.size() == series.size()` is satisfiable at every size; do not assert the boxes have area.
- `check_progress_legibility.py` P3/P4 needs neutral-grey ink in the Progress caption band and no gold in it — draw the x axis label in `kProgressCaptionText` at the caption band, not a new colour.
- `include/LayoutDump.hpp:272-311` emits the Progress legend rows keyed by spec id and `:257-269` emits the Profits furniture; D8b inherits those keys, so a label that moves on screen must move there too.
- The HUD panes are legend-exempt (D0a-2 carve-out, one series each at `src/HUD.cpp:358`/`:388`); they stay in the rubric for title, axes, intervals and plotted data.
- `shoes` was added to the accepted unit vocabulary for the top Progress chart's x label; if a later round renames that axis, update `hasUnit()` and the audit line together.
- Next round: the operator's follow-up — a full data reset to view fresh graphs — is not in this item and was not started.
