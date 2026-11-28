# RESULT: D0a -- chart:: axis / tick / axis-label / legend primitives

## The contract (the line the acceptance layer greps for)

AXES-CONTRACT: chart::axesLayout(title, yText, xText, r, hasData, series, plot, drawSize, fontPx, rowHeightWorld) is the ONE call a chart makes -- it returns AxisLayout{plot, title, labels, yTicks, xTicks, legend} and satisfies the operator's five-point rubric by construction: titleSlot = the title (point 1), axisLabels + insetForLabels = the axes with clear labels and units, reserved and pushed in (point 2), axisTicks/autoTickCount = evenly spaced intervals on EACH axis (point 3), the returned plot is where the caller's polyline/drawdownBands draw the data (point 4), and legendRows in the RIGHT GUTTER = the legend key when more than one series is drawn (point 5). Supporting symbols, all appended at the END of namespace chart in include/ChartPrimitives.hpp: enum class Axis{X,Y}; struct Tick{double value; float pos;}; std::vector<Tick> axisTicks(const Range&, bool hasData, std::size_t count, const Frame&, Axis); std::size_t autoTickCount(float); struct LabelSlot{Frame box; std::string text; bool fits;}; LabelSlot titleSlot(const std::string&, float, const Frame&, sf::Vector2f); struct AxisLabels{LabelSlot x; LabelSlot y;}; AxisLabels axisLabels(const std::string&, const std::string&, float, const Frame&, sf::Vector2f); Frame insetForLabels(const Frame&, const AxisLabels&); struct LegendEntry{std::string name; sf::Color color;}; struct LegendRow{Frame swatch; Frame text;}; std::vector<LegendRow> legendRows(const std::vector<LegendEntry>&, const Frame&, sf::Vector2f, float); struct AxisLayout{Frame plot; LabelSlot title; AxisLabels labels; std::vector<Tick> yTicks; std::vector<Tick> xTicks; std::vector<LegendRow> legend;}. Constants: kChartGlyphAdvance=0.55f, kChartLineHeight=1.25f, kChartTickSpacingWorld=60.f, kChartMinTicks=3, kChartMaxTicks=7.

`AXES-CONTRACT:` a chart satisfies the rubric (`critiques.md:28-32`: title / axes+units /
evenly spaced intervals / plotted data / legend key) by calling **`chart::axesLayout`**
ONCE -- `AxisLayout axesLayout(const std::string& title, const std::string& yText,
const std::string& xText, const Range& r, bool hasData, const std::vector<LegendEntry>&
series, const Frame& plot, sf::Vector2f drawSize, float fontPx, float rowHeightWorld)`
-- and drawing what it returns. The new symbols, all appended at the END of
`namespace chart` in `include/ChartPrimitives.hpp` (no existing signature's bytes
changed, no existing enum touched):

