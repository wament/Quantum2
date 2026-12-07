# PHASE E4b -- the prompt box clips its own text, the strategy buttons show with the prompt OFF, and `C` does not put the count on screen (critiques.md:23, :24, :25)

PHASE: E4b. GOAL: size the NPC prompt box from the text it must contain, hide the action buttons
when the prompt that asks for them is OFF, and prove the reveal key puts the count in a row the
panel actually draws. DEPENDS_ON: E4a (the same row stack and clip -- do not fight it).
Exemplar: `.summaries/0.7/RESULT_D8c.md` (the panel stack and its blind spots).

THE GROUND TRUTH (measured at `3441873`):
- the box's geometry is `promptBoxes(w, h)` (`src/StrategyTrainer.cpp:633`), and the prompt text is
  drawn from `promptLines()` (:654, :950-955). The box is a rect from a table and the text is a row
  list: nothing measures the text against the rect. The operator's "it doesn't cover the full text"
  is exactly that gap, and D8c's report names the same shape as this screen's past defect (a panel
  that drew fixed pt against scaled bands).
- the action buttons: `StrategyTrainer::buttonRects` (`:789`), `buttonIndexAt` (`:805`) and
  `buttonActions()` (the five plays, `include/StrategyTrainer.hpp:166-175`) are drawn
  unconditionally in `draw()` (`:739`). The prompt's state is `promptOn_` (`:419`, `:669`), driven
  by the authored `drill_npc_prompt` Spec and the `M` key (`src/InputHandler.cpp:1232`). The
  operator's ":23 hide the basic strategy response buttons if the NPC prompt is turned off"
  therefore has no code path today: the buttons do not read the prompt state.
- the reveal: `toggleCountRevealed()` flips `countRevealed_` (`:963-970`), the count row is emitted
  ONLY under that flag (`:909-913`), and the footer names the key (`:873`). The key is bound at
  `src/InputHandler.cpp:1209`. The panel draws at most `L.visibleLines` rows and CLIPS the rest
  (`:528-531`), so a revealed row that lands past the clip is invisible while the model holds it --
  the operator's "pressing C doesn't actually show the count". `grep -n "countRevealed"
  tests/test_practice_drill.cpp` -> 3 sites (:705, :2256, :2297): the flag's state IS pinned,
  the row's VISIBILITY is not -- that is the gap, and it is D8c's named blind-spot class.
- Prove it: `grep -rn "Counting:promptbox:" tests/` -> EMPTY; the shipped reveal group is
  `Counting:hide:` (9 cases).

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
- Size from the MEASURED text, in world units, scaled: the box's rect is computed from the text's
  own advance/height (the D8c rule: "every drawn size SCALED"), never a hand-tuned literal. Sizes
  asserted at 1280x720, 1024x640 AND 900x560.
- Do NOT open `tests/test_practice_drill.cpp` whole (29,755 tok): grep the pinned cases.
- Hiding is a DRAW and HIT-TEST pair: when the buttons are hidden, `buttonIndexAt` must report
  "nothing under the cursor" for the same geometry, so a click cannot grade an answer for a button
  that is not drawn. One geometry source (`buttonRects`), one visibility predicate, both asserted.
- The reveal is asserted as a DRAWN row within `visibleLines`, never as the boolean alone. The
  shipped `Counting:hide:` cases stay green and unedited.
- ASCII. Append, never insert. No public-signature, enum, data-shape, serialization, or
  value-control-Spec position change.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor `-ge 867` (measured by the harness at `3441873`, 2026-12-07). Not the coder's number.

```step0
ORDER: 12
ITEM: E4b
TITLE: prompt box sized to its text, buttons gated on the prompt switch, the revealed count proven on screen
GOAL: Grow the prompt box from the measured prompt text at every asserted size, gate the five
  action buttons (draw AND hit-test) on the prompt being ON, and prove the reveal key produces a
  drawn, in-clip count row.
