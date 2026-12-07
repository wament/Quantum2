# PHASE E3a -- the side-bet paytable is stacked on the controls hint; the side-bet read-out is one run-on line (critiques.md:6, :8)

PHASE: E3a. GOAL: move the side-bet paytable to the bottom-RIGHT corner as a stacked list, and
give the side bet its own left-aligned three-row block (Name / Bet / Result) at the side, instead
of the run-on string appended to the seat's label. DEPENDS_ON: E2c (the bottom band -- read its
OPEN_DECISIONS; do not collide with it). Exemplar: `.summaries/0.7/PHASE_D0a.md`.

THE GROUND TRUTH (measured at `3441873`):
- the paytable is drawn at `src/GameRenderer.cpp:1070-1075`:
  `std::string paytable = SideBetEvaluator::paytableText(g.activeSideBetKind());` then
  `textdraw::drawText(g.window, paytable, 12.f, sf::Vector2f(hintX, controlsY - 46.f), ...)` --
  in the SAME left-hand column as the two controls hints, and drawn ONLY while a non-None kind is
  selected. `SideBetEvaluator::paytableText` (`src/SideBet.cpp:54-58`) returns "one line per tier,
  highest first" -- the list order the operator wants to keep.
- the side-bet read-out is `label += sidebet::resultLabel(game.hudState.sideBetWager,
  game.hudState.sideBetPayout);` at `src/GameRenderer.cpp:1221` -- appended to a `label` string and
  drawn as ONE line with the wager and the result run together. `sidebet::resultLabel` lives in
  `include/SideBetLabels.hpp` (259 B), beside `ModeStatsLabels.hpp`, whose header states the
  "pure string helpers shared by the renderer and a test TU" convention.
- every fact the operator wants as a row is already in `hudState` (`include/HUDState.hpp:128-132`:
  `hasSideBet`, `sideBetKind`, `sideBetWager`, `sideBetPayout`), and the kind names exist
  (`SideBetKind` is `None/PerfectPairs/TwentyOneThree`, `include/SideBet.hpp:12-16`).