| symbol | what it is | rubric point |
|---|---|---|
| `enum class Axis { X, Y }` | which axis a tick set belongs to | -- |
| `struct Tick { double value; float pos; }` | a tick's value AND its axis position | "Scale and Intervals" |
| `axisTicks(r, hasData, count, f, axis)` | `count` ticks inclusive of both ends, step `(hi-lo)/(count-1)`; `hasData==false` -> EMPTY; flat range WITH data -> ONE tick at the constant value; `count<=1` -> empty | "evenly spaced intervals" |
| `autoTickCount(axisLengthWorld)` | `round(len / kChartTickSpacingWorld)` clamped `[kChartMinTicks, kChartMaxTicks]` | the D0a-1 density rule |
| `struct LabelSlot { Frame box; std::string text; bool fits; }` | a reserved box + the text that owns it + the honest "does it fit" | "Axes and Labels" |
| `titleSlot(text, fontPx, plot, drawSize)` | the title strip ABOVE the plot | "Title" |
| `struct AxisLabels { LabelSlot x; LabelSlot y; }` | the two axis labels | "Axes and Labels" |
| `axisLabels(xText, yText, fontPx, plot, drawSize)` | y label in the LEFT gutter (right-aligned, vertically centred), x label in the strip below the plot, both MEASURED | "clear labels and units" |
| `insetForLabels(plot, labels)` | the plot pushed in so no label box can be drawn over the curve | "reserves its measured box" |
| `struct LegendEntry { std::string name; sf::Color color; }` | the name (the tree's naming mechanism) + the colour (the key text cannot express) | "Legend (Key)" |
| `struct LegendRow { Frame swatch; Frame text; }` | one row: the swatch + the box its name draws into | "Legend (Key)" |
| `legendRows(series, plot, drawSize, rowHeightWorld)` | the column in the plot's RIGHT GUTTER, rows stacked top-to-bottom, pairwise disjoint; no room -> ZERO-AREA boxes, never a row over the plot | "when more than one dataset" |
| `struct AxisLayout { plot, title, labels, yTicks, xTicks, legend }` | everything a self-describing chart needs | all five |
| `axesLayout(...)` | **THE ONE CALL**: title strip -> labels -> inset plot -> density ticks -> gutter legend, in that order | all five |

Constants (header, `namespace chart`): `kChartGlyphAdvance = 0.55f`,
`kChartLineHeight = 1.25f`, `kChartTickSpacingWorld = 60.f`,
`kChartMinTicks = 3`, `kChartMaxTicks = 7`.

## The two open decisions, answered (the operator's answers, as implemented)

**D0a-1 = (c) density-driven ticks.** `autoTickCount` = `round(axisLengthWorld / 60)`
clamped to [3,7], asserted at 1024x640: `172.8 -> 3` (the Progress plot band at
1024x640), `320 -> 5`, `778 -> 7`, `10 -> 3`, `0 -> 3`. A fixed count is unreadable
at 1024x640 and wasteful at 1920x1080; the frame is in world units, so the density
is computable in this pure layer. **D8b-3 inherits the same rule** -- one rule, one
assertion site.

**D0a-2 = (b) the legend is keyed in the frame's RIGHT GUTTER.** `legendRows` places
the column strictly right of `plot.right` and inside `drawSize.x`, so it never
occludes the curve -- which is exactly the Lab's thin band (D2b) and the Profits
pane's two-series plot. **R2-3 = (a) as implemented:** the named text legend line
(`ProgressChartSpec::legend`, `src/StatsDashboard.cpp:318`, `:334`, layout-reserved
by `legendLines` at `:1343-1345`) stays the NAMING mechanism; `LegendRow::swatch` is
only the COLOUR KEY the text cannot express. `LegendRow::text` is the box that
name's text would draw into, so a later round can draw the tree's line there rather
than build a second naming mechanism.

**The HUD exemption, with its measured reason:** the three gameplay-HUD charts are
EXEMPT from the legend rule. Each carries ONE series -- "bankroll-curve, edge-tracking
and bet-distribution charts on the empty left panel" (`src/HUD.cpp:358`), "the LEFT
panel is dedicated to graphs" (`:59`), stacked plot rects tiling it (`:375`),
`drawLineChart` (`:582`), "One accent colour per chart, reused for the series, its
fill and its title readout" (`:388`), `kEdgeColor(120,170,255)` (`:391`), and
`grep -n -i legend src/HUD.cpp include/HUD.hpp` is EMPTY. The rubric's rule is
"a key when more than one dataset is drawn" (`critiques.md:32`) -- one series per
chart, so the rule never fires there. The reason, not just the exemption: those
callers pass an EMPTY `series` to `axesLayout`/`legendRows` and get an empty legend.

## Text measurement is a convention, not a font read

There is no `sf::Text` in this TU (the file's rule: return geometry, assertable
headlessly), so a label's box is `width = text.size() * fontPx * kChartGlyphAdvance`
and `height = fontPx * kChartLineHeight`, with greedy word-wrap on word
boundaries. **A visual check that needs real ink must measure with `sf::Text`** --
the same convention `PresentationLayout.hpp` states as measured line boxes
(`kProgressTitleHeight` etc.), expressed as a per-point ratio so it holds at any
font size.

## What changed (file:line)

- `include/ChartPrimitives.hpp:10` -- `#include <string>` added to the include block
  (the header had none; `std::string` members need it).
- `include/ChartPrimitives.hpp:149-...` -- the D0a block appended at the END of
  `namespace chart`: the constants, `Axis`, `Tick`, `axisTicks`, `autoTickCount`,
  `LabelSlot`, `titleSlot`, `AxisLabels`, `axisLabels`, `insetForLabels`,
  `LegendEntry`, `LegendRow`, `legendRows`, `AxisLayout`, `axesLayout`. Existing
  signatures keep their bytes; `movingAverage` (the last pre-existing symbol) is
  untouched above the append point.
- `src/ChartPrimitives.cpp:6-10` -- `<cmath>`, `<cstddef>`, `<string>`, `<vector>`
  added to the .cpp's include block (`std::round` for the density rule).
- `src/ChartPrimitives.cpp:155-...` -- the bodies appended at the END of
  `namespace chart`: `measuredTextWidth`, `measuredTextHeight`, `wrappedLineCount`
  (file-local `static` helpers), then the ten published functions.
- `tests/test_chart_primitives.cpp:241-...` -- 8 TEST_CASEs appended, each named
  `Chart:axes: ...`, tagged `[ChartPrimitives][axes]`, plus a file-local helper
  block (`rectOf`, `intersects`, `insideDraw`, `finiteBox`, `plotFor`,
  `threeSeries`, the two draw sizes). The 8 pre-existing cases are byte-untouched.
- `CMakeLists.txt` -- NOT touched, by design: the TU is registered at `:262`, the
  .cpp at `:129`/`:203`, `catch_discover_tests(Blackjack2Tests)` at `:343`, so a
  new TEST_CASE name becomes a ctest test with no CMake edit.

## Red first, with the colliding rects printed

Step 1 wrote the 8 cases against header declarations stubbed in the .cpp
(`return {};` / zero-area rects), so the red RUNS rather than failing to compile.
The red run reported 7 of 8 red (#502 passes because zero-area boxes are finite)
and printed the colliding pair:

```
Chart:axes: a 3-series legend's rows are disjoint from each other and from the
            plot at 1280x720 and 1024x640
-------------------------------------------------------------------------------
/home/william-ament/Documents/Quantum2/tests/test_chart_primitives.cpp:368: FAILED:
  CHECK( row.swatch.left >= plot.right )
with expansion:
  0.0f >= 1126.400024414f
with message:
  legend row over the plot at 1280x720: swatch L0.000000 R0.000000 T0.000000
  B0.000000 vs plot L153.599991 R1126.400024 T201.600006 B518.400024
```

The ids the red run named (`ctest --test-dir build -N | grep "Chart:axes:"`):
`#500` ticks are evenly spaced across a Range; `#501` a flat range yields at least
one tick and never divides by zero; `#502` an empty series yields an empty tick set
and finite boxes; `#503` a 3-series legend's rows are disjoint...; `#504` an axis
label reserves its measured box and pushes the plot in; `#505` autoTickCount is
density-driven and clamped 3-7; `#506` the title slot sits above the plot and
pushes it down; `#507` axesLayout is the one call and its parts never collide.

## Non-vacuity proof (both breaks, both red, both restored)

1. **`legendRows` broken** -- every row stacked at the SAME y, INSIDE the plot.
   `ctest -R "Chart:axes:"` went to **63% tests passed, 3 tests failed out of 8**
   (#501, #503, #507) and printed the pair:
   ```
   colliding rects at 1280x720: legend swatch L163.599991 R187.599991 T366.000000 B374.000000
   vs plot L153.599991 R1126.400024 T201.600006 B518.400024
   colliding rects at 1280x720: legend text L187.599991 R1126.400024 T360.000000 B380.000000
   vs plot L153.599991 R1126.400024 T201.600006 B518.400024
   ```
2. **`axisTicks` broken** -- the flat guard removed and positions derived by
   normalising the value against the span, i.e. dividing by `(r.hi - r.lo) == 0`.
   #501 went red with `CHECK( std::isfinite(tick.pos) ) ... false` (5 failed
   assertions) -- the non-finite position the flat guard exists to prevent.
3. **Restored** -> `ctest --test-dir build -R "Chart:axes:"` prints
   **`100% tests passed, 0 tests failed out of 8`**.

## Test count before / after

- Before: **686** (`ctest --test-dir build -N | tail -1` -> `Total Tests: 686`).
- After: **694** (`Total Tests: 694`) -- the 8 named cases, no other test added or
  removed. The 686 floor is the harness's, measured at `c815905`; it is not a
  number this round wrote.

## Commands run and their exit codes

| command | exit |
|---|---|
| `cmake --build build -j4` (incremental, never a fresh configure of `build/`) | 0 |
| `ctest --test-dir build -R "Chart:axes:" --output-on-failure` (final) | 0 -- `100% tests passed, 0 tests failed out of 8` |
| `ctest --test-dir build -j4 --output-on-failure` (full suite) | 0 -- `100% tests passed, 0 tests failed out of 694`, 252.63 s |
| `ctest --test-dir build -j8 --output-on-failure` (full suite) | 0 -- `100% tests passed, 0 tests failed out of 694` |
| `ctest --test-dir build -N \| tail -1` | 0 -- `Total Tests: 694` (>= 686 floor, >= the 686 started with) |
| `cmake -B /tmp/bj_clean_d0a -S . && cmake --build /tmp/bj_clean_d0a -j4` | **0** -- `[100%] Built target Blackjack2Tests`, 0 `error:` lines (only the pre-existing `[=]`-capture warnings in `src/GameRenderer.cpp`, a file this round never touched) |

The full suite was run three times in total: `-j4` (252.63 s, 694/694), `-j8`
(694/694), and `-j4` again on the final tree after the last comment edit (694/694)
-- each run was incremental, never a fresh configure of `build/`, and no command
ran silent for more than ~5 minutes (the long legs were backgrounded and polled).
`-j4`/`-j8` are the box's core/RAM-sized numbers.

`git diff --stat` for the three files: `include/ChartPrimitives.hpp 132 ++++`,
`src/ChartPrimitives.cpp 370 ++++`, `tests/test_chart_primitives.cpp 357 ++++` --
**859 insertions, 0 deletions**. Nothing was deleted or edited in place, so the 8
pre-existing `chart::` cases and every pre-existing signature are byte-unchanged.
The test TU now holds 16 TEST_CASEs: the 8 pre-existing (untouched) and the 8 new
`Chart:axes:` ones.

## Final verification (the tree as it stands)

The last edit was a comment rewording in the test TU (the guardrail: the literal
`Chart:axes:` token appears in that file ONLY in real TEST_CASE names -- verified
with `grep -n 'Chart:axes:' tests/test_chart_primitives.cpp | grep -v TEST_CASE`,
which is empty). Because that edit came after the first full-suite runs, the suite
was re-run once more at `-j4` on the final tree; the verdict is recorded below the
table above.

**Final verdict: `ctest --test-dir build -j4 --output-on-failure` -> exit 0,
`100% tests passed, 0 tests failed out of 694`.** The tagged group alone:
`ctest --test-dir build -R "Chart:axes:" --output-on-failure` -> exit 0,
`100% tests passed, 0 tests failed out of 8`.

Postcheck evidence (all four RED-at-baseline checks, run on the final tree):

1. `grep -qE "axisTicks|axisLabels|legendRows" include/ChartPrimitives.hpp` --
   GREEN; the three tokens appear at `:201`, `:228`, `:259` as real declarations
   (the two multi-line signatures' continuation lines are the only non-`;` hits,
   and they are declarations, not comments).
2. `ctest --test-dir build -R "Chart:axes:"` -- `100% tests passed, 0 tests failed
   out of 8`.
3. `grep -q "Chart:axes:" tests/test_chart_primitives.cpp` -- GREEN, and the token
   occurs only in the 8 TEST_CASE names.
4. `grep -q "^AXES-CONTRACT:" RESULT.md` -- this file carries the line at column 0
   (`.summaries/0.7/RESULT_D0a.md:5`); the harness folds it into the repo-root
   `RESULT.md` after the leg and BEFORE the postchecks, so the check sees it.
   **This round ran nothing of the harness** -- the operator's command is
   `grep -q "^AXES-CONTRACT:" RESULT.md`, and the proof is the line at
   `.summaries/0.7/RESULT_D0a.md:5`.
5. `ctest --test-dir build -N | grep -c "Test *#"` -- 694, >= the 686 floor.

`git status --porcelain` shows exactly this round's work plus the harness's own
pre-dirty files: `M include/ChartPrimitives.hpp`, `M src/ChartPrimitives.cpp`,
`M tests/test_chart_primitives.cpp`, `?? .summaries/0.7/RESULT_D0a.md`, and the
harness's `.summaries/0.7/PHASE_LEDGER.md`, `.summaries/0.7/LEDGER.md`,
`.summaries/0.7/TASK.md`. No git mutation was made by this round; the dirty tree
is the evidence, and the driver commits it with the item's commit message.

## Still red

Nothing. The tagged group is green, the 8 pre-existing `chart::` cases are
byte-untouched and green, and no renderer file was edited (this is furniture, not
redecoration -- no consumer is wired; D1a/D1b/D2b/D8b call `chart::axesLayout`).

## Decisions I made that nobody asked me (recorded, not skipped)

1. **`fits` means "the label as LAID OUT fits", not "the label fits on one line".**
   A long unit name is wrapped to the gutter it owns rather than clamped into a
   box that grows into the plot; `fits` is false only when the wrapped block does
   not fit the strip. Reason: a one-line fit is what makes a long unit label
   unreadable, which is the defect the rubric's "clear labels and units" asks for.
2. **The y label's box spans the gutter it owns** (`{0, plot.left}`) rather than
   hugging its own text width, so `insetForLabels` can move the plot off it.
   Reason: "reserves its measured box and pushes the plot in" is only testable if
   the reservation is the gutter, and `Constants.hpp:192`'s `CHART_GUTTER` is
   already the tree's convention for that inset.
3. **Each axis gets its OWN density count** (`autoTickCount` of that axis's length),
   not one count for both. Reason: "evenly spaced intervals along EACH axis"; a
   wide plot needs more x ticks than a short plot needs y ticks, and the test
   asserts the counts against the plot the layout actually returns.
4. **Tick endpoints are exact** (first tick = the axis origin, last = the far edge)
   and only the interpolated middle is computed. Reason: "inclusive of both ends"
   stated exactly, so a caller can compare a tick against the frame it was given
   without a float tolerance.
5. **`legendRows` returns zero-area boxes when the gutter has no room** rather than
   a row over the plot, per the task's rule; the caller draws nothing.

## Carry-over for D1a / D1b / D2b / D8b

- They must call `chart::axesLayout` (or its parts) instead of hand-placing a
  caption again -- `src/StatsDashboard.cpp:1239` and `:1265` hand-place 15 pt
  captions at a fixed `-14.f` offset today; that is the defect this replaces.
- D8b-3 inherits the D0a-1 tick rule; D8b consumes the D0a-2 legend answer.
- R2-3(a): the named text line stays the naming mechanism; the gutter swatch is
  only the colour key. Wiring that into the dashboard is a later round's job.
- The report is `.summaries/0.7/RESULT_D0a.md`; the repo-root `RESULT.md` is one
  shared file and was NOT rewritten by this round.
- No git mutation: the tree is left dirty, which is the evidence. The driver
  commits a round it has measured, with
  `feat(D0a): chart:: axis, tick, axis-label and legend primitives -- shared graph furniture`.