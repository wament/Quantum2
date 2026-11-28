# PHASE D5a -- Tournament: the next stage must be reachable, including under AutoPlay (critiques.md:14)

PHASE: D5a. GOAL: a tournament stage ends and the operator can start the next one -- including when the game speed is AutoPlay, Hyper or Gamer. DEPENDS_ON: none (C4b landed the seam; this item is the residual). Exemplar: `.summaries/0.6/PHASE_C4b.md`.
THE GROUND TRUTH: C4b landed the seam and its 5 postchecks replay green -- `Game::startNextTournamentStage()` at `src/Game.cpp:2274`, called from `finishTournamentShoe` (`:2267`) and bound to a key at `src/InputHandler.cpp:900`. The operator STILL cannot advance, and asks whether autoplay is the cause. The manual-input gate is `src/Game.cpp:2148-2153`: the human seat may act only when `activePlayerIndex == 0 && !GameTiming::isAutoPlaying(gameSpeed)`; `src/InputHandler.cpp:1610-1611` blocks player actions in AutoPlay (and refresh-rate Gamer); `src/Game.cpp:2074` auto-advances seats above 0. So under AutoPlay/Hyper/Gamer the human seat is driven by `npcTakeTurn`, and the stage control's reachability in that state is exactly the open question. The pure machine is green (`tests/test_tournament_mode.cpp`) and must stay untouched.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. Never count tests as the gate.
- Point-in-time claims are `git cat-file -e <sha>:<path>`, NEVER `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4; coder window 131,072 tok (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: `AppMode`'s last value keys the renderer's dispatch; `MenuOption`'s last value keys the menu's. Append only, and this item needs NO new mode.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`. A tournament run's ONLY durable write is `sessionLifecycle_.commitTournamentShoe` -- career stats stay untouched; do not widen the write.
- WORLD UNITS, never window pixels; the next-stage control's label resolves by name from `--print-layout` at 1280x720 and 1024x640. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/.
- A POSTCHECK that greps a file for a token: that token must NOT be written in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (measured at c815905, 2026-11-28). The floor is the harness's, not the coder's; it COUNTS tests, the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 9
ITEM: D5a
TITLE: Tournament -- the next stage must be reachable at EVERY game speed, AutoPlay included
GOAL: Drive a headless tournament to a stage boundary at each game speed and find why the operator still cannot advance. Name the gate that blocks it, fix the seam so the next stage begins (min bet escalates, stage label moves, play is not parked at GameOver), and make the operator's control reachable in the state they were actually playing in. Answer the autoplay question with the measured gate.
SCOPE:
  - src/Game.cpp
  - include/Game.hpp
  - src/InputHandler.cpp
  - src/GameRenderer.cpp
  - src/Tournament.cpp
  - include/Tournament.hpp
  - src/SessionLifecycle.cpp
  - tests/test_tournament_mode.cpp
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D5a.md
DO_NOT_TOUCH:
  - src/StatsDashboard.cpp
  - src/Replay.cpp
  - src/StrategyTrainer.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 4200  # medium round: session seam + input gate
READ_BUDGET: src/Tournament.cpp whole (709 tok). include/Tournament.hpp whole (1,143). src/Game.cpp BY RANGE ONLY (file 27,522 tok): grep -n 'finishTournamentShoe|startNextTournamentStage|isAutoPlaying|advanceStage' then +/-40, four times ~= 1,500 tok (anchors :2074 :2148 :2227 :2274). include/Game.hpp BY RANGE ONLY (file 17,134 tok): grep -n 'Tournament|startNextTournamentStage' then +/-25, twice ~= 700 tok (anchors :222 :961). src/InputHandler.cpp BY RANGE ONLY (file 20,641 tok): grep -n 'Tournament|isAutoPlaying|Key::' then +/-45, three times ~= 1,400 tok (anchors :900 :1610). src/GameRenderer.cpp BY RANGE ONLY (file 28,825 tok): grep -n 'Tournament' then +/-30, twice ~= 700 tok. src/SessionLifecycle.cpp BY RANGE ONLY (file 7,596 tok): grep -n 'commitTournamentShoe' then +/-40, once ~= 400 tok. tests/test_tournament_mode.cpp BY RANGE ONLY (file 6,571 tok): grep -n 'TEST_CASE' then +/-20, twice ~= 900 tok. NEVER open src/GameRenderer.cpp whole, src/Game.cpp whole, src/InputHandler.cpp whole, include/nlohmann/json.hpp (~229,993 tok -- BIGGER THAN THE CODER'S WHOLE WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl. Estimated read 7,452 tok.
FIRST_RED_TEST: tests/test_tournament_mode.cpp, red first, tagged `Tournament:stage2:`. Drive a seeded headless tournament at EACH speed (Normal, AutoPlay, Hyper, Gamer) from stage 1 to its shoe end and assert: the stage-end condition fires; the named stage gate is TRUE at the boundary in every speed; stage 2 begins with `minBetForStage(2)` in force; play is NOT parked at GameOver; and the key path at `src/InputHandler.cpp:900` is not gated out by `isAutoPlaying`. Print, per speed, the state the machine reached and the gate that blocked it into RESULT_D5a.md.
MILESTONES:
  - 1. The test is red and prints the per-speed table naming the blocking gate.
  - 2. RESULT_D5a.md carries a `STAGE-GATE2:` line naming the condition that blocked the advance under autoplay, with its file:line.
  - 3. The pure machine is NOT rewritten: the existing stage-advance cases stay green and unedited.
  - 4. The only durable write stays `commitTournamentShoe` -- one record per stage, career stats untouched.
  - 5. The next-stage control's label resolves by name from `--print-layout` at 1280x720 and 1024x640, in every speed.
  - 6. POSTCHECK 1 greps Game.hpp for `canAdvanceTournamentStage`: do not write that token in a comment there.
OPEN_DECISIONS: Record in RESULT_D5a.md (a) whether the next stage starts automatically at the shoe end under autoplay or requires the key, and (b) whether autoplay should be refused on tournament entry. The operator asked "Does it have anything to do with being on autoplay?" -- answer it with the measured gate, not a guess.
POSTCHECK:
  # RED TODAY: grep -n canAdvanceTournamentStage include/Game.hpp is empty
  - bash -c 'grep -q canAdvanceTournamentStage include/Game.hpp && echo "the stage-advance gate is a named, testable predicate"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Tournament:stage2:" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the per-speed stage cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Tournament:stage2:" tests/test_tournament_mode.cpp && echo "the cases are tagged and named"'
  # RED TODAY: RESULT.md carries no STAGE-GATE2: line
  - bash -c 'grep -q "^STAGE-GATE2:" RESULT.md && echo "the autoplay answer is on the record"'
  # FLOOR, not the feature gate: it counts tests, green at baseline (trap 32); the gate is the -R check. Floor measured at c815905, never written by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the per-speed table, and are green; at Normal, AutoPlay, Hyper and Gamer a stage boundary advances with the escalated min bet and is not parked at GameOver; the control resolves by name on screen; the pure machine is untouched; one shoe record per stage with career stats unmoved; suite >= floor. Write the report at `.summaries/0.7/RESULT_D5a.md`; the harness folds it into root RESULT.md before the postchecks. Do NOT rewrite root RESULT.md.
COMMIT: fix(D5a): tournament stages advance at every game speed
```

