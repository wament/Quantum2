# PHASE D6e -- the drill's own deck count, and a per-session drill seed (answer D6a-3 = c)

PHASE: D6e. GOAL: the counting drill's deck count is editable on screen (D0b's control), and every drill session deals a DIFFERENT shoe. DEPENDS_ON: D0b (the control), D6a (the live table). Exemplar: `.summaries/0.6/PHASE_C4a.md`.
THE GROUND TRUTH (measured 2026-11-28): the deck count is a hard-coded literal `6` at the two production call sites -- `src/InputHandler.cpp:744` (the click) and `:784` (Enter) -- and on the SAME two lines the seed is the literal `0xB5B5ULL`, consumed by `shoe_.shuffleWithSeed(seed)` at `src/DrillScorer.cpp:47`. So **every counting-drill session deals the identical 6-deck shoe**: in a tool whose whole purpose is tracking a count, the fifth session knows the shoe. The seam is clean -- `beginDrill(type, decks, seed, scale)` (`src/DrillScorer.cpp:41`) already takes both, so the fix is the CALL SITES, not the scorer. The tests keep their literals (`tests/test_practice_drill.cpp:150,264,296,362`, `tests/test_practice_chooser.cpp:424`, `tests/test_drill_scorer.cpp:307`) so determinism survives: a test that passes a literal seed must still get the shoe it expects.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. never count tests as the gate.
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- The scorer's API is NOT widened: `beginDrill(type, decks, seed, scale)` keeps its signature. NO new RNG -- the seed is minted by the ONE existing seed path (`Deck::shuffleWithSeed`), never by an OS draw.
- Determinism is preserved where it is asserted: a test that passes a literal seed gets the shoe it expects. Do not edit a test's expectation to make it pass.
- APPEND, never INSERT: `Branch` (`include/PracticeChooser.hpp:24`) and the trainer row table are append-only; NO new `AppMode`.
- The control is D0b's, consumed as published -- no hand-rolled rect, no second stepper.
- WORLD UNITS, never window pixels; the control resolves BY NAME from `--print-layout` at 1280x720 and 1024x640. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No $HOME guard per test.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (at c815905). The floor COUNTS tests; the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 20
ITEM: D6e
TITLE: The drill's own deck count on screen, and a per-session seed (no more 0xB5B5 shoe)
GOAL: Replace the two literals at `src/InputHandler.cpp:744` and `:784` -- deck count `6` and seed `0xB5B5ULL` -- with a deck count the operator sets on screen via D0b's control, and a seed that differs per drill session. Two sessions in a row must NOT deal the same shoe, and a session must be reproducible from the seed it prints.
SCOPE:
  - src/InputHandler.cpp
  - src/StrategyTrainer.cpp
  - include/StrategyTrainer.hpp
  - include/PracticeChooser.hpp
  - src/GameRenderer.cpp
  - tests/test_practice_drill.cpp
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D6e.md
DO_NOT_TOUCH:
  - src/DrillScorer.cpp
  - include/DrillScorer.hpp
  - src/StatsDashboard.cpp
  - src/Replay.cpp
  - include/ValueControl.hpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 3600  # medium round: two call sites, one control, one seed source
