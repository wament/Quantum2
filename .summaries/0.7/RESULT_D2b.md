# RESULT: D2b — the Lab plot gets a named minimum height; the 12 result rows go to two columns with a measured-box pitch

PLOT-GEOMETRY: the plot's minimum height is `0.30` of the world height (`kSimLabPlotMinHeightFrac = 0.30f`), floored additionally by a `1:6` height:width ratio (`kSimLabPlotMinRatio`) and by the absolute 24-unit floor (`kSimLabPlotMinHeight`); the plot is placed FIRST and the row block gets the rest. The row pitch's new unit is **the pair of measured line boxes plus the surface's clearance** — `pitch = 0.5f * (own + next) + kSimLabRowClearance`, i.e. 22 world units for two 14 pt rows (line box 20 each, clearance 2) and 27 across a 22 pt seed pair (line box 32), never the constant `kSimLabRowMinPitch` as a floor. The 12 rows are laid out in TWO COLUMNS (`kSimLabRowColumns = 2`, `rowsPerColumn = 6`); the row table and its key order are unchanged, the column index is layout.

## Measured BEFORE (the red state, printed by the `SimLab:plot:` cases)

The plot is the row block's leftover, so it lands on the 24-unit floor at every size:

```
[SimLab:plot] 1600x900 plot height (world units): 24  fraction of world height: 0.0266667
[SimLab:plot] 1280x720 plot height (world units): 24  fraction of world height: 0.0333333
[SimLab:plot] 1024x640 plot height (world units): 24  fraction of world height: 0.0375
[SimLab:plot] 1600x900 height:width ratio: 1:53.3333
[SimLab:plot] 1280x720 height:width ratio: 1:42.6667
[SimLab:plot] 1024x640 height:width ratio: 1:34.1334
```

The three column cases are red by COMPILE — the model has no such members:

```
error: 'const struct PresentationLayout::SimLabResultsLayout' has no member named 'columns'
error: ... has no member named 'rowColumns'
error: ... has no member named 'rowLefts'
error: ... has no member named 'rowRights'
error: ... has no member named 'firstOverflowingRow'
error: 'simlab::SimLabSurface' has no function named 'slotXAt'
```

The full-suite build names them too (`cmake --build build -j8`, 43 errors, exit 2):

```
tests/test_presentation_layout.cpp:696:19: error: 'const struct PresentationLayout::SimLabResultsLayout'
  has no member named 'firstOverflowingRow'
... has no member named 'columns' / 'rowColumns' / 'rowLefts' / 'rowRights'
gmake[2]: *** [.../test_presentation_layout.cpp.o] Error 1
gmake: *** [Makefile:101: all] Error 2
```

and a one-file probe against the pre-change headers (`git show HEAD:` copies, compiled with
`g++ -fsyntax-only`, never read) names the remaining two:

```
error: 'const struct PresentationLayout::SimLabResultsLayout' has no member named 'plotMinHeightFrac'
error: 'slotXAt' is not a member of 'simlab'; did you mean 'slotYAt'?
```

## Measured AFTER

The plot now honours its named minimum at all three sizes (printed by the `SimLab:plot:` cases):

```
[SimLab:plot] 1600x900 plot minimum (world units): 270  honoured plot minimum fraction: 0.3
[SimLab:plot] 1280x720 plot minimum (world units): 216  honoured plot minimum fraction: 0.3
[SimLab:plot] 1024x640 plot minimum (world units): 192  honoured plot minimum fraction: 0.3
[SimLab:plot] 1600x900 height:width ratio: 1:4.74074
[SimLab:plot] 1280x720 height:width ratio: 1:4.74074
[SimLab:plot] 1024x640 height:width ratio: 1:4.26667
```

So the fraction went 0.0267 → 0.30, 0.0333 → 0.30, 0.0375 → 0.30, and the ratio went
1:53.3 → 1:4.74, 1:42.7 → 1:4.74, 1:34.1 → 1:4.27. At 16:9 the 0.30 height fraction is what
binds (the ratio lands ~0.21, above the 1:6 floor); the ratio floor is what protects a wide/short
window.

Two columns, per-column bands and the pitch (printed by the column case):

```
[SimLab:plot] 1600x900 column 0 pair 0/1 own band [440.5, 497.75) next band [499.75, 569) pitch 59.25
[SimLab:plot] 1600x900 column 0 pair 1/2 own band [499.75, 569)   next band [571, 628.25)  pitch 71.25
[SimLab:plot] 1024x640 column 0 pair 0/1 own band [326.1, 362.55) next band [364.55, 413)  pitch 38.45
[SimLab:plot] 1024x640 column 0 pair 1/2 own band [364.55, 413)   next band [415, 451.45)  pitch 50.45
```

Every band's bottom is strictly below the next band's top (the 2-unit clearance is the gap), so
**no within-column pair intersects at any of the three sizes** — `collidingA/collidingB` stay -1.

