# PHASE C4a -- COUNTING-DRILL AVAILABILITY INVESTIGATION (critiques.MD:10)

PHASE: C4a. GOAL: find the gate that hides a LANDED feature. DEPENDS_ON: B5b landed and verified green. Exemplar: `.summaries/0.5/PHASE_B4.md`.
THE SUSPECT (do not assume the feature is missing): the drill's scorer is landed -- src/DrillScorer.cpp, include/DrillScorer.hpp, tests/test_practice_drill.cpp all exist. The Practice screen still draws the B5a stub line "The Counting drill arrives in B5b" and RETURNS before dealing: src/StrategyTrainer.cpp:279-284, string at include/PracticeChooser.hpp:171. A gate that hides a landed feature is the bug.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. Never count tests as the gate.
- Point-in-time claims are `git cat-file -e <sha>:<path>`, NEVER `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4. Coder window 131,072 tok (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: practice::Branch's last value is `BasicStrategy` (include/PracticeChooser.hpp:24-26); the Counting branch keeps its numeric position.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`. A session that must not touch the profile uses the ONE predicate `persistsProgress()`.
- WORLD UNITS, never window pixels. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No per-test $HOME guard.
- A POSTCHECK that greps a file for a token: that token must NOT be written in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 608` (measured by the harness at af48711). The floor is the harness's, NOT a number the coder writes -- a coder that picks its own floor has no floor. The floor COUNTS tests; the `-R "<tag>"` check is what RUNS them (trap 32).

```step0
ORDER: 10
ITEM: C4a
TITLE: COUNTING-DRILL AVAILABILITY INVESTIGATION -- the drill says "arrives with b5b", and b5b is landed
GOAL: Reproduce the operator's dead end: choose the Counting branch and show what the screen does. Name the gate that hides the drill. B5b is landed and green, so the feature is NOT missing -- the stub branch that prints the arrival line and returns is the suspect. Remove the gate, wire the landed scorer in, and prove the drill is reachable.
SCOPE:
  - src/StrategyTrainer.cpp
  - include/StrategyTrainer.hpp
  - include/PracticeChooser.hpp
  - include/DrillScorer.hpp
  - src/DrillScorer.cpp
  - tests/test_practice_chooser.cpp
  - tests/test_practice_drill.cpp
  - CMakeLists.txt
  - .summaries/0.6/RESULT_C4a.md
DO_NOT_TOUCH:
  - src/GameRenderer.cpp
  - src/InputHandler.cpp
  - src/StatsDashboard.cpp
  - include/Game.hpp
  - src/PlayerProfile.cpp
  - include/Serialization.hpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.5/NEXT_STEPS.md
  - .summaries/0.5/LEDGER.md
