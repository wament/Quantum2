# PHASE E3b -- the side-bet wager steps by 10, with no minimum and no 100 cap (critiques.md:7)

PHASE: E3b. GOAL: make the side-bet wager a stepped, bounded value -- step 1, minimum 1, maximum
100 -- authored through the tree's ONE value-control seam, so the keys, a click, the clamp and the
on-screen hint all read the same spec. DEPENDS_ON: E3a (the block that displays the wager).
Exemplar: `.summaries/0.7/PHASE_D0b.md` (the authored value control), `.summaries/0.7/PHASE_D0a.md`.

THE GROUND TRUTH (measured at `3441873`): the operator wants "the raise/lower increment ... by 1
instead of 10. If you hold it, it will increase quickly. The maximum is 100. The minimum is 1."
- The keys are hand-rolled at `src/InputHandler.cpp:2134-2149` (the PlaceBets block):
  X: `int nextWager = p.hands[0].getSideBetWager() + 10;` then
  `if (p.getBankroll() < nextWager) nextWager = p.getBankroll();`; V: `- 10` then
  `if (nextWager < 0) nextWager = 0;`. Step is a literal 10 in two places; there is NO minimum and
  NO 100 maximum -- the only bounds are the bankroll and zero.
- The seam the tree already publishes is NOT used here: `valuecontrol::authoredControls()`
  (`src/ValueControl.cpp:157-256`) authors FOUR Specs -- `drill_decks`, `tournament_tempo`,
  `keep_run_history`, `drill_npc_prompt` -- each with name, key, range, step and label, and
  `valuecontrol::step` CLAMPS and never wraps (`src/ValueControl.cpp:47,60`). No side-bet Spec exists.
- Key-hold behaviour is undecided in this path: the X/V cases live in the `KeyPressed` switch, so
  holding X runs at the OS auto-repeat rate with no cap -- while the rules panel's wheel has a
  0.15 s rate cap (`gameRulesScrollRateLimitSeconds`, `src/InputHandler.cpp:1896`) and its
  Left/Right keys are EDGE-triggered (`rulesRightPrev_`, `src/Game.cpp:1487-1499`). Three repeat
  policies, one game; E5a is deciding the arrow-key one.
- The hint that advertises the keys is one string at `src/Game.cpp:232-237`:
  `"Z Switch Side-Bet Type   X Raise Wager   V Lower Wager"`, pinned by
  `tests/test_betting_controls_hint.cpp`; it never says what a press is worth.
- The commit gate is `Game::placeSideBet` (`src/Game.cpp:2306-2308`), which refuses a wager above
  the available bankroll -- the range's other bound.
- Prove it: `grep -n "getSideBetWager() + 10" src/InputHandler.cpp` -> the step;
  `grep -c "Spec{" src/ValueControl.cpp` -> 4, none for the side bet;
  `grep -rn "SideBet:step:" tests/` -> EMPTY.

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
- ONE Spec, ONE step function: append a `side_bet` Spec to `authoredControls()` (step 1, min 1,
  max 100) and route X and V through `valuecontrol::step` with a direction. The literals `+ 10` /
  `- 10` do not survive. The bankroll cap and the Spec's 100 cap coexist: the wager is the
  LOWEST of (spec max, what the seat can cover) -- state that order in the report.
