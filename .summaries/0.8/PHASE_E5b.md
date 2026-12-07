# PHASE E5b -- the review/history screen: a click on a shoe row does nothing, and a top-right text redraws every frame (critiques.md:16)

PHASE: E5b. GOAL: make the past-daily review screen clickable -- a click on a shoe row opens that
shoe's history/replay -- and find the top-right text that "is rapidly being redrawn", which the
operator rightly reads as a clue. MEASURE FIRST: the click path exists, so the finding is the band
that misses the row. DEPENDS_ON: none. Exemplar: `.summaries/0.6/PHASE_C1b.md`
(investigate-then-name).

THE GROUND TRUTH (measured at `3441873`):
- `AppMode::DailyHistory`'s click path is `src/InputHandler.cpp:1768-1800`: a left click asks
  `getHoveredDailyHistoryIndex(game)`, and if that returns < 0 the handler RETURNS -- silently. On
  success it maps the visible index through the scroll, `setDailyHistorySelection(index)`, and opens
  a replay for a `Replay` row (`openDailyReplay(row.dateKey)`) or starts practice for the rest.
- The hit test is `GameRenderer::getHoveredDailyHistoryIndex` (`src/GameRenderer.cpp:1576-1582`) over
  bands built as `RowBand{dailyHistoryRowYAt(i, worldSize.y), 22.f, 300.f}` (`:1564`) -- a FIXED
  half-height 22 and half-width 300, tested by `hitTestRowBand`
  (`include/PresentationLayout.hpp:74-89`: `dy <= halfHeight && dx <= halfWidth`, -1 when no band
  contains the cursor).
- The pitch is NOT fixed: `dailyHistoryRowYAt(i, worldH) = (0.30f + 0.055f * i) * worldH`
  (`include/GameRenderer.hpp:176-179`) -- 49.5 at worldH 900, 39.6 at 720, 35.2 at 640. A 22-unit
  half-height therefore leaves DEAD GAPS of ~5.5 units at 900 (22 < 49.5/2) and OVERLAPPING bands at
  640 (44 > 35.2). The screen's own comment promises "a drawn row and its click target cannot
  separate at any window size" (`src/GameRenderer.cpp:1543-1546`); the fixed 22/300 pair breaks it,
  and it is the 22-unit literal shape 0.7 D8c named on the lab history header. The SCALED precedent
  is in the same file: the lab's rows use `13.f * worldSize.y / kDesignWorldHeight` (`:1960`).
- The rows are DRAWN by `drawMenuItem(game, row.label(), selected, dailyHistoryRowYAt(w, world.y),
  w == hovered)` (`:1657-1663`) from the SAME y function, with `scale = world.y / kDesignWorldHeight`
  and the label's measured width. MEASURE, do not assume: print at each size the band rect, the
  drawn label's rect, and the index `hoveredDailyHistoryRowAt` returns for a point at the centre of
  the DRAWN label. The gap between "the row I can see" and "the band that answers" is the defect, and
  a miss has no visible symptom: `hovered < 0` -> `return`, and the hover state shows only when the
  band already answered.
- The top-right redraw is measurable as ABSENT in the renderer, and that is the clue's direction:
  `drawDailyHistory` draws EVERYTHING centred (`center(...)` at `0.16f`, `0.40f`, `0.84f`, `0.88f`
  of `world.y`), `grep -rn "Anchor::Right\\|Anchor::TopRight\\|Anchor::BottomRight" src/*.cpp` is
  EMPTY, and there is no `sf::Window::setTitle` call. So the churn is NOT a renderer row: measure the
  per-frame writers that remain -- the Logger's live status column (the console sits at the top of
  the screen windowed), the achievement toast (`game.hudState.pendingAchievementName`,
  `src/GameRenderer.cpp:346-353`, cleared only by `RoundEngine::tick`, which does not run in
  `AppMode::DailyHistory`), and the layout dump's per-frame rows (`include/LayoutDump.hpp`). Name
  the source with frame-by-frame evidence, and stop it.