- Prove it: `grep -n "controlsY - 46.f" src/GameRenderer.cpp` -> the stacked paytable;
  `grep -n "sidebet::resultLabel" src/GameRenderer.cpp` -> the run-on append;
  `grep -rn "SideBet:paytable:" tests/` -> EMPTY. The overlap guard (`Layout:overlap:`) is the gate
  for "bottom right, not on top of the seat's own rows".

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
- ONE source for the strings: the rows come from a helper in `include/SideBetLabels.hpp`
  (`sidebet::rowsFor(kind, wager, payout)` returning three strings in the operator's order),
  appended beside `resultLabel`, and the renderer draws what the helper returns. Do NOT build the
  strings at the draw site.
- `paytableText`'s OUTPUT is not reworded: tiers, wording and order are the contract of
  `tests/test_side_bets.cpp` (U9). Move WHERE it draws and HOW it lays out, not WHAT it says.
- Geometry is a named block: the bottom-right band (rect + row pitch) and the side block (rect, row
  pitch, left-aligned x) are named values in `include/PresentationLayout.hpp`, read by the draw site
  and by the test. No pixel arithmetic at the call site.
- "Left aligned" means the rows share one x -- assert it, do not infer it from the ink.
- The guard stays GREEN and the layout dump stays TRUE; asserted at 1280x720 AND 1024x640 (plus
  1600x900). ASCII only into `sf::Text` (U13).
- Append, never insert: no enum, serialization, save-shape, or public-signature change; `hudState`
  fields are appended, never reordered.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor `-ge 867` (measured by the harness at `3441873`, 2026-12-07). Not the coder's number.

```step0
ORDER: 9
ITEM: E3a
TITLE: side-bet paytable to the bottom-right stack + a left-aligned Name/Bet/Result block at the side
GOAL: Draw the active side bet's paytable in the felt's bottom-right corner as a stacked list (the
  paytable's own tier order), and give the side bet a named, left-aligned three-row block -- Name,
  Bet, Result -- at the side, built by one pure helper from the live `hudState` fields. The seat's
  own label keeps the main-hand text it carries today.
SCOPE:
  - include/SideBetLabels.hpp
  - src/GameRenderer.cpp
  - include/PresentationLayout.hpp
  - include/GameRenderer.hpp
  - tests/test_side_bet_layout.cpp
  - CMakeLists.txt
  - .summaries/0.8/RESULT_E3a.md
DO_NOT_TOUCH:
  - src/SideBet.cpp
  - include/SideBet.hpp
  - src/InputHandler.cpp
READ_BUDGET: src/GameRenderer.cpp BY RANGE ONLY (29,725 tok -- NEVER open whole): lines 1040-1090
  (the controls block + the paytable draw), lines 1180-1235 (the seat label build,
  `sidebet::resultLabel` append, the summary gate) -- ~5,600 B ~ 1,400 tok.
  include/SideBetLabels.hpp WHOLE (259 tok) + include/ModeStatsLabels.hpp WHOLE (422) -- the pure
  helper convention. include/SideBet.hpp WHOLE (584) -- the kinds and the documented tiers.
  src/SideBet.cpp BY RANGE (722): lines 40-70 -- `paytableText`'s exact output.
  include/PresentationLayout.hpp BY RANGE ONLY (18,101 tok): `grep -n "BOTTOM_HEIGHT|controls|
  kDesignWorldHeight" include/PresentationLayout.hpp` +/-20 -- ~1,600 B ~ 400 tok.
  include/GameRenderer.hpp WHOLE (5,702). include/HUDState.hpp BY RANGE (2,821): lines 120-160.
  tests/test_side_bets.cpp BY RANGE ONLY (6,057 tok): `grep -n "paytableText"
  tests/test_side_bets.cpp` +/-25 -- the pinned paytable contract. tests/test_hud_layout.cpp WHOLE
  (4,794). tests/test_text_overlap_guard.cpp BY RANGE ONLY: the `Layout:overlap:` cases at :161,
  :212, :297. tests/test_support.hpp WHOLE (3,050). CMakeLists.txt BY RANGE: lines 220-285.
  Estimated read 18,900 tok. NEVER open src/Game.cpp (30,866), src/InputHandler.cpp (27,820),
  include/Game.hpp (18,845), include/nlohmann/json.hpp (~230,000), .summaries/0.4/CONTEXT.md,
  any METRICS.jsonl.
FIRST_RED_TEST: tests/test_side_bet_layout.cpp, red first, tagged `SideBet:paytable:`, asserted
  from the geometry and the helper with NO window: (a) the paytable block's rect is in the bottom
  RIGHT band (its right edge near the play area's right edge; today it is the left-hand `hintX`
  column at `controlsY - 46.f` -- print the rect in the red run); (b) the paytable's rows stack
  with a named pitch and do not intersect each other, the seat label rows, the controls hints, or
  E2c's banner band at 1600x900, 1280x720 AND 1024x640; (c) `sidebet::rowsFor` returns EXACTLY
  three strings in the order Name, Bet, Result, for each of PerfectPairs and 21+3, and for the
  None kind it returns nothing to draw; (d) the three rows share one left x (left aligned), and
  the row set's block is at the SIDE, not across the middle of the felt; (e) the Bet row shows the
  wager and the Result row shows the outcome for a WIN, a LOSS and "not resolved yet" -- from
  `hudState`, not from a formatted copy of the seat label.
MILESTONES:
  - 1. The `SideBet:paytable:` cases are RED before the change (the rects quoted) and GREEN after.
  - 2. `grep -c "controlsY - 46.f" src/GameRenderer.cpp` is 0 and the paytable draws from the named
    bottom-right block.
  - 3. `grep -c "sidebet::resultLabel" src/GameRenderer.cpp` is 0 (the block reads `rowsFor`); the
    seat label's main-hand text is byte-unchanged, and `resultLabel` stays in the header for its
    existing callers/tests -- do not delete a published helper.
  - 4. `tests/test_side_bets.cpp` is unedited and green: the paytable strings did not move.
  - 5. `ctest -R "Layout:overlap:"` stays GREEN at three sizes with an empty
    `overlapGuardFollowUps()`; POSTCHECK 1 greps include/SideBetLabels.hpp for the new helper name:
    do not write that token in a comment there.
OPEN_DECISIONS: Record in .summaries/0.8/RESULT_E3a.md (a) which side is "the side" for the
  Name/Bet/Result block -- the felt's left column (where the hints are) or the right (where the
  paytable goes): two blocks cannot share a corner; (b) is the paytable list ALL tiers of the
  active kind (long for 21+3, 7 rows) or the top tiers that fit the corner -- measure the corner at
  1024x640 and report it; (c) does the block show for BOTH hands after a split (one side bet per
  hand in `Hand`, one aggregate in `hudState`); (d) the Result wording for a push and for an
  unresolved bet. Do not decide silently.
