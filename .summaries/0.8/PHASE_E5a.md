# PHASE E5a -- the custom rules panel's Up/Down are read every frame, so the highlight runs to the end of the list (critiques.md:30)

PHASE: E5a. GOAL: make the rules panel's arrow keys step ONE row per tap, with holding the key
repeat at a named, capped rate -- the panel already does this for its wheel and for Left/Right.
DEPENDS_ON: none. Exemplar: `.summaries/0.7/PHASE_D0a.md`.

THE GROUND TRUTH (measured at `3441873`): the operator says "the up/down keys move too quickly. It
jumps to the first or last item in the list, instead of cycling one by one."
- The panel's arrow handling is NOT in `InputHandler` at all: it is inside `Game::update()`'s
  `AppMode::GameRules` case, `src/Game.cpp:1472-1499`, and it POLLS key state every frame:
  `if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up)) { if (gameRulesSelectedRow > 0) --gameRulesSelectedRow; }`
  and the same for Down against `rowCount - 1`. At an uncapped frame rate a held arrow crosses the
  whole list in a fraction of a second -- which is exactly what the operator saw.
- The SAME block already fixed this for the EDIT keys: Left/Right are edge-triggered
  (`if (rightHeld && !rulesRightPrev_)`, `src/Game.cpp:1487-1499`), and the header says so --
  "B6: edge-triggered so one tap is exactly one step ... the pre-fix `if (rightHeld || leftHeld)`
  re-edited every frame at uncapped fps" (`src/Game.cpp:1485-1486`). The prev flags
  (`rulesRightPrev_`, `rulesLeftPrev_`) and the test override (`m_rulesKeyOverride_`,
  `m_rulesRightHeld_`, `m_rulesLeftHeld_`) live in `include/Game.hpp:798-806`. There is NO
  `rulesUpPrev_`/`rulesDownPrev_` and no Up/Down override: the row-nav keys are the one keys block
  in the panel that never got the B6 treatment.
- The wheel path in the panel is rate-capped: `gameRulesScrollRateLimitSeconds = 0.15f`
  (`src/InputHandler.cpp:1896`, "the cooldown decays by real time once per frame", :1347) -- the
  tree's existing answer to "the wheel spins fast".
- `gameRuleRows()` is the row list (`src/GameRules.cpp:1,098 tok`), the renderer marks the
  selected row at `src/GameRenderer.cpp:1809`, and `tests/test_rules_panel_editing.cpp` (2,880 tok)
  pins the panel's editing. Prove it: `grep -n "rulesUpPrev_" include/Game.hpp` -> EMPTY;
  `grep -rn "Rules:nav:" tests/` -> EMPTY.

HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -- no check.
- Read discipline (measured 2026-12-07 from 70 recorded rounds): the strongest single
  driver of a long round is how many files the round keeps opening -- files_opened
  correlates +0.80 with the round-time residual (median 146 opens per round, p90 260;
  coder input median 7.0M tokens, p90 13.4M). Cap yourself near 120 opens, then WRITE:
  reading is not progress, and the round that reads 260 files is the round that times out.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" -E "Bench|Slow" 2>&1 | tail -4 |
  grep -q "100% tests passed"`. Never count tests as the gate.
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- Use the panel's OWN cure: edge detection with prev-flags, the same shape as `rulesRightPrev_`.
  The list does NOT wrap (it is a bounded highlight -- `moveChooserRow`'s non-wrapping is the
  precedent at `include/StrategyTrainer.hpp:72-75`), so "cycling one by one" means
  bounded stepping, and the ends must be asserted (Up at row 0 stays at 0).
- Holding is a named, capped rate, decided once and stated: the wheel's 0.15 s cap is the
  precedent. A held arrow must never cross the list in less than (rows x cap) -- assert it for the
  real row count.
- Testable without a display: the `m_rulesKeyOverride_` door is the tree's answer to
  `sf::Keyboard::isKeyPressed` in a headless test, so add the Up/Down override in the SAME shape
  (`m_rulesUpHeld_`, `m_rulesDownHeld_`). No test may call `sf::Keyboard::isKeyPressed`.
- No behaviour for other screens: `navigateMenu` (the main menu's Up/Down,
  `src/InputHandler.cpp:1977-1982`) and the stats/daily screens' navigation are NOT touched -- this
  item is the rules panel's row keys.
- ASCII. Append, never insert: `gameRulesSelectedRow` keeps its type and meaning; new members are
  appended in `include/Game.hpp`.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor `-ge 867` (measured by the harness at `3441873`, 2026-12-07). Not the coder's number.

```step0
ORDER: 15
ITEM: E5a
TITLE: rules panel arrows step ONE row per tap, with a capped hold rate -- the B6 edge cure applied to nav
GOAL: Edge-trigger the rules panel's Up/Down with prev-flags, cap the held repeat at a named rate,
  add the headless key-override door the panel already uses for Left/Right, and pin the ends of the
