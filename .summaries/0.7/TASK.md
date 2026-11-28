# TASK: D0a — chart:: axis / tick / axis-label / legend primitives (pure geometry, no drawing, no consumer)
## Files in scope
- include/ChartPrimitives.hpp
- src/ChartPrimitives.cpp
- tests/test_chart_primitives.cpp
- .summaries/0.7/RESULT_D0a.md

**DROPPED from the manifest's SCOPE**
- CMakeLists.txt — the test TU is ALREADY registered (`tests/test_chart_primitives.cpp` at `CMakeLists.txt:262`) and `src/ChartPrimitives.cpp` is ALREADY in both source lists (`:129` app, `:203` test binary), with `catch_discover_tests(Blackjack2Tests)` at `:343`. This round appends free functions to an existing header/cpp and appends TEST_CASEs to an already-registered TU, so no CMake edit is needed; declaring it would make `scope_complete` demand a literal file the round never changes. Confirm by reading the ranges cited below, then leave the file untouched.
- tools/visual_check/_TEMPLATE.py — the manifest bills it as a read, but this round draws nothing and wires no consumer (furniture only), so no visual check is authored. Reading it spends 1,590 tok for nothing.

## Read first
- include/ChartPrimitives.hpp lines 1-149 -- the whole published surface (`Frame`, `Range`, `frame`, `range`, `isFlat`, `scaleX/scaleY`, `polyline`, `Extreme`, `careerSeries`, `movingAverage`); new symbols append at the END of `namespace chart`
- src/ChartPrimitives.cpp lines 1-155 -- the definition style (the guarded-span pattern in `scaleY`/`scaleX`) the new bodies must match
- tests/test_chart_primitives.cpp lines 1-241 -- the file the new cases append to; its 8 existing cases (tag `[ChartPrimitives]`) must stay green and byte-untouched
- .summaries/0.7/PHASE_D0a.md lines 16-60 -- this item's step0 block: FIRST_RED_TEST, milestones, postchecks, DONE_WHEN
- .summaries/0.7/critiques.md lines 27-32 -- the operator's five-point graph rubric verbatim (title / axes+units / evenly spaced intervals / plotted data / legend key)
- .summaries/0.7/DECISIONS_07.md lines 249-268 -- the BINDING answers: D0a-1 density ticks, D0a-2 right gutter, in the operator's own words
- .summaries/0.7/DECISIONS_07.md lines 700-732 -- why the HUD charts are exempt, and the finding that a text legend form already exists
- .summaries/0.7/DECISIONS_07.md lines 925-931 -- R2-3 = (a): the named text line stays the naming mechanism, the gutter swatch is the colour key
- src/StatsDashboard.cpp lines 300-345 -- the tree's named text legend lines (`s.legend = "gold line: ..."`, `:318`, `:334`): the naming mechanism the new geometry must NOT replace
- src/StatsDashboard.cpp lines 1230-1275 -- what a chart hand-places today (the 15 px captions at `:1239`, `:1265`): the defect the furniture replaces
- src/StatsDashboard.cpp lines 1330-1360 -- `legendLines = 2` band reservation and how `chart::Frame topFrame{w*0.12f, w*0.88f, ...}` is built from world fractions: the shape a caller uses
- include/StatsDashboard.hpp lines 160-190 -- `ProgressChartSpec` (id/title/yQuantity/unit/xRange/legend/plotsData): the naming vocabulary legend entries speak to
- include/PresentationLayout.hpp lines 860-975 -- `kProgressTitleHeight/CaptionHeight/LegendHeight/BandGap`, `ProgressPanelLayout`, `progressPanelLayout()`: the existing reserve-a-band convention the new slots must agree with
- include/Constants.hpp lines 185-200 -- `Constants::Hud::CHART_TITLE / CHART_XAXIS / CHART_TICK / CHART_LABEL_FONT / CHART_TITLE_FONT / CHART_Y_GRIDLINES`: the strip vocabulary already in the tree
- CMakeLists.txt lines 125-135, 200-212, 255-270, 340-345 -- READ ONLY, to confirm both files are already registered so you know you must NOT edit it
- Do NOT open: `src/GameRenderer.cpp` whole, `src/Game.cpp` whole, `src/InputHandler.cpp` whole, `include/Game.hpp` whole (16,703 tok), `include/nlohmann/json.hpp` (~230,000 tok, HTTP 400), `src/StatsDashboard.cpp` outside the three ranges above, `include/PresentationLayout.hpp` outside 860-975, `src/HUD.cpp` whole, `.summaries/0.4/CONTEXT.md`, `.summaries/0.6/LEDGER.md`, `.summaries/0.6/METRICS.jsonl`, anything under `build/`
- Estimated read: ~51,500 chars ≈ 12,900 tok (cap 25,000). Read each range ONCE; do not re-read a file to "check" it — quote from the copy you already have.