- Prove the gap is unpinned: `grep -rn "Daily:history:" tests/` -> EMPTY;
  `grep -n "300.f" src/GameRenderer.cpp` -> the fixed band width (and the lab's SCALED row at
  `:1960`). The guard registers these rows (`include/TextOverlapGuard.hpp:293-296`) and the dump
  emits them (`include/LayoutDump.hpp:151-155`), so the geometry is already published for a test.

HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Read discipline (measured 2026-12-07 from 70 recorded rounds): the strongest single
  driver of a long round is how many files the round keeps opening -- files_opened
  correlates +0.80 with the round-time residual (median 146 opens per round, p90 260;
  coder input median 7.0M tokens, p90 13.4M). Cap yourself near 120 opens, then WRITE:
  reading is not progress, and the round that reads 260 files is the round that times out.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" -E "Bench|Slow" 2>&1 | tail -4 |
  grep -q "100% tests passed"`. Never count tests as the gate.
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- MEASURE FIRST, in the report: the band rect, the drawn label's measured rect, the band pitch, and
  the hover index for a point in the middle of the DRAWN label, for the FIRST and LAST visible row
  at 1600x900, 1280x720 and 1024x640. That table is the finding.
- The band is the DRAWN row, measured: derive it from the row's real height and the label's measured
  width (the `--print-layout` section rows are the shared source), not a literal 22/300. One geometry
  source for draw, hit test, keyboard and the dump -- the rule the screen's comment at
  `src/GameRenderer.cpp:1543-1546` states.
- A miss is not silent: a row that is hovered shows it (the `hovered` flag the draw already takes),
  and a click that lands outside every row does nothing (never activates the selected row).
- The redraw: name its source in the report and stop the per-frame churn. Do NOT hide the toast to
  make the flicker go away, and do NOT disable the layout dump (the guard's door depends on it).
- Scroll parity: the band index is a VISIBLE-window index and the handler adds the scroll -- pin
  the mapping at scroll 0 and at a non-zero scroll.
- ASCII. Append, never insert. No public-signature, enum, data-shape, serialization change.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor `-ge 867` (measured by the harness at `3441873`, 2026-12-07). Not the coder's number.

```step0
ORDER: 16
ITEM: E5b
TITLE: the review screen is clickable -- measured row bands, a visible hover, and the top-right redraw named and stopped
GOAL: Find why a click on a shoe row in the past-daily review screen returns no row, make the band
  the drawn row (measured width and pitch, one source for draw/hit-test/keyboard/dump), give the
  hover a visible state, and identify and stop the top-right text that redraws every frame.
SCOPE:
  - src/GameRenderer.cpp
  - include/GameRenderer.hpp
  - src/InputHandler.cpp
  - include/LayoutDump.hpp
  - include/TextOverlapGuard.hpp
  - tests/test_daily_history_click.cpp
  - tests/test_history_browser.cpp
  - CMakeLists.txt
  - .summaries/0.8/RESULT_E5b.md
DO_NOT_TOUCH:
  - src/DailyChallenge.cpp
  - src/Challenge.cpp
  - src/SessionLifecycle.cpp
  - src/Replay.cpp
  - include/Replay.hpp
  - tests/test_text_overlap_guard.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - RESULT.md
  - any METRICS.jsonl
  - build/
