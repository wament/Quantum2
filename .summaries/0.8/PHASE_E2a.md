# PHASE E2a -- the seat's name/bankroll sits 20 too high, and the end-of-round summary lands below it (critiques.md:3)

PHASE: E2a. GOAL: move the seat's name + bankroll line down ~20 units, and put the end-of-round
summary row ABOVE the seat's name -- the operator's order is "summary, then name, then bankroll",
today it is "name, then summary". DEPENDS_ON: none. Exemplar: `.summaries/0.7/PHASE_D0a.md`;
the layout discipline is 0.7 D8a's (the text-overlap guard).

THE GROUND TRUTH (measured at `3441873`):
- the seat label is drawn in `GameRenderer::drawPlayers` at `src/GameRenderer.cpp:699-700`:
  `playerLabel = p.getName() + "  $" + std::to_string(p.getBankroll())` at
  `sf::Vector2f(Constants::PLAYER_X + xOffset - 20, Constants::PLAYER_Y + yOffset + 160.f)`, 16 pt.
  The `+ 160.f` and the `- 20` are LITERALS at the call site.
- the end-of-round summary is drawn at `src/GameRenderer.cpp:1250-1252`:
  `float summaryY = Constants::PLAYER_Y + pos.y + Constants::CARD_HEIGHT + 120.f;` (14 pt), fed from
  `hudState.playerSummaries` (`include/HUDState.hpp:135`) and timed by
  `HandEvaluator.cpp:235,254`. With `Constants::CARD_HEIGHT = 64` (`include/Constants.hpp:203`) and
  `PLAYER_Y = 470` (:264), the summary row sits at ~654 and the name row at ~630 -- the summary is
  BELOW the name, which is exactly the inversion the operator reports.
- the `+ 120.f` / `+ 160.f` pair is the whole stack: nothing in the tree states "the seat's rows,
  top to bottom" as one fact, which is why moving one row silently crosses the other.
- the guard is live: `tests/test_text_overlap_guard.cpp` runs `Layout:overlap:` cases -- every
  section the layout dump emits is registered, no two text rows intersect at 1600x900, 1280x720
  AND 1024x640, and each section's widest label fits its row budget. A moved row that collides
  turns that guard RED, and the guard's door (`overlapGuardFollowUps()`) is empty at 0.7's end, so
  a green guard means clean.
- Prove it: `grep -n "160.f" src/GameRenderer.cpp | head` -> the name row;
  `grep -n "CARD_HEIGHT + 120.f" src/GameRenderer.cpp` -> the summary row;
  `grep -rn "Hud:seatstack:" tests/` -> EMPTY.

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
- ONE stack, named: the seat's vertical rows (summary, name+bankroll, and the hand-total row E2b
  moves) become ONE layout source -- a row-offset table in `include/PresentationLayout.hpp`, read by
  both draw sites. No literal `+ 160.f` / `+ 120.f` survives at a call site. E2b builds on this
  table, so it is published in the report, not invented twice.
- The guard stays GREEN and the layout dump stays TRUE: the moved rows are the rows
  `--print-layout` and `tools/visual_check` measure. Register/refresh the section rows so the
  guard measures the new geometry; do NOT register a row as DECORATIVE to dodge a collision --
  0.7 D8c's named blind spot is the lesson.
- Text sizes are SCALED, not literal: 0.7 D8c found the screen drawing fixed pt against scaled
  bands. The moved rows keep their existing scaled sizes.
- Asserted at 1280x720 AND 1024x640 (and the guard's 1600x900), never 1600x900 alone.
- ASCII into sf::Text. Append, never insert, in every enum. No signature change.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 867` (measured at
  `3441873`, 2026-12-07). The floor is the harness's, NOT a number the coder writes.

```step0
ORDER: 6
ITEM: E2a
TITLE: seat stack -- name/bankroll down ~20, end-of-round summary ABOVE the name, one named row table
GOAL: Put the summary row above the seat's name+bankroll row, move the name+bankroll row down by
  the operator's ~20 units, and express BOTH offsets (plus the hand-total row's) as one named
  row-offset table in the layout header so the order is a fact of the layout, not of two call
  sites. The layout dump's section rows and the overlap guard follow the move.
