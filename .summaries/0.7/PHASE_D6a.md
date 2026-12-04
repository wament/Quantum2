# PHASE D6a -- Counting drill: a real table, cards on screen, 3 NPC seats on basic strategy (critiques.md:16)

PHASE: D6a. GOAL: the Counting drill plays a real shoe on screen -- cards dealt, seats visible, 3 NPC seats on basic strategy, ending at a cut card with a summary -- so the user can track a count. DEPENDS_ON: none. REDEFINE per answers D6a-1/D6a-2: WATCH-ONLY, no human seat. The quiz (D6c), the prompt (D6d) and the deck control (D6e) are SEPARATE items -- do not fold them in. Exemplar: `.summaries/0.6/PHASE_C4a.md`.
THE GROUND TRUTH: C4a landed Counting as a TEXT drill. `StrategyTrainer::countingScreenLines()` (`src/StrategyTrainer.cpp:508-545`) is what the screen draws (`:314-330`); the drill runs on `drill::liveDrill()`'s updater (`:229-260`, `countingDrillActiveForTest` at `:548`). There is NO shoe on screen, no seats, no cards -- the operator: "no actual cards being dealt on the screen, so the user can't even practice tracking the count, which is the whole point of the tool". The scorer is `src/DrillScorer.cpp`; the branch is chosen at `include/PracticeChooser.hpp:24,54-58,136`; the trainer's deck is `deck.create(deckCount)` at `:124`; keys route from `src/InputHandler.cpp:712-780`. The game HAS a working table, NPC seats and a basic-strategy driver (`npcTakeTurn`, `src/Game.cpp:2074`): REUSE it, do not build a second one.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. never count tests as the gate.
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: `Branch` (`include/PracticeChooser.hpp:24`) and the trainer row table are append-only; this item needs NO new `AppMode`.
- ONE ENGINE, ONE RNG: the SAME `Game` engine, the same `Deck::shuffleWithSeed`, the same NPC driver. NO second table, card renderer, strategy implementation or RNG; `persistsProgress()` is the ONE write predicate.
- WORLD UNITS, never window pixels; the seats and cards must lay out at 1280x720 and 1024x640. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (at c815905). The floor is the harness's, not the coder's; it COUNTS tests, the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 16
ITEM: D6a
TITLE: Counting drill -- a live table: cards dealt, 3 NPC seats on basic strategy, shoe ends at the cut card
GOAL: Turn Counting from a text panel into a real table: a seeded shoe runs itself, cards appear, and 3 NPC seats play basic strategy, so the user tracks the count over hands they can SEE. WATCH-ONLY: NO human seat. The shoe ENDS AT A CUT CARD and produces an end-of-shoe summary. Reuse the game's engine, deck, NPC driver and card layout -- no second table, strategy table or RNG.
SCOPE:
  - src/StrategyTrainer.cpp
  - include/StrategyTrainer.hpp
  - src/DrillScorer.cpp
  - include/DrillScorer.hpp
  - include/PracticeChooser.hpp
  - src/GameRenderer.cpp
  - src/InputHandler.cpp
  - src/Game.cpp
  - include/Game.hpp
  - tests/test_practice_drill.cpp
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D6a.md
DO_NOT_TOUCH:
  - src/StatsDashboard.cpp
  - src/Replay.cpp
  - src/SimLabSurface.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 5400  # large round