SCOPE:
  - src/StrategyTrainer.cpp
  - include/StrategyTrainer.hpp
  - src/InputHandler.cpp
  - tests/test_practice_drill.cpp
  - .summaries/0.8/RESULT_E4b.md
DO_NOT_TOUCH:
  - src/DrillScorer.cpp
  - src/Game.cpp
  - src/GameRenderer.cpp
  - include/ValueControl.hpp
  - src/ValueControl.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - RESULT.md
  - any METRICS.jsonl
  - build/
TIMEOUT: 7500  # model leg-p90 x1.25 (70 recorded rounds; was 4200) -- medium round: a measured box, a visibility gate, a drawn-row proof
READ_BUDGET: src/StrategyTrainer.cpp BY RANGE ONLY (20,040 tok -- NEVER open whole): lines 380-430
  (the prompt trigger, `promptPaused`), 515-545 (the clip, `visibleLines`), 595-700 (the box, the
  colours, the prompt rows, the Spec read, the prompt fallback), 730-830 (`draw`'s button block,
  `buttonRects`, `buttonIndexAt`), 860-975 (the panel lines, the footer, the reveal row,
  `countRevealed`, `toggleCountRevealed`). ~16,000 B ~ 4,000 tok. include/StrategyTrainer.hpp BY
  RANGE (7,587): lines 150-345 -- the buttons, box, prompt and stack surface, including the
  header's own POSTCHECK-token warning. tests/test_counting_box_label.cpp WHOLE (631).
  tests/test_practice_drill.cpp NEVER OPEN WHOLE (29,755): targeted
  `grep -n "countRevealed\\|Counting:hide:\\|buttonIndexAt\\|promptBoxes" tests/test_practice_drill.cpp`
  +/-15 -- ~800 tok. tests/test_hud_layout.cpp WHOLE (4,794) -- the geometry-assert style.
  tests/test_support.hpp WHOLE (3,050). CMakeLists.txt BY RANGE: lines 220-285.
  .summaries/0.7/RESULT_D8c.md BY RANGE (grep "CountingStack|visibleLines|prompt_box", +/-40).
  Estimated read 19,800 tok. NEVER open tests/test_deal_timing.cpp (17,478),
  src/GameRenderer.cpp (29,725), include/Game.hpp (18,845), include/nlohmann/json.hpp (~230,000),
  .summaries/0.4/CONTEXT.md, any METRICS.jsonl.
FIRST_RED_TEST: tests/test_counting_prompt_box.cpp, red first, tagged `Counting:promptbox:`:
  (a) every prompt row fits its box: the rect from `promptBoxes(w,h)` contains the measured text
  box of every row of `promptLines()` at 1280x720, 1024x640 AND 900x560 -- print the offending
  row's width against the box's width in the red run; (b) with the prompt OFF, `buttonRects` yields
  nothing to draw and `buttonIndexAt` returns -1 inside the rect that used to be a button; with it
  ON, the five actions hit-test as today; (c) the trainer's reveal key (`Key::C`) makes the count
  row one of the rows the panel DRAWS at all three sizes -- computed against `visibleLines`, not
  the boolean; (d) the count row is absent from the DRAWN set while hidden (the same proof,
  inverted); (e) the shipped `Counting:hide:` group is green and unedited.
MILESTONES:
  - 1. The `Counting:promptbox:` cases are RED before the change and GREEN after, with the (a) and
    (c) red transcripts (the numbers) quoted.
  - 2. The box size is DERIVED from the measured text at the asserted sizes -- the diff shows the
    rect computed, not widened by a new hand-tuned constant.
  - 3. ONE visibility predicate gates both the draw and the hit test; `promptOn_` is not tested ad
   hoc in a second place.
  - 4. The reveal proof is a drawn-row index against `visibleLines`, and the report states the
    numbers at each asserted size.
  - 5. POSTCHECK 1 greps include/StrategyTrainer.hpp for the visibility predicate's name: do not
    write that token in a comment there.
