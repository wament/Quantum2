# PHASE D3b -- Leak report: which sessions are allowed to write a leak row (critiques.md:10)

PHASE: D3b. GOAL: prove, with tests, that the leak ledger contains ONLY the human's Regular-play decisions -- no Daily, no Tournament, no practice-tool/drill hands, no NPC hands -- and name every writer into the record the ledger reads. DEPENDS_ON: D3a (its reconstruction fix). Exemplar: `.summaries/0.6/PHASE_C1b.md`.
THE GROUND TRUTH: the leak ledger's input is `shoesForSource(progress_, progressSource_)` (`src/StatsDashboard.cpp:79-91`, used `:254`), which returns the career, daily or tournament vector. `leakDeviationsFromShoes` skips `mode != Regular` (`:533`), continuations (`:535`) and `playerIndex != 0` (`:551`), so Daily, Tournament and NPC hands are excluded BY STRUCTURE today. What is NOT established is which sessions WRITE into the career vector at all: the Strategy Trainer's drill (`src/StrategyTrainer.cpp:229-260`, `src/DrillScorer.cpp`), the Decision Fork, a shoe-code guest session, a replay, and a Simulation Lab run. `persistsProgress()` is the ONE predicate that decides a profile write, and `SessionLifecycle` owns the commits. This item is an AUDIT with tests: enumerate every writer, prove headlessly which of them land rows in the ledger, and if a writer must be gated, record the fix as its OWN item rather than widening this one.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. never count tests as the gate.
- Point-in-time claims: `git cat-file -e <sha>:<path>`, never `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: `ShoeMode`'s last value is the append point; `Tab`'s last value is `Leaks` (`include/StatsDashboard.hpp:59-66`). No new tab, no new mode.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`; the ONE predicate `persistsProgress()` decides profile writes -- do not add a second "should this save?" test.
- WORLD UNITS, never window pixels. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No $HOME guard per test.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (at c815905). The floor is the harness's, not the coder's; it COUNTS tests, the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 9
ITEM: D3b
TITLE: Leak report -- prove which sessions may write a leak row, and enumerate every writer
GOAL: Prove with tests that the leak ledger contains ONLY the human's Regular-play decisions: no Daily, no Tournament, no practice-tool/drill hands, no NPC hands, no replay, no fork. Enumerate every writer into the record the ledger reads and mark each EXCLUDED, INCLUDED, or UNGATED. Add proof, not a second filter: the structural exclusions that exist today stay where they are.
SCOPE:
  - src/StatsDashboard.cpp
  - include/StatsDashboard.hpp
  - src/SessionLifecycle.cpp
  - include/SessionLifecycle.hpp
  - src/PlayerProfile.cpp
  - tests/test_leak_report.cpp
  - tests/test_session_lifecycle.cpp
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D3b.md
DO_NOT_TOUCH:
  - src/GameRenderer.cpp
  - src/Game.cpp
  - src/InputHandler.cpp
  - src/StrategyTrainer.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 3600  # audit round with tests
READ_BUDGET: include/SessionLifecycle.hpp whole (1,426 tok). src/StatsDashboard.cpp RANGE (20,046 tok): grep -n 'shoesForSource|leakDeviationsFromShoes|setLeakData|progressSource' +/-40 x3 ~= 1,200. include/StatsDashboard.hpp RANGE (6,041 tok): grep -n 'leakDeviationsFromShoes|setLeakData|ProgressData' +/-25 x2. src/SessionLifecycle.cpp RANGE (7,596 tok): grep -n 'commit|persistsProgress|ShoeMode' +/-35 x3. src/PlayerProfile.cpp RANGE (4,776 tok): grep -n 'persistsProgress|LongHistory|ShoeMode' +/-30 x2. tests/test_leak_report.cpp RANGE (8,132 tok): grep -n 'TEST_CASE' +/-20 x2. tests/test_session_lifecycle.cpp RANGE (2,682 tok): grep -n 'TEST_CASE' +/-15 x2. NEVER open src/GameRenderer.cpp (28,825), src/Game.cpp (27,522), src/InputHandler.cpp (20,641), include/nlohmann/json.hpp (~229,993 tok -- BIGGER THAN THE CODER'S WHOLE WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl Estimated read 6,112 tok.
FIRST_RED_TEST: tests/test_leak_report.cpp, red first, tagged `Leaks:source:`. Headless and seeded, with the profile redirected through the ONE predicate `persistsProgress()`: run one Regular shoe, one Daily shoe, one Tournament shoe, one Strategy-Trainer drill session, one Decision-Fork session, one shoe-code guest session and one replay, each through its real session path. Then read the leak ledger and assert rows exist ONLY for the Regular human hands. Assert NPC hands never appear: a 5-seat Regular shoe where seats 1-4 deviate and seat 0 does not must yield ZERO rows. Print, per session, the count of shoes written into the career vector and the count of leak rows produced, into RESULT_D3b.md.
MILESTONES:
  - 1. The test is red and prints the per-session table.
  - 2. RESULT_D3b.md carries a `WRITERS:` line: every writer into the record the ledger reads, each marked EXCLUDED / INCLUDED / UNGATED.
  - 3. Any writer found UNGATED is recorded as its OWN item in OPEN_DECISIONS -- do not widen this item to fix it.
  - 4. The structural exclusions (mode, continuation, playerIndex) stay exactly where they are: this item adds proof, not a second filter.
  - 5. POSTCHECK 1 greps StatsDashboard.cpp for `leakSourceExcluded`: do not write that token in a comment there.
OPEN_DECISIONS: Record in RESULT_D3b.md which sessions the operator should be able to see leaks from. The Progress tab's source picker offers Career / Daily / Tournament, while leaks are Regular-only today -- say whether that is the intent, and name the ungated writers as follow-up items. OPERATOR DECISION (2026-11-28): D3b-1 = (a) leak rows come from Regular career play ONLY. A drill deviation is a lesson, not a leak. Prove headlessly that Daily, Tournament, the drill, the Decision Fork, a shoe-code guest, a replay and a Lab run write no leak rows, and that NPC seats never appear.
POSTCHECK:
  # RED TODAY: grep -n leakSourceExcluded src/StatsDashboard.cpp is empty
  - bash -c 'grep -q leakSourceExcluded src/StatsDashboard.cpp && echo "the source exclusion is a named, testable predicate"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Leaks:source:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the source-exclusion cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Leaks:source:" tests/test_leak_report.cpp && echo "the cases are tagged and named"'
  # RED TODAY: RESULT.md carries no WRITERS: line
  - bash -c 'grep -q "^WRITERS:" RESULT.md && echo "every writer into the record is enumerated on the record"'
  # FLOOR, not the gate: it counts tests, green at baseline (trap 32). Floor measured at c815905, never by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the per-session table, and are green; rows appear only for Regular human hands; the NPC shoe yields zero rows; the `WRITERS:` list enumerates every writer with its verdict; no ungated writer was silently fixed here; suite >= floor. Write the report at `.summaries/0.7/RESULT_D3b.md`; the harness folds it into root RESULT.md before the postchecks. Do NOT rewrite root RESULT.md.
COMMIT: test(D3b): leak ledger proven Regular-human-only; every writer enumerated
DRIVER: verify

```

