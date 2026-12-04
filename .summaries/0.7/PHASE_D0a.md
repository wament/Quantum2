# PHASE D0a -- chart:: axis, tick, axis-label and legend primitives (critiques.md:27-32)

PHASE: D0a. GOAL: give every chart ONE shared set of axis / tick / axis-label / legend primitives, so D1a, D1b, D2b and D8b satisfy the operator's five-point graph rubric by CALLING them instead of hand-placing text. DEPENDS_ON: none. Exemplar: `.summaries/0.5/PHASE_B4.md`.
THE GROUND TRUTH: `include/ChartPrimitives.hpp` (7,695 B = 1,924) publishes `frame`, `range`, `isFlat`, `scaleY`, `scaleX`, `polyline`, `drawdownBands`, `runningPeak`, `movingAverage`, `bucketExtremes`, `careerSeries`. `grep -nE 'axisTicks|axisLabels|legendRows' include/ChartPrimitives.hpp` is EMPTY today: no axis geometry, no tick spacing, no legend box. Every chart hand-places its one caption -- `src/StatsDashboard.cpp:1236` ("Bankroll progression over rounds"), `:1264` ("Per-round net profit"), `:1351`/`:1427` (Progress frames). The rubric (critiques.md:28-32) demands a title, labelled axes with units, evenly spaced intervals, plotted data, and a legend when more than one series is drawn. Nothing in the tree can produce four of those five today.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. never count tests as the gate.
- Point-in-time claims: `git cat-file -e <sha>:<path>`, never `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: `chart::` gains free functions at the end of the header; existing signatures keep their bytes. `Tab`, `AppMode`, `MenuOption` are NOT touched.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`. A session that must not touch the profile uses the ONE predicate `persistsProgress()`.
- WORLD UNITS, never window pixels: every frame is a fraction of the DRAW SIZE (this file's own rule); legibility asserted at 1280x720 and 1024x640, not 1600x900. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No $HOME guard per test.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (measured by the harness at c815905, 2026-11-28). The floor is the harness's, NOT a number the coder writes. The floor COUNTS tests; the `-R "<tag>"` check is what RUNS them (trap 32).

```step0
ORDER: 1
ITEM: D0a
TITLE: chart:: axis / tick / axis-label / legend primitives -- the shared graph furniture
GOAL: Add the pure geometry that makes a chart self-describing: a tick set of evenly spaced values across a Range, an axis-label slot that reserves its own measured box, a title slot, and a legend that lays out N named series without colliding with the plot frame. Return geometry, draw nothing -- the file's rule is that every function is assertable from a headless TU. Publish the contract in RESULT.md so D1a, D1b, D2b and D8b call these instead of inventing their own.
SCOPE:
  - include/ChartPrimitives.hpp
  - src/ChartPrimitives.cpp
  - tests/test_chart_primitives.cpp
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D0a.md
DO_NOT_TOUCH:
  - src/StatsDashboard.cpp
  - src/SimLabSurface.cpp
  - src/GameRenderer.cpp
  - src/Game.cpp
  - src/InputHandler.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 4200  # medium round: pure geometry + a new test group
READ_BUDGET: include/ChartPrimitives.hpp whole (4,057 tok) -- the whole published surface. src/ChartPrimitives.cpp whole (6,802 tok). tests/test_chart_primitives.cpp whole (6,574 tok) -- the existing group's style to match. tools/visual_check/_TEMPLATE.py whole (1,590 tok) -- the shape a visual check takes. src/StatsDashboard.cpp RANGE (20,046 tok): grep -n 'Bankroll progression over rounds|Per-round net profit|chart::' +/-25 x2, to see what a chart hand-places today. NEVER open src/GameRenderer.cpp (28,825), src/Game.cpp (27,522), src/InputHandler.cpp (24,657), include/nlohmann/json.hpp (~229,993 tok -- BIGGER THAN THE CODER'S WHOLE WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl Estimated read 19,022 tok.
FIRST_RED_TEST: tests/test_chart_primitives.cpp, red first, tagged `Chart:axes:`. Assert from the pure helpers with NO window: (a) ticks over Range{0,1000} at 5 ticks yield 0,250,500,750,1000 -- evenly spaced, so a distance on the axis equals a fixed change in value; (b) a flat Range{7,7} yields at least one tick and never divides by zero; (c) an empty series yields finite frame values and an EMPTY tick set, not NaN; (d) a legend of 3 named series returns rects that do not overlap each other and do not intersect the plot frame at 1280x720 AND at 1024x640; (e) an axis label reserves its measured box and pushes the plot frame in, so a long unit label cannot be drawn over the curve. Print the failing rect pair into .summaries/0.7/RESULT_D0a.md when (d) is red.
MILESTONES:
  - 1. The test is red and prints the colliding rects.
  - 2. .summaries/0.7/RESULT_D0a.md carries an `AXES-CONTRACT:` line naming each new symbol and the one call a chart makes to satisfy the rubric.
  - 3. The existing `chart::` signatures are byte-unchanged and their cases stay green and unedited.
  - 4. POSTCHECK 1 greps ChartPrimitives.hpp for `axisTicks`: do not write that token in a comment there.
  - 5. No renderer file is touched: this item is furniture, not redecoration.
OPEN_DECISIONS: Record in .summaries/0.7/RESULT_D0a.md (a) the tick-count default when a caller asks for "auto" ticks, and (b) whether the legend draws inside the frame or beside it -- the operator asked for a key, not a position. D8b consumes both answers; do not decide them silently. OPERATOR DECISION (2026-11-28): D0a-1 = (c) density-driven ticks: one y tick per ~60 world units, clamped 3-7, asserted at 1024x640. D0a-2 = (b) the legend is keyed in the frame's RIGHT GUTTER, and the three gameplay-HUD charts are EXEMPT from the legend rule (one series per chart: src/HUD.cpp:358, :388; grep -i legend src/HUD.cpp is empty). FORM pending R2-3: keep the tree's named text legend line (src/StatsDashboard.cpp:318, :334, layout-reserved by legendLines at :1343-1345) AND add the gutter swatch column; do not build a second naming mechanism. R2-3 = (a) CONFIRMED by the operator: the named text line stays the naming mechanism, the gutter swatch column is the colour key the text cannot express.
POSTCHECK:
  # RED TODAY: ChartPrimitives.hpp declares no axis/tick/legend symbol (grep -nE 'axisTicks|axisLabels|legendRows' include/ChartPrimitives.hpp is empty)
  - bash -c 'grep -qE "axisTicks|axisLabels|legendRows" include/ChartPrimitives.hpp && echo "the shared chart furniture symbols exist"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Chart:axes:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the axis/legend cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Chart:axes:" tests/test_chart_primitives.cpp && echo "the cases are tagged and named"'
  # RED TODAY: RESULT.md carries no AXES-CONTRACT: line
  - bash -c 'grep -q "^AXES-CONTRACT:" RESULT.md && echo "the contract every chart must call is on the record"'
  # FLOOR, NOT THE FEATURE GATE: it counts tests and is green at baseline by design (trap 32); the feature gate is the `-R "<tag>"` check above, which RUNS the cases. The floor is the harness's, measured at c815905, never written by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the colliding rects, and are green; ticks are evenly spaced over a Range and safe on flat and empty series; legend and axis-label boxes do not overlap each other or the plot frame at 1280x720 AND 1024x640; the pre-existing `chart::` cases are untouched; suite >= floor. Write the report at `.summaries/0.7/RESULT_D0a.md` -- the harness folds it into the repo-root RESULT.md after the leg and BEFORE the postchecks, so every POSTCHECK grepping root RESULT.md for this item's token sees it. Do NOT rewrite root RESULT.md: it is one shared file; a round that rewrites it erases its predecessors (0.6: C4a destroyed C2a's and C3b's).
COMMIT: feat(D0a): chart:: axis, tick, axis-label and legend primitives -- shared graph furniture
DRIVER: verify
```

