# PHASE C1c -- PROGRESS-TAB MEANING INVESTIGATION (critiques.MD:7)

PHASE: C1c. GOAL: explain, label, or remove the Progress tab's graphs. DEPENDS_ON: B5b landed green. Exemplar: `.summaries/0.5/PHASE_B4.md`.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. Never count tests as the gate.
- Point-in-time claims are `git cat-file -e <sha>:<path>`, NEVER `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4. Coder window 131,072 tok (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: Tab's last value today is `Leaks` (include/StatsDashboard.hpp:53-60); same rule for AppMode and MenuOption.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`. A session that must not touch the profile uses the ONE predicate `persistsProgress()`.
- WORLD UNITS, never window pixels. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No per-test $HOME guard.
- A POSTCHECK that greps a file for a token: that token must NOT be written in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 608` (measured by the harness at af48711). The floor is the harness's, NOT a number the coder writes -- a coder that picks its own floor has no floor. The floor COUNTS tests; the `-R "<tag>"` check is what RUNS them (trap 32).

```step0
ORDER: 3
ITEM: C1c
TITLE: PROGRESS-TAB MEANING INVESTIGATION -- explain the graphs, label them, or remove them
GOAL: The operator cannot say what the Progress graphs convey. Dump every string the tab draws at a non-1600x900 size, then decide with evidence per chart: LABEL it (title, y quantity, unit, x range), RELABEL it, or REMOVE it. The operator left the choice open -- record the call, do not make it silently.
SCOPE:
  - src/StatsDashboard.cpp
  - include/StatsDashboard.hpp
  - include/PresentationLayout.hpp
  - include/ChartPrimitives.hpp
  - tests/test_progress_tab.cpp
  - tools/visual_check/check_progress_legibility.py
  - CMakeLists.txt
  - .summaries/0.6/RESULT_C1c.md
DO_NOT_TOUCH:
  - src/ChartPrimitives.cpp
  - src/GameRenderer.cpp
  - include/Game.hpp
  - src/PlayerProfile.cpp
  - include/Serialization.hpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.5/NEXT_STEPS.md
  - .summaries/0.5/LEDGER.md
TIMEOUT: 4200  # investigation round
READ_BUDGET: src/StatsDashboard.cpp BY RANGE ONLY (file 14,136 tok): grep -n 'drawProgressTab' then +/-60 (anchor :685) and the hint-text block near :664 +/-20 ~= 350 tok. include/StatsDashboard.hpp whole (4,557) -- the two-axis Progress contract is documented in its header comment near :62. include/ChartPrimitives.hpp whole (1,417). tests/test_progress_tab.cpp whole (6,014). include/PresentationLayout.hpp whole (7,836). NEVER open src/GameRenderer.cpp (27,599), include/Game.hpp (16,703), include/nlohmann/json.hpp (230,000 tok -- LARGER THAN THE CODER'S WHOLE 131,072-tok WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md. Estimated read 11,467 tok.
FIRST_RED_TEST: tests/test_progress_tab.cpp, red first, tagged `Progress:meaning:`. A pure builder returns, for every chart the tab draws, its title, y-axis quantity, unit and x range; assert each is a non-empty ASCII string and that NO chart is drawn without a title. Print the full list of drawn strings into .summaries/0.6/RESULT_C1c.md so the operator reads the tab's own vocabulary. A chart with nothing to say is reported as a removal candidate, not silently kept.
MILESTONES:
  - 1. The test is red and prints the unlabelled chart list.
  - 2. .summaries/0.6/RESULT_C1c.md names each chart: what it plots, over what range, verdict LABEL / RELABEL / REMOVE with the reason.
  - 3. The two axes (SOURCE = which recorded history; the second axis per the header comment at :62) are stated in plain words ON SCREEN, not only in code.
  - 4. Labels are world-unit positioned and pass isSfmlSafeAscii.
  - 5. POSTCHECK 1 greps StatsDashboard.cpp for `progressChartSpec`: do not write that token in a comment there.
OPEN_DECISIONS: Operator's words: "maybe we can remove them unless you can explain what they mean." Record the label-vs-remove call in .summaries/0.6/RESULT_C1c.md with the per-chart evidence and let the operator confirm. Do NOT delete a chart in this item unless the evidence is that it plots nothing.
POSTCHECK:
  # RED TODAY: no pure spec builder exists to name the charts (grep -n progressChartSpec src/StatsDashboard.cpp is empty)
  - bash -c 'grep -q progressChartSpec src/StatsDashboard.cpp && echo "every chart is named by a testable spec"'
  # RED TODAY: RESULT.md carries no per-chart meaning table
  - bash -c 'grep -q "^PROGRESS-MEANING:" RESULT.md && echo "the tab explains itself on the record"'
  # RED TODAY: the tagged cases do not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Progress:meaning:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the meaning cases GREEN, not merely registered"'
  # RED TODAY: the on-screen check file does not exist
  - bash -c 'test -f tools/visual_check/check_progress_legibility.py && echo "on-screen check ships with the fix"'
  # FLOOR, NOT THE FEATURE GATE: this counts tests and is green at baseline by design; the feature gate is the `-R "<tag>"` check above, which RUNS the cases (trap 32). The floor is the harness's, measured at af48711, never written by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 608 at af48711)"; test "$n" -ge 608'
DONE_WHEN: The tagged cases went red first and are green; every drawn chart carries a title, quantity, unit and range; .summaries/0.6/RESULT_C1c.md carries the PROGRESS-MEANING table with a per-chart LABEL/RELABEL/REMOVE verdict; the on-screen check runs on :97 at a non-1600x900 size; suite >= baseline. Proof in .summaries/0.6/RESULT_C1c.md -- run no harness command. Write the report at `.summaries/0.6/RESULT_C1c.md` -- the harness folds that file into the repo-root RESULT.md after the leg and BEFORE the postchecks, so every POSTCHECK grepping root RESULT.md for this item's token sees it. Do NOT rewrite the repo-root RESULT.md: it is one shared file, and a round that rewrites it can erase its predecessors' reports (on this slate C4a's round destroyed C2a's and C3b's).
COMMIT: fix(C1c): Progress tab -- name every chart, label it, record the remove verdict
DRIVER: verify
```