OPEN_DECISIONS: Record in .summaries/0.8/RESULT_E4b.md (a) with the prompt OFF the buttons vanish
  -- say what the operator sees on EACH branch (the authored Spec is `drill_npc_prompt`, the
  keyboard H/D/S/P/R stays) and whether that is what ":23" means; (b) the box's growth rule (pad
  from the text vs wrap the text) -- a box that grows past the panel's clip re-creates E4a's defect;
  (c) does `C` reveal for the rest of the shoe; (d) does the reveal also unmask the end-of-shoe
  summary line (D6b-2 left it blank). Do not decide silently.
POSTCHECK:
  # RED TODAY: the buttons never read the prompt state, so they draw with the prompt OFF
  - bash -c 'grep -qE "buttonsVisible|promptButtonsVisible" include/StrategyTrainer.hpp && echo "one visibility predicate gates the buttons"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Counting:promptbox:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the prompt-box cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Counting:promptbox:" tests/test_counting_prompt_box.cpp && echo "the cases are tagged and named"'
  # RED TODAY: the shipped hide/reveal group is the contract -- it must survive
  - bash -c 'ctest --test-dir build -R "Counting:hide:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the 9 shipped count-hiding cases are still green"'
  # RED TODAY: RESULT.md carries no PROMPT-BOX: line
  - bash -c 'grep -q "^PROMPT-BOX:" RESULT.md && echo "the box sizing, button gating and reveal proof are on the record"'
  # FLOOR, NOT THE FEATURE GATE: it counts tests and is green at baseline by design (trap 32)
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 867 at 3441873)"; test "$n" -ge 867'
DONE_WHEN: The `Counting:promptbox:` cases went red first and are green; the box contains its own
  text at three sizes; hidden buttons draw nothing and hit-test -1; the revealed count is a drawn,
  in-clip row; `Counting:hide:` is green and unedited. Write the report at
  `.summaries/0.8/RESULT_E4b.md` -- the harness folds it into root RESULT.md before the postchecks.
  Do NOT rewrite root RESULT.md.
COMMIT: fix(E4b): the prompt box fits its text, the buttons gate on the prompt, and C reveals a drawn count row
DRIVER: verify
```

  - src/StrategyTrainer.cpp
  - include/StrategyTrainer.hpp
  - tests/test_counting_prompt_box.cpp
  - CMakeLists.txt
  - .summaries/0.8/RESULT_E4b.md

---

OPERATOR DECISION (2026-12-07) -- answered in `.summaries/0.8/DECISIONS_08.md`, applied here.
- **E4b-1: REPLACED -- the buttons and nothing else.** "if the npc prompt is off, we don't need to
  show anything. When the npc prompt is on, show the buttons and let the user answer if there is a
  basic strategy question." So: prompt OFF -> the strategy buttons are NOT drawn and NO
  replacement line is drawn (the "Answers: H/D/S/P/R" idea is REJECTED); prompt ON -> the buttons
  are drawn and the user can answer a basic-strategy question. The keyboard answers stay bound in
  both states (the manifest's existing rule).
- **E4b-2: yes** -- pad from the measured text, WRAP at the panel width, derive the height; never
  a hand-tuned width; the box must never exceed the panel's clip.
- **E4b-3: yes** -- `C` is a toggle for the rest of the shoe (press again to hide)
  (`src/StrategyTrainer.cpp:963-970`), and the count must be a DRAWN row (the clip at `:528-531`
  is why it "doesn't show").
- **E4b-4: yes** -- one rule everywhere: hidden means hidden everywhere, revealed means revealed
  everywhere, including 0.7's D6b-2 end-of-shoe summary line.
SCOPE CHANGE: drop the "affordance moves to text" step from the rubric; the ON/OFF branches are
  asserted as "buttons drawn / no buttons and no extra line".

