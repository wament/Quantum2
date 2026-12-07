# PHASE E4d -- the Basic Strategy drill answers nothing: not by click, not by key (critiques.md:28)

PHASE: E4d. GOAL: make the Basic Strategy drill answerable again -- a click on a response button
grades the play, and the play's key grades it, at every window size. MEASURE FIRST: the click path
exists, so the finding is the coordinate space (or the session state) that makes it a no-op.
DEPENDS_ON: none. Exemplar: `.summaries/0.6/PHASE_C1b.md` (investigate-then-name).

THE GROUND TRUTH (measured at `3441873`): the operator says "I was previously able to click on the
response buttons, but now I can't submit an answer. I should also be able to answer by pressing the
related key button on my keyboard, but that isn't working either."
- The click path is `src/InputHandler.cpp:1104-1109`: `sf::Mouse::getPosition(game.window)` (WINDOW
  PIXELS) and `game.window.getSize()` are fed into `game.trainer->buttonIndexAt(x, y, w, h)`.
  `buttonRects(w,h)` is documented as world-unit geometry
  (`include/StrategyTrainer.hpp:170-175`: "world units derived from w/h, never window pixels read
  off a comment"; `src/StrategyTrainer.cpp:1625` repeats it). The SAME handler's neighbour block
  for the `drill_npc_prompt` control does it correctly: it builds `world` from
  `mapPixelToCoords(0,0)`/`mapPixelToCoords(size)` and passes world coordinates
  (`src/InputHandler.cpp:1084-1101`). So the buttons are fed pixels and measured in world units:
  they only match when pixels == world, which is the design size -- and the operator "previously"
  could click.
- The keyboard path is `src/InputHandler.cpp:1214-1218` (H/S/D/P and Y/R →
  `submitAction(char)`), reached only after the counting-branch control block at :1181-1195 and the
  quiz-key block at :1150-1170. `StrategyTrainer::submitAction` is documented as "a no-op while no
  question is live" (`include/StrategyTrainer.hpp:119-122`), so a session that is not live
  swallows every key with no feedback. A no-op that says nothing is why the operator cannot tell
  which door is broken.
- `tests/test_strategy_trainer.cpp` (3,480 tok) pins the grading; no case drives a CLICK through
  InputHandler at a non-design window size. Prove it: `grep -rn "buttonIndexAt" tests/` ->
  the trainer's own geometry cases, never the InputHandler path; `grep -rn "Trainer:submit:" tests/`
  -> EMPTY.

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
- MEASURE FIRST and paste the transcript: at 1600x900, 1280x720 and 1024x640, compute
  `buttonRects` for the drawn buttons, take the CENTRE of each rect, and ask `buttonIndexAt` for
  the same point in the coordinate space the click path uses today. The report's first section is
  that table: it names the defect in numbers before any code moves.
- ONE coordinate space for input: the click path converts pixels to world exactly as the
  `drill_npc_prompt` block does (`mapPixelToCoords`), then asks `buttonIndexAt` in world units. Do
  NOT change `buttonRects`' space, and do NOT add a scaling fudge factor inside `buttonIndexAt` --
  the geometry is right, the caller is wrong.
- A swallowed key is a defect too: if a play key arrives with no live question, the drill says so
  (a status line, not a log), so "nothing happened" is never silent. Keep the grading itself
  identical.
- Do NOT open `tests/test_practice_drill.cpp` whole (29,755 tok): grep the pinned cases.
- The chooser's consume-and-return rule stays: the click that picks a branch never grades a play.
- ASCII. Append, never insert. No public-signature, enum, data-shape, serialization change.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor `-ge 867` (measured by the harness at `3441873`, 2026-12-07). Not the coder's number.

```step0
ORDER: 14
ITEM: E4d
TITLE: the Basic Strategy drill answers again -- click and key, at every window size, in one coordinate space
GOAL: Find why a response button click and a play key do nothing, and make both grade the play at
  1600x900, 1280x720 and 1024x640. The click path converts to world units like its neighbour block;
DO_NOT_TOUCH:
  - src/Game.cpp
  - src/GameRenderer.cpp
  - src/DrillScorer.cpp
  - include/PracticeChooser.hpp
  - tests/test_practice_drill.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - RESULT.md
  - any METRICS.jsonl
  - build/
TIMEOUT: 6600  # model leg-p90 x1.25 (70 recorded rounds; was 3600) -- small round: one coordinate fix, one reported no-op, one new test group
READ_BUDGET: src/InputHandler.cpp BY RANGE ONLY (27,820 tok -- NEVER open whole): lines 945-1015
  (the trainer handler, the chooser's consume-and-return), 1055-1135 (the click path: the prompt
  gate, the `drill_npc_prompt` world-unit block, the button click), 1140-1235 (the quiz keys, the
  counting-branch controls, the play keys) -- ~9,800 B ~ 2,450 tok. include/StrategyTrainer.hpp BY
  RANGE (7,587): lines 115-200 -- `submitAction`, `buttonActions`, `buttonRects`, `buttonIndexAt`
  and their world-unit contract. src/StrategyTrainer.cpp BY RANGE ONLY (20,040): lines 730-830
  (`draw`'s button block, `buttonRects`, `buttonIndexAt`), 1615-1650 (the world-unit geometry
  note) -- ~5,000 B ~ 1,250 tok. tests/test_strategy_trainer.cpp WHOLE (3,480) -- the pinned
  grading. tests/test_practice_chooser.cpp WHOLE (6,201) -- the chooser's click contract.
  tests/test_practice_drill.cpp NEVER OPEN WHOLE (29,755): targeted `grep -n "submitAction\\|
  buttonIndexAt" tests/test_practice_drill.cpp` +/-15. tests/test_support.hpp WHOLE (3,050).
  CMakeLists.txt BY RANGE: lines 220-285. Estimated read 18,000 tok. NEVER open
  src/GameRenderer.cpp (29,725), src/Game.cpp (30,866), include/Game.hpp (18,845),
  tests/test_deal_timing.cpp (17,478), include/nlohmann/json.hpp (~230,000),
  .summaries/0.4/CONTEXT.md, any METRICS.jsonl.
FIRST_RED_TEST: tests/test_trainer_submit.cpp, red first, tagged `Trainer:submit:`:
  (a) the MEASUREMENT table, printed in the report: at 1600x900, 1280x720 and 1024x640, for each of
  the five buttons, the rect centre in world units, that point expressed as window pixels, and what
  `buttonIndexAt` returns for the PIXELS today -- the red run shows -1 at the non-design sizes and
  a hit only where pixels == world; (b) a click at the centre of a drawn button's rect grades that
  play, driving the real InputHandler click path, not `buttonIndexAt` alone; (c) the play keys
  (H, D, S, P, R) grade the play when a question is live; (d) a play key with NO live question
  produces a visible status ("no question is live -- press Enter to start"), not silence -- assert
  the status text, not a log line; (e) the chooser's contract is intact: the click that picks a
  branch does NOT grade a play (the shipped chooser cases stay green and unedited).
MILESTONES:
  - 1. The report's FIRST section is the (a) measurement table at three sizes. The
    `Trainer:submit:` cases are RED before the change and GREEN after.
  - 2. The click path converts with `mapPixelToCoords` like its neighbour block and asks
    `buttonIndexAt` in world units. `git diff` shows NO change to `buttonRects`' geometry and no
    scaling factor inside `buttonIndexAt`.
  - 3. The no-op submit is reported on screen (one status line from the trainer's own row source).
  - 4. `tests/test_strategy_trainer.cpp` and `tests/test_practice_chooser.cpp` are unedited, green.
  - 5. POSTCHECK 1 greps src/InputHandler.cpp for the conversion named in the postcheck: do not
    write that token in a comment there.
OPEN_DECISIONS: Record in .summaries/0.8/RESULT_E4d.md (a) if the measurement shows the buttons
  already hit-test at the design size, name what ELSE the operator's build changed (windowed play,
  the D8c stack, the prompt gate at :1061) -- the report says what was ACTUALLY broken, not what the
  manifest guessed; (b) does the open prompt keep swallowing clicks (the gate at :1061), and does
  that read as "can't submit"; (c) is the no-question status a panel line, a toast, or both;
  (d) do the buttons get a pressed/hover state so a landing click is seen. Do not decide silently.
POSTCHECK:
  # RED TODAY: the button click is fed window pixels into world-unit geometry
  - bash -c 'test "$(sed -n "1055,1135p" src/InputHandler.cpp | grep -c "mapPixelToCoords")" -ge 3 && echo "the click path is in world units"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Trainer:submit:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the trainer submit cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Trainer:submit:" tests/test_trainer_submit.cpp && echo "the cases are tagged and named"'
  # RED TODAY: the shipped grading and chooser contracts are the floor -- they must survive
  - bash -c 'ctest --test-dir build -R "Trainer|Practice" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the shipped trainer and chooser cases are still green"'
  # RED TODAY: RESULT.md carries no TRAINER-SUBMIT: line
  - bash -c 'grep -q "^TRAINER-SUBMIT:" RESULT.md && echo "the measured coordinate table and the submit doors are on the record"'
  # FLOOR, NOT THE FEATURE GATE: it counts tests and is green at baseline by design (trap 32)
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 867 at 3441873)"; test "$n" -ge 867'
DONE_WHEN: The measurement table is in the report; the `Trainer:submit:` cases went red first and
  are green; a click on a drawn button grades the play at all three sizes; the keys grade the play;
  a key with no live question says so; the chooser and grading contracts are green and unedited.
  Write the report at `.summaries/0.8/RESULT_E4d.md` -- the harness folds it into root RESULT.md
  before the postchecks. Do NOT rewrite root RESULT.md.