## Do exactly
1. **Write the failing tests FIRST and confirm they are RED.** Append to `tests/test_chart_primitives.cpp` these TEST_CASEs, each **name starting with the literal `Chart:axes:`** (that prefix is what `ctest -R "Chart:axes:"` runs, and postcheck 3 greps the file for it), Catch2 tags `"[ChartPrimitives][axes]"`:
   - `Chart:axes: ticks are evenly spaced across a Range` — `Range{0,1000}`, `count=5`, `hasData=true` yields values 0, 250, 500, 750, 1000 and positions with a constant |delta| (a distance on the axis equals a fixed change in value).
   - `Chart:axes: a flat range yields at least one tick and never divides by zero` — `Range{7,7}` with data yields ≥ 1 tick, every `pos` finite, every `value == 7`.
   - `Chart:axes: an empty series yields an empty tick set and finite boxes` — `chart::range({})` + `hasData=false` yields an EMPTY tick vector, and every box returned by `axesLayout` is finite (no NaN/inf).
   - `Chart:axes: a 3-series legend's rows are disjoint from each other and from the plot at 1280x720 and 1024x640` — 3 named series; every row pair disjoint, every row disjoint from the plot frame, the whole column inside the draw size, at BOTH sizes. **`INFO`/`CAPTURE` the failing rect pair so the red run prints it** (milestone 1).
   - `Chart:axes: an axis label reserves its measured box and pushes the plot in` — a long unit label ("bankroll at each shoe end, in chips") yields a box with width > 0 and height > 0, and the plot returned by `insetForLabels` no longer intersects that box, at 1280x720 and 1024x640.
   - `Chart:axes: autoTickCount is density-driven and clamped 3-7` — D0a-1: `round(axisLengthWorld / 60)` clamped to [3,7]; assert 172.8 → 3 (the Progress plot band at 1024x640), 320 → 5, 778 → 7, 10 → 3.
   - `Chart:axes: the title slot sits above the plot and pushes it down` — the title box is disjoint from the pushed plot and inside the draw size at both sizes.
   - `Chart:axes: axesLayout is the one call and its parts never collide` — the bundle: title, both labels, both tick sets and the legend pairwise disjoint from the plot and inside the draw size at 1280x720 AND 1024x640.
   To get a red that RUNS (not a compile error), FIRST declare the new signatures in the header with stub bodies in the .cpp (`return {};` / zero-area rects), then `cmake --build build -j4 && ctest --test-dir build -R "Chart:axes:" --output-on-failure`. Record the assertion failures and the printed colliding rect pair, and name the ids from `ctest --test-dir build -N | grep "Chart:axes:"` in the report.
