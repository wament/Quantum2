# PHASE D8b -- Full audit: every graph against the five-point rubric (critiques.md:27-32)

PHASE: D8b. GOAL: inventory EVERY graph in the project, score each against the operator's five points (title; axes and labels with units; scale and intervals; plotted data; legend), fix the gaps by CALLING D0a's shared primitives, and land a guard that fails the build when a graph stops declaring its title, axes and legend. DEPENDS_ON: D0a (furniture), D1a, D1b, D2b (the three worst graphs land first). Exemplar: `.summaries/0.6/PHASE_C1b.md`.
THE GROUND TRUTH: the graphs, with anchors. Profits: `src/StatsDashboard.cpp:1187-1268` (bankroll curve + per-round bars, one 15 px caption at `:1236` and `:1264`, no axis, no unit, no legend). Progress: `:1309-1486` -- TWO charts (career + live), captions from `topAxisCaption`/`bottomAxisCaption` (`include/StatsDashboard.hpp:192-193`), frames at `:1351`, `:1427`. Overview: `:1571`. Hands: `:1638`. Lab: `src/GameRenderer.cpp:2167 drawSimulationLab` over `simlab::plotFrame` (`src/SimLabSurface.cpp:218-231`). `chart::` publishes `frame`, `range`, `scaleX/scaleY`, `polyline`, `drawdownBands`, `movingAverage` -- geometry only: no title, ticks, axis label or legend until D0a lands them. So rubric points 1, 2, 3 and 5 are unmet by EVERY graph today, and no assertion checks a graph for a title.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. never count tests as the gate.
- Point-in-time claims: `git cat-file -e <sha>:<path>`, never `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: `Tab`'s last value is `Leaks` (`include/StatsDashboard.hpp:59-66`); the graph registry is append-only. `chart::` gains functions at the end of the header.
- ONE ENGINE, ONE RNG: the audit reads the SAME series accessors the renderer reads (`progressCareerSeries`, `progressLiveSeries`, `bankrollSeriesForTest`) -- never a copied data set.
- WORLD UNITS, never window pixels; every graph's furniture asserted at 1280x720 AND 1024x640. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (at c815905). The floor is the harness's, not the coder's; it COUNTS tests, the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 25
ITEM: D8b
TITLE: Full graph audit -- every graph scored against the five-point rubric, then fixed
GOAL: Inventory EVERY graph, score each against the five points (title; axes and labels with units; evenly spaced scale; plotted data; legend), close the gaps by CALLING D0a's primitives, and land a guard that fails the build when a registered graph stops declaring a title, an axis label with a unit, a tick set, and a legend per series.
SCOPE:
  - src/StatsDashboard.cpp
  - include/StatsDashboard.hpp
  - src/SimLabSurface.cpp
  - include/SimLabSurface.hpp
  - src/GameRenderer.cpp
  - tests/test_graph_rubric.cpp
  - tools/visual_check/check_graph_rubric.py
  - .summaries/0.7/GRAPH_AUDIT.md
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D8b.md
DO_NOT_TOUCH:
  - include/ChartPrimitives.hpp
  - src/ChartPrimitives.cpp
  - src/Replay.cpp
  - src/StrategyTrainer.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 5400  # audit + graph fixes
READ_BUDGET: include/ChartPrimitives.hpp whole (4,057 tok) -- D0a's published furniture, read-only here. src/SimLabSurface.cpp whole (6,410 tok). include/SimLabSurface.hpp whole (2,829 tok). src/StatsDashboard.cpp RANGE (20,046 tok): grep -n 'drawProgressTab|topAxisCaption|bottomAxisCaption|plotRect|bankrollSeries|perRoundProfit|drawOverviewTab|drawHandsTab' +/-45, five times ~= 2,300. include/StatsDashboard.hpp RANGE (6,041 tok): grep -n 'progressCareerSeries|progressLiveSeries|AxisCaption|plotRect' +/-25 x2 ~= 600. src/GameRenderer.cpp RANGE (28,825 tok): grep -n 'drawSimulationLab|polyline|plotFrame' +/-45 x2 ~= 1,400 (anchor :2167). NEVER open src/StatsDashboard.cpp, src/GameRenderer.cpp, src/Game.cpp (27,522), include/nlohmann/json.hpp (~229,993 tok -- BIGGER THAN THE CODER'S WHOLE WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl Estimated read 13,309 tok.
FIRST_RED_TEST: tests/test_graph_rubric.cpp, red first, tagged `Graphs:rubric:`. A REGISTRY of the graphs (Profits curve, Profits bars, Progress top, Progress bottom, Overview, Hands, Lab plot); for each, assert the five points from its OWN accessors, headless, at 1280x720 and 1024x640: (a) a non-empty title; (b) a non-empty x-axis label with a unit and a y-axis label with a unit; (c) a tick set of >= 3 evenly spaced, finite, unique values across the plotted range; (d) a non-empty series with every point inside the frame; (e) a legend with one entry per series drawn. Print the five verdicts per graph, naming the missing item, into .summaries/0.7/GRAPH_AUDIT.md.
MILESTONES:
  - 1. The test is red and prints the per-graph scorecard.
  - 2. .summaries/0.7/GRAPH_AUDIT.md carries one `GRAPH:` line per graph: its anchor file:line, the five verdicts, the unit chosen for each axis, and what was fixed vs left.
  - 3. RESULT_D8b.md carries a `RUBRIC-SEAM:` line naming the ONE call each graph makes for points 1, 2, 3 and 5 -- the fix routes through D0a's primitives, not hand-placed text.
  - 4. No graph hand-places a title, axis label, tick or legend with its own `sf::Text`.
  - 5. Units are the project's real vocabulary: currency, rounds, hands, percent -- ASCII only.
  - 6. POSTCHECK 1 greps StatsDashboard.cpp for `graphRubricTitle`: do not write that token in a comment there.
OPEN_DECISIONS: Record in RESULT_D8b.md (a) each axis's unit string, (b) whether Hands and Overview get a full axis set or are declared "not a graph" and excluded with a reason, and (c) the tick count at 1024x640. The operator listed the rubric without naming the screens. OPERATOR DECISION (2026-11-28): D8b-1 = (a) chips -- ALREADY the tree's convention (s.unit = "chips" at src/StatsDashboard.cpp:329, printed by the legend lines at :334, :376): recorded as CONFIRMED, not new. D8b-2 = (b) Hands and Overview are declared NOT a graph, each excluded with a stated reason. D8b-3 = (c) inherit D0a-1's tick rule, asserted at 1024x640. CARVE-OUT from D0a-2: the three gameplay-HUD charts (src/HUD.cpp:358, one series each per :388) are exempt from the LEGEND requirement only -- they stay in the rubric for title, axes, intervals and plotted data. Score against the ProgressChartSpec table (src/StatsDashboard.cpp:325-335: id, title, yQuantity, unit, xRange, plotsData, legend) and the layout dump, not against pixels.
POSTCHECK:
  # RED TODAY: grep -n graphRubricTitle src/StatsDashboard.cpp is empty
  - bash -c 'grep -q graphRubricTitle src/StatsDashboard.cpp && echo "the rubric seam is a named, testable accessor"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Graphs:rubric:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the rubric cases are GREEN, not merely registered"'
  # RED TODAY: the audit document does not exist
  - bash -c 'test "$(grep -c "^GRAPH:" .summaries/0.7/GRAPH_AUDIT.md 2>/dev/null)" -ge 5 && echo "the audit scores at least 5 graphs"'
  # RED TODAY: RESULT.md carries no RUBRIC-SEAM: line
  - bash -c 'grep -q "^RUBRIC-SEAM:" RESULT.md && echo "the one call every graph makes is on the record"'
  # FLOOR, not the gate: it counts tests, green at baseline (trap 32). Floor measured at c815905, never by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the scorecard, and are green; every registered graph declares a title, both axis labels with units, an evenly spaced tick set, its plotted series, and a legend per series; the fixes route through D0a's primitives; the audit doc scores every graph; suite >= floor. Write the report at `.summaries/0.7/RESULT_D8b.md`; the harness folds it into root RESULT.md before the postchecks. Do NOT rewrite root RESULT.md.
COMMIT: audit(D8b): every graph scored and fixed against the five-point rubric
DRIVER: verify
```

