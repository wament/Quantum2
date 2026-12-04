# PHASE C4b -- Tournament stage progression (critiques.MD:3)

PHASE: C4b. GOAL: stages advance when a stage ends, and the operator can start the next one. DEPENDS_ON: none. Exemplar: `.summaries/0.5/PHASE_B4.md`.
THE GROUND TRUTH: the operator played a MANUAL Tournament session on 2026-11-22 08:31-08:34 local and the stages did not advance. The pure state machine is green (tests/test_tournament_mode.cpp:69-78: advanceStage true/true/false). The seam is src/Game.cpp:2244 (`advanceStage()`), :2250 (commitTournamentShoe) and the comment at :2264 ("lets play continue into the new stage rather than being parked at GameOver"). A manual session drives the shoe through the ordinary input path (src/InputHandler.cpp:783), so the stage-end condition is the suspect, not the machine.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. Never count tests as the gate.
- Point-in-time claims are `git cat-file -e <sha>:<path>`, NEVER `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4. Coder window 131,072 tok (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: AppMode's last value keys the dispatch table at src/GameRenderer.cpp:82-145; MenuOption's last value keys :1765-1841.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`. A tournament run's ONLY durable write is sessionLifecycle_.commitTournamentShoe -- career stats stay untouched; do not widen the write.
- WORLD UNITS, never window pixels. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No per-test $HOME guard.
- A POSTCHECK that greps a file for a token: that token must NOT be written in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 608` (measured by the harness at af48711). The floor is the harness's, NOT a number the coder writes -- a coder that picks its own floor has no floor. The floor COUNTS tests; the `-R "<tag>"` check is what RUNS them (trap 32).

```step0
ORDER: 11
ITEM: C4b
TITLE: Tournament stage progression -- a finished stage must start the next one
GOAL: Reproduce a manual tournament session headlessly and find why the stage did not advance. Fix the seam so that when a stage's shoe ends, the next stage begins (min bet escalates, stage label moves) and the operator can see and use the control that starts it. The final stage ends the tournament with the leaderboard.
SCOPE:
  - src/Game.cpp
  - include/Game.hpp
  - src/Tournament.cpp
  - include/Tournament.hpp
  - src/SessionLifecycle.cpp
  - src/InputHandler.cpp
  - src/GameRenderer.cpp
  - tests/test_tournament_mode.cpp
  - tests/test_session_lifecycle.cpp
  - CMakeLists.txt
  - .summaries/0.6/RESULT_C4b.md
DO_NOT_TOUCH:
  - src/StatsDashboard.cpp
  - include/StatsDashboard.hpp
  - src/ShoeShare.cpp
  - src/Replay.cpp
  - src/PlayerProfile.cpp
  - include/Serialization.hpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.5/NEXT_STEPS.md
  - .summaries/0.5/LEDGER.md