SCOPE:
  - include/PresentationLayout.hpp
  - src/GameRenderer.cpp
  - include/LayoutDump.hpp
  - tests/test_hud_seat_stack.cpp
  - CMakeLists.txt
  - .summaries/0.8/RESULT_E2a.md
DO_NOT_TOUCH:
  - src/HUD.cpp
  - src/InputHandler.cpp
  - src/Game.cpp
  - tests/test_text_overlap_guard.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - RESULT.md
  - any METRICS.jsonl
  - build/
TIMEOUT: 7200  # model leg-p90 x1.25 (70 recorded rounds; was 4200) -- medium round: a layout table, two draw sites, the guard and the dump follow the move
READ_BUDGET: src/GameRenderer.cpp BY RANGE ONLY (29,725 tok -- NEVER open whole): lines 690-710
  (the seat label), lines 1229-1258 (the summary rows and `summaryOverlayRowCount`) -- ~3,300 B
  ~ 825 tok. include/PresentationLayout.hpp BY RANGE ONLY (18,101 tok): `grep -n
  "seatRow|kDesignWorldHeight|totalPillRect|kCardFanStep" include/PresentationLayout.hpp` +/-20
  lines -- ~2,000 B ~ 500 tok. include/LayoutDump.hpp WHOLE (6,495) -- the rows `--print-layout`
  emits and the section names. include/HUDState.hpp BY RANGE (2,821): lines 120-160 -- the summary
  overlay fields. src/HandEvaluator.cpp BY RANGE (4,650): lines 230-262 -- who builds the summary
  strings. tests/test_hud_layout.cpp WHOLE (4,794) -- the layout cases to match.
  tests/test_text_overlap_guard.cpp BY RANGE ONLY: the three `Layout:overlap:` cases at
  :161, :212, :297 (+/-30 lines) -- the gate that scores the move. include/Constants.hpp BY RANGE:
  `PLAYER_X`/`PLAYER_Y` (263-264), `CARD_HEIGHT` (203), `BOTTOM_HEIGHT` (184).
  tests/test_support.hpp WHOLE (3,050). CMakeLists.txt BY RANGE: lines 220-285.
  .summaries/0.7/PHASE_D0a.md WHOLE (~2,100) -- the format. Estimated read 20,700 tok.
  NEVER open src/InputHandler.cpp (27,820), src/Game.cpp (30,866), include/Game.hpp (18,845),
  src/StrategyTrainer.cpp (20,040), include/nlohmann/json.hpp (~230,000),
  .summaries/0.4/CONTEXT.md, any METRICS.jsonl.
FIRST_RED_TEST: tests/test_hud_seat_stack.cpp, red first, tagged `Hud:seatstack:`, asserted from
  the layout model with NO window: (a) the summary row's Y is ABOVE the seat name row's Y (today it
  is below -- print both numbers in the red run); (b) the name+bankroll row sits ~20 units lower
  than the shipped position, measured, not eyeballed; (c) the row order is a property of ONE table
  -- asking the table for the seat's rows returns summary-then-name, and the two draw sites read
  it (assert the table, then assert each site's row index); (d) at 1280x720 AND 1024x640 the
  summary row, the name row and the hand-total row do not intersect each other, and each fits its
  row's width budget; (e) the layout dump names the moved rows, so `--print-layout` and the visual
  check see the geometry, not the old one.
MILESTONES:
  - 1. The `Hud:seatstack:` cases are RED before the change (quote the two Y numbers) and GREEN
    after.
  - 2. `grep -c "CARD_HEIGHT + 120.f" src/GameRenderer.cpp` is 0 and the `+ 160.f` literal is gone
    from the seat label -- the offsets live in the table.
  - 3. `ctest --test-dir build -R "Layout:overlap:"` stays GREEN at all three sizes, and
    `overlapGuardFollowUps()` stays EMPTY (the door 0.7 closed).
  - 4. No row was registered DECORATIVE to pass the guard (`git diff -- include/LayoutDump.hpp`
    shows row names and geometry, never a decoration flag on a text row).
  - 5. POSTCHECK 1 greps include/PresentationLayout.hpp for the table's name: do not write that
    token in a comment there.
OPEN_DECISIONS: Record in .summaries/0.8/RESULT_E2a.md (a) the exact offset (~20 units of WHAT --
  window pixels at the felt's scale, or the design-world units `PresentationLayout` uses; the felt
  today mixes both, and the answer decides the number); (b) whether the summary stays one row per
  seat above the name, or the six seats' summaries share one band above the table (six rows above
  six seats has no room at 1024x640 -- measure it and report the squeeze); (c) does the
  "YOUR TURN" row (`src/GameRenderer.cpp:708`) move with the name, since it is anchored to the same
  seat; (d) the summary's fade timer is untouched -- confirm, do not assume. Do not decide silently.
POSTCHECK:
  # RED TODAY: the seat's rows are two literals at two call sites, and the summary is BELOW the name
  - bash -c 'test "$(grep -c "CARD_HEIGHT + 120.f" src/GameRenderer.cpp)" = "0" && echo "the summary row reads the shared seat table"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Hud:seatstack:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the seat-stack cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Hud:seatstack:" tests/test_hud_seat_stack.cpp && echo "the cases are tagged and named"'
  # RED TODAY: the overlap guard's door -- a moved row must keep it green at three sizes
  - bash -c 'ctest --test-dir build -R "Layout:overlap:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the text-overlap guard is green after the move"'
  # RED TODAY: RESULT.md carries no SEAT-STACK: line
  - bash -c 'grep -q "^SEAT-STACK:" RESULT.md && echo "the seat row order and offsets are on the record"'
  # FLOOR, NOT THE FEATURE GATE: it counts tests and is green at baseline by design (trap 32)
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 867 at 3441873)"; test "$n" -ge 867'
DONE_WHEN: The `Hud:seatstack:` cases went red first and are green; the summary sits above the
  name at both asserted sizes; the name+bankroll row is down by the asserted offset; the row order
  is one named table read by both sites; the guard is green with an empty door; the layout dump
  carries the new geometry. Write the report at `.summaries/0.8/RESULT_E2a.md` -- the harness folds
  it into root RESULT.md before the postchecks. Do NOT rewrite root RESULT.md.
COMMIT: feat(E2a): the seat's rows are one table -- summary above the name, name down ~20
DRIVER: verify
```


---

OPERATOR DECISION (2026-12-07) -- answered in `.summaries/0.8/DECISIONS_08.md`, applied here.
- **E2a-1: the offset is the TEXT'S OWN HEIGHT, not a literal 20.** "It doesn't need to be exactly
  20. I'm not sure what units to use. Just move the text down the screen, in the y-axis, by
  approximately the size of the text itself." So: measure the drawn row's height
  (`localBounds().height` of the text being placed) and offset by that, in the felt's SCALED world
  units (the same scale the row's font size uses), and DELETE the literal `+ 160.f`
  (`src/GameRenderer.cpp:700`) and the `CARD_HEIGHT + 120.f` (`:1250-1252`). Assert: the summary
  row's top is BELOW the name row's bottom at 1280x720 AND 1024x640, with no overlap, and the
  offset is a measured number printed in the report per size.
- **E2a-2: yes** -- one row per seat, with the SHORT form ("LOSE -25") at the small sizes and the
  long form at 1600x900.
- **E2a-3: yes** -- the "YOUR TURN" marker (`src/GameRenderer.cpp:708`) moves with the name.
- **E2a-4: yes** -- the fade timers are untouched; the report prints 5 s Normal / 2 s Fast /
  0.3 s Hyper from `GameTiming::SUMMARY_*`.