COMMIT: fix(E4d): the Basic Strategy drill answers again -- clicks in world units, keys, no silent no-op
DRIVER: verify
```

  a key with no live question is reported, not swallowed.
SCOPE:
  - src/InputHandler.cpp
  - src/StrategyTrainer.cpp
  - include/StrategyTrainer.hpp
  - tests/test_trainer_submit.cpp
  - CMakeLists.txt
  - .summaries/0.8/RESULT_E4d.md

---

OPERATOR DECISION (2026-12-07) -- answered in `.summaries/0.8/DECISIONS_08.md`, applied here.
- **E4d-1: the BLOCKER is ANSWERED, and the answer is a RECIPE.** "it works if i enter the basic
  strategy tool first, but if i go into the counting tool first, and then leave and enter the basic
  strategy tool, the button clicks don't register." So this is a **state leak between drill modes**,
  not a raw geometry bug: enter the COUNTING tool, leave it, enter the BASIC STRATEGY tool, click a
  response button -> dead. The FIRST_RED_TEST is that exact sequence, headless, asserting the click
  lands in the strategy tool AFTER a counting-tool visit, and red when it does not. The leg names
  the leaked state (the panel's row/clip state, a rect cache, a mode/target value, an input gate --
  `src/StrategyTrainer.cpp`, `include/StrategyTrainer.hpp`, the drill click path at
  `src/InputHandler.cpp:1061-1109` where window pixels feed world-unit geometry) and fixes THAT,
  plus the conversion. Also assert the clean order (strategy first) stays green, and assert a
  counting->strategy->counting round trip.
- **E4d-2: yes** -- keep "an open count box owns the click" (D6c), and make it VISIBLE: the box
  says it owns the input.
- **E4d-3: yes** -- "no question is live" is one line on the drill's own panel, not a toast.
- **E4d-4: yes** -- hover and pressed states on the response buttons, under the tree's U1 rule
  (hover must not look like selection).
SCOPE CHANGE: the repro is FIXED by the operator's words (counting-tool-first). The
  "measure the hit test at 1600x900" step is now secondary to the mode-leak sequence; the pixel/
  world conversion fix is still in scope, since it is the mechanism the leak rides on.