READ_BUDGET: include/StrategyTrainer.hpp whole (2,858 tok). src/DrillScorer.cpp whole (2,035 tok). src/StrategyTrainer.cpp BY RANGE ONLY (6,110): grep -n 'countingScreenLines|Branch::Counting|liveDrill' +/-40 x2. src/GameRenderer.cpp BY RANGE ONLY (28,825): grep -n 'StrategyTrainer' +/-35 x2. src/InputHandler.cpp BY RANGE ONLY (20,641): grep -n 'StrategyTrainer|Branch' +/-35 x2 ~= 800 (anchor :712). src/Game.cpp BY RANGE ONLY (27,522): grep -n 'npcTakeTurn' +/-40 x2 ~= 800 (anchor :2074). tests/test_practice_drill.cpp BY RANGE ONLY (5,817): grep -n 'TEST_CASE' +/-20 x2. NEVER open src/GameRenderer.cpp, src/Game.cpp, src/InputHandler.cpp, include/nlohmann/json.hpp (~229,993 tok -- BIGGER THAN THE CODER'S WHOLE WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl. Estimated read 8,809 tok.
FIRST_RED_TEST: tests/test_practice_drill.cpp, red first, tagged `Counting:table:`. Headless and seeded: start the Counting branch and assert (a) a shoe EXISTS and cards are dealt -- the drill exposes the seat hands and the dealer up-card, and after N steps a card has reached each of 3 NPC seats; (b) the seats act on BASIC STRATEGY: each seat's recorded action equals `BasicStrategy::getRecommendedAction` for the situation it faced; (c) the count is driven by the SAME cards -- it changes exactly when a card is dealt, and the counted list equals the union of the seats' and the dealer's cards; (d) the shoe STOPS at the cut card: a seeded shoe deals a bounded number of cards, reports itself over, and deals no more; (e) an end-of-shoe summary EXISTS naming the final count, the penetration and the hands played; (f) no profile write, via the ONE predicate `persistsProgress()`. Print the seat hands and count sequence into RESULT_D6a.md when (a) is red.
MILESTONES:
  - 1. Red, printing the empty seat list.
  - 2. RESULT_D6a.md carries a `TABLE-SEAM:` line naming the ONE engine and ONE NPC driver reused, with file:line for both.
  - 3. No second card layout, strategy table or RNG.
  - 4. C4a's text accessor stays headless -- joined, not deleted.
  - 5. Seats and cards lay out at 1280x720 and 1024x640, no overlap, from the layout.
  - 6. POSTCHECK 1 greps StrategyTrainer.hpp for `countingSeats`, POSTCHECK 4 for `shoeIsOver`: never in a comment.
OPEN_DECISIONS: None -- the operator answered: WATCH-ONLY (3 NPC seats, no human seat); the shoe ENDS AT THE CUT CARD with an end-of-shoe summary; the deck count is D6e's, not this item's. Record in RESULT_D6a.md only the cut card depth and the summary fields. OPERATOR DECISION (2026-11-28): D6a-1 = (c) watch-only: 3 NPC seats, the user counts. D6a-2 = (a) the shoe ends at the CUT CARD, with an END-OF-SHOE SUMMARY. D6a-3 = (c) the drill exposes its OWN deck count -- built by D6e, not folded into D6a. The count quiz (D6c), the NPC prompt (D6d) and the deck control (D6e) are NOT folded into D6a: it is already the largest item on the slate.
POSTCHECK:
  # RED TODAY: grep -n countingSeats include/StrategyTrainer.hpp is empty
  - bash -c 'grep -q countingSeats include/StrategyTrainer.hpp && echo "the drill seats are a named, testable accessor"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Counting:table:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the live-table cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Counting:table:" tests/test_practice_drill.cpp && echo "the cases are tagged and named"'
  # RED TODAY: grep -n shoeIsOver include/StrategyTrainer.hpp is empty
  - bash -c 'grep -q shoeIsOver include/StrategyTrainer.hpp && echo "the cut card is a named, testable end-of-shoe state"'
  # RED TODAY: RESULT.md carries no TABLE-SEAM: line
  - bash -c 'grep -q "^TABLE-SEAM:" RESULT.md && echo "the engine the drill reuses is on the record"'
  # FLOOR, not the gate: it counts tests, green at baseline (trap 32). Floor measured at c815905, never by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the empty seat list, and are green; a seeded drill deals cards to 3 NPC seats on basic strategy; the count is driven by exactly those cards; the shoe stops at the cut card and shows the summary; no profile write; ONE engine, ONE RNG, ONE strategy table; layout at 1280x720 and 1024x640; suite >= floor. Write the report at `.summaries/0.7/RESULT_D6a.md`; the harness folds it into root RESULT.md. Do NOT rewrite root RESULT.md.
COMMIT: feat(D6a): counting drill runs a live table with 3 NPC seats
DRIVER: verify

```

