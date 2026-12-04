# PHASE C1d -- Profits smoothing, Hands rework, Overview completeness (critiques.MD:7)

PHASE: C1d. GOAL: smoothing on the Profits plot, a real Hands tab, a complete Overview. DEPENDS_ON: C1a (row pitch + truncation marker). Exemplar: `.summaries/0.5/PHASE_B4.md`.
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
ORDER: 4
ITEM: C1d
TITLE: Profits graph smoothing + Hands-tab rework + Overview completeness
GOAL: (1) Profits: clicking the graph pane toggles a smoothing function on the line plot. (2) Hands: replace "last 10 hands" with the 5 biggest winners, the 5 biggest losers, and the longest win streak and longest loss streak each with the SUM of the bets in that streak. (3) Overview: display every player stat the record already carries -- enumerate from the record's own fields, show the missing ones, record any deliberate omission.
SCOPE:
  - src/StatsDashboard.cpp
  - include/StatsDashboard.hpp
  - include/ChartPrimitives.hpp
  - include/PresentationLayout.hpp
  - include/GameRecord.hpp
  - tests/test_stats_batching.cpp
  - tools/visual_check/check_dashboard_hands.py
  - CMakeLists.txt
  - .summaries/0.6/RESULT_C1d.md
DO_NOT_TOUCH:
  - src/ChartPrimitives.cpp
  - src/ActionEV.cpp
  - include/ActionEV.hpp
  - src/GameRenderer.cpp
  - include/Game.hpp
  - src/PlayerProfile.cpp
  - include/Serialization.hpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.5/NEXT_STEPS.md
  - .summaries/0.5/LEDGER.md
TIMEOUT: 5400  # large round: three surfaces
READ_BUDGET: src/StatsDashboard.cpp BY RANGE ONLY (file 20,045 tok): grep -n 'Tab::Hands|Tab::Profits|Tab::Overview' then +/-40 (anchors :527 :563 :596) ~= 400 tok. include/StatsDashboard.hpp whole (6,040). include/ChartPrimitives.hpp whole (1,923) -- polyline exists, the smoothing helper is added here; runningPeaks does NOT exist. include/GameRecord.hpp BY RANGE ONLY (file 5,400 tok): grep -n 'struct ShoeRecord|struct HandRecord|streak' then +/-30, twice ~= 700 tok. tests/test_stats_batching.cpp whole (9,964). include/PresentationLayout.hpp whole (10,235) -- reuse C1a's leakLayout pitch. tools/visual_check/_TEMPLATE.py whole (1,590). NEVER open src/Game.cpp (26,860), src/GameRenderer.cpp (27,599), include/Game.hpp (16,703), include/nlohmann/json.hpp (230,000 tok -- LARGER THAN THE CODER'S WHOLE 131,072-tok WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md. Estimated read 31,112 tok.
FIRST_RED_TEST: tests/test_stats_batching.cpp, red first, three tagged groups. `Profits:smoothing:` -- a pure smoothing function over a known series returns hand-computed values, is identity at window 1, never invents a point outside the input range, and the pane's click toggles raw/smoothed with the mode visible on screen. `Hands:extremes:` -- the row builder returns exactly the 5 biggest winners and 5 biggest losers from a fixture shoe, ordered, plus the longest win streak and longest loss streak each with the SUM of the bets in that streak; ties broken deterministically. `Overview:complete:` -- the stat list is derived from the fields GameRecord carries, so a stat added later shows up; assert no carried stat is silently absent.
MILESTONES:
  - 1. The three groups are red and name the missing builders.
  - 2. Rows come from ONE pure builder shared by draw and test (the formatLeakRows pattern at :414).
  - 3. Smoothing is pure and window-free; the plot stays on the world-units basis.
  - 4. Streak bet sums are computed from the recorded bets, not derived from the net.
  - 5. Overview enumerates stats from the record's own fields -- no hand-typed list that can drift.
  - 6. Append, never insert: Tab's last value is `Leaks`; do not reorder.
  - 7. POSTCHECK 1 greps StatsDashboard.cpp for `smoothingMode`: do not write that token in a comment there.
OPEN_DECISIONS: Record in .summaries/0.6/RESULT_C1d.md the smoothing algorithm/window chosen, and the list of stats deliberately NOT shown on Overview with the reason. The operator said Profits "is okay for now" beyond smoothing -- do not redesign it.
POSTCHECK:
  # RED TODAY: no smoothing symbol exists (grep -n smoothingMode src/StatsDashboard.cpp is empty)
  - bash -c 'grep -q smoothingMode src/StatsDashboard.cpp && echo "smoothing is a pure testable symbol"'
  # RED TODAY: the tagged groups do not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Profits:smoothing:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "smoothing cases GREEN"'
  # RED TODAY: the Hands tab draws the last 10 hands, so no top5/bottom5/streak rows exist to pass
  - bash -c 'ctest --test-dir build -R "Hands:extremes:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "top5/bottom5/streak-bet-sum GREEN"'
  # RED TODAY: Overview's stat list is hand-typed, so a carried stat can be silently absent today
  - bash -c 'ctest --test-dir build -R "Overview:complete:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "overview completeness GREEN"'
  # RED TODAY: the Hands tab draws the last 10 hands, so no top5/bottom5/streak rows exist to pass
  - bash -c 'grep -q "Hands:extremes:" tests/test_stats_batching.cpp && echo "the Hands cases are tagged and named"'
  # RED TODAY: Overview's stat list is hand-typed, so a carried stat can be silently absent
  - bash -c 'grep -q "Overview:complete:" tests/test_stats_batching.cpp && echo "the Overview completeness cases are tagged and named"'
  # RED TODAY: the on-screen check file does not exist
  - bash -c 'test -f tools/visual_check/check_dashboard_hands.py && echo "on-screen check ships with the fix"'
  # FLOOR, NOT THE FEATURE GATE: this counts tests and is green at baseline by design; the feature gate is the `-R "<tag>"` check above, which RUNS the cases (trap 32). The floor is the harness's, measured at af48711, never written by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 608 at af48711)"; test "$n" -ge 608'
DONE_WHEN: All three tagged groups went red first and are green; smoothing toggles on pane click and is pure; Hands shows 5 winners, 5 losers and both streaks with bet sums; Overview lists every carried stat with omissions recorded; rows come from one pure builder; world units throughout; on-screen check on :97 at a non-1600x900 size; suite >= baseline. Proof in .summaries/0.6/RESULT_C1d.md -- run no harness command. Write the report at `.summaries/0.6/RESULT_C1d.md` -- the harness folds that file into the repo-root RESULT.md after the leg and BEFORE the postchecks, so every POSTCHECK grepping root RESULT.md for this item's token sees it. Do NOT rewrite the repo-root RESULT.md: it is one shared file, and a round that rewrites it can erase its predecessors' reports (on this slate C4a's round destroyed C2a's and C3b's).
COMMIT: feat(C1d): Profits smoothing, Hands top5/bottom5/streak-bet-sum, Overview completeness
DRIVER: verify
```