POSTCHECK:
  # RED TODAY: the paytable draws in the left hint column at controlsY - 46
  - bash -c 'test "$(grep -c "controlsY - 46.f" src/GameRenderer.cpp)" = "0" && echo "the paytable draws in the named bottom-right block"'
  # RED TODAY: the side bet's read-out is a run-on append to the seat label
  - bash -c 'grep -q "rowsFor" include/SideBetLabels.hpp && echo "the three side-bet rows are one pure helper"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "SideBet:paytable:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the side-bet layout cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "SideBet:paytable:" tests/test_side_bet_layout.cpp && echo "the cases are tagged and named"'
  # RED TODAY: RESULT.md carries no SIDEBET-PAYTABLE: line
  - bash -c 'grep -q "^SIDEBET-PAYTABLE:" RESULT.md && echo "the paytable block and the row block are on the record"'
  # FLOOR, NOT THE FEATURE GATE: it counts tests and is green at baseline by design (trap 32)
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 867 at 3441873)"; test "$n" -ge 867'
DONE_WHEN: The `SideBet:paytable:` cases went red first and are green; the paytable stacks in the
  bottom-right band; the side bet has three left-aligned rows from one helper; the paytable's
  strings and the seat label are unchanged; the guard is green at three sizes. Write the report at
  `.summaries/0.8/RESULT_E3a.md` -- the harness folds it into root RESULT.md before the postchecks.
  Do NOT rewrite root RESULT.md.
COMMIT: feat(E3a): the side-bet paytable stacks bottom-right, and the side bet gets a Name/Bet/Result block
DRIVER: verify
```

  - src/HUD.cpp
  - include/HUDState.hpp
  - tests/test_side_bets.cpp
  - tests/test_text_overlap_guard.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - RESULT.md
  - any METRICS.jsonl
  - build/
TIMEOUT: 7200  # model leg-p90 x1.25 (70 recorded rounds; was 4200) -- medium round: two blocks of geometry, one pure row helper, the guard follows

---

OPERATOR DECISION (2026-12-07) -- answered in `.summaries/0.8/DECISIONS_08.md`, applied here.
- **E3a-1: the 3-row block goes LEFT OF THE PLAYER'S HAND, not the left column** -- "to the left
  of the players hand, it can be lowered to avoid collision with the neighboring players". So:
  Name/Bet/Result anchored left of the player's fan, and the block MAY move down to clear the
  neighbour lanes; the paytable stays bottom-right (his words for it). Measure at 1024x640 the
  lane width left of the seat, the block's width, and the vertical drop chosen; prove no overlap
  with the seat's pill (E2b), the neighbour's fan, the ALL IN label (E1a-4) or the banner (E2c).
- **E3a-2: (a)** all tiers, with the row pitch computed from the corner's height; never shrink the
  type past the legibility floor.
- **E3a-3: one block, and the settlement order he states is ALREADY TRUE -- assert it, do not
  rewrite it:** "the side bet only counts for the initial hand, and the side bets are paid out or
  collected before any player has a chance to split." Measured:
  `RoundDealer::resolveSideBets()` (`src/RoundDealer.cpp:10-50`) prices the bet from
  `getCard(0)`/`getCard(1)` only and moves the chips with `winBet`/`loseBet`, and it is called at
  `src/RoundDealer.cpp:84` INSIDE `deal()` -- `src/Game.cpp:2297` records "inside deal() (see
  resolveSideBets): BEFORE any main-hand settlement". So the leg's job is a test that PROVES the
  order (side bet settled at the deal, before `RoundState::PlayerTurn`, and a split never
  re-prices it) and a label that says the bet belongs to the initial hand. Do NOT move the
  settlement.
- **E3a-4: yes** -- `Result: --` while unresolved, `PUSH` on a tie, `+15 (5:1)` on a win.
SCOPE CHANGE: E3a-3 is now a PROOF item (the rule exists), and the block's home is the seat's
  left, which makes the collision set bigger: pill, fan, ALL IN label, neighbour lanes.

