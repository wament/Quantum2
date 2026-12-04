# PHASE D6c -- the count quiz: a box at every round's end, red on wrong, green on right (D6a-1)

PHASE: D6c. GOAL: at the end of every round the drill asks the RUNNING count; a wrong answer goes red and reveals it; a right answer escalates to the TRUE count, and a right one there goes all green. In Reko there is no separate true count, so it asks once and goes green. DEPENDS_ON: D6a (the live table), D0b (its focus rule). Exemplar: `.summaries/0.6/PHASE_C4a.md`.
THE GROUND TRUTH: the count is printed from the first card -- `countingScreenLines()` (`src/StrategyTrainer.cpp:508-545`) emits the label, `trueCount()` and `runningCount()` at `:525-526`, drawn at `:314-330`. The number the drill exists to train is handed over immediately; D6b hides it, this item asks for it. The scale rule is already the contract: `DrillScorer::trueCount()` (`src/DrillScorer.cpp:181-189`) returns `runningCount_` for Reko -- "Reko is unbalanced so the running count IS the betting count" -- so in Reko two questions grade ONE number twice; ask once. Mechanically: **digits, `Plus`, `Subtract` are unbound** in `src/InputHandler.cpp`, so numeric entry is free; **Enter IS bound** to the drill's five plays (`:829-830`), so with the box focused Enter must submit the ANSWER and the plays be suspended. Negative counts need a minus sign.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. never count tests as the gate.
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- ONE SCORER: the answer is graded against `DrillScorer`'s own `runningCount()` / `trueCount()` -- the quiz NEVER keeps its own count.
- Reko asks ONCE. Assert the second question is never asked when `trueCount() == runningCount()` -- grading one number twice is a fake skill.
- The focus rule is the seam: box open = Enter submits, the five plays (`src/InputHandler.cpp:829-830`) suspend; box closed = restored EXACTLY. APPEND, never INSERT: the trainer row table and `Branch` are append-only; NO new `AppMode`. The quiz is SCORED STATE, not a write: `persistsProgress()` is the ONE predicate.
- WORLD UNITS, never window pixels; the box, its border colour and its prompt resolve BY NAME from `--print-layout` at 1280x720 and 1024x640. ASCII only into sf::Text (a minus sign, not a Unicode dash). NEVER touch ~/.local/share/blackjack/saves/. No $HOME guard per test.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (at c815905). The floor COUNTS tests; the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 18
ITEM: D6c
TITLE: The count quiz -- asked at the end of every round, red on wrong, green on right, Reko asks once
GOAL: End of round: a box asks the RUNNING count. Wrong = red border AND reveal it. Right = ask the TRUE count; right there = all green. Reko asks once and goes green. Entry uses the unbound digit / `Plus` / `Subtract` keys; with the box focused Enter submits and the five plays are suspended. Negative counts must be enterable.
SCOPE:
  - src/StrategyTrainer.cpp
  - include/StrategyTrainer.hpp
  - src/InputHandler.cpp
  - src/GameRenderer.cpp
  - src/DrillScorer.cpp
  - include/DrillScorer.hpp
  - tests/test_practice_drill.cpp
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D6c.md
DO_NOT_TOUCH:
  - src/StatsDashboard.cpp
  - src/Replay.cpp
  - src/SimLabSurface.cpp
  - include/ValueControl.hpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 5400  # large round: a focus rule, an input path, a two-stage quiz
