# PHASE D1a -- Profits tab: scroll the full history, rescale, label the graph (critiques.md:6)

PHASE: D1a. GOAL: the operator scrolls the Profits tab through the whole history, the plot rescales to the VISIBLE window, and the graph carries a bold title, labelled axes with units, and a legend. DEPENDS_ON: D0a. Exemplar: `.summaries/0.5/PHASE_B4.md`.
THE GROUND TRUTH: `grep -niE 'scroll|wheel|viewport' src/StatsDashboard.cpp` is EMPTY -- the dashboard has no scroll. The Profits case is `src/StatsDashboard.cpp:1187-1268`: the curve is scaled to the min/max of the ENTIRE `computed_.bankrollSeries` (`:1218-1220`), so 600 rounds compress into one flat band; the bars are `(w * 0.76f) / perRoundProfit.size()` wide (`:1251`) -- under one pixel each at 600 rounds, the likeliest cause of the operator's "segments where the line disappears". The only text is a plain 15 px caption at `:1236` and `:1264`: no axis, no tick, no unit, no bold title. The pane is `profitsPlotRect(w,h)` (`include/StatsDashboard.hpp:307`, used `:1200`) -- the ONE rect the smoothing-toggle click hit-tests, and that coupling must survive.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. never count tests as the gate.
- Point-in-time claims: `git cat-file -e <sha>:<path>`, never `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: `Tab`'s last value is `Leaks` (`include/StatsDashboard.hpp:59-66`) -- append only, and this item needs NO new tab. New `StatsDashboard` members go at the end of the private section.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`; `persistsProgress()` is the ONE write predicate.
- WORLD UNITS, never window pixels; legibility asserted at 1280x720 and 1024x640, not 1600x900. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No $HOME guard per test.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (at c815905). The floor is the harness's, not the coder's; it COUNTS tests, the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 3
ITEM: D1a
TITLE: Profits tab -- scroll the full history, rescale to the visible window, label the graph
GOAL: Give the Profits tab a scrollable window over the full history (wheel and arrow keys), scale the y axis to the MIN/MAX OF THE VISIBLE WINDOW, and draw the graph with a bold title, a labelled y axis with its unit (currency), a labelled x axis with its unit (rounds), and a legend naming both series. `profitsPlotRect` and the bars must keep working inside the window. Reproduce the vanishing-line defect red first.
SCOPE:
  - src/StatsDashboard.cpp
  - include/StatsDashboard.hpp
  - src/InputHandler.cpp
  - tests/test_dashboard_profits_scroll.cpp
  - tools/visual_check/check_dashboard_profits.py
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D1a.md
DO_NOT_TOUCH:
  - src/GameRenderer.cpp
  - src/Game.cpp
  - src/SimLabSurface.cpp
  - src/Replay.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 5400  # large round: input path + panel + a new visual check