TIMEOUT: 4200  # investigation round
READ_BUDGET: include/PracticeChooser.hpp whole (1,942 tok) -- Branch :24, rows() :54-58, labelFor :136, countingArrivesInB5bLine :171. include/StrategyTrainer.hpp whole (2,576). src/StrategyTrainer.cpp BY RANGE ONLY (file 6,109 tok): grep -n 'Branch::Counting|countingArrivesInB5bLine|DrillScorer' then +/-40 (anchor :279-284) ~= 400 tok. include/DrillScorer.hpp whole (2,135) -- the landed drill's API. src/DrillScorer.cpp BY RANGE ONLY (file 1,793 tok): grep -n 'dealCard|CountScale' then +/-30, twice ~= 500 tok. tests/test_practice_chooser.cpp BY RANGE ONLY (file 6,200 tok): grep -n 'countingArrivesInB5bLine|Branch::Counting' then +/-30 (anchors :165 :282) ~= 500 tok. tests/test_practice_drill.cpp BY RANGE ONLY (file 5,817 tok): grep -n 'TEST' then +/-25, twice ~= 800 tok. NEVER open src/GameRenderer.cpp (27,599), src/InputHandler.cpp (17,697), include/Game.hpp (16,703), include/nlohmann/json.hpp (230,000 tok -- LARGER THAN THE CODER'S WHOLE 131,072-tok WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md. Estimated read 13,154 tok.
FIRST_RED_TEST: tests/test_practice_chooser.cpp, red first, tagged `Practice:available:`. Drive the chooser headlessly: select Branch::Counting and a CountScale, and assert the drill DEALS -- the scorer's shoe advances, a card count is reported, and the screen's row set contains no "arrives in B5b" string. PRINT into .summaries/0.6/RESULT_C4a.md the exact code path taken (the branch, the line that returned) so the gate is named by evidence, not by guess. Assert the existing B5a guarantee still holds: choosing Counting leaves the TRAINER's deck empty (test_practice_chooser.cpp:282's contract) -- the drill owns its own shoe.
MILESTONES:
  - 1. The test is red and prints the gate: the file:line that returns before dealing.
  - 2. .summaries/0.6/RESULT_C4a.md carries a GATE: line naming that line and saying plainly that the feature is landed and the gate is the stub.
  - 3. The stub branch is replaced by the landed DrillScorer -- no new drill engine, no re-implementation.
  - 4. The arrival string is gone from the screen; the B5a deck-isolation contract is asserted, not deleted.
  - 5. The drill's session does not write the profile: persistsProgress() is the ONE predicate.
  - 6. POSTCHECK 2 greps StrategyTrainer.cpp for `DrillScorer`: do not write that token in a comment there.
OPEN_DECISIONS: Record in .summaries/0.6/RESULT_C4a.md which of the three sub-drills (running count / true count / bet-to-edge) is reachable first and whether the CountScale picker (Reko vs Hi-Lo, PracticeChooser.hpp:28) is shown at selection time -- the operator asked only that the drill be reachable.
POSTCHECK:
  # RED TODAY: StrategyTrainer.cpp:279-284 returns after drawing the arrival line, so the drill is unreachable
  - bash -c '! grep -q countingArrivesInB5bLine src/StrategyTrainer.cpp && echo "the stub gate is gone from the screen path"'
  # RED TODAY: the Practice screen path never touches the landed scorer
  - bash -c 'grep -q DrillScorer src/StrategyTrainer.cpp && echo "the screen drives the landed drill, not a stub"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Practice:available:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "reachability cases GREEN, not merely registered"'
  # RED TODAY: RESULT.md carries no GATE: line
  - bash -c 'grep -q "^GATE:" RESULT.md && echo "the gate is named on the record with its file:line"'
  # FLOOR, NOT THE FEATURE GATE: this counts tests and is green at baseline by design; the feature gate is the `-R "<tag>"` check above, which RUNS the cases (trap 32). The floor is the harness's, measured at af48711, never written by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 608 at af48711)"; test "$n" -ge 608'
DONE_WHEN: The tagged cases went red first, printed the gate, and are green; .summaries/0.6/RESULT_C4a.md carries a GATE: line naming the file:line that hid a landed feature; the Counting branch deals through the landed DrillScorer; the arrival string is gone from the screen path; the B5a deck-isolation contract still passes; the drill session leaves the profile byte-identical via persistsProgress(); suite >= baseline. Proof in .summaries/0.6/RESULT_C4a.md -- run no harness command. Write the report at `.summaries/0.6/RESULT_C4a.md` -- the harness folds that file into the repo-root RESULT.md after the leg and BEFORE the postchecks, so every POSTCHECK grepping root RESULT.md for this item's token sees it. Do NOT rewrite the repo-root RESULT.md: it is one shared file, and a round that rewrites it can erase its predecessors' reports (on this slate C4a's round destroyed C2a's and C3b's).
COMMIT: fix(C4a): counting drill reachable -- remove the B5a stub gate, wire the landed DrillScorer
DRIVER: verify
```