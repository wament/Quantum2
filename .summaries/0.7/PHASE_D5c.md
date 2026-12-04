# PHASE D5c -- AutoPlay is refused inside a tournament (answer D5a-2, "a future task")

PHASE: D5c. GOAL: a tournament never runs on AutoPlay, Hyper or Gamer. Once the tournament has its own speed (D5b), AutoPlay has no job there -- and the operator's D5a complaint ("I cannot get to the next stage") lives exactly in that state. DEPENDS_ON: D5b. Exemplar: `.summaries/0.6/PHASE_C4b.md`.
THE GROUND TRUTH: the human seat may act only when `activePlayerIndex == 0 && !GameTiming::isAutoPlaying(gameSpeed)` (`src/Game.cpp:2148-2153`), and `src/InputHandler.cpp:1610-1611` blocks player actions in AutoPlay and in refresh-rate Gamer, while `src/Game.cpp:2074` auto-advances seats above 0. So in a tournament on AutoPlay the human seat is NPC-driven and the stage controls are unreachable -- the state the operator was in. `GameSpeed` is `{ Fast, Normal, Slow, AutoPlay, Hyper, Gamer }` (`include/Constants.hpp`); `cycleGameSpeed()` is `src/InputHandler.cpp:506-560`. The tournament's own speed (D5b) is the replacement lever.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. never count tests as the gate.
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- NO new `GameSpeed` value, NO new `AppMode`. The main game KEEPS AutoPlay, Hyper and Gamer: this item gates them at the tournament boundary, it does not delete them.
- The main game's speed is RESTORED on exit, byte-identical -- a tournament that leaves the player stuck on Normal is a defect.
- The pure tournament machine is NOT rewritten: the existing stage-advance cases stay green and unedited.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`; the ONLY durable tournament write stays `commitTournamentShoe`.
- WORLD UNITS, never window pixels; the refusal's message resolves BY NAME from `--print-layout` at 1280x720 and 1024x640. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No $HOME guard per test.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (at c815905). The floor COUNTS tests; the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 15
ITEM: D5c
TITLE: AutoPlay, Hyper and Gamer are refused inside a tournament, and the main speed is restored on exit
GOAL: Entering a tournament must not leave the player on a speed where the human seat is NPC-driven and the stage controls are unreachable. Refuse AutoPlay, Hyper and Gamer for the duration of a tournament, say so on screen, and restore the player's speed exactly on exit. The main game keeps all three.
SCOPE:
  - src/Game.cpp
  - include/Game.hpp
  - src/InputHandler.cpp
  - src/Tournament.cpp
  - include/Tournament.hpp
  - src/GameRenderer.cpp
  - tests/test_tournament_mode.cpp
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D5c.md
DO_NOT_TOUCH:
  - src/StatsDashboard.cpp
  - src/Replay.cpp
  - src/StrategyTrainer.cpp
  - include/Constants.hpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 3600  # small round: one boundary gate, one message, one restore
READ_BUDGET: include/Tournament.hpp whole (1,143 tok). src/Tournament.cpp whole (709 tok). src/Game.cpp BY RANGE ONLY (27,522): grep -n 'isAutoPlaying|startTournament|finishTournamentShoe' +/-40 x3 ~= 1,350. src/InputHandler.cpp BY RANGE ONLY (20,641): grep -n 'cycleGameSpeed|isAutoPlaying|Tournament' +/-40 x3 ~= 1,350 (: :506-560 :900 :1610). src/GameRenderer.cpp BY RANGE ONLY (28,825): grep -n 'Tournament' +/-30 x2. NEVER open src/GameRenderer.cpp, src/Game.cpp, src/InputHandler.cpp, include/nlohmann/json.hpp (~229,993 tok: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl. Estimated read 5,284 tok.
FIRST_RED_TEST: tests/test_tournament_mode.cpp, red first, tagged `Tournament:noautoplay:`. Headless, seeded: (a) entering a tournament while the main speed is AutoPlay leaves the tournament in a state where the human seat CAN act -- today red, the seat is NPC-driven at `src/Game.cpp:2148-2153`; (b) the same for Hyper and Gamer; (c) pressing the speed key inside a tournament never lands on AutoPlay, Hyper or Gamer; (d) the refusal is visible: a named message resolves BY NAME from `--print-layout` at 1280x720 and 1024x640; (e) on exit the player's speed is EXACTLY what it was, for each of the three; (f) the main game still reaches AutoPlay, Hyper and Gamer outside a tournament -- the gate is a boundary, not a deletion. Print the per-speed state into RESULT_D5c.md.
MILESTONES:
  - 1. Red, printing the per-speed table.
  - 2. RESULT_D5c.md carries a `NO-AUTOPLAY-RULE:` line naming the boundary (file:line), the three refused values, and the restore path.
  - 3. The main game keeps all three speeds: case (f) is green.
  - 4. The pure machine is untouched: the existing stage cases stay green and unedited.
  - 5. The only durable write stays `commitTournamentShoe`; career stats untouched.
  - 6. POSTCHECK 1 greps Game.cpp for `tournamentAllowsAutoPlay`: never in a comment.
OPEN_DECISIONS: Record in RESULT_D5c.md (a) whether entering a tournament CLAMPS the speed to the tournament's own (D5b) or refuses and prompts, (b) whether a tournament STARTED from a lobby keeps a requested speed at all, and (c) whether the refusal is a toast, a HUD line, or a blocking dialog. The operator asked to "disable autoplay in tournaments" and named no UI. OPERATOR DECISION (2026-11-28): Answer 6: IN 0.7. AutoPlay is disabled for tournament play; the tournament's own speed (D5b) replaces it. The regular game keeps autoplay -- the player uses it there.
POSTCHECK:
  # RED TODAY: grep -n tournamentAllowsAutoPlay src/Game.cpp is empty
  - bash -c 'grep -q tournamentAllowsAutoPlay src/Game.cpp && echo "the tournament speed gate is a named, testable predicate"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Tournament:noautoplay:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the no-autoplay cases are GREEN, not merely registered"'
  # RED TODAY: the main game must keep all three speeds; a deletion would pass the gate and break the game
  - bash -c 'grep -q AutoPlay include/Constants.hpp && grep -q Gamer include/Constants.hpp && echo "AutoPlay, Hyper and Gamer still exist for the main game"'
  # RED TODAY: RESULT.md carries no NO-AUTOPLAY-RULE: line
  - bash -c 'grep -q "^NO-AUTOPLAY-RULE:" RESULT.md && echo "the boundary and the restore path are on the record"'
  # FLOOR, not the gate: it counts tests, green at baseline (trap 32). Floor measured at c815905, never by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the per-speed table, and are green; a tournament never runs on AutoPlay, Hyper or Gamer; the human seat can act at the boundary; the refusal is on screen by name; the player's speed is restored exactly on exit; the main game keeps all three; the pure machine is untouched; suite >= floor. Write the report at `.summaries/0.7/RESULT_D5c.md`; the harness folds it into root RESULT.md. Do NOT rewrite root RESULT.md.
COMMIT: fix(D5c): tournaments refuse AutoPlay, Hyper and Gamer
DRIVER: verify
```
