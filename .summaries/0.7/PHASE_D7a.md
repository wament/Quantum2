# PHASE D7a -- Replay: animate exactly ONE card per step (critiques.md:18)

PHASE: D7a. GOAL: at any step, exactly the newly revealed card animates. Cards already on the table stay still. DEPENDS_ON: none (C3b landed the stepped clock; this is the residual). Exemplar: `.summaries/0.6/PHASE_C3b.md`.
THE GROUND TRUTH: C3b made the tween age a function of the stepped replay position -- `src/ReplayView.cpp:216` `tween.elapsed = replay.animAgeForDealer(i)` and `:259` `= replay.animAgeForPlayer(h, c)`, over the pure helper `animAge(dealOrdinal, cardsShown, secondsSinceStep, stagger, duration)` at `include/Replay.hpp:130-135`, which computes `behind = cardsShown - 1 - dealOrdinal`. The residual defect the operator reports: cards that are NOT the one just dealt animate again -- sometimes all of them, sometimes the last hand plus the dealer's. That is the signature of an age that is non-zero for every card behind the cursor after a step, so a step re-animates the visible set instead of exactly one card. Acceptance is per-card: at a given step, EXACTLY the newly revealed card has an age inside the animating range, and every older card has an age >= duration (finished).
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. never count tests as the gate.
- Point-in-time claims: `git cat-file -e <sha>:<path>`, never `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: `ReplayStep::Type`'s values and the `Replay` public surface are append-only; `AppMode`'s last value keys the renderer's dispatch.
- ONE ENGINE, ONE RNG: the age stays a function of the STEPPED position, never of wall-clock time -- that is C3b's rule and it must not regress. A replay makes NO profile write: the ONE predicate is `persistsProgress()`.
- WORLD UNITS, never window pixels. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No $HOME guard per test.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (at c815905). The floor is the harness's, not the coder's; it COUNTS tests, the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 21
ITEM: D7a
TITLE: Replay -- animate EXACTLY one card per step; older cards stay still
GOAL: At any replay step, exactly the newly revealed card animates. Every card already on the table is finished and must not move again. Today the operator sees all cards animate, or the last hand plus the dealer's. Fix the age so one step means one card, and keep the age a function of the STEPPED position, never of wall-clock time.
SCOPE:
  - include/Replay.hpp
  - src/Replay.cpp
  - src/ReplayView.cpp
  - tests/test_deal_timing.cpp
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D7a.md
DO_NOT_TOUCH:
  - src/GameRenderer.cpp
  - src/Game.cpp
  - src/StatsDashboard.cpp
  - src/StrategyTrainer.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 3600  # medium round: pure helper + view + test
READ_BUDGET: include/Replay.hpp RANGE (4,206 tok): grep -n 'animAge|cardsShown|dealOrdinal|revealAt|skip' +/-30 x3 ~= 1,300 (: :130-135). src/Replay.cpp RANGE (11,141 tok): grep -n 'animAge|cardsShown|revealAt|skipHand|skipRound' +/-40 x3 ~= 1,500 (: :690-800 :960-1110). src/ReplayView.cpp RANGE (8,299 tok): grep -n 'animAgeForDealer|animAgeForPlayer|tween.elapsed' +/-35 x2 ~= 900. tests/test_deal_timing.cpp RANGE (9,811 tok): grep -n 'TEST_CASE' +/-25 x2 ~= 1,300 (: :599 :622 :645 -- C3b's stepped cases). NEVER open src/GameRenderer.cpp (28,825), src/Game.cpp (27,522), src/InputHandler.cpp (24,657), include/nlohmann/json.hpp (~229,993 tok -- BIGGER THAN THE CODER'S WHOLE WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl Estimated read 5,000 tok.
FIRST_RED_TEST: tests/test_deal_timing.cpp, red first, tagged `Replay:one-card:`. Drive a seeded recorded shoe through EVERY step, headlessly, and at each step assert: (a) the number of cards whose age is inside the animating range (0 <= age < duration) is EXACTLY 1 -- today more than one card qualifies, which is the defect; (b) every card with a deal ordinal below the newly revealed one has age >= duration, i.e. finished; (c) every card not yet revealed has no age at all; (d) the age depends only on the stepped position: step to the same index by two different routes (advance one at a time, and jump) and assert the per-card ages are identical. Print, for the first failing step, the ordinal, cardsShown, and the age of every card into RESULT_D7a.md.
MILESTONES:
  - 1. The test is red and prints the per-card ages at the first failing step.
  - 2. RESULT_D7a.md carries an `ANIM-AGE-RULE:` line stating the rule that makes exactly one card animate, with its file:line.
  - 3. C3b's rule survives: the age is a function of the stepped position, never of wall-clock time -- assert it in (d).
  - 4. The public surface is APPENDED to, never reordered: `animAgeForDealer` / `animAgeForPlayer` keep their signatures.
  - 5. A replay makes NO profile write, via the ONE predicate `persistsProgress()`.
  - 6. POSTCHECK 1 greps Replay.hpp for `animatingCardOrdinal`: do not write that token in a comment there.
OPEN_DECISIONS: Record in RESULT_D7a.md (a) what animates on a step that reveals NO card (a round boundary, a settlement step), and (b) what animates after a jump/skip lands mid-hand -- the operator asked for one card per step; a step with no new card needs a stated answer. OPERATOR DECISION (2026-11-28): D7a-1 = (a) on a step that reveals no card, NO card animates -- every card stays finished (chip/stack movement may animate). D7a-2 = (a) after a jump, only the LAST card the jump revealed animates.
POSTCHECK:
  # RED TODAY: grep -n animatingCardOrdinal include/Replay.hpp is empty
  - bash -c 'grep -q animatingCardOrdinal include/Replay.hpp && echo "the single animating card is a named, testable accessor"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Replay:one-card:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the one-card-per-step cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Replay:one-card:" tests/test_deal_timing.cpp && echo "the cases are tagged and named"'
  # RED TODAY: RESULT.md carries no ANIM-AGE-RULE: line
  - bash -c 'grep -q "^ANIM-AGE-RULE:" RESULT.md && echo "the age rule is on the record"'
  # FLOOR, not the gate: it counts tests, green at baseline (trap 32). Floor measured at c815905, never by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the per-card ages, and are green; at every step exactly one card animates; older cards are finished; un-revealed cards have no age; the age is position-derived and route-independent; the public surface is appended, not reordered; suite >= floor. Write the report at `.summaries/0.7/RESULT_D7a.md`; the harness folds it into root RESULT.md before the postchecks. Do NOT rewrite root RESULT.md.
COMMIT: fix(D7a): replay animates exactly one card per step
DRIVER: verify

```