TIMEOUT: 7500  # model leg-p90 x1.25 (70 recorded rounds; was 4200) -- an investigation round: a measured band, a visible hover, a redraw source to name
READ_BUDGET: src/GameRenderer.cpp BY RANGE ONLY (29,725 tok -- NEVER open whole): lines 1540-1585
  (the band builders, the "cannot separate" comment, the hit tests), 1629-1680
  (`drawDailyHistory`), 340-360 (the toast) -- ~8,600 B ~ 2,150 tok. include/GameRenderer.hpp
  WHOLE (5,702) -- `dailyHistoryRowYAt`, `kDailyHistoryVisibleRows`, the hit tests.
  src/InputHandler.cpp BY RANGE ONLY (27,820 tok): lines 1700-1850 (`openDailyReplay`,
  `processDailyHistoryEvents`) -- ~4,300 B ~ 1,075 tok. include/PresentationLayout.hpp BY RANGE
  ONLY (18,101 tok): lines 60-95 (`RowBand`, `hitTestRowBand`) plus the scaled-band precedents via
  `grep -n "RowBand|halfHeight"` -- ~1,800 B ~ 450 tok. include/LayoutDump.hpp WHOLE (6,495) --
  the `dailyhistory` rows at :151-155. include/TextOverlapGuard.hpp BY RANGE (grep
  "dailyHistoryRowYAt", +/-30) -- the registered rows at :293-296. include/GameRecord.hpp BY RANGE
  (5,532): `grep -n "dailyhistory::Row|Kind::Replay"` +/-20 -- the row shape and `label()`.
  tests/test_history_browser.cpp WHOLE (1,349) -- the pinned cases this item extends.
  tests/test_daily_summary.cpp WHOLE (4,340). tests/test_daily_challenge.cpp BY RANGE (8,239 tok):
  `grep -n "dailyHistoryRows|DailyHistory"` +/-20. tests/test_support.hpp WHOLE (3,050).
  CMakeLists.txt BY RANGE: lines 220-285. Estimated read 19,600 tok. NEVER open src/Game.cpp
  (30,866), src/StrategyTrainer.cpp (20,040), include/Game.hpp (18,845), include/nlohmann/json.hpp
  (~230,000), .summaries/0.4/CONTEXT.md, any METRICS.jsonl.
FIRST_RED_TEST: tests/test_daily_history_click.cpp, red first, tagged `Daily:history:`:
  (a) the MEASUREMENT table in the report: at 1600x900, 1280x720 and 1024x640, for the FIRST and
  LAST visible row -- the band rect (centre, half-height, half-width), the drawn label's measured
  rect, the pitch, and the index `hoveredDailyHistoryRowAt` returns for the centre of the DRAWN label
  AND for a point 3 units below it (the red run shows the dead gap: -1 for a point the operator calls
  "on the row"); (b) a left click at the centre of a drawn row's label SELECTS and OPENS it (a
  `Replay` row opens the replay, the rest start practice), driven through the real `InputHandler`
  click path, not the hit test alone; (c) at a non-zero scroll the click maps through the scroll to
  the right row; (d) a click in the gap between rows selects and opens NOTHING; (e) the hovered row
  is DRAWN differently from its neighbours, so a clickable row looks clickable; (f) the churn: the
  per-frame drawn-text inventory for this screen, captured twice, is IDENTICAL -- the red run shows
  the entry that changes.
MILESTONES:
  - 1. The report's FIRST section is the (a) measurement table at three sizes; the
    `Daily:history:` cases are RED before the change and GREEN after.
  - 2. The band is computed from the drawn row: the fixed 22/300 pair is gone from
    `hoveredDailyHistoryRowAt`, and draw / hit-test / keyboard / dump read ONE geometry (the scaled
    precedent is `13.f * worldSize.y / kDesignWorldHeight` at `src/GameRenderer.cpp:1960`).
  - 3. The top-right churn has a NAME in the report: the site, the per-frame value, the evidence,
    and the fix. "It flickers" without a name is not a finding.
  - 4. `tests/test_history_browser.cpp` is extended, not rewritten, and stays green; the shipped
    daily cases are unedited. POSTCHECK 1 greps the band builder's body for the literal named
    there: do not write that token in a comment in that function.
