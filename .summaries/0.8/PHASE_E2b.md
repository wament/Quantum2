# PHASE E2b -- the hand total sits above the cards; the operator wants it under the seat name, and the grey pill is too short at the bottom (critiques.md:5)

PHASE: E2b. GOAL: move each player's hand-total pill BELOW the seat's name row (it is drawn above
the card fan today) and lengthen the dark backing pill's BOTTOM, so the number is not crowded by
the card that reaches up behind it. DEPENDS_ON: E2a (the row-offset table this item joins).
Exemplar: `.summaries/0.7/PHASE_D0a.md`.

THE GROUND TRUTH (measured at `3441873`):
- the pill and the number come from `GameRenderer::drawTotal` (`src/GameRenderer.cpp:652-673`),
  called at `:786` for every player hand (`drawTotal(game, hand.getValue(), cx, cy, false)`) and at
  `:579` for the dealer (right-aligned, flush left of its cards).
- the backing rect is `totalPillRect(cx, cy, textWidth, textHeight)`
  (`include/PresentationLayout.hpp:503-510`): `kPadX = 8.f`, `kPadY = 4.f`, symmetric --
  `h = textHeight + 2*kPadY` centred on the anchor. The operator's "add a little more length to the
  bottom of the grey hand total background" is the bottom pad: the card fan is drawn UP from the
  hand anchor, so the number's bottom edge is the edge that meets the card.
- the seat's name row is `src/GameRenderer.cpp:699-700` (E2a moves it); the fan's top edge is the
  hand anchor (`handY = Constants::PLAYER_Y + yOffset + lanes[..].offsetY[handIndex]`,
  `src/GameRenderer.cpp:714-717`), so "below the name" is a NEW anchor under the name row, not the
  existing `cy` -- and E2a's row table is what makes that position expressible.
- the overlap guard (`tests/test_text_overlap_guard.cpp`, `Layout:overlap:`) scores text rows at
  1600x900, 1280x720, 1024x640; the pill is a backing shape, so the guard sees the number, not the
  pill. 0.7 D8c's named blind spot is exactly that: a shape registered with no text checked
  against it. The moved total row must be a MEASURED row.
- Prove it: `grep -n "kPadY" include/PresentationLayout.hpp` -> symmetric padding;
  `grep -n "drawTotal(game, hand.getValue()" src/GameRenderer.cpp` -> the one player call site;
  `grep -rn "Hud:totalpill:" tests/` -> EMPTY.

HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Read discipline (measured 2026-12-07 from 70 recorded rounds): the strongest single
  driver of a long round is how many files the round keeps opening -- files_opened
  correlates +0.80 with the round-time residual (median 146 opens per round, p90 260;
  coder input median 7.0M tokens, p90 13.4M). Cap yourself near 120 opens, then WRITE:
  reading is not progress, and the round that reads 260 files is the round that times out.
- Gates RUN their cases. Never count tests as the gate.
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- The pill's geometry stays ONE function: `totalPillRect` gains the asymmetric bottom pad (a named
  constant, documented as the card-fan clearance), and every caller keeps its centring convention
  (dealer right-align unchanged). A second pill rect is the defect.
- The dealer's total does NOT move: the operator asked about "the players". Pin the dealer's
  position as it is today so a shared-constant edit cannot drift it.
- Split hands: a seat with 2+ hands has one total per hand. The rule "below the seat name" is
  stated for the seat, and a multi-hand seat needs each total readable -- name where they go in the
  report as an open decision, and make the guard prove they do not collide.
- The guard stays GREEN, the layout dump stays TRUE, and the pill is asserted against the CARD
  rect, not only against text (`StrategyTrainer::countingCardRects` is the precedent for a
  card-rect accessor a test can read).
- Asserted at 1280x720 AND 1024x640. ASCII. Append, never insert. No signature change.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor `-ge 867` (measured by the harness at `3441873`, 2026-12-07). Not the coder's number.