TIMEOUT: 5400  # large round: session seam + input + label
READ_BUDGET: include/Tournament.hpp whole (1,143 tok) -- Config defaults, advanceStage :58. src/Tournament.cpp whole (709). src/Game.cpp BY RANGE ONLY (file 26,752 tok): grep -n 'advanceStage|commitTournamentShoe|startTournamentSession|GameOver' then +/-40 (anchors :2244 :2250 :2264) ~= 1,200 tok. include/Game.hpp BY RANGE ONLY (file 16,703 tok): grep -n 'startTournamentSession|tournament' then +/-25, twice ~= 700 tok. src/SessionLifecycle.cpp BY RANGE ONLY (file 7,596 tok): grep -n 'commitTournamentShoe' then +/-40 ~= 400 tok. src/InputHandler.cpp BY RANGE ONLY (file 17,697 tok): grep -n 'processTournamentEvents' then +/-50 (anchors :557 :740 :781) ~= 900 tok. src/GameRenderer.cpp BY RANGE ONLY (file 27,599 tok): grep -n 'Tournament' then +/-30, twice ~= 700 tok. tests/test_tournament_mode.cpp whole (6,571). tests/test_session_lifecycle.cpp BY RANGE ONLY: grep -n 'Tournament' then +/-30 ~= 400 tok. NEVER open src/Game.cpp whole, src/InputHandler.cpp whole, src/GameRenderer.cpp whole, include/nlohmann/json.hpp (230,000 tok -- LARGER THAN THE CODER'S WHOLE 131,072-tok WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md. Estimated read 18,867 tok.
FIRST_RED_TEST: tests/test_tournament_mode.cpp, red first, tagged `Tournament:stage:`. Drive a headless tournament (Game(true), seeded) through stage 1 to its shoe end and assert: currentStage() becomes 2, minBetForStage(2) is in force for the next hand, the stage label on screen reads the new stage, and play is NOT parked at GameOver. Print into .summaries/0.6/RESULT_C4b.md the condition that ended (or failed to end) the stage. Assert the last stage ends the tournament (advanceStage false -> leaderboard) and that exactly one shoe record per stage lands in the tournament history, career stats unmoved.
MILESTONES:
  - 1. The test is red and prints the stage-end condition that did not fire.
  - 2. .summaries/0.6/RESULT_C4b.md carries a STAGE-GATE: line naming the condition (shoe-end detection, GameOver parking, or the missing control) with its file:line.
  - 3. The pure machine is NOT rewritten -- tests/test_tournament_mode.cpp:69-78 stays green and unedited.
  - 4. The on-screen control that starts the next stage is discoverable: its label resolves by name from --print-layout.
  - 5. The only durable write stays commitTournamentShoe -- one record per stage, career stats untouched.
  - 6. POSTCHECK 3 greps Game.cpp for `startNextTournamentStage`: do not write that token in a comment there.
OPEN_DECISIONS: Record in .summaries/0.6/RESULT_C4b.md whether the next stage starts automatically at the shoe end or requires the operator to press a key (the operator asked "How do we start the next stage of the tournament?", which suggests a visible control is missing). Record the key chosen.
POSTCHECK:
  # RED TODAY: no test drives a headless tournament to a stage boundary and asserts stage 2
  - bash -c 'grep -q "Tournament:stage:" tests/test_tournament_mode.cpp && echo "the stage-advance cases are tagged and named"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Tournament:stage:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the stage-advance cases are GREEN, not merely registered"'
  # RED TODAY: Game.cpp has no named next-stage entry point (grep -n startNextTournamentStage src/Game.cpp is empty)
  - bash -c 'grep -q startNextTournamentStage src/Game.cpp && echo "the stage seam is a named, testable entry point"'
  # RED TODAY: RESULT.md carries no STAGE-GATE: line
  - bash -c 'grep -q "^STAGE-GATE:" RESULT.md && echo "the reason the stages did not advance is on the record"'
  # FLOOR, NOT THE FEATURE GATE: this counts tests and is green at baseline by design; the feature gate is the `-R "<tag>"` check above, which RUNS the cases (trap 32). The floor is the harness's, measured at af48711, never written by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 608 at af48711)"; test "$n" -ge 608'
DONE_WHEN: The tagged cases went red first, printed the failing condition, and are green; a seeded headless tournament reaches stage 2 with the escalated minimum bet and is not parked at GameOver; the final stage ends the run with the leaderboard; one shoe record per stage in tournament history with career stats unmoved; the pure machine's existing cases untouched; suite >= baseline. Proof in .summaries/0.6/RESULT_C4b.md -- run no harness command. Write the report at `.summaries/0.6/RESULT_C4b.md` -- the harness folds that file into the repo-root RESULT.md after the leg and BEFORE the postchecks, so every POSTCHECK grepping root RESULT.md for this item's token sees it. Do NOT rewrite the repo-root RESULT.md: it is one shared file, and a round that rewrites it can erase its predecessors' reports (on this slate C4a's round destroyed C2a's and C3b's).
COMMIT: fix(C4b): tournament stages advance at the shoe end, with a discoverable next-stage control
DRIVER: verify
```