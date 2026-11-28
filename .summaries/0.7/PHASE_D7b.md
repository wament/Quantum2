# PHASE D7b -- Replay: analysis that matches the hand on screen (critiques.md:18)

PHASE: D7b. GOAL: the replay's analysis panel describes the hand the operator is LOOKING at, not the end of the shoe. DEPENDS_ON: D7a. Exemplar: `.summaries/0.6/PHASE_C3b.md`.
THE GROUND TRUTH: C3b landed the stepped cursor -- `revealAt` / `cardsShown` on `Replay` (`include/Replay.hpp`), consumed by `src/ReplayView.cpp` for the table. The analysis side was NOT stepped: the operator reports the analysis "shows the last hand, not the current one", the signature of an analysis view that reads the record's TAIL (the last hand of the shoe) instead of the hand under the cursor. The analysis panel lives in `src/ReplayView.cpp` (its analysis tab) and the deviation rows come from the same `DeviationRecord` list the Leak tab reads -- which D3a is fixing. So this item must key the analysis to the cursor and must NOT duplicate the leak reconstruction: it consumes it.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. Never count tests as the gate.
- Point-in-time claims are `git cat-file -e <sha>:<path>`, NEVER `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4; coder window 131,072 tok (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: `ReplayStep::Type`'s values and the `Replay` public surface are append-only.
- ONE ENGINE, ONE RNG: the analysis reads the SAME stepped cursor the table draws from -- ONE cursor, not a second index. A replay makes NO profile write: the ONE predicate is `persistsProgress()`.
- WORLD UNITS, never window pixels; the analysis panel's labels resolve by name from `--print-layout` at 1280x720 and 1024x640. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/.
- A POSTCHECK that greps a file for a token: that token must NOT be written in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (measured at c815905, 2026-11-28). The floor is the harness's, not the coder's; it COUNTS tests, the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 13
ITEM: D7b
TITLE: Replay -- "H" walks player by player; "R" lands at a round's start, not its end
GOAL: Make the skip keys step the way the operator described. "H" on a fresh round skips the initial deal and stops where every player has two cards and the first player has the first action; each further "H" finishes the CURRENT player and stops at the NEXT player. "R" once reaches the end of the current round; "R" again reaches the BEGINNING of the next round, not its end. Reproduce the two reported jumps red first.
SCOPE:
  - src/Replay.cpp
  - include/Replay.hpp
  - src/ReplayView.cpp
  - tests/test_deal_timing.cpp
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D7b.md
DO_NOT_TOUCH:
  - src/GameRenderer.cpp
  - src/Game.cpp
  - src/StatsDashboard.cpp
  - src/StrategyTrainer.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 4200  # medium round: two skip seams + step walk
READ_BUDGET: src/Replay.cpp BY RANGE ONLY (file 11,141 tok): grep -n 'skipHand|skipRound|findHandStartStep|findRoundEndStep|DealerDraw|currentHandIndex' then +/-45, four times ~= 1,800 tok (anchors :696 :731 :761 :989). include/Replay.hpp BY RANGE ONLY (file 4,206 tok): grep -n 'skipHand|skipRound|currentHandIndex|ReplayStep' then +/-30, twice ~= 800 tok (anchors :197 :198). src/ReplayView.cpp BY RANGE ONLY (file 8,299 tok): grep -n 'skipHand|skipRound|Key::H|Key::R' then +/-30, twice ~= 700 tok (anchor :989). tests/test_deal_timing.cpp BY RANGE ONLY (file 9,811 tok): grep -n 'TEST_CASE' then +/-25, twice ~= 1,300 tok (anchors :599 :622 :645). NEVER open src/Replay.cpp whole, src/ReplayView.cpp whole, src/GameRenderer.cpp (28,825), src/Game.cpp (27,522), include/nlohmann/json.hpp (~229,993 tok -- BIGGER THAN THE CODER'S WHOLE WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl. Estimated read 4,600 tok.
FIRST_RED_TEST: tests/test_deal_timing.cpp, red first, tagged `Replay:skip:`. Drive a seeded 3-hand, 3-player round headlessly and assert the LANDINGS, printing the step index, round, hand and acting seat at every stop: (a) from the round's first step, one "H" lands where all three players hold exactly two cards and the first player has the first action -- today `skipHand` jumps to the NEXT hand's start, so the first hand is left mid-deal; (b) each further "H" advances exactly ONE player and stops with the next player acting -- today it jumps hands; (c) "H" past the last player lands on the dealer's first action, not past the settlement; (d) from mid-round, one "R" lands on the round's end step, and a SECOND "R" lands on the FIRST step of the NEXT round (a round start, all hands empty), not on that round's end -- today `skipRound` re-lands on the same end step, so the second press is a no-op; (e) a third "R" reaches the next round's end. Assert every landing is a real step index inside the shoe.
MILESTONES:
  - 1. The test is red and prints the landing table for the reported jumps.
  - 2. RESULT_D7b.md carries a `SKIP-CONTRACT:` line stating, per key, the landing rule, with file:line for each seam.
  - 3. The stepped cursor stays ONE index: no second position variable, no parallel playhead.
  - 4. D7a's rule survives: a skip lands with exactly one card animating, and the age stays position-derived.
  - 5. `stepForward` / `stepBackward` / `goToRound` keep their behaviour -- the skip seams change, the single-step path does not.
  - 6. POSTCHECK 1 greps Replay.cpp for `skipToNextPlayer`: do not write that token in a comment there.
OPEN_DECISIONS: Record in RESULT_D7b.md (a) what "H" does at a round's very end (advance to the next round's start, or to the next round's post-deal action point), and (b) what "R" does at the shoe's end. The operator specified the mid-shoe sequence; the boundaries need a stated answer.
POSTCHECK:
  # RED TODAY: grep -n skipToNextPlayer src/Replay.cpp is empty
  - bash -c 'grep -q skipToNextPlayer src/Replay.cpp && echo "the per-player skip is a named, testable seam"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Replay:skip:" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the skip-landing cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Replay:skip:" tests/test_deal_timing.cpp && echo "the cases are tagged and named"'
  # RED TODAY: RESULT.md carries no SKIP-CONTRACT: line
  - bash -c 'grep -q "^SKIP-CONTRACT:" RESULT.md && echo "the per-key landing rules are on the record"'
  # FLOOR, not the feature gate: it counts tests, green at baseline (trap 32); the gate is the -R check. Floor measured at c815905, never written by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the landing table, and are green; "H" walks post-deal then player by player; "R" once ends the round and twice reaches the NEXT round's start; one cursor; D7a's one-card rule holds; the single-step path is unchanged; suite >= floor. Write the report at `.summaries/0.7/RESULT_D7b.md`; the harness folds it into root RESULT.md before the postchecks. Do NOT rewrite root RESULT.md.
COMMIT: fix(D7b): replay H walks player by player; R lands at the next round's start
```

