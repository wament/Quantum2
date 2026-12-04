# PHASE D6d -- the NPC "what should I do" prompt, an optional drill modifier (D6a-1)

PHASE: D6d. GOAL: mid-hand, at random, the drill prompts "what should I do?"; the operator clicks the box matching the correct basic-strategy action. Clicked wrong = red on the click AND green on the truth. Clicked right = green. It is an OPTIONAL modifier, off by default. DEPENDS_ON: D6a (the live table). Exemplar: `.summaries/0.6/PHASE_C4a.md`.
THE GROUND TRUTH: the pieces exist and are not joined. The trainer builds action-button rects at `src/StrategyTrainer.cpp:452`, and the truth is one call away: `BasicStrategy::getRecommendedAction` (`include/BasicStrategy.hpp:15,20`). The drill's screen is `countingScreenLines()` (`:508-545`), drawn at `:314-330`; the drill runs on `drill::liveDrill()`'s updater (`:229-260`). The click convention is a world rect tested with `.contains(world)` (`src/InputHandler.cpp:976, :1541, :1551`); an unnamed row prints "Unknown" (`include/LayoutDump.hpp:53`). Undecided: where the toggle lives, and whether the prompt is scored -- see OPEN_DECISIONS.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. never count tests as the gate.
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- ONE TRUTH: the correct action is `BasicStrategy::getRecommendedAction`, called once per prompt and stored. The prompt NEVER keeps its own strategy table, and the chart is byte-identical.
- OFF BY DEFAULT: with the modifier off, the drill behaves EXACTLY as D6a left it -- assert the emitted lines are unchanged.
- Randomness is SEEDED: the prompt fires from the drill's existing seed path, never an OS draw, and a seeded session reproduces its prompt sequence. APPEND, never INSERT: the trainer row table and `Branch` (`include/PracticeChooser.hpp:24`) are append-only; NO new `AppMode`.
- The prompt is SCORED STATE, not a profile write, unless the operator chooses persistence -- then name the new durable write in OPEN_DECISIONS, do not add one silently. `persistsProgress()` is the ONE predicate.
- WORLD UNITS, never window pixels; every action box resolves BY NAME from `--print-layout` at 1280x720 and 1024x640, with no overlap. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No $HOME guard per test.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (at c815905). The floor COUNTS tests; the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 19
ITEM: D6d
TITLE: The NPC what-should-I-do prompt -- click the right action; red on the click, green on the truth
GOAL: Mid-hand, at random (possibly several times a hand), the drill asks "what should I do?" and the operator clicks the action box that matches basic strategy. Wrong click = red on the clicked box AND green on the correct one. Right click = green. The modifier is OFF by default and changes nothing when off. The truth comes from `BasicStrategy::getRecommendedAction`, once per prompt.
SCOPE:
  - src/StrategyTrainer.cpp
  - include/StrategyTrainer.hpp
  - include/PracticeChooser.hpp
  - src/InputHandler.cpp
  - src/GameRenderer.cpp
  - include/BasicStrategy.hpp
  - tests/test_practice_drill.cpp
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D6d.md
DO_NOT_TOUCH:
  - src/StatsDashboard.cpp
  - src/Replay.cpp
  - src/SimLabSurface.cpp
  - include/ValueControl.hpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 4200  # medium round: a prompt state, click targets, a seeded trigger
