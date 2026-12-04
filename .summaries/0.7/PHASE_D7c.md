# PHASE D7c -- Replay: the Analysis panel's text stops overlapping (critiques.md:23)

PHASE: D7c. GOAL: the replay Analysis panel's stats text is spaced out and sits lower, so no line overlaps another at any window size. DEPENDS_ON: none. Exemplar: `.summaries/0.6/PHASE_C3b.md`.
THE GROUND TRUTH: `ReplayView::drawAnalysisOverlay` (`src/ReplayView.cpp:286-...`) stacks its lines with a HARD-CODED `float y = 45.f` start and `const float lineHeight = 22.f`, inside a panel `sf::RectangleShape bg(sf::Vector2f(260.f, g.panelH))` at `x = panelX`. The lines are 14 pt text ("Running Count: N", "True Count: N.N", "Cards Remaining: N", then the "Basic Strategy:" block). A 14 pt line in a 22-unit pitch is the overlap seam, and the panel's 260-unit width is fixed while the strings are not -- "Cards Remaining: 313" is the widest. The panel's X and height come from `ReplayLayout::geometryFor` (world units), so the geometry is already world-based; the vertical stack is the part that is not derived from measured text.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. never count tests as the gate.
- Point-in-time claims: `git cat-file -e <sha>:<path>`, never `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: `ReplayLayout::Geometry`'s fields are append-only -- add a field, never reorder.
- ONE ENGINE, ONE RNG: the panel reads the SAME stepped cursor the table draws from. A replay makes NO profile write: the ONE predicate is `persistsProgress()`.
- WORLD UNITS, never window pixels; the pitch must be derived from the measured text box, and asserted at 1280x720 and 1024x640. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (at c815905). The floor is the harness's, not the coder's; it COUNTS tests, the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 23
ITEM: D7c
TITLE: Replay -- the Analysis panel's stats text is spaced out and sits clear of the table
GOAL: The replay Analysis panel stacks its lines on a hard-coded 22-unit pitch with a hard-coded 45-unit start, inside a 260-unit-wide panel, so the stats text overlaps at small windows. Derive the pitch from the MEASURED text box, start the stack where the panel geometry says it starts, and prove no two lines intersect at 1280x720 or 1024x640.
SCOPE:
  - src/ReplayView.cpp
  - include/ReplayLayout.hpp
  - include/ReplayView.hpp
  - tests/test_replay_layout.cpp
  - tools/visual_check/check_replay_sizes.py
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D7c.md
DO_NOT_TOUCH:
  - src/Replay.cpp
  - include/Replay.hpp
  - src/GameRenderer.cpp
  - src/StatsDashboard.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 3600  # medium round: one panel, one layout table
READ_BUDGET: include/ReplayLayout.hpp RANGE (2,423 tok): grep -n 'panelX|panelH|geometryFor|struct Geometry' +/-35 x2 ~= 800. include/ReplayView.hpp whole (400 tok). src/ReplayView.cpp RANGE (8,299 tok): grep -n 'drawAnalysisOverlay|lineHeight|panelX|Basic Strategy' +/-45 x3 ~= 1,400. tests/test_replay_layout.cpp RANGE (2,314 tok): grep -n 'TEST_CASE' +/-20 x2. tools/visual_check/check_replay_sizes.py RANGE (5,187 tok): grep -n 'Analysis|panel|overlap' +/-15 x2. NEVER open src/ReplayView.cpp, src/Replay.cpp (11,141), src/GameRenderer.cpp (28,825), src/Game.cpp (27,522), include/nlohmann/json.hpp (~229,993 tok -- BIGGER THAN THE CODER'S WHOLE WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl Estimated read 3,464 tok.
FIRST_RED_TEST: tests/test_replay_layout.cpp, red first, tagged `Replay:analysis:`. Assert on the PURE panel geometry, no window: (a) the panel exposes an ordered list of line boxes, and for every adjacent pair the boxes do NOT intersect at 1600x900, 1280x720 and 1024x640 -- today the pitch is a constant 22 units against 14 pt text, so the boxes collide; (b) every line box fits INSIDE the panel rect (x within panelX..panelX+width, y within 10..10+panelH) -- print the overflowing box; (c) the widest string ("Cards Remaining: NNN" at its real width) fits the panel width, so text cannot run past the panel edge; (d) the stack's total height is <= the panel height, and if the content cannot fit, the layout says so loudly rather than drawing over itself. Print the colliding box pair and the measured pitch into RESULT_D7c.md when (a) is red.
MILESTONES:
  - 1. The test is red and prints the colliding boxes.
  - 2. RESULT_D7c.md carries an `ANALYSIS-PITCH:` line naming the pitch's new unit (the measured text box) and the stack's start, with the measured pitch before and after.
  - 3. `ReplayLayout::Geometry`'s existing fields keep their order -- a new field is APPENDED.
  - 4. The panel's X and height stay world-derived from `geometryFor` -- no window pixel enters.
  - 5. The panel reads the SAME stepped cursor the table draws from: no second index.
  - 6. POSTCHECK 1 greps ReplayLayout.hpp for `analysisLinePitch`: do not write that token in a comment there.
OPEN_DECISIONS: Record in RESULT_D7c.md (a) the panel's width if it must grow for the widest string, (b) whether the Basic Strategy block is a separate section with its own header gap, and (c) what happens when the content exceeds the panel height at 1024x640 -- shrink the font, drop the least important line, or grow the panel. The operator asked for "spaced out better" and "not overlapping", not for numbers. OPERATOR DECISION (2026-11-28): D7c-1 = (b) a named width in ReplayLayout::geometryFor, MEASURED against the widest string with the real font (precedent tests/test_hud_layout.cpp:20-29), replacing the literal 260.f at src/ReplayView.cpp:297. D7c-2 = (a) the Basic Strategy block gets its own header and a one-line gap (no divider). D7c-3 = (d) SCROLL the panel: wheel ONLY (Up/Down are bound in ReplayPlaying, src/InputHandler.cpp:921-946), clamped the way maxHistoryScrollOffset() clamps (src/Replay.cpp:921-923), and the layout dump reports what is scrolled past so silent truncation stays impossible.
POSTCHECK:
  # RED TODAY: grep -n analysisLinePitch include/ReplayLayout.hpp is empty
  - bash -c 'grep -q analysisLinePitch include/ReplayLayout.hpp && echo "the analysis pitch is a named, testable layout rule"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Replay:analysis:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the panel-spacing cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Replay:analysis:" tests/test_replay_layout.cpp && echo "the cases are tagged and named"'
  # RED TODAY: RESULT.md carries no ANALYSIS-PITCH: line
  - bash -c 'grep -q "^ANALYSIS-PITCH:" RESULT.md && echo "the pitch before and after is on the record"'
  # FLOOR, not the gate: it counts tests, green at baseline (trap 32). Floor measured at c815905, never by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the colliding boxes, and are green; no adjacent line box intersects at 1600x900, 1280x720 or 1024x640; every box sits inside the panel; the widest string fits; the geometry fields are appended, not reordered; suite >= floor. Write the report at `.summaries/0.7/RESULT_D7c.md`; the harness folds it into root RESULT.md before the postchecks. Do NOT rewrite root RESULT.md.
COMMIT: fix(D7c): replay Analysis panel derives its pitch from measured text; no overlap
DRIVER: verify
```