DO_NOT_TOUCH:
  - src/InputHandler.cpp
  - src/GameRenderer.cpp
  - src/GameRules.cpp
  - include/GameRules.hpp
  - tests/test_game_rules.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - RESULT.md
  - any METRICS.jsonl
  - build/
TIMEOUT: 6600  # model leg-p90 x1.25 (70 recorded rounds; was 3600) -- small round: one edge-trigger pair, one cap, one override door, one new group
READ_BUDGET: src/Game.cpp BY RANGE ONLY (30,866 tok -- NEVER open whole): lines 1440-1505
  (`Game::update()`'s AppMode switch and the whole `AppMode::GameRules` case) -- ~2,900 B
  ~ 725 tok. include/Game.hpp BY RANGE ONLY (18,845 tok): lines 780-810 (the rules-panel state,
  the prev flags, the override door) and lines 980-1000 (the same shape documented) -- ~2,400 B
  ~ 600 tok. src/GameRules.cpp WHOLE (1,098) -- `gameRuleRows()` and the row ids.
  src/InputHandler.cpp BY RANGE ONLY (27,820 tok): lines 1340-1360 and 1890-1932
  (`gameRulesScrollRateLimitSeconds`, `scrollCooldown_`, the panel's wheel + hover select) --
  ~2,600 B ~ 650 tok. tests/test_rules_panel_editing.cpp WHOLE (2,880) -- the panel's pinned
  editing (this item extends it). tests/test_game_rules.cpp BY RANGE (5,051):
  `grep -n "gameRulesSelectedRow" tests/test_game_rules.cpp` +/-15. tests/test_game.cpp WHOLE
  (4,288) -- the headless style. tests/test_support.hpp WHOLE (3,050). CMakeLists.txt BY RANGE:
  lines 220-285. Estimated read 16,000 tok. NEVER open src/GameRenderer.cpp (29,725),
  tests/test_practice_drill.cpp (29,755), include/PresentationLayout.hpp (18,101),
  include/nlohmann/json.hpp (~230,000), .summaries/0.4/CONTEXT.md, any METRICS.jsonl.
FIRST_RED_TEST: tests/test_rules_nav.cpp, red first, tagged `Rules:nav:`, driving the panel through
  the override door (no display): (a) one tap of Up moves the highlight exactly ONE row (the red
  run holds the key for 100 update steps and shows the highlight at the top of the list -- print
  the row index per step); (b) holding Up for N seconds moves it at most `ceil(N / cap)` rows, for
  the real row count, and reaches row 0 no earlier; (c) Up at row 0 stays at 0 and Down at the last
  row stays there (the list does not wrap); (d) a tap of Left/Right still edits exactly ONE value
  (the shipped B6 edge behaviour is pinned, unedited); (e) the highlight and the edit are
  independent -- a row tap never edits a rule.
MILESTONES:
  - 1. The `Rules:nav:` cases are RED before the change and GREEN after, with the (a) per-step
    index log quoted.
  - 2. `grep -c "isKeyPressed(sf::Keyboard::Key::Up)" src/Game.cpp` is 0 and the prev-flag pair
    exists for Up/Down beside the Left/Right pair.
  - 3. The held rate cap is ONE named value; the manifest, the code and the test agree on it, and
    the test asserts the (rows x cap) bound.
  - 4. `tests/test_rules_panel_editing.cpp` is extended, not rewritten, and stays green.
  - 5. POSTCHECK 1 greps include/Game.hpp for the new prev-flag member: do not write that token in
    a comment there.
OPEN_DECISIONS: Record in .summaries/0.8/RESULT_E5a.md (a) does holding an arrow repeat at all --
  the operator asked for "cycling one by one", which reads as one step per tap; the named cap
  answers the hold; (b) the cap value: the wheel's 0.15 s is the precedent, and the rules list has
  N rows (print N) -- state the worst-case traversal time a held key takes; (c) does the panel get
  the wheel's hover-select parity (`applyMenuRowSelection` on MouseMoved, `src/InputHandler.cpp:1902`)
  now that the keys are honest; (d) is 0.15 s the project-wide key-repeat policy, which is E3b's
  open question -- answer it ONCE in the ledger, not in two manifests. Do not decide silently.
POSTCHECK:
  # RED TODAY: the panel polls Up/Down every frame with no edge detection
  - bash -c 'test "$(grep -c "isKeyPressed(sf::Keyboard::Key::Up)" src/Game.cpp)" = "0" && echo "the per-frame Up poll is gone"'
  # RED TODAY: no prev-flags exist for the nav keys
  - bash -c 'grep -q "rulesUpPrev_" include/Game.hpp && echo "the nav keys are edge-triggered like the edit keys"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Rules:nav:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the rules-nav cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Rules:nav:" tests/test_rules_nav.cpp && echo "the cases are tagged and named"'
  # RED TODAY: the shipped panel-edit contract must survive
  - bash -c 'ctest --test-dir build -R "Rules" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the shipped rules-panel cases are still green"'
  # RED TODAY: RESULT.md carries no RULES-NAV-STEP: line
  - bash -c 'grep -q "^RULES-NAV-STEP:" RESULT.md && echo "the step, the cap and the ends are on the record"'
  # FLOOR, NOT THE FEATURE GATE: it counts tests and is green at baseline by design (trap 32)
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 867 at 3441873)"; test "$n" -ge 867'
DONE_WHEN: The `Rules:nav:` cases went red first and are green; one tap is one row; a held key
  repeats at the named cap and never crosses the list in less than rows x cap; the ends are
  bounded; the edit keys' B6 behaviour is untouched; the shipped panel cases are green. Write the
  report at `.summaries/0.8/RESULT_E5a.md` -- the harness folds it into root RESULT.md before the
  postchecks. Do NOT rewrite root RESULT.md.
COMMIT: fix(E5a): the rules panel's arrows step one row per tap -- the B6 edge cure applied to nav
DRIVER: verify
```

  list. One tap is one row.
SCOPE:
  - src/Game.cpp
  - include/Game.hpp
  - tests/test_rules_nav.cpp
  - tests/test_rules_panel_editing.cpp
  - CMakeLists.txt

---

OPERATOR DECISION (2026-12-07) -- answered in `.summaries/0.8/DECISIONS_08.md`, applied here.
- **E5a-1: yes** -- one tap = one row; a held key repeats at the named cap.
- **E5a-2: yes to ONE project-wide policy, with his caveat:** "yes, in some instances we might
  want to move faster. I'm open to ideas on how to move from 1 to 500 without taking 10+ seconds of
  input." The policy E5a names, in ONE header, with TWO named rates (measured arithmetic in
  `ANSWERS_08.md`): **LIST rate 0.15 s** for row arrows (the wheel's proven number) and **FINE rate
  0.075 s** for value steppers (E3b-1's "2x as fast"). The "1 to 500" problem is NOT a repeat-rate
  problem -- 499 steps at 0.075 s is 37 s -- and the answer is typed entry + a coarse modifier
  step, which is **`PHASE_E3c.md` (night C)**. E5a's job: name the rates, make the arrows
  edge-triggered, and leave a pointer to E3c in the report.
- **E5a-3: correct** -- no wrap; Up at the top stays at the top, asserted.
- **E5a-4: yes** -- the panel gets the wheel's hover-select parity in the same item
  (`applyMenuRowSelection` on MouseMoved, `src/InputHandler.cpp:1902`).

SCOPE CHANGE: the cap is not one number -- it is one named policy with a LIST rate (0.15 s, rows)
  and a FINE rate (0.075 s, steppers). E3b/E3c consume the FINE rate; the wheel keeps the LIST
  rate. If E3b lands first, it names the constant and E5a reuses the name -- never a second one.

OPERATOR DECISION (2026-12-07, ROUND 2) -- **Q17 CONFIRMED**: one named repeat policy, TWO rates,
in ONE header -- **LIST 0.15 s** (row arrows; the wheel's proven number,
`src/InputHandler.cpp:1896`) and **FINE 0.075 s** (value steppers; the operator's "2x as fast").
This item NAMES the policy and the two constants; the wheel keeps LIST, `PHASE_E3b` and
`PHASE_E3c` consume FINE. Not a Rec any more -- assert the names exist in one header and that no
second repeat literal appears in `src/InputHandler.cpp`. (The operator also confirmed, Q21, that
E5b-3's top-right churn is answered from that leg's frame-by-frame report -- nothing for this item.)


  - .summaries/0.8/RESULT_E5a.md