READ_BUDGET: include/StrategyTrainer.hpp whole (4,793 tok). include/DrillScorer.hpp whole (3,222 tok). src/StrategyTrainer.cpp BY RANGE ONLY (9,465): grep -n 'countingScreenLines|liveDrill|Branch::Counting' +/-40 x3 ~= 1,200. src/InputHandler.cpp BY RANGE ONLY (24,657): grep -n 'StrategyTrainer|Key::Return|Key::Num' +/-40 x3 ~= 1,200 (: :712-780 :829-830). the header D0b publishes -- read `.summaries/0.7/RESULT_D0b.md`'s CONTROL-SURFACE block (~700), then the header it names. NEVER open src/GameRenderer.cpp (28,825 tok), src/Game.cpp (27,522), src/InputHandler.cpp, include/nlohmann/json.hpp (~229,993 tok: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl. Estimated read 8,215 tok.
FIRST_RED_TEST: tests/test_practice_drill.cpp, red first, tagged `Counting:quiz:`. Pure, headless, seeded, no window: (a) at a round end the quiz is ASKED and the emitted lines carry NO answer -- today red, the lines print the count at `:525-526`; (b) a WRONG running-count answer sets the state to wrong AND reveals the running count; (c) a RIGHT answer on a Hi-Lo scale escalates to the true count, and a right answer there is all-green; (d) on a REKO scale the quiz asks ONCE and goes green -- assert the true-count question is never asked, and print the scale; (e) a NEGATIVE count is enterable and grades correctly (a seeded shoe that ends below zero); (f) box open = the five plays do NOT fire, box closed = they fire again -- assert both halves; (g) no profile write, via `persistsProgress()`. Print the asked / wrong / green line sets into RESULT_D6c.md.
MILESTONES:
  - 1. Red, printing the lines that hand over the count.
  - 2. RESULT_D6c.md carries a `QUIZ-CONTRACT:` line: when it is asked, the two stages, the Reko single-ask rule, the key set, and the focus rule.
  - 3. The answer is graded by `DrillScorer`, never by a count the quiz keeps itself.
  - 4. The five plays are suspended and RESTORED exactly -- case (f) proves both directions.
  - 5. The box, its border state and its prompt resolve BY NAME at 1280x720 and 1024x640.
  - 6. POSTCHECK 1 greps StrategyTrainer.hpp for `quizActive`: never in a comment.
OPEN_DECISIONS: Record in RESULT_D6c.md (a) whether the shoe PAUSES while the box is open or keeps dealing -- the operator was asked and has not answered, so state the assumption the code implements, (b) whether the quiz is on by default or a modifier, and (c) whether a streak is scored, and if so where it lives (a profile write is a NEW durable write -- say so). OPERATOR DECISION (2026-11-28): Answer 8: the shoe PAUSES at the end of every round until the user submits the running count and/or true count. After the submission and after the box lights red or green, HOLD 3 SECONDS, then deal the next hand. The hold is a NAMED CONSTANT driven by the drill's own drillClock_ accumulator, not a wall-clock read (src/StrategyTrainer.cpp:235-236: 'the cadence is the machine's and not a wall-clock session timer'). Wrong running count = red border + reveal the running count; right = ask the true count; right = all green; a single-count method (Reko) asks once and goes green. ONE named pause state, shared with D6d's prompt.
POSTCHECK:
  # RED TODAY: grep -n quizActive include/StrategyTrainer.hpp is empty
  - bash -c 'grep -q quizActive include/StrategyTrainer.hpp && echo "the quiz state is a named, testable accessor"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Counting:quiz:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the quiz cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Counting:quiz:" tests/test_practice_drill.cpp && echo "the cases are tagged and named"'
  # RED TODAY: RESULT.md carries no QUIZ-CONTRACT: line
  - bash -c 'grep -q "^QUIZ-CONTRACT:" RESULT.md && echo "the ask, the stages and the focus rule are on the record"'
  # FLOOR, not the gate: it counts tests, green at baseline (trap 32). Floor measured at c815905, never by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the line sets, and are green; the quiz is asked with no answer shown; wrong goes red and reveals; right escalates to green; Reko asks once; a negative count grades; the five plays are suspended and restored; the box resolves by name at both sizes; no write; ONE scorer; suite >= floor. Write the report at `.summaries/0.7/RESULT_D6c.md`; the harness folds it into root RESULT.md. Do NOT rewrite root RESULT.md.
COMMIT: feat(D6c): the count quiz, red on wrong, green on right
DRIVER: verify
```