READ_BUDGET: include/StrategyTrainer.hpp whole (4,021 tok). include/PracticeChooser.hpp whole (1,859 tok). src/DrillScorer.cpp BY RANGE ONLY (5,237): grep -n 'beginDrill|shuffleWithSeed' +/-25 x2 ~= 500 (: :41 :47) -- READ ONLY, the API is fixed. src/InputHandler.cpp BY RANGE ONLY (20,641): grep -n 'beginDrill|0xB5B5|deckCount' +/-35 x3 ~= 1,050. src/StrategyTrainer.cpp BY RANGE ONLY (9,465): grep -n 'deckCount|beginDrill|seed' +/-35 x2 ~= 700 (anchor :124). the header D0b publishes -- read `.summaries/0.7/RESULT_D0b.md`'s CONTROL-SURFACE block (~700), then the header it names. NEVER open src/GameRenderer.cpp (28,825 tok), src/Game.cpp (27,522), src/InputHandler.cpp, include/nlohmann/json.hpp (~229,993 tok: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl. Estimated read 7,667 tok.
FIRST_RED_TEST: tests/test_practice_drill.cpp, red first, tagged `Counting:decks:`. Headless, seeded: (a) two drill sessions started in sequence deal DIFFERENT shoes -- today red, both are `0xB5B5ULL` on 6 decks, so the card sequences are equal; (b) a session is reproducible from the seed it prints: start, capture the seed, start again WITH that seed, and the card sequences are EQUAL; (c) the deck count is a settable value with a stated range, and the shoe's card count equals decks x 52 -- assert at the range's ends; (d) the control's rect resolves BY NAME from `--print-layout` at 1280x720 and 1024x640; (e) the drill makes NO profile write, via the ONE predicate `persistsProgress()`. Print the first eight cards of two consecutive sessions side by side into RESULT_D6e.md when (a) is red.
MILESTONES:
  - 1. Red, printing the identical sequences.
  - 2. RESULT_D6e.md carries a `DECK-SEAM:` line naming the two call sites fixed, the seed source, and the deck range.
  - 3. NO new RNG, NO widened scorer API: `beginDrill`'s signature is byte-identical.
  - 4. Every existing drill test stays green WITHOUT editing its expected shoe.
  - 5. The seed is printed on screen, so a session can be reproduced.
  - 6. POSTCHECK 1 asserts `0xB5B5` is gone from InputHandler.cpp and POSTCHECK 2 greps StrategyTrainer.hpp for `drillDeckCount`: never write those tokens in a comment.
OPEN_DECISIONS: Record in RESULT_D6e.md (a) the deck range (the operator was asked "1-8?" and has not answered), (b) whether changing decks mid-shoe RESTARTS the shoe or applies to the NEXT one, and (c) how the per-session seed is minted -- a counter over sessions, so a run of sessions is reproducible as a series, versus a monotonic draw. Do not pick silently. OPERATOR DECISION (2026-11-28): Answer 10: deck range 2-8 (clamped in the control, not the scorer -- beginDrill already takes decks, src/DrillScorer.cpp:41). Changing decks does NOT restart the running shoe: keep a named 'decks pending' state distinct from decks in play. The user CAN manually restart from the HUD, which re-enters the shoe at the current deck count with a fresh COUNTER-MINTED seed (the D2a-2 rule, printed on screen) so a session's shoes are reproducible as a series. The seam is the two literal call sites src/InputHandler.cpp:744 and :784 (decks 6, seed 0xB5B5ULL); the tests keep their literals so determinism is preserved.
POSTCHECK:
  # RED TODAY: grep -c 0xB5B5 src/InputHandler.cpp is 2
  - bash -c '! grep -q 0xB5B5 src/InputHandler.cpp && echo "the fixed drill seed is gone from the call sites"'
  # RED TODAY: grep -n drillDeckCount include/StrategyTrainer.hpp is empty
  - bash -c 'grep -q drillDeckCount include/StrategyTrainer.hpp && echo "the drill deck count is a named, testable value"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Counting:decks:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the deck/seed cases are GREEN, not merely registered"'
  # RED TODAY: RESULT.md carries no DECK-SEAM: line
  - bash -c 'grep -q "^DECK-SEAM:" RESULT.md && echo "the fixed call sites, the seed source and the range are on the record"'
  # FLOOR, not the gate: it counts tests, green at baseline (trap 32). Floor measured at c815905, never by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the identical sequences, and are green; consecutive sessions deal different shoes; a session reproduces from its printed seed; the deck count is settable within a stated range and the shoe is decks x 52; the control resolves by name at both sizes; no profile write; no new RNG; the scorer API untouched; every existing drill test green unedited; suite >= floor. Write the report at `.summaries/0.7/RESULT_D6e.md`; the harness folds it into root RESULT.md. Do NOT rewrite root RESULT.md.
COMMIT: feat(D6e): the drill gets an editable deck count and a per-session seed
DRIVER: verify

```