2. **Add the geometry** — declarations at the END of `namespace chart` in `include/ChartPrimitives.hpp`, bodies at the END of `src/ChartPrimitives.cpp`. Add `#include <string>` to the header's include block (it has none today; `std::string` members need it). Append, never insert: no existing signature's bytes change, no existing enum touched.
   - `enum class Axis { X, Y };`
   - `struct Tick { double value = 0.0; float pos = 0.0f; };`
   - `std::vector<Tick> axisTicks(const Range& r, bool hasData, std::size_t count, const Frame& f, Axis axis);` — `count` ticks INCLUSIVE of both ends, step `(hi-lo)/(count-1)`; `hasData == false` → EMPTY; flat range WITH data → ONE tick at the constant value (never divide by a zero span); `count <= 1` → empty.
   - `std::size_t autoTickCount(float axisLengthWorld);` — `round(axisLengthWorld / kChartTickSpacingWorld)` clamped to [3, 7].
   - `struct LabelSlot { Frame box; std::string text; bool fits = true; };`
   - `LabelSlot titleSlot(const std::string& text, float fontPx, const Frame& plot, sf::Vector2f drawSize);` — a strip above the plot.
   - `struct AxisLabels { LabelSlot x; LabelSlot y; };` and `AxisLabels axisLabels(const std::string& xText, const std::string& yText, float fontPx, const Frame& plot, sf::Vector2f drawSize);` — y label in the LEFT gutter, vertically centred on the plot; x label in the strip below the plot.
   - `Frame insetForLabels(const Frame& plot, const AxisLabels& labels);` — the plot pushed in so no label box can be drawn over the curve.
   - `struct LegendEntry { std::string name; sf::Color color{}; };` (name = the naming mechanism, colour = the key the text cannot express)
   - `struct LegendRow { Frame swatch; Frame text; };`
   - `std::vector<LegendRow> legendRows(const std::vector<LegendEntry>& series, const Frame& plot, sf::Vector2f drawSize, float rowHeightWorld);` — the column sits in the plot's **RIGHT gutter**: strictly right of `plot.right`, inside `drawSize.x`, rows stacked top-to-bottom, pairwise disjoint; if the gutter has no room, return rows with zero-area boxes (finite, non-overlapping) — never a row that overlaps the plot.
   - `struct AxisLayout { Frame plot; LabelSlot title; AxisLabels labels; std::vector<Tick> yTicks; std::vector<Tick> xTicks; std::vector<LegendRow> legend; };`
   - `AxisLayout axesLayout(const std::string& title, const std::string& yText, const std::string& xText, const Range& r, bool hasData, const std::vector<LegendEntry>& series, const Frame& plot, sf::Vector2f drawSize, float fontPx, float rowHeightWorld);` — **the ONE call a chart makes**: title strip, labels, inset plot, density ticks, gutter legend, in that order.
   - Text measurement is a **convention, not a font read** (no `sf::Text` in a headless TU): `inline constexpr float kChartGlyphAdvance = 0.55f;` (`width = text.size() * fontPx * 0.55f`), `inline constexpr float kChartLineHeight = 1.25f;` (`height = fontPx * 1.25f`), `inline constexpr float kChartTickSpacingWorld = 60.f;`, `inline constexpr std::size_t kChartMinTicks = 3;`, `kChartMaxTicks = 7;`. Say so in the header comment and in the report: a visual check that needs real ink measures with `sf::Text`.
   - Every box derives from `drawSize` (world units) and the plot's fractions — no hard-coded pixel offsets, no `window.getSize()`.
3. **Prove the checks non-vacuous.** Break `legendRows` (stack all rows at the same y, INSIDE the plot) and `axisTicks` (drop the flat guard) and watch the tagged group go red; restore, re-run, green. Record both red outputs in the report.
4. **Write the report at `.summaries/0.7/RESULT_D0a.md`** (that file only — never the repo-root `RESULT.md`). It MUST contain a line starting at column 0 with `AXES-CONTRACT:` naming every new symbol and the one call (`chart::axesLayout`) a chart makes to satisfy the rubric's five points. Record there: the red run's test ids and the printed colliding rect pair; the D0a-1 answer as implemented (one y tick per ~60 world units, clamped 3-7, asserted at 1024x640); the D0a-2 answer as implemented (legend keyed in the frame's RIGHT GUTTER, swatch column = colour key, named text line stays the naming mechanism per R2-3(a)); and the HUD exemption with its measured reason (one series per chart, `src/HUD.cpp:358`, `:388`, `grep -i legend src/HUD.cpp` empty).
5. **Re-run the full suite**: `cmake --build build -j4 && ctest --test-dir build -j4 --output-on-failure`, then `-j8`, then `ctest --test-dir build -N | tail -1` (must be ≥ 686 and ≥ the count you started with), then a clean configure+build in a fresh dir: `cmake -B /tmp/bj_clean_d0a -S . && cmake --build /tmp/bj_clean_d0a -j4` exits 0.
6. Commit: `feat(D0a): chart:: axis, tick, axis-label and legend primitives -- shared graph furniture`.

## Acceptance
- The `Chart:axes:` cases went **red first** (with the colliding rect pair printed) and are **green**: `ctest --test-dir build -R "Chart:axes:"` prints `100% tests passed`.
- Ticks are evenly spaced over a `Range` (0, 250, 500, 750, 1000 for {0,1000} at count 5) and safe on a flat range (≥ 1 tick, no division) and an empty series (empty tick set, all boxes finite).
- Legend rows and axis-label boxes do not overlap each other, the plot frame, or the draw size at **1280x720 AND 1024x640**; the title slot reserves its strip and pushes the plot down; the label box reserves its measured box and the inset plot no longer intersects it.
- `axisTicks`, `axisLabels`, `legendRows` appear in `include/ChartPrimitives.hpp` as **declarations** (not inside a comment there).
- `.summaries/0.7/RESULT_D0a.md` carries a line beginning `AXES-CONTRACT:` at column 0 (the harness folds that file into root `RESULT.md` after the leg and BEFORE the postchecks, so `grep -q "^AXES-CONTRACT:" RESULT.md` passes).
- The 8 pre-existing `chart::` cases are byte-untouched and green; the pre-existing `chart::` signatures are byte-unchanged.
- Breaking `legendRows` and `axisTicks` makes the tagged group go red (non-vacuity), and restoring makes it green.
- Suite ≥ 686 at the end, green at `-j4` and `-j8`; clean configure in a fresh directory exits 0; the developer's real profile md5 unchanged across the suite; `git status --porcelain` empty (the pre-dirty `.summaries/0.7/LEDGER.md`, `TASK.md`, `PHASE_LEDGER.md` are the harness's, not yours).

