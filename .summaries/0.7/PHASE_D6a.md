# PHASE D6a -- Counting drill: a real table, cards on screen, 3 NPC seats on basic strategy (critiques.md:16)

PHASE: D6a. GOAL: the Counting drill plays a real shoe on screen -- cards dealt, seats visible, hands run by 3 NPC seats on basic strategy -- so the user can track a count. DEPENDS_ON: none. Exemplar: `.summaries/0.6/PHASE_C4a.md`.
THE GROUND TRUTH: C4a landed the Counting branch as a TEXT drill. `StrategyTrainer::countingScreenLines()` (`src/StrategyTrainer.cpp:508-545`) is what the screen draws (`:314-330`), and the drill runs on `drill::liveDrill()`'s own updater (`:229-260`, `countingDrillActiveForTest` at `:548`). There is NO shoe on screen, no seats and no cards -- the operator's complaint is exact: "no actual cards being dealt on the screen, so the user can't even practice tracking the count, which is the whole point of the tool". The landed scorer is `src/DrillScorer.cpp` (8,140 B); the branch is chosen in `include/PracticeChooser.hpp:24,54-58,136`; the trainer's deck is `deck.create(deckCount)` at `:124`; its keys route from `src/InputHandler.cpp:712-780`. The game already has a working table, NPC seats and a basic-strategy driver (`npcTakeTurn`, reached when a seat is not human -- `src/Game.cpp:2074`), so the drill must REUSE that engine, not build a second one.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. Never count tests as the gate.
- Point-in-time claims are `git cat-file -e <sha>:<path>`, NEVER `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4; coder window 131,072 tok (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: `Branch`'s values (`include/PracticeChooser.hpp:24`) and the trainer's row table are append-only; `AppMode`'s last value keys dispatch -- append only, and this item needs NO new mode.
- ONE ENGINE, ONE RNG: the drill runs on the SAME `Game` engine, the same `Deck::shuffleWithSeed` seeding and the same NPC driver. NO second table, card renderer, strategy implementation, or RNG; the ONE predicate `persistsProgress()` decides profile writes.
- WORLD UNITS, never window pixels; the seats and cards must lay out at 1280x720 and 1024x640. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/.
- A POSTCHECK that greps a file for a token: that token must NOT be written in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (measured at c815905, 2026-11-28). The floor is the harness's, not the coder's; it COUNTS tests, the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 10
ITEM: D6a
TITLE: Counting drill -- a live table: cards dealt, 3 NPC seats on basic strategy, running itself
GOAL: Turn the Counting branch from a text panel into a real table. A seeded shoe runs automatically, cards appear on screen, and 3 NPC seats play basic strategy, so the user tracks the count over hands they can SEE. Reuse the game's engine, deck, NPC driver and card layout -- no second table, strategy table, or RNG.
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
READ_BUDGET: include/StrategyTrainer.hpp whole (2,858 tok). include/DrillScorer.hpp whole (2,257). src/DrillScorer.cpp whole (2,035). include/PracticeChooser.hpp whole (1,859). src/StrategyTrainer.cpp BY RANGE ONLY (file 6,110 tok): grep -n 'countingScreenLines|Branch::Counting|liveDrill|startSessionWith' then +/-40, three times ~= 1,150 tok (anchors :229 :314 :508). src/GameRenderer.cpp BY RANGE ONLY (file 28,825 tok): grep -n 'StrategyTrainer' then +/-35, twice ~= 800 tok. src/InputHandler.cpp BY RANGE ONLY (file 20,641 tok): grep -n 'StrategyTrainer|Branch' then +/-35, twice ~= 800 tok (anchor :712). src/Game.cpp BY RANGE ONLY (file 27,522 tok): grep -n 'npcTakeTurn' then +/-40, twice ~= 800 tok (anchor :2074). tests/test_practice_drill.cpp BY RANGE ONLY (file 5,817 tok): grep -n 'TEST_CASE' then +/-20, twice ~= 900 tok. NEVER open src/GameRenderer.cpp whole, src/Game.cpp whole, src/InputHandler.cpp whole, include/nlohmann/json.hpp (~229,993 tok -- BIGGER THAN THE CODER'S WHOLE WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl. Estimated read 13,759 tok.
FIRST_RED_TEST: tests/test_practice_drill.cpp, red first, tagged `Counting:table:`. Headless and seeded: start the Counting branch and assert (a) a shoe EXISTS and cards are being dealt -- the drill exposes the seat hands and the dealer up-card, and after N steps at least one card has reached each of 3 NPC seats; (b) the seats act on BASIC STRATEGY: for a seeded hand each seat's recorded action equals `BasicStrategy::getRecommendedAction` for the situation it faced; (c) the count is driven by the SAME cards on the seats -- it changes exactly when a card is dealt, and the counted list equals the union of the seats' and the dealer's cards; (d) no profile write, via the ONE predicate `persistsProgress()`. Print the seat hands and count sequence into RESULT_D6a.md when (a) is red.
MILESTONES:
  - 1. The test is red and prints the empty seat list.
  - 2. RESULT_D6a.md carries a `TABLE-SEAM:` line naming the ONE engine and the ONE NPC driver the drill reuses, with file:line for both.
  - 3. No second card layout, strategy table, or RNG: the drill reuses the game's.
  - 4. C4a's pure text accessor stays available headless -- the drill's lines are joined by the table, not deleted.
  - 5. Seats and cards lay out at 1280x720 and 1024x640 with no overlap, from the layout.
  - 6. POSTCHECK 1 greps StrategyTrainer.hpp for `countingSeats`: never write that token in a comment there.
OPEN_DECISIONS: Record in RESULT_D6a.md (a) whether the human plays a 4th seat or watches the 3 NPCs, (b) what ends a drill shoe, (c) how the drill's shoe relates to the chooser's deck count.
POSTCHECK:
  # RED TODAY: grep -n countingSeats include/StrategyTrainer.hpp is empty
  - bash -c 'grep -q countingSeats include/StrategyTrainer.hpp && echo "the drill seats are a named, testable accessor"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Counting:table:" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the live-table cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Counting:table:" tests/test_practice_drill.cpp && echo "the cases are tagged and named"'
  # RED TODAY: RESULT.md carries no TABLE-SEAM: line
  - bash -c 'grep -q "^TABLE-SEAM:" RESULT.md && echo "the engine the drill reuses is on the record"'
  # FLOOR, not the feature gate: it counts tests, green at baseline (trap 32); the gate is the -R check. Floor measured at c815905, never written by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the empty seat list, and are green; a seeded drill deals cards to 3 NPC seats that act on basic strategy; the count is driven by exactly those cards; no profile write; ONE engine, ONE RNG, ONE strategy table; layout asserted at 1280x720 and 1024x640; suite >= floor. Write the report at `.summaries/0.7/RESULT_D6a.md`; the harness folds it into root RESULT.md before the postchecks. Do NOT rewrite root RESULT.md.
COMMIT: feat(D6a): counting drill runs a live table with 3 NPC seats on basic strategy
```