OPEN_DECISIONS: Record in .summaries/0.8/RESULT_E5b.md (a) what a row click SHOULD do per row kind
  -- you said "view the history", and today a Replay row opens a replay while the rest START
  PRACTICE, a state-changing action from a review screen; (b) click activates, or click selects and
  Enter activates (the tree's U1 rule; the main menu's precedent at
  `src/InputHandler.cpp:1955-1975`); (c) is the top-right churn a feature to keep or an artifact to
  gate behind the harness; (d) a scrollbar affordance at 1024x640, where the bands overlap today.
  Do not decide silently.
POSTCHECK:
  # RED TODAY: the review row band is a fixed 22/300 pair over a pitch that scales with the window
  - bash -c 'test "$(awk "/int GameRenderer::hoveredDailyHistoryRowAt/,/^}/" src/GameRenderer.cpp | grep -c "300.f")" = "0" && echo "the review row band is measured, not a literal"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Daily:history:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the review-screen click cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Daily:history:" tests/test_daily_history_click.cpp && echo "the cases are tagged and named"'
  # RED TODAY: the shipped history-browser cases are the floor -- they must survive
  - bash -c 'ctest --test-dir build -R "History|Browser|Daily" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the shipped history and daily cases are still green"'
  # RED TODAY: RESULT.md carries no HISTORY-HITTEST: line
  - bash -c 'grep -q "^HISTORY-HITTEST:" RESULT.md && echo "the band geometry, the click door and the redraw source are on the record"'
  # FLOOR, NOT THE FEATURE GATE: it counts tests and is green at baseline by design (trap 32)
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 867 at 3441873)"; test "$n" -ge 867'
DONE_WHEN: The measurement table is in the report; the `Daily:history:` cases went red first and are
  green; a click on a drawn row selects and opens it at three sizes and under scroll; a miss does
  nothing and a hit shows a hover state; the bands are computed from the drawn row; the top-right
  churn is named with evidence and stopped. Write the report at `.summaries/0.8/RESULT_E5b.md` --
  the harness folds it into root RESULT.md before the postchecks. Do NOT rewrite root RESULT.md.
COMMIT: fix(E5b): the review screen is clickable -- measured bands, visible hover, the redraw named
DRIVER: verify
```

---

OPERATOR DECISION (2026-12-07) -- answered in `.summaries/0.8/DECISIONS_08.md`, applied here.
- **E5b-1: (c)** -- click SELECTS, Enter activates, with a visible selection; a `Replay` row's
  "view" opens the shoe's history. A list you browse must not silently start a session.
- **E5b-2: yes** -- click selects, double-click or Enter activates (the main menu's precedent,
  `src/InputHandler.cpp:1955-1975`).
- **E5b-3: STILL UNANSWERED -- it is the blocker, and this is how it is handled.** The leg's FIRST
  report section names the top-right text with frame-by-frame evidence (the candidates: the
  Logger/console's live status line, the achievement toast
  `game.hudState.pendingAchievementName` -- cleared only by `RoundEngine::tick`, which does not run
  in `AppMode::DailyHistory` -- and the harness layout dump's per-frame rows,
  `include/LayoutDump.hpp`), then STOPS at the keep / throttle / gate-behind-the-harness choice and
  puts the question to the operator in `RESULT_E5b.md`. Ship the hit-test fix (E5b-1/2/4/5) in the
  same leg; do NOT "fix" the churn by deleting a feature you cannot name.
- **E5b-4: yes** -- a visible page indicator plus the measured bands; no scrollbar widget here.
- **E5b-5: yes** -- the band IS the row (no gaps), and a miss changes nothing; assert both.
SCOPE CHANGE: the row bands are measured from the drawn rows (the pitch that SCALES at
  `include/GameRenderer.hpp:176`), not the fixed `22.f` / `300.f` at `src/GameRenderer.cpp:1564`;
  the click's MEANING changes (select, not start), so today's "every other row STARTS PRACTICE"
  behaviour is the red state to beat.


