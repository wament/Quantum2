# PHASE E2c -- the Daily Challenge banner is pinned to the top pixels; it belongs bottom-centre above the controls (critiques.md:4)

PHASE: E2c. GOAL: move the Daily Challenge banner out of the top of the window to the bottom
middle, just above the controls text, in derived units, without colliding with the controls hints
that already live there. DEPENDS_ON: none (E3a shares this band -- read its SCOPE note).
Exemplar: `.summaries/0.7/PHASE_D0a.md`.

THE GROUND TRUTH (measured at `3441873`): `GameRenderer::drawDailyBanner`
(`src/GameRenderer.cpp:1131-1160`) centres on `cx = g.window.getSize().x / 2.0f` (WINDOW PIXELS)
and draws at fixed pixel rows `34.f`, `54.f`, `74.f`: the 22 pt gold title, the 16 pt
"date | Streak | Start: 500 chips" line (or the booked `Net:` line), and, when complete,
"Press R for the main menu". The bottom band the operator points at already has residents:
`constexpr float controlsY = WINDOW_HEIGHT - Constants::Hud::BOTTOM_HEIGHT - 24.f;` (`:1061`),
`bettingControlsHint()` at `controlsY - 30.f` (`:1064`), `sideBetControlsHint()` at
`controlsY - 14.f` (`:1068`) and the paytable at `controlsY - 46.f` (`:1075`, which E3a moves).
So the banner's new band is the strip above that block, and its height is the banner's own rows.
Prove it: `grep -n "34.f" src/GameRenderer.cpp | head` -> the top rows;
`grep -n "controlsY - " src/GameRenderer.cpp` -> the bottom band's residents;
`grep -rn "Daily:banner:" tests/` -> EMPTY. The text-overlap guard
(`tests/test_text_overlap_guard.cpp`, `Layout:overlap:`) scores text rows at 1600x900, 1280x720
and 1024x640 -- it is the gate that says "the banner and the hints do not share a line".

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
- No window pixels in layout math: `g.window.getSize()` must not decide the banner's band. Derive
  it from the world size / `Constants::Hud::BOTTOM_HEIGHT` the controls strip already uses, and
  state the band as ONE named value in `include/PresentationLayout.hpp` (E3a reads the same band).
- The banner's content is NOT rewritten: the strings, their sizes, the daily/complete branch and
  the "Press R" row stay. This item moves them.
- The guard stays GREEN and the layout dump stays TRUE: the banner rows are registered rows, and
  the band is asserted at 1280x720 AND 1024x640 (plus the guard's 1600x900). ASCII only.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor `-ge 867` (measured by the harness at `3441873`, 2026-12-07). Not the coder's number.

```step0
ORDER: 8
ITEM: E2c
TITLE: the Daily banner moves to the bottom middle, above the controls, out of the top pixels
GOAL: Draw the Daily Challenge banner in a named band at the bottom centre, directly above the
  controls-hint block, derived from the world layout instead of window pixels, with its rows
  registered in the layout dump and proved not to intersect the controls hints at any asserted size.
SCOPE:
  - include/PresentationLayout.hpp
  - src/GameRenderer.cpp
  - include/GameRenderer.hpp
  - tests/test_daily_banner_band.cpp
  - CMakeLists.txt
  - .summaries/0.8/RESULT_E2c.md
DO_NOT_TOUCH:
  - src/DailyChallenge.cpp
  - src/Challenge.cpp
  - src/SessionLifecycle.cpp
  - src/HUD.cpp
  - tests/test_text_overlap_guard.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - RESULT.md
  - any METRICS.jsonl
  - build/
TIMEOUT: 6600  # model leg-p90 x1.25 (70 recorded rounds; was 3600) -- small round: a band, one draw site, the guard follows
READ_BUDGET: src/GameRenderer.cpp BY RANGE ONLY (29,725 tok -- NEVER open whole): lines 125-140
  (the draw dispatch), lines 1040-1090 (the controls block: `controlsY`, `hintX`, the two hints,
  the paytable), lines 1127-1165 (`drawDailyBanner` end to end) -- ~6,000 B ~ 1,500 tok.
  include/PresentationLayout.hpp BY RANGE ONLY (18,101 tok): `grep -n "BOTTOM_HEIGHT|kDesign
  WorldHeight|controls" include/PresentationLayout.hpp` +/-20 lines -- ~1,600 B ~ 400 tok.
  include/GameRenderer.hpp WHOLE (5,702). include/Constants.hpp BY RANGE: `BOTTOM_HEIGHT` (184),
  `WINDOW_HEIGHT` (grep). include/HUDState.hpp BY RANGE (2,821): lines 145-175.
  include/DailyChallenge.hpp BY RANGE (2,521): `grep -n "kStartingBankroll|SummaryData"
  include/DailyChallenge.hpp` +/-15 -- ~1,200 B ~ 300 tok. tests/test_daily_summary.cpp WHOLE
FIRST_RED_TEST: tests/test_daily_banner_band.cpp, red first, tagged `Daily:banner:`, asserted from
  the layout model with NO window: (a) the banner's rows sit in the bottom band -- assert the
  banner's lowest row is above the highest controls-hint row, and its top row is below the window's
  mid-line (today all three rows sit at 34/54/74 px from the TOP: print them in the red run);
  (b) the band's Y is a function of the world height, not of `window.getSize()`: assert the same
  band at 1280x720 and 1024x640 keeps the same fraction of the strip; (c) the banner's rows do not
  intersect `bettingControlsHint()`, `sideBetControlsHint()` or the paytable rows at 1600x900,
  1280x720 AND 1024x640; (d) the strings are the shipped ones (title, date/streak/start, the
  COMPLETE variant and its "Press R" row) -- asserted by content, so a move cannot rewrite copy.
MILESTONES:
  - 1. The `Daily:banner:` cases are RED before the change (the pixel rows quoted) and GREEN after.
  - 2. The banner's pixel rows are gone from `drawDailyBanner` (the `34.f` literal is not in the
    function body) and the band is a named value.
  - 3. `ctest -R "Layout:overlap:"` stays GREEN at all three sizes, with an empty
    `overlapGuardFollowUps()`.
  - 4. E3a's bottom-right paytable block and this band do not intersect. If E3a has not landed,
    assert the band against the paytable's CURRENT rows at `controlsY - 46.f`.
  - 5. POSTCHECK 1 greps include/PresentationLayout.hpp for the band's name: do not write that
    token in a comment there.
