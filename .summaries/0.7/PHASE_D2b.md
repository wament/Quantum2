# PHASE D2b -- Simulation Lab: give the plot real height, and stop the number labels stacking (critiques.md:4)

PHASE: D2b. GOAL: the Lab's convergence plot uses the space it is owed, and its result labels are readable -- no stacked numbers. DEPENDS_ON: D0a. Exemplar: `.summaries/0.5/PHASE_B4.md`.
THE GROUND TRUTH: the plot is the row block's LEFTOVER. `simlab::plotFrame()` (`src/SimLabSurface.cpp:218-231`) returns `{0.10, 0.90, L.plotTop/H, L.plotBottom/H}` from `PresentationLayout::simLabResultsLayout`, whose comment (:745-750) says the stack is solved from the footer UPWARD, the rows cost `rowCount * kSimLabRowMinPitch` world units, and "the plot frame gets the leftover space". `kSimLabRowMinPitch` is 22 units (:702) and the Lab emits 12 result rows (`src/SimLabSurface.cpp:165-167`), so the block eats ~264 units and the plot keeps a thin band (~1:20 against its width). The labels: `src/GameRenderer.cpp:2267` draws each row as `center(row.label + "   " + row.value, pt, ...)`, `pt = kResultRowFontPt * scale` -- a world-height-scaled font against a pitch floored at a constant: the A5 overlap seam.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. never count tests as the gate.
- Point-in-time claims: `git cat-file -e <sha>:<path>`, never `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: `simlab::Phase`'s values and `SimLabSurface`'s row table (`src/SimLabSurface.cpp:152-176`) are append-only.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`. A session that must not touch the profile uses the ONE predicate `persistsProgress()`.
- WORLD UNITS, never window pixels: the plot frame stays a set of FRACTIONS of the draw size; legibility asserted at 1280x720 and 1024x640, not 1600x900. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No $HOME guard per test.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (measured by the harness at c815905, 2026-11-28). The floor is the harness's, NOT a number the coder writes. The floor COUNTS tests; the `-R "<tag>"` check is what RUNS them (trap 32).

```step0
ORDER: 6
ITEM: D2b
TITLE: Simulation Lab -- the plot gets real height and the result labels stop stacking
GOAL: The plot is the leftover of a 12-row stack, so it is a thin band (~1:20 against its width), and the row labels use a world-height-scaled font against a pitch floored at a constant, so numbers stack. Give the plot a MINIMUM height the layout must honour, and derive the pitch from each row's measured text box, so a label cannot overlap its neighbour at any window size. Reproduce both red first, with the measured numbers printed.
SCOPE:
  - include/PresentationLayout.hpp
  - src/SimLabSurface.cpp
  - include/SimLabSurface.hpp
  - src/GameRenderer.cpp
  - tests/test_presentation_layout.cpp
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D2b.md
DO_NOT_TOUCH:
  - src/StatsDashboard.cpp
  - src/Replay.cpp
  - src/InputHandler.cpp
  - src/StrategyTrainer.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
TIMEOUT: 4200  # medium round: layout model + renderer
READ_BUDGET: include/PresentationLayout.hpp RANGE (13,936 tok): grep -n 'SimLabResultsLayout|simLabResultsLayout|kSimLabRowMinPitch' +/-45 x3 ~= 1,400. src/SimLabSurface.cpp RANGE (4,781 tok): grep -n 'plotFrame|rowGeometry|kResultRowCount' +/-30 x2 ~= 900. include/SimLabSurface.hpp whole (2,829 tok). src/GameRenderer.cpp RANGE (28,825 tok): grep -n 'drawSimulationLab|plotFrame|resultRows' +/-45 x2 ~= 1,400. tests/test_presentation_layout.cpp RANGE (6,883 tok): grep -n 'simLabResultsLayout' +/-25 x2. NEVER open src/GameRenderer.cpp, src/Game.cpp (27,522), src/InputHandler.cpp (24,657), tools/visual_check/check_simulation_lab.py (5,458), include/nlohmann/json.hpp (~229,993 tok -- BIGGER THAN THE CODER'S WHOLE WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl Estimated read 6,616 tok.
FIRST_RED_TEST: tests/test_presentation_layout.cpp, red first, tagged `SimLab:plot:`. Assert on the PURE layout, no window, at 1600x900, 1280x720 and 1024x640: (a) the plot's height is at least a stated fraction of the world height -- print the measured fraction; (b) its height-to-width ratio is at least a stated floor (the operator's 1:20 is the symptom, not the spec); (c) for every adjacent row pair, one row's measured line box does not intersect the next row's band -- print both bands and the pitch; (d) `fits` is true for the Lab's real row count at all three sizes, and if not, the layout says so loudly. Print the measured ratio and the first colliding pair into RESULT_D2b.md.
MILESTONES:
  - 1. The test is red and prints the measured plot ratio and the colliding band pair.
  - 2. .summaries/0.7/RESULT_D2b.md carries a `PLOT-GEOMETRY:` line naming the plot's minimum-height rule and the row pitch's new unit, with the measured ratio before and after.
  - 3. The row table is APPENDED to, never reordered: `simlab::rowGeometry()`'s keys keep their order; the plot frame stays FRACTIONS of the draw size -- no window pixel enters the layout.
  - 4. All rows stay on screen at 1024x640: `visibleRows` and `fits` are honoured; a row that cannot fit is reported, not dropped.
  - 5. POSTCHECK 1 greps PresentationLayout.hpp for `plotMinHeightFrac`: do not write that token in a comment there.
OPEN_DECISIONS: Record in RESULT_D2b.md (a) the plot's minimum height as a fraction of the world height, (b) what the Lab does when 12 rows plus a real plot cannot both fit at 1024x640 -- scroll, shrink the font, or drop a row -- and (c) the ratio floor. The operator asked for "more space", not numbers. OPERATOR DECISION (2026-11-28): D2b-1 = (b) the plot's minimum height is 0.30 of the world height. D2b-2 = (d) TWO COLUMNS of rows (no scroll, no font shrink, nothing dropped). D2b-3 = (a) 1:6 height:width floor. With two columns the red test must assert non-overlap PER COLUMN AND cross-column (a long value in column 1 must not run under column 2's label). The row table stays append-only and slotYAt keeps resolving the keys -- the column index is layout.
POSTCHECK:
  # RED TODAY: grep -n plotMinHeightFrac include/PresentationLayout.hpp is empty
  - bash -c 'grep -q plotMinHeightFrac include/PresentationLayout.hpp && echo "the plot minimum height is a named layout rule"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "SimLab:plot:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the plot/label cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "SimLab:plot:" tests/test_presentation_layout.cpp && echo "the cases are tagged and named"'
  # RED TODAY: RESULT.md carries no PLOT-GEOMETRY: line
  - bash -c 'grep -q "^PLOT-GEOMETRY:" RESULT.md && echo "the geometry before and after is on the record"'
  # FLOOR, NOT THE FEATURE GATE: it counts tests and is green at baseline by design (trap 32); the feature gate is the `-R "<tag>"` check above, which RUNS the cases. The floor is the harness's, measured at c815905, never written by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the measured ratio and the colliding bands, and are green; the plot honours a named minimum height at 1600x900, 1280x720 and 1024x640; no adjacent row band intersects at any of the three sizes; the row table is appended, not reordered; suite >= floor. Write the report at `.summaries/0.7/RESULT_D2b.md`; the harness folds it into root RESULT.md before the postchecks. Do NOT rewrite root RESULT.md: a round that rewrites it erases its predecessors.
COMMIT: fix(D2b): Lab plot gets real height; result labels stop stacking
DRIVER: verify
```