- CLAMP, never wrap (the Spec's published semantics, `src/ValueControl.cpp:47,60`): X at 100 stays
  at 100, V at 1 stays at 1. A seat that can only cover 7 caps at 7 (E1a's clamp rule is the same
  law -- read its OPEN_DECISIONS).
- The hint states the step, from the Spec, not from a literal typed at the call site -- a hint that
  says "by 10" while the code steps by 1 is the defect class, so the hint string and the Spec are
  asserted together and `tests/test_betting_controls_hint.cpp` is UPDATED, not deleted.
- Minimum 1 vs Off: `SideBetKind::None` means no side bet; a minimum of 1 applies to a kind that is
  ON. Cycling the kind OFF must still zero the wager -- pin it.
- ASCII into `sf::Text`. Append, never insert: no enum, serialization, save-shape, or public
  signature change; new Specs append to the authored table (positions are the layout's contract).
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor `-ge 867` (measured by the harness at `3441873`, 2026-12-07). Not the coder's number.

```step0
ORDER: 10
ITEM: E3b
TITLE: side-bet wager -- step 1, min 1, max 100, authored as a value-control Spec and stated in the hint
GOAL: Author a `side_bet` value-control Spec (step 1, range 1..100) and drive the X/V keys and the
  clamp through `valuecontrol::step`, so the wager has one step, one range and one clamp site.
  Update the on-screen hint to name the step, sourced from the Spec.
SCOPE:
  - src/ValueControl.cpp
  - include/ValueControl.hpp
  - src/InputHandler.cpp
  - src/Game.cpp
  - tests/test_side_bet_step.cpp
  - tests/test_betting_controls_hint.cpp
  - CMakeLists.txt
  - .summaries/0.8/RESULT_E3b.md
DO_NOT_TOUCH:
  - src/GameRenderer.cpp
  - include/PresentationLayout.hpp
  - src/SideBet.cpp
  - include/SideBet.hpp
  - include/HUDState.hpp
  - tests/test_side_bets.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - RESULT.md
  - any METRICS.jsonl
  - build/
TIMEOUT: 7200  # model leg-p90 x1.25 (70 recorded rounds; was 3600) -- small round: one Spec, two key cases, one hint string, one new test group
READ_BUDGET: src/ValueControl.cpp WHOLE (2,673 tok) -- the authored table, `step`, `valueString`,
  the clamp semantics. include/ValueControl.hpp WHOLE (1,797) -- the `Spec` shape (name, key, min,
  max, step, label) a new Spec must fill. src/InputHandler.cpp BY RANGE ONLY (27,820 tok -- NEVER
  open whole): lines 2080-2160 (the PlaceBets block: the `Z` kind cycle, X, V) -- ~2,800 B ~ 700 tok.
  src/Game.cpp BY RANGE ONLY (30,866 tok): lines 210-240 (the two control hints), lines 2295-2320
  (`placeSideBet`'s availability gate) -- ~2,900 B ~ 725 tok. include/Hand.hpp WHOLE (670) -- the
  side-bet accessors the keys read. tests/test_side_bets.cpp BY RANGE ONLY (6,057 tok):
  `grep -n "SideBetWager\\|placeSideBet" tests/test_side_bets.cpp` +/-20.
  tests/test_betting_controls_hint.cpp WHOLE (427) -- the hint contract this item updates.
  tests/test_game.cpp WHOLE (4,288). tests/test_support.hpp WHOLE (3,050). CMakeLists.txt BY RANGE:
  lines 220-285. .summaries/0.7/PHASE_D0b.md WHOLE (~2,200) -- the authored-Spec item this joins.
  Estimated read 16,400 tok. NEVER open tests/test_practice_drill.cpp (29,755),
  src/GameRenderer.cpp (29,725), include/Game.hpp (18,845), include/nlohmann/json.hpp (~230,000),
  .summaries/0.4/CONTEXT.md, any METRICS.jsonl.
FIRST_RED_TEST: tests/test_side_bet_step.cpp, red first, tagged `SideBet:step:`, driven through a
  headless `Game(true)` (no window): (a) one X press on a kind that is ON raises the wager by
  EXACTLY 1 (today it is 10 -- print the wager before and after in the red run); (b) one V press
  lowers it by exactly 1; (c) 100 is the ceiling: stepping X past 100 holds at 100; (d) 1 is the
  floor: V at 1 holds at 1, and a wager of 1 with the kind ON is legal; (e) a seat that can cover 7
  chips cannot be stepped above 7 (the seat cap and the spec cap coexist, lowest wins); (f) cycling
  the kind to OFF zeroes the wager; (g) the hint string states the step, and the number it names
  equals the Spec's step -- assert the PAIR, so the hint cannot drift from the code.
MILESTONES:
  - 1. The `SideBet:step:` cases are RED before the change and GREEN after, with the (a) transcript
    quoted in the report.
  - 2. The `+ 10` / `- 10` literals are gone from the PlaceBets block and both cases call
    `valuecontrol::step` with the `side_bet` Spec.
  - 3. The new Spec's range is 1..100 with step 1, asserted FROM THE TABLE by a test, not from the
    manifest's prose.
  - 4. The hint and the Spec are asserted together: `tests/test_betting_controls_hint.cpp` is
    UPDATED and green -- not deleted, and no assertion weakened to make it pass.
  - 5. POSTCHECK 1 greps include/ValueControl.hpp for the Spec-name token: do not write that token
    in a comment in that header.
OPEN_DECISIONS: Record in .summaries/0.8/RESULT_E3b.md (a) the key-HOLD rate: the operator says
  "if you hold it, it will increase quickly" -- name the rate cap (the wheel's 0.15 s is the
  precedent, `src/InputHandler.cpp:1896`) and the top speed, and say whether it becomes the
  project's arrow-key policy (that is E5a's question -- do not settle it from here); (b) the MAIN
  wager's step: `bettingControlsHint()` advertises the same X/V idiom for the main bet, which steps
  by 10 today -- is 1 right there too (critiques.md:7 is about the side bet), and if not, say so
  loudly; (c) the maximum: 100 absolute, or `min(100, MAXIMUM_BET, bankroll)` -- name the order;
  (d) does a click on E3a's block step the wager, and by how much. Do not decide silently.
POSTCHECK:
  # RED TODAY: the step is a literal 10 in two key cases, with no minimum and no 100 cap
  - bash -c 'test "$(grep -c "getSideBetWager() + 10" src/InputHandler.cpp)" = "0" && test "$(grep -c "getSideBetWager() - 10" src/InputHandler.cpp)" = "0" && echo "the literal 10-steps are gone"'
  # RED TODAY: the authored table has 4 Specs and none of them is the side-bet wager
  - bash -c 'grep -q "side_bet" src/ValueControl.cpp && echo "the side-bet wager is an authored value control"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "SideBet:step:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the side-bet step cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "SideBet:step:" tests/test_side_bet_step.cpp && echo "the cases are tagged and named"'
  # RED TODAY: RESULT.md carries no SIDEBET-STEP: line
  - bash -c 'grep -q "^SIDEBET-STEP:" RESULT.md && echo "the step, range and clamp order are on the record"'
  # FLOOR, NOT THE FEATURE GATE: it counts tests and is green at baseline by design (trap 32)
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 867 at 3441873)"; test "$n" -ge 867'
DONE_WHEN: The `SideBet:step:` cases went red first and are green; X/V step the side-bet wager by
  1 inside 1..100, clamped never wrapped; the seat cap and the spec cap coexist with the lowest
  winning; the hint names the step from the Spec; the literal 10s are gone. Write the report at
  `.summaries/0.8/RESULT_E3b.md` -- the harness folds it into root RESULT.md before the postchecks.
  Do NOT rewrite root RESULT.md.
COMMIT: feat(E3b): the side-bet wager steps by 1 inside 1..100, authored as one value-control Spec
DRIVER: verify
```


---

OPERATOR DECISION (2026-12-07) -- answered in `.summaries/0.8/DECISIONS_08.md`, applied here.
- **E3b-1: "make it 2x as fast"** -- so the repeat cap for the wager steppers is HALF the wheel's
  0.15 s: **0.075 s** (~13.3 steps/s). Name it in `include/Constants.hpp` (E5a names the shared
  policy; E3b/E3c consume it). The hint text says "hold to repeat".
- **E3b-2: the MAIN bet's step and speed are NOT this item -- they are `PHASE_E3c.md` (night
  C):** "the main bet should step by [1] instead of 10, and it should also step twice as fast. Are
  we able to add the ability for the player to directly type a bet size, like 185". E3b keeps its
  hands OFF the main bet (its Up/Down ±5 rows at `src/InputHandler.cpp:110-118` stay for E3c) and
  owns only the side bet's step/min/max/click.
- **E3b-3: yes** -- `min(100, stack)`, lowest wins, and the felt shows the number landed on.
- **E3b-4: yes** -- a click on the side-bet block steps 1 on the left/right half, the same numbers
  as the keys.

SCOPE CHANGE: the step is 1 (not 10) for the SIDE bet with a 100 cap and a 1 minimum; the
  2x-repeat number is shared, not local; the main bet's step moves out of this item.

OPERATOR DECISION (2026-12-07, ROUND 2) -- **Q17 CONFIRMED**: the repeat policy is ONE name in one
header with TWO rates, **LIST 0.15 s** (rows) and **FINE 0.075 s** (steppers). This item consumes
FINE for the side-bet stepper (it steps 1, min 1, max `min(100, stack)`) and the wheel keeps LIST.
Also confirmed in round 2 (Q11): the side bet gets **no typed entry field** -- the typed wager is
main-bet only, and that is `PHASE_E3c`'s item, not this one.