Cross-column (a long value in column 1 vs column 2's label) — the widest measured row always
clears the column it was given, so the x bands are disjoint:

```
[SimLab:plot] 1600x900 column width: 640     widest measured row: 481.25
[SimLab:plot] 1600x900 cross-column pair 0/6 x bands [388.125, 571.875) and [1045.62, 1194.38)
[SimLab:plot] 1024x640 column width: 409.6   widest measured row: 342.222
[SimLab:plot] 1024x640 cross-column pair 0/6 x bands [241.867, 372.533) and [663.911, 769.689)
```

The first colliding pair is therefore **none** in either direction at any of the three sizes;
the pairs above are the ones whose y bands intersect, printed so the report can name them.

Fit at all three sizes (nothing dropped, nothing scrolled, no font shrink):

```
[SimLab:plot] 1600x900 visibleRows: 6 fits: yes firstOverflowingRow: -1 pitch: 58.25
[SimLab:plot] 1280x720 visibleRows: 6 fits: yes firstOverflowingRow: -1 pitch: 43.85
[SimLab:plot] 1024x640 visibleRows: 6 fits: yes firstOverflowingRow: -1 pitch: 37.45
```

`visibleRows` is per-column capacity (6 per column × 2 columns = the Lab's 12 rows), `fits` is
true, and `firstOverflowingRow` is -1 — a row that cannot fit would be reported there, never
dropped.

## OPEN_DECISIONS — the operator's calls, not mine

- **D2b-1 = (b) 0.30 of the world height.** The plot's minimum height is a fraction of the
  world rect, so no window pixel enters the layout.
- **D2b-2 = (d) TWO COLUMNS of rows** — no scroll, no font shrink, nothing dropped. `kResultRowCount`
  stays 12; the row table stays append-only and `slotYAt()` keeps resolving every key; the column
  index lives in the layout (`rowColumns`), never in the data.
- **D2b-3 = (a) 1:6 height:width floor.** The 0.30 height fraction does the real work at 16:9
  (the ratio lands ~0.21–0.23, comfortably above the floor); the ratio floor is what protects a
  wide/short window (1920x1080 letterboxed, any future non-16:9 view).

## Colliding pairs (per column and cross-column)

`collidingA` and `collidingB` are **both -1 at 1600x900, 1280x720 and 1024x640** — no within-column
y collision and no cross-column x collision. The pairs the cases print (the ones whose y bands
intersect, whose x bands are disjoint) are in the "Measured AFTER" block above.

## What changed (file:line)

- `include/PresentationLayout.hpp`
  - `:709` `kSimLabRowClearance = 2.f`; `:740` `kSimLabPlotMinHeightFrac = 0.30f`; `:743`
    `kSimLabPlotMinRatio = 1.f/6.f`; `:750` `kSimLabRowColumns = 2`; `:756` `kSimLabGlyphAdvance = 8.75f`
    (derived: the measured worst-case advance is 0.625 em, so the Lab's 14 pt row is 8.75 design units
    per glyph); `:762` `kSimLabLongestRowGlyphs = 56`; `:767` `simLabRowTextWidth()`.
  - `:797-812` — the struct's appended fields (`setupBandBottom`, `plotMinHeightFrac`, `plotHeight`,
    `plotHeightRatio`, `columns`, `rowsPerColumn`, `rowColumns`, `rowLefts`, `rowRights`,
    `rowCentresX`, `firstOverflowingRow`, `collidingA/collidingB`). Nothing existing was moved or renamed.
  - `:821-1013` — the model: `:821` forward declaration, `:824-828` the 3-arg form (signature unchanged,
    it delegates with the authored worst-case length), `:830-1013` the core — the plot is placed FIRST
    (`:883` `plotMin = max(worldH * 0.30, textWidth * 1/6, 24)`), the results stack is bounded by the
    header's bottom only (`:876`), the rows are split into columns (`:896`), each pair's pitch is
    `0.5 * (own + next) + clearance` (`:968`), the leftover room is spread per column, and the
    fit/overflow/collision state is reported.
  - `:1017-1085` — the text-aware overload `simLabResultsLayout(worldW, worldH, rowTexts)`: same model,
    bands refined to the real strings (`:1027`), collisions and overflow reported.
  - The token `plotMinHeightFrac` appears only as the field declaration (`:797`) and its assignment
    (`:888`) — never in a comment in this header.
- `include/SimLabSurface.hpp:107` — `Slot::xFrac` appended at the END of the struct;
  `:141` — `float slotXAt(const std::string& key, float worldW);` declared next to `slotYAt`.
- `src/SimLabSurface.cpp:169-172` — the hand-placed slots carry `xFrac = 0.5f` (centred, as before);
  `:186-195` — `rowGeometry()` pushes the SAME keys in the SAME order with `xFrac` from the model's
  `rowCentresX[i] / 1600.f`; `:213-219` — `slotXAt()` mirrors `slotYAt()`. `plotFrame()` is unchanged
  in shape (fractions of the draw size) and inherits the honoured minimum through the model.
- `src/GameRenderer.cpp:2177-2193` — `centerAt(x, …)` added and `center` delegates to it with `cx`, so
  the header / setup rows / progress bar / footer are byte-identical in behaviour;
  `:2268` — the gold 22 pt seed line is drawn at `simlab::slotXAt("seed", world.x)`;
  `:2282` — each result row at `simlab::slotXAt(row.key, world.x)`. Font size, colour and pitch basis
  unchanged.
- `tests/test_presentation_layout.cpp:560-745` — the five `SimLab:plot:` cases (`[SimLab][plot][D2b]`)
  at `:589`, `:616`, `:640`, `:682`, `:721`, plus `#include "SimLabSurface.hpp"`, `"BetPolicy.hpp"`,
  `<iostream>`, `<sstream>` after the existing includes (`Constants.hpp` → `Game.hpp` order kept).
- `tests/test_sim_lab_surface.cpp` — the four single-column cases updated to per-column adjacency and
  per-column x bands: `:418-478` (A5 no-overlap), `:537-596` (1280x720 pitch), `:599-656` (1024x640
  pitch), `:658-753` (no band touches the plot/seed/setup/footer, now reading `setupBandBottom`).
  Shared helpers `pairPitchFloor()` (`:519`) and `columnsOf()` (`:528`) name the pair floor and the
  column through the surface's own seams. `:755` "the drawn row table is simLabResultsLayout" is
  untouched and green.

## Test count before / after

- Before: **716** (`ctest --test-dir build -N | grep -c "Test *#"` at the round's start).
- After: **721** — the five `SimLab:plot:` cases added; the four updated cases stay four.
  `100% tests passed, 0 tests failed out of 721`.

## The exact commands and their exit codes

```
cmake --build build -j8 > /tmp/b.log 2>&1; tail -3 /tmp/b.log          # exit 0
ctest --test-dir build -j25 --output-on-failure > /tmp/t.log 2>&1      # exit 0
grep -E 'Failed|tests passed' /tmp/t.log                               # 100% tests passed, 0 tests failed out of 721
ctest --test-dir build -N | grep -c "Test *#"                          # 721
ctest --test-dir build -R "SimLab:plot:" 2>&1 | tail -4               # exit 0, "100% tests passed, 0 tests failed out of 5"
grep -q plotMinHeightFrac include/PresentationLayout.hpp               # exit 0 (field declaration at :797)
grep -q "SimLab:plot:" tests/test_presentation_layout.cpp              # exit 0 (TEST_CASE names only)
grep -q "^PLOT-GEOMETRY:" .summaries/0.7/RESULT_D2b.md                # exit 0 (column 0)
```

The red-first commands (before any code change) and what they printed:

```
cmake --build build -j8 > /tmp/b.log 2>&1                              # exit 2, 43 errors, names columns/rowColumns/rowLefts/rowRights/firstOverflowingRow
ctest --test-dir build -R "SimLab:plot:" 2>&1 | tail -4               # "No tests were found!!!"
./build/Blackjack2Tests "SimLab:plot*"                                 # 2 cases ran, both FAILED with the measured numbers above
g++ -fsyntax-only /tmp/probe.cpp                                       # names plotMinHeightFrac and "'slotXAt' is not a member of 'simlab'"
```

## Still red

Nothing. The full suite is green at 721, and every postcheck in the manifest passes. The only
outstanding work is the visual-script follow-up recorded above (L10's per-column bands need the
column in `--print-layout`, i.e. `include/LayoutDump.hpp` — D8a's seam), which this item
deliberately does not build.

## Visual-script follow-up (recorded, deliberately NOT built here)

`--print-layout` carries only key + y, so `tools/visual_check/check_simulation_lab.py`'s L10
"band between two adjacent rows" probe walks the dump's order, which is now column-major: its
neighbour pairs and its x crop must be re-pointed per column, and that needs the **column** in
the dump — i.e. `include/LayoutDump.hpp`, which is D8a's overlap-guard seam, not this item.
L1/L1b/L5 survive because the row keys do not change (the probes resolve rows by name).

## Setup-screen reservation

The results stack no longer reserves the Setup screen's rows (they are a different screen):
`stackBottom` is the header's bottom only, and the model still reports `setupBandBottom` so
`tests/test_sim_lab_surface.cpp`'s "no band touches the plot frame, the seed row, the setup rows
or the footer" case can still assert the results rows clear them. If a later item draws setup
rows and result rows together, it must re-add the reservation deliberately.

## Seed-line width note

The 22 pt gold seed line and the 14 pt `seed` row share a slot; the seed row's band is 32 units
to cover both. If D2c puts a run list on this screen, the seed line's width (~40 glyphs at 22 pt)
is the widest string in column 1 — measure it, do not widen the column by eye.