```step0
ORDER: 7
ITEM: E2b
TITLE: hand total below the seat name + a taller pill bottom -- one row table, one pill rect
GOAL: Draw each player's hand total from a row BELOW the seat's name+bankroll row (using E2a's row
  table), and give the dark backing pill a larger, named BOTTOM pad so the number clears the card
  that reaches up behind it. The dealer's total stays exactly where it is. The pill geometry and the
  seat row positions are asserted, not eyeballed.
SCOPE:
  - include/PresentationLayout.hpp
  - src/GameRenderer.cpp
  - include/GameRenderer.hpp
  - tests/test_hud_total_pill.cpp
  - CMakeLists.txt
  - .summaries/0.8/RESULT_E2b.md
DO_NOT_TOUCH:
  - src/HUD.cpp
  - src/InputHandler.cpp
  - src/Game.cpp
  - src/StrategyTrainer.cpp
  - tests/test_text_overlap_guard.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - RESULT.md
  - any METRICS.jsonl
  - build/
TIMEOUT: 6600  # model leg-p90 x1.25 (70 recorded rounds; was 3600) -- small round: one anchor move behind E2a's table + one pad constant
READ_BUDGET: include/PresentationLayout.hpp BY RANGE ONLY (18,101 tok): lines 470-520
  (`cardFanCenterShift`, `totalPillRect`, the fan step) +/- the E2a row table -- ~2,400 B ~ 600 tok.
  src/GameRenderer.cpp BY RANGE ONLY (29,725 tok): lines 570-590 (the dealer total),
  lines 640-800 (`drawTotal`, `drawStatusLabel`, `drawPlayers`, the fan anchors) -- ~7,400 B
  ~ 1,850 tok. include/GameRenderer.hpp WHOLE (5,702) -- `drawTotal`'s declaration.
  include/StrategyTrainer.hpp BY RANGE (7,587): lines 285-300 -- the `countingCardRects` precedent
  for a card-rect accessor a test can read. tests/test_hud_layout.cpp WHOLE (4,794).
  tests/test_text_overlap_guard.cpp BY RANGE ONLY: the `Layout:overlap:` cases at :161, :212, :297.
  include/Constants.hpp BY RANGE: `PLAYER_X`/`PLAYER_Y`, `CARD_HEIGHT`, `kCardFanStep`.
  tests/test_support.hpp WHOLE (3,050). .summaries/0.7/RESULT_D8c.md BY RANGE (grep
  "CountingStack", +/-40 lines) -- the "five coupled sources become one stack" precedent.
  CMakeLists.txt BY RANGE: lines 220-285. Estimated read 16,300 tok.
  NEVER open src/Game.cpp (30,866), src/InputHandler.cpp (27,820), include/Game.hpp (18,845),
  src/StrategyTrainer.cpp (20,040), include/nlohmann/json.hpp (~230,000),
  .summaries/0.4/CONTEXT.md, any METRICS.jsonl.
FIRST_RED_TEST: tests/test_hud_total_pill.cpp, red first, tagged `Hud:totalpill:`, asserted from
  geometry with NO window: (a) a player hand's total rect is BELOW the seat name row's rect (today
  it is above the fan -- print both rects in the red run); (b) the pill's bottom extends past the
  text's own bottom by a named pad, and the pill's TOP pad is unchanged -- the bottom grows, the
  centring convention does not move; (c) the pill and the number it backs cover the same centre
  (a taller pill must not slide the glyph); (d) the dealer's total rect is byte-identical to
  today's (its right-align convention pinned); (e) at 1280x720 AND 1024x640 a hand's total rect
  does not intersect the seat's name rect, the summary rect (E2a), or the top card rect of that
  hand's fan -- a two-hand seat's two totals do not intersect each other.
MILESTONES:
  - 1. The `Hud:totalpill:` cases are RED before the change (the rects are quoted) and GREEN after.
  - 2. `totalPillRect` is still the ONLY pill rect in the tree (`grep -c "sf::Rect<float> totalPillRect"
    include/PresentationLayout.hpp` = 1) and its bottom pad is a named constant.
  - 3. The dealer's total position is unchanged (the pinned rect, and `git diff` shows no change to
    the `:579` call site).
  - 4. `ctest -R "Layout:overlap:"` stays GREEN at all three sizes and the total row is a MEASURED
    row, never DECORATIVE.
  - 5. POSTCHECK 1 greps include/PresentationLayout.hpp for the named bottom pad: do not write that
    token in a comment there.
OPEN_DECISIONS: Record in .summaries/0.8/RESULT_E2b.md (a) where a SPLIT seat's totals go -- one
  per hand under that hand, or one per seat under the name (the operator wrote "below their player
  name", singular, for a single-hand seat); (b) the pad amount in units, and the unit (E2a's
  answer); (c) does the status label ("BUSTED"/"BLACKJACK!", `drawStatusLabel`) move with the
  total, since both are anchored to the hand today; (d) does the dealer get the same taller pill
  (the operator's words are about the players). Do not decide silently.
POSTCHECK:
  # RED TODAY: the pill pads are symmetric (kPadY top == bottom), so the bottom is crowded
  - bash -c 'grep -qE "kPadBottom|kPadYBottom|cardClearance" include/PresentationLayout.hpp && echo "the pill has a named bottom pad"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Hud:totalpill:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the total-pill cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Hud:totalpill:" tests/test_hud_total_pill.cpp && echo "the cases are tagged and named"'
  # RED TODAY: the overlap guard -- a moved total row must clear the name and the card fan
  - bash -c 'ctest --test-dir build -R "Layout:overlap:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the text-overlap guard is green after the move"'
  # RED TODAY: RESULT.md carries no PILL-GEOMETRY: line
  - bash -c 'grep -q "^PILL-GEOMETRY:" RESULT.md && echo "the pill and total-anchor contract is on the record"'
  # FLOOR, NOT THE FEATURE GATE: it counts tests and is green at baseline by design (trap 32)
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 867 at 3441873)"; test "$n" -ge 867'
DONE_WHEN: The `Hud:totalpill:` cases went red first and are green; each player total draws from a
  row below the seat name; the pill's bottom pad is named and larger; the dealer's total and every
  centring convention are unchanged; the guard is green at three sizes. Write the report at
  `.summaries/0.8/RESULT_E2b.md` -- the harness folds it into root RESULT.md before the postchecks.
  Do NOT rewrite root RESULT.md.
COMMIT: feat(E2b): the hand total moves below the seat name and the pill's bottom clears the fan
DRIVER: verify
```


---

OPERATOR DECISION (2026-12-07) -- answered in `.summaries/0.8/DECISIONS_08.md`, applied here.
- **E2b-1: (b), with the label UNDER EACH OFFSET HAND** -- "b, with the label under each offset
  hand". So a split seat gets one total pill UNDER its own hand (the current anchor, moved below
  the fan), one per hand. The reconciliation with critiques.md:5 ("below their player name") is
  the layout TABLE the report must print for a 1-hand, a 2-hand and a 3-hand seat: a single-hand
  seat's total sits in the seat's row block under the name, a multi-hand seat's totals sit under
  their own hands. Print the measured y for each size (1280x720, 1024x640) and prove no overlap
  with the name row, the fan, the status word, or the neighbour seat's lane.
- **E2b-2: yes** -- bottom pad 8 (double the top's 4), in the same SCALED unit E2a picks, top pad
  unchanged (`include/PresentationLayout.hpp:503-510`, `kPadX 8` / `kPadY 4`).
- **E2b-3: yes** -- the status word moves with the total; it sits beside the NAME row
  (`drawStatusLabel`, `src/GameRenderer.cpp:703-712`), never on top of the total.
- **E2b-4: yes** -- the dealer's total gets the same bottom pad and does NOT move
  (`src/GameRenderer.cpp:579`, right-aligned).
SCOPE CHANGE: E2b-1 is NOT "one row under the name for every seat" (the original Rec) -- the
  operator chose per-hand placement, so the split case is the hard case and carries the tests.