READ_BUDGET: include/StatsDashboard.hpp RANGE (6,041 tok): grep -n 'profitsPlotRect|smoothingMode|bankrollSeries' +/-30 x2. src/StatsDashboard.cpp RANGE (20,046 tok): grep -n 'Tab::Profits|profitsPlotRect|bankrollSeries|perRoundProfit|smoothingLabel' +/-45 x4 ~= 1,800. src/InputHandler.cpp RANGE (20,641 tok): grep -n 'StatsDashboard|MouseWheelScrolled|Key::Left' +/-40 x2. include/ChartPrimitives.hpp whole (3,571 tok) -- D0a's published surface. tools/visual_check/_TEMPLATE.py whole (1,590 tok). tests/test_dashboard_profits_scroll.cpp is NEW (0 tok). NEVER open src/GameRenderer.cpp (28,825), src/Game.cpp (27,522), include/nlohmann/json.hpp (~229,993 tok -- BIGGER THAN THE CODER'S WHOLE WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl Estimated read 7,018 tok.
FIRST_RED_TEST: tests/test_dashboard_profits_scroll.cpp, red first, tagged `Profits:scroll:`. Feed the panel a seeded 600-round series headlessly (no window) and assert the PURE window accessor: (a) the visible window is strictly smaller than the series when the series exceeds the pane's pixel budget, so no bar is under one pixel; (b) scrolling one notch moves the window and the y range is recomputed from the VISIBLE samples only -- assert the returned range equals the min/max of the visible slice, not of the whole series; (c) at the series' end the window clamps; (d) the rect used for the smoothing hit-test is the SAME rect the curve is drawn into. Print the whole-series and visible-window ranges side by side into RESULT_D1a.md when (b) is red.
MILESTONES:
  - 1. The test is red and prints both ranges.
  - 2. RESULT_D1a.md carries a `VANISH-CAUSE:` line naming what made the line disappear (sub-pixel bars, range compression, or a real data gap), with its file:line.
  - 3. The scroll state lives in StatsDashboard, not in the renderer: the panel owns it, the renderer reads it; `profitsPlotRect` stays the ONE rect both the click test and the curve read.
  - 4. Title, axis labels, units and legend resolve BY NAME from `--print-layout` -- the visual check never guesses pixels.
  - 5. POSTCHECK 1 greps StatsDashboard.cpp for `profitsVisibleWindow`: do not write that token in a comment there.
OPEN_DECISIONS: Record in RESULT_D1a.md (a) the wheel direction and the page size (one screen per notch, or a fixed sample step), (b) whether the per-round bars scroll with the curve or stay whole-shoe, and (c) the bold title's world-unit height -- the operator asked for "bold" without a number. OPERATOR DECISION (2026-11-28): D1a-1 = (b) wheel up = NEWER, one screen per notch, reusing the scrollCooldown_ rate-limit pattern (src/InputHandler.cpp:1427-1435). Do NOT unify the direction with the replay shoe list, whose wheel is up = EARLIER (src/Replay.cpp:913-924) -- flipping it breaks a green test. D1a-2 = (a) the bars scroll with the window and the y axis rescales to the visible window (this is the manifest's assertion (b): confirmed). D1a-3 = (b) 24 world units, bold via setStyle(sf::Text::Bold) (src/GameRenderer.cpp:733, :852, :1380) on the variable face -- not a second font asset. R2-5 = (a) KEEP BOTH wheel directions: chart up = newer, replay shoe list up = earlier (src/Replay.cpp:913-924, clamped by maxHistoryScrollOffset() at :921-923). Do NOT unify them -- the replay list's direction is covered by a green test, and each is right for its content (a list reads top = oldest, a chart reads right = newest).
POSTCHECK:
  # RED TODAY: grep -n profitsVisibleWindow src/StatsDashboard.cpp is empty
  - bash -c 'grep -q profitsVisibleWindow src/StatsDashboard.cpp && echo "the visible-window accessor exists and is the plot source"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Profits:scroll:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the scroll/rescale cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Profits:scroll:" tests/test_dashboard_profits_scroll.cpp && echo "the cases are tagged and named"'
  # RED TODAY: there is no Profits visual check at all
  - bash -c 'test -f tools/visual_check/check_dashboard_profits.py && echo "a visual check photographs the Profits tab at a small window size"'
  # RED TODAY: RESULT.md carries no VANISH-CAUSE: line
  - bash -c 'grep -q "^VANISH-CAUSE:" RESULT.md && echo "the cause of the disappearing line is on the record"'
  # FLOOR, not the gate: it counts tests, green at baseline (trap 32). Floor measured at c815905, never by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed both ranges, and are green; the window is smaller than the series so no bar is sub-pixel; the y range comes from the visible samples; the pane coupling survives; title, axis labels, units and legend resolve by name from --print-layout at 1280x720 and 1024x640; suite >= floor. Write the report at `.summaries/0.7/RESULT_D1a.md`; the harness folds it into root RESULT.md before the postchecks. Do NOT rewrite root RESULT.md.
COMMIT: fix(D1a): Profits tab scrolls, rescales to the visible window, labels its graph
DRIVER: verify
```