READ_BUDGET: include/StrategyTrainer.hpp whole (5,660 tok). include/PracticeChooser.hpp whole (1,859 tok). include/BasicStrategy.hpp whole (879 tok). src/StrategyTrainer.cpp BY RANGE ONLY (14,012): grep -n 'countingScreenLines|actionRect|Branch::Counting|liveDrill' +/-40 x3 ~= 1,200. src/InputHandler.cpp BY RANGE ONLY (24,657): grep -n 'StrategyTrainer|contains(world)' +/-40 x2 ~= 900 (: :712-780 :976). tests/test_practice_drill.cpp BY RANGE ONLY (25,340): grep -n 'TEST_CASE' +/-20 x2. NEVER open src/GameRenderer.cpp (28,825 tok), src/Game.cpp (27,522), src/InputHandler.cpp, include/nlohmann/json.hpp (~229,993 tok: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl. Estimated read 8,396 tok.
FIRST_RED_TEST: tests/test_practice_drill.cpp, red first, tagged `Counting:prompt:`. Pure, headless, seeded: (a) with the modifier ON, a seeded hand fires at least one prompt, and the prompt names the situation and the action set -- today red, no prompt state exists; (b) the truth is the chart: the prompt's correct action EQUALS `BasicStrategy::getRecommendedAction` for the situation the prompt shows -- assert equality, not a hard-coded answer; (c) clicking the correct box yields the right state; clicking a WRONG box yields the wrong state AND names the correct box; (d) with the modifier OFF the emitted lines are BYTE-IDENTICAL to the same seeded run without this item -- the default changes nothing; (e) the prompt sequence is reproducible from the seed: two runs of the same seed fire prompts at the same hands; (f) every action box resolves BY NAME from `--print-layout` at 1280x720 and 1024x640, pairwise non-overlapping. Print the prompt, the truth and the click result into RESULT_D6d.md.
MILESTONES:
  - 1. Red: no prompt state.
  - 2. RESULT_D6d.md carries a `PROMPT-CONTRACT:` line: the trigger rule, the cadence cap per hand, the click targets, and the two colour states.
  - 3. The truth is ONE call to the chart, stored per prompt; no second strategy table.
  - 4. OFF is provably inert: case (d) is byte-identical.
  - 5. No new RNG; the seeded sequence reproduces.
  - 6. POSTCHECK 1 greps StrategyTrainer.hpp for `promptBoxes`: never in a comment.
OPEN_DECISIONS: Record in RESULT_D6d.md (a) where the modifier's toggle lives -- a chooser row (`include/PracticeChooser.hpp:54-58` is the row table) or a settings row on the drill screen -- the operator has not answered; (b) whether the prompt is SCORED into a practice stat; (c) if scored, whether that stat PERSISTS -- a profile write is a NEW durable write and must be named, not added silently; (d) the cadence cap (prompts per hand). OPERATOR DECISION (2026-11-28): Answer 9: the prompt is NOT scored beyond the red/green light and there is NO persistence -- no profile field, no practice stat; the drill's existing practice stack (src/StrategyTrainer.cpp:249, :259) is untouched. The modifier toggle lives ON THE COUNTING DRILL'S HUD (a D0b switch, resolved by name from --print-layout at 1280x720 and 1024x640). Answer 8: with the modifier ON, the shoe PAUSES until the user makes the decision for the NPC.
POSTCHECK:
  # RED TODAY: grep -n promptBoxes include/StrategyTrainer.hpp is empty
  - bash -c 'grep -q promptBoxes include/StrategyTrainer.hpp && echo "the prompt boxes are a named, testable accessor"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Counting:prompt:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the prompt cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Counting:prompt:" tests/test_practice_drill.cpp && echo "the cases are tagged and named"'
  # RED TODAY: RESULT.md carries no PROMPT-CONTRACT: line
  - bash -c 'grep -q "^PROMPT-CONTRACT:" RESULT.md && echo "the trigger, the targets and the colours are on the record"'
  # FLOOR, not the gate: it counts tests, green at baseline (trap 32). Floor measured at c815905, never by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first and are green; a seeded hand fires a prompt; the truth equals the chart; right and wrong clicks give the two colour states; OFF is byte-identical; the sequence is seeded; the boxes resolve by name, non-overlapping, at both sizes; suite >= floor. Write the report at `.summaries/0.7/RESULT_D6d.md`; the harness folds it into root RESULT.md; do NOT rewrite it.
COMMIT: feat(D6d): the NPC what-should-I-do drill modifier
DRIVER: verify
```
