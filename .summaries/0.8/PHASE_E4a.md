# PHASE E4a -- the count box shows the words "border: asking", the main-row '-' is dead, and the typed number is clipped out (critiques.md:20, :21, :22)

PHASE: E4a. GOAL: make the count box a player's box -- drop the developer's border-state word,
accept the '-' the operator's keyboard actually sends, show what they typed, and put the controls
and explanation BELOW the box. DEPENDS_ON: none. Exemplar: `.summaries/0.7/PHASE_D0a.md`; the
D8c lesson (`.summaries/0.7/RESULT_E...` -- use `.summaries/0.7/RESULT_D8c.md`) on the panel stack.

THE GROUND TRUTH (measured at `3441873`):
- The box's rows are built by `StrategyTrainer::promptLines()` (`src/StrategyTrainer.cpp:1104-1140`):
  the prompt row, the typed-buffer row (`lines.push_back("You typed: " + quizBuffer_)` at :1126)
  and a STATE row whose text is the developer shorthand `"border: red"` / `"border: green"` /
  `"border: asking"` (:1130-1134). The operator's "the 'border asking' text should be removed" is
  that third row: the border's COLOUR already carries the verdict (`:601-621` derives the border
  colour from `QuizStage`), so the word is a duplicate of an ink signal.
- The minus key: the quiz's key map is `src/InputHandler.cpp:1150-1170` -- the ten digits,
  `Key::Add` → '+', `Key::Subtract` → '-', `Backspace`, Enter. The vendored SFML keyset
  (`/home/william-ament/SFML/include/SFML/Window/Keyboard.hpp`) documents `Key::Subtract` at :122
  as "The - key (minus, **usually from numpad**)", lists `Scancode::Hyphen` at :217 as
  "Keyboard - and _ key" (the MAIN row) and `Scancode::NumpadMinus` at :271, and documents
  `Key::Equal` at :109 as "The = key" (Shift+Equal is '+' on a US layout). So the map binds the
  numpad pair; the main-row dash and the shift-pair plus are unbound. Measure the code the layout
  sends (from the vendored tables and SFML's scancode map) before binding it -- do NOT guess.
  `grep -n "Key::Hyphen\\|Key::Equal\\|Key::Minus" src/InputHandler.cpp` -> EMPTY.
- The typed row may never reach the screen: the counting panel draws AT MOST `L.visibleLines` rows
  and CLIPS the rest -- `const std::size_t drawnLines = std::min(lines.size(),
  static_cast<std::size_t>(std::max(1, L.visibleLines)));` (`src/StrategyTrainer.cpp:528-531`,
  `visibleLines` computed at :1164, :1220, :1226). The box's rows ride in that stack, so a row past
  the clip is invisible while the model holds it. The operator's ":21 the number should be
  displayed in the result box" is that, and the same clip is why ":25 C doesn't show the count"
  (E4b) is measured in the same file.
- The controls/explanation footer is the LAST line of `countingScreenLines()`
  (`src/StrategyTrainer.cpp:873`, "C: show/hide the count   F: speed ..."), i.e. the bottom of the
  top-anchored stack, not below the box. The box rows are drawn from `promptBoxes(w, h)` and
  `countingBoxYAt` (:598-630, :940-955) -- the operator wants the controls AFTER the box.
- Prove it: `grep -n "border: asking" src/StrategyTrainer.cpp` -> the shipped row;
  `grep -rn "Counting:box:" tests/` -> EMPTY.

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
- Do NOT open `tests/test_practice_drill.cpp` (29,755 tok -- bigger than a comfortable read).
  Find the pinned behaviour with `grep -n "You typed\\|border:\\|Counting:quiz\\|promptLines"
  tests/test_practice_drill.cpp` +/-15 lines. Those cases are the contract: `Counting:quiz:` has
  10 cases today and ALL of them stay green.
- ONE row source: `promptLines()` is the box's only row builder. Removing the state row is a
  change to that ONE function, and the colour of the border stays the verdict signal. A row built
  at the draw site is the duplication class.
- The clip is a first-class fact: any row the operator must SEE is asserted to be within
  `visibleLines` at 1280x720 AND 900x560 (D8c's asserted sizes) as well as 1024x640 -- a row that
  exists in the model and is clipped on screen is exactly the D8c blind spot.
- The minus mapping is a KEY BINDING, so it lives in InputHandler's key map, and the trainer keeps
  taking 7-bit characters (`appendQuizKey(int code)`, `src/StrategyTrainer.cpp:1004-1027`). No new
  parser, no second buffer. ASCII only.
- Append, never insert; no public-signature, enum, data-shape or serialization change.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor `-ge 867` (measured by the harness at `3441873`, 2026-12-07). Not the coder's number.

```step0
ORDER: 11
ITEM: E4a
TITLE: count box -- no "border: asking" row, the main-row '-' typed works, the typed value is on screen, controls below the box
GOAL: Remove the border-state word from the box's rows, bind the '-' (and the shift-pair '+') the
  operator's keyboard sends, prove the typed buffer lands in a VISIBLE row of the box, and place the
  controls/explanation rows after the box.
DO_NOT_TOUCH:
  - src/DrillScorer.cpp
  - include/DrillScorer.hpp
  - include/PracticeChooser.hpp
  - src/Game.cpp
  - src/GameRenderer.cpp
  - tests/test_practice_drill.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - RESULT.md
  - any METRICS.jsonl
  - build/
TIMEOUT: 7200  # model leg-p90 x1.25 (70 recorded rounds; was 4200) -- medium round: a row set, a key binding, the clip proof, the footer placement
READ_BUDGET: src/StrategyTrainer.cpp BY RANGE ONLY (20,040 tok -- NEVER open whole):
  lines 515-545 (the panel clip + `visibleLines`), 595-660 (the box, the border colour, the prompt
  rows), 860-955 (the panel's line source, the footer, the reveal row, the box rows), 1100-1145
  (`promptLines`), 1155-1240 (`visibleLines`). ~13,000 B ~ 3,250 tok. include/StrategyTrainer.hpp
  BY RANGE (7,587): lines 150-340 -- the box/quiz/stack surface. src/InputHandler.cpp BY RANGE ONLY
  (27,820): lines 1140-1235 (the quiz key map, the counting-branch controls, the trainer's switch)
  -- ~3,300 B ~ 825 tok. tests/test_counting_box_label.cpp WHOLE (631) -- the contract amended.
  tests/test_practice_drill.cpp NEVER OPEN WHOLE (29,755): targeted `grep -n "You typed\\|border:\\|
  promptLines\\|visibleLines" tests/test_practice_drill.cpp` +/-15 -- ~750 tok.
  tests/test_support.hpp WHOLE (3,050). CMakeLists.txt BY RANGE: lines 220-285.
  .summaries/0.7/RESULT_D8c.md BY RANGE (grep "CountingStack|visibleLines", +/-40) -- the panel
  stack and blind-spot lesson. Estimated read 19,500 tok. NEVER open tests/test_deal_timing.cpp
  (17,478), src/GameRenderer.cpp (29,725), include/Game.hpp (18,845),
  include/nlohmann/json.hpp (~230,000), .summaries/0.4/CONTEXT.md, any METRICS.jsonl.
FIRST_RED_TEST: tests/test_counting_box_rows.cpp, red first, tagged `Counting:box:`:
  (a) `promptLines()` contains NO row naming the border state -- the shipped "border: asking" row
  is quoted in the red run, and the border's COLOUR case stays green (the signal is not lost);
  (b) a '-' typed on the key the platform's main row sends appends '-' to the buffer and the graded
  answer reads as negative -- the red run shows the key producing NOTHING, and the report names the
  Key/Scancode pair measured from the vendored SFML tables; (c) the shift-pair '+' lands as '+';
  (d) the typed buffer's row is one of the rows the panel DRAWS at 1280x720, 1024x640 AND 900x560
  -- computed against `visibleLines`, so a clipped row is RED even though the model holds it;
  (e) the controls/explanation rows are positioned AFTER (below) the box's rows at all three sizes;
  (f) the 10 shipped `Counting:quiz:` cases stay green and unedited.
MILESTONES:
  - 1. The `Counting:box:` cases are RED before the change and GREEN after, with the (a) and (b)
    red transcripts quoted.
  - 2. `grep -c "border: asking" src/StrategyTrainer.cpp` is 0, and the header docs that name the
    box rows are updated, not left describing a row that no longer exists.
  - 3. The minus binding is MEASURED, not guessed: the report names the Key/Scancode pair, the
    vendored file and line that documents it, and the platform(s) it covers.
  - 4. The clip proof is a NUMBER: the report states the box row's index and `visibleLines` at each
    asserted size.
  - 5. POSTCHECK 1 greps src/StrategyTrainer.cpp for the token it names: do not write that token in
    a comment there.
OPEN_DECISIONS: Record in .summaries/0.8/RESULT_E4a.md (a) with the state word gone, is colour
  alone enough for a colour-blind player, or does a WRONG answer keep words (the Wrong-stage
  prompt at :1121 already names the true running count); (b) the exact keys to bind for '-' and '+'
  per platform, and whether the numpad pair stays bound; (c) does "below the asking box" move the
  panel's footer, or draw the controls inside the box's rows; (d) is the typed value echoed live
  while typing, or after Enter. Do not decide silently.
POSTCHECK:
  # RED TODAY: the box draws the developer's border-state word
  - bash -c 'test "$(grep -c "border: asking" src/StrategyTrainer.cpp)" = "0" && echo "the border-state row is gone from the box"'
  # RED TODAY: only the numpad pair is bound for the sign keys
  - bash -c 'grep -qE "Key::Hyphen|Key::Equal|Key::Minus" src/InputHandler.cpp && echo "the main-row sign keys are bound"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Counting:box:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the count-box cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Counting:box:" tests/test_counting_box_rows.cpp && echo "the cases are tagged and named"'
  # RED TODAY: the shipped quiz group is the contract -- it must survive
  - bash -c 'ctest --test-dir build -R "Counting:quiz:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the 10 shipped quiz cases are still green"'
  # RED TODAY: RESULT.md carries no QUIZ-BOX-ROWS: line
  - bash -c 'grep -q "^QUIZ-BOX-ROWS:" RESULT.md && echo "the box row set, keys and clip numbers are on the record"'
  # FLOOR, NOT THE FEATURE GATE: it counts tests and is green at baseline by design (trap 32)
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 867 at 3441873)"; test "$n" -ge 867'
DONE_WHEN: The `Counting:box:` cases went red first and are green; the state word is gone with the
  colour signal intact; the operator's '-' and '+' grade a negative and a positive count; the typed
  value is drawn inside the clip at all three sizes; the controls sit below the box; the shipped
  `Counting:quiz:` group is green and unedited. Write the report at
  `.summaries/0.8/RESULT_E4a.md` -- the harness folds it into root RESULT.md before the postchecks.
  Do NOT rewrite root RESULT.md.
COMMIT: fix(E4a): the count box drops its state word, takes the real minus, echoes the typed value
DRIVER: verify
```

SCOPE:
  - src/StrategyTrainer.cpp
  - include/StrategyTrainer.hpp
  - src/InputHandler.cpp
  - tests/test_counting_box_label.cpp
  - tests/test_counting_box_rows.cpp
  - CMakeLists.txt
  - .summaries/0.8/RESULT_E4a.md

---

OPERATOR DECISION (2026-12-07) -- answered in `.summaries/0.8/DECISIONS_08.md`, applied here.
- **E4a-1: yes** -- remove the `border: asking` row; keep the Wrong-stage sentence that names the
  true count so the verdict is not colour-only (`src/StrategyTrainer.cpp:1130-1134`, the border
  colour at `:601-621`).
- **E4a-2: yes** -- bind `Key::Hyphen` AND `Key::Subtract` for '-', `Key::Equal` AND `Key::Add`
  for '+' (`src/InputHandler.cpp:1150-1170`; SFML's own comments at
  `/home/william-ament/SFML/include/SFML/Window/Keyboard.hpp:109-122` document why the main-row
  '-' is dead today). The numpad keeps working; the main row starts working.
- **E4a-3: yes** -- live echo while typing, asserted as a DRAWN row (the clip at `:528-531` is the
  thing that must not swallow it).
- **E4a-4: yes, and leave a gap:** "one named band under the box's own rect... Leave some empty
  space in the middle to separate the upper text from the card + action area." So the controls
  band sits under the box, AND there is a deliberate, measured vertical gap between the panel's
  upper text stack and the card+action area (the row the panel draws today at `:873` becomes the
  band's source). Print the gap's height in world units at 1280x720 and 1024x640 -- a gap that
  pushes rows past the clip re-creates E4a's invisible-row defect, so the panel's row budget is
  asserted with the gap in place.