OPEN_DECISIONS: Record in .summaries/0.8/RESULT_E2c.md (a) "just above the controls text" means
  above the FIRST hint row (`controlsY - 30.f`) or above the whole block including the paytable
  (`controlsY - 46.f`) -- measure the room at 1024x640 and report the squeeze; (b) does the
  COMPLETE variant's "Press R for the main menu" row join the band, and does
  `AppMode::DailySummary` say it instead; (c) is the banner centred on the felt's centre line (the
  arc's anchor) or the window's -- at the HUD insets those are not the same x. Do not decide silently.
POSTCHECK:
  # RED TODAY: the banner's rows are pixel literals measured from the top of the window
  - bash -c 'test "$(sed -n "1131,1160p" src/GameRenderer.cpp | grep -c "34.f")" = "0" && echo "the banner draws in the named bottom band"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Daily:banner:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the banner band cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Daily:banner:" tests/test_daily_banner_band.cpp && echo "the cases are tagged and named"'
  # RED TODAY: the guard -- the banner must clear the hints it is moving next to
  - bash -c 'ctest --test-dir build -R "Layout:overlap:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the text-overlap guard is green after the move"'
  # RED TODAY: RESULT.md carries no BANNER-BAND: line
  - bash -c 'grep -q "^BANNER-BAND:" RESULT.md && echo "the banner band and its clearances are on the record"'
  # FLOOR, NOT THE FEATURE GATE: it counts tests and is green at baseline by design (trap 32)
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 867 at 3441873)"; test "$n" -ge 867'
DONE_WHEN: The `Daily:banner:` cases went red first and are green; the banner draws in a named
  bottom-centre band above the controls hints, derived from the world layout; its strings are the
  shipped ones; the guard is green with an empty door at three sizes. Write the report at
  `.summaries/0.8/RESULT_E2c.md` -- the harness folds it into root RESULT.md before the postchecks.
  Do NOT rewrite root RESULT.md.
COMMIT: feat(E2c): the Daily Challenge banner moves to the bottom middle, above the controls
DRIVER: verify
```

  (4,340). tests/test_hud_layout.cpp WHOLE (4,794). tests/test_text_overlap_guard.cpp BY RANGE
  ONLY: the `Layout:overlap:` cases at :161, :212, :297. tests/test_support.hpp WHOLE (3,050).
  CMakeLists.txt BY RANGE: lines 220-285. Estimated read 18,000 tok. NEVER open src/Game.cpp
  (30,866), src/InputHandler.cpp (27,820), include/Game.hpp (18,845),
  include/nlohmann/json.hpp (~230,000), .summaries/0.4/CONTEXT.md, any METRICS.jsonl.

---

OPERATOR DECISION (2026-12-07) -- answered in `.summaries/0.8/DECISIONS_08.md`, applied here.
- **E2c-1: (a)** the banner sits above the WHOLE controls block (the three rows at
  `src/GameRenderer.cpp:1061-1075`: main hints `controlsY-30`, side-bet hint `-14`, paytable
  `-46`), and E3a moves the paytable to the bottom-RIGHT in the same sprint, which frees the left
  column. Measure the squeeze at 1024x640 and print the numbers.
- **E2c-2: yes** -- the COMPLETE variant's "Press R for the main menu" stays in the band, and the
  `AppMode::DailySummary` screen keeps its own row.
- **E2c-3: yes** -- centre on the FELT's centre line, not `window.getSize().x / 2`.
SCOPE CHANGE: none to the rubric; the coordination note stands -- E3a (same night) owns the
  paytable's move out of that band, so the two legs must not both claim the row.