## Guardrails
- Gates RUN their cases: the feature gate is `ctest -R "Chart:axes:"` reaching `100% tests passed`, never a test count. The 686 floor is the harness's (measured at `c815905`), not a number you write.
- APPEND, never INSERT: `chart::` gains free functions at the end of the header; existing signatures keep their bytes. `Tab`, `AppMode`, `MenuOption`, `ShoeMode`, `Branch` are not touched — no new enum value anywhere.
- Pure geometry only: no `sf::RenderWindow`, no `sf::Text`, no `Game&`, no drawing, **no consumer wired** — D1a/D1b/D2b/D8b are the consumers, not this round. No renderer file is edited: this is furniture, not redecoration.
- World units, never window pixels: every box is a fraction of the draw size the caller passes; legibility asserted at 1280x720 and 1024x640, not 1600x900.
- ASCII only for any string reaching `sf::Text` (U13); the legend names are ASCII.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file — `axisTicks`/`axisLabels`/`legendRows` in the header appear only as real declarations; `Chart:axes:` in the test file appears only in real TEST_CASE names.
- The report is `.summaries/0.7/RESULT_D0a.md`. Do NOT rewrite the repo-root `RESULT.md` — it is ONE shared file and a round that rewrites it erases its predecessors (0.6: C4a destroyed C2a's and C3b's).
- Hermetic: no test touches `~/.local/share/blackjack/saves/`; no per-test `$HOME` guard (process-scope isolation already covers it).
- **Anti-stall (the last leg died this way, at 1675 s with 720 s of no transcript advance):** build incrementally (`cmake --build build -j4`, never a fresh configure of `build/`), run the full suite at most twice, never re-read a file you have already read, and append to the report as you go so the transcript keeps advancing. No command that can run silent for more than ~5 minutes.

## Do NOT touch
- src/StatsDashboard.cpp
- src/SimLabSurface.cpp
- src/GameRenderer.cpp
- src/Game.cpp
- src/InputHandler.cpp
- include/nlohmann/json.hpp
- .summaries/0.4/CONTEXT.md
- .summaries/0.6/LEDGER.md
- .summaries/0.6/METRICS.jsonl

(Reading the cited ranges of `src/StatsDashboard.cpp` is required; editing it is not. `CMakeLists.txt` is in scope-by-drop: read the cited ranges, change nothing.)

## Carry over
- D1a, D1b, D2b, D8b call `chart::axesLayout` (or its parts) — they must not hand-place captions again; the contract is the `AXES-CONTRACT:` line in root `RESULT.md`.
- D0a-1 (density ticks, ~60 world units, clamp 3-7, asserted at 1024x640) and D0a-2 (right-gutter swatch column, HUD exempt) are recorded in `.summaries/0.7/RESULT_D0a.md`; D8b-3 inherits the same tick rule, D8b consumes the legend answer.
- R2-3(a): the named text legend line (`ProgressChartSpec::legend`, layout-reserved by `legendLines` at `src/StatsDashboard.cpp:1343-1345`) stays the naming mechanism; the gutter swatch is only the colour key. Wiring that into the dashboard is a later round's job, not D0a's.
- Text measurement is a convention (`kChartGlyphAdvance`, `kChartLineHeight`), not a font read; a visual check that needs real ink must measure with `sf::Text`.
- `CMakeLists.txt` is untouched by design: the TU is registered at `:262`, the .cpp at `:129`/`:203`, `catch_discover_tests` at `:343` — a new TEST_CASE name becomes a ctest test with no CMake edit.
- Suite floor 686 at `c815905`; this round adds 8 named cases, so the count grows — never quote a stale number.
- The prior D0a leg (2026-11-28 19:03Z) stalled with NO source work; the preserved cache says "NO SOURCE WORK ... the item is re-dispatched with fresh context", and the tree is clean at `71b9e0e` with no `axisTicks`/`axisLabels`/`legendRows` anywhere — nothing to restore, nothing to tidy.
