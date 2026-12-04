# PHASE D3c -- leak rows never flag a forced action, and never accuse a split hand (answer D3a-1)

PHASE: D3c. GOAL: a leak row must never accuse the player of an action they were FORCED into, and must never accuse a post-split hand of the split. DEPENDS_ON: D3d (the `isSplit` / `forcedAction` signal). Exemplar: `.summaries/0.6/PHASE_C1b.md`.
THE GROUND TRUTH: `leakDeviationsFromShoes` (`src/StatsDashboard.cpp:523-624`) emits a row for every recorded deviation, and `formatLeakRows` (`:672-690`) renders it as `"<situation>   you <actionTaken>, <correctAction> was right   <dollars> at $ <stake>"` (`:679-682`), plus `" N plays"` when `plays > 1` -- so the operator's example prints as `15 vs 2   you split, stood was right   -$50 at $100`: two action words in one clause, over the POST-SPLIT pair, phrased as an accusation. The forced cases are real and unscored: an ace split that receives a ten is FORCED to stand (`include/Hand.hpp:22,24`, member `:72`), and standing on 21 is not a leak. D3d's `isSplit` / `forcedAction` is the signal this item reads -- it is the reason D3d runs first.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. never count tests as the gate.
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: `Tab`'s last value is `Leaks` (`include/StatsDashboard.hpp:59-66`) -- append only, no new tab, no new row field.
- READ the signal, do NOT redefine it: `include/GameRecord.hpp` is D3d's. If the signal is missing a cause this item needs, record it in OPEN_DECISIONS -- do not widen D3d from here.
- The chart is NOT negotiable: `BasicStrategy::getRecommendedAction` stays byte-identical. A row the chart says is correct is CORRECT; if it reads wrong, that is WORDING and goes to OPEN_DECISIONS.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`; `persistsProgress()` is the ONE write predicate.
- WORLD UNITS, never window pixels. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No $HOME guard per test.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (at c815905). The floor COUNTS tests; the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 11
ITEM: D3c
TITLE: Leak rows never flag a forced action, and never accuse a split hand
GOAL: Zero leak rows for an action the player was FORCED into, and zero rows that attribute a split to a post-split hand. A leak row must describe a choice the player actually had. Print every produced row verbatim so the round can see what the ledger says, and do NOT bend the chart to make a row read nicer.
SCOPE:
  - src/StatsDashboard.cpp
  - include/StatsDashboard.hpp
  - tests/test_leak_report.cpp
  - tests/fixtures/leak_forced.json
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D3c.md
DO_NOT_TOUCH:
  - include/GameRecord.hpp
  - src/GameRenderer.cpp
  - src/Game.cpp
  - src/InputHandler.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 3600  # medium round: one filter over a landed signal
READ_BUDGET: src/StatsDashboard.cpp BY RANGE ONLY (28,055): grep -n 'leakDeviationsFromShoes|formatLeakRows|forcedAction|isSplit|appendSituationLabel' +/-45 x3 ~= 1,350. include/StatsDashboard.hpp BY RANGE ONLY (8,200): grep -n 'leakDeviationsFromShoes|setLeakData|Tab' +/-25 x2 ~= 600 (: :59-66). include/GameRecord.hpp BY RANGE ONLY (5,399): grep -n 'DeviationRecord' +/-20 once ~= 300 (READ ONLY -- D3d owns this file). include/Hand.hpp BY RANGE ONLY (670): grep -n 'splitAce' +/-20 x2 ~= 400. tests/test_leak_report.cpp BY RANGE ONLY (19,791): grep -n 'TEST_CASE' +/-20 x2. NEVER open src/GameRenderer.cpp (28,825), src/Game.cpp (27,522), src/InputHandler.cpp (20,641), include/nlohmann/json.hpp (~229,993 tok: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl. Estimated read 3,142 tok.
FIRST_RED_TEST: tests/test_leak_report.cpp, red first, tagged `Leaks:forced:`. Seeded, headless, through `leakDeviationsFromShoes` -> `leakReportFor` -> `formatLeakRows`: (a) a shoe with SPLIT ACES each receiving a ten produces ZERO rows for the forced stands -- today red, the ledger has no idea a stand was forced; (b) a seeded 7,7 vs 2 split whose FIRST hand stands on 15 produces no row accusing that stand; (c) every produced row's `actionTaken` is an action the player COULD have chosen -- assert no row's action is a forced one; (d) no row's situation is the post-split pair while its action is the split; (e) a genuine, unforced deviation STILL produces exactly one row -- the filter must not silence the ledger. Print every produced row verbatim into RESULT_D3c.md, before and after.
MILESTONES:
  - 1. Red, printing the rows that accuse a forced stand.
  - 2. RESULT_D3c.md carries a `FORCED-RULES:` line: every rule applied, each naming the signal field it reads (file:line).
  - 3. The ledger is NOT silenced: case (e) proves a real leak still books.
  - 4. `BasicStrategy` is untouched, and `include/GameRecord.hpp` is untouched.
  - 5. The reproducing shoe is checked in as `tests/fixtures/leak_forced.json`, not paraphrased.
  - 6. POSTCHECK 1 greps StatsDashboard.cpp for `forcedActionSkipped`: never in a comment.
OPEN_DECISIONS: Record in RESULT_D3c.md (a) the WORDING of a row that is correct-by-chart but reads as an accusation (the operator's 9,9 vs 2 and soft 19 vs 6 -- both the chart's answer), and (b) any cause of a forced action D3d's signal cannot express -- name it as a follow-up item, do not widen D3d. OPERATOR DECISION (2026-11-28): Answer 4: the row must show PROVENANCE -- the split pair BEFORE the total it became, e.g. 'split 7,7 -> hand 1: 15 vs 2, stood'. A split ace that received a ten is 'split A,A -> 21, stand (forced)' and is NEVER a leak. A split hand renders as a PARENT line plus child lines: formatLeakRows is one clause today (src/StatsDashboard.cpp:679-682), so this is a formatting change the leak panel and tools/visual_check/check_leak_legibility.py both read.
POSTCHECK:
  # RED TODAY: grep -n forcedActionSkipped src/StatsDashboard.cpp is empty
  - bash -c 'grep -q forcedActionSkipped src/StatsDashboard.cpp && echo "the forced-action filter is a named, testable rule"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Leaks:forced:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the forced-action cases are GREEN, not merely registered"'
  # RED TODAY: no fixture for the forced shoe
  - bash -c 'test -f tests/fixtures/leak_forced.json && echo "the forced shoe is checked in"'
  # RED TODAY: RESULT.md carries no FORCED-RULES: line
  - bash -c 'grep -q "^FORCED-RULES:" RESULT.md && echo "every rule and the signal it reads is on the record"'
  # FLOOR, not the gate: it counts tests, green at baseline (trap 32). Floor measured at c815905, never by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the accusing rows verbatim, and are green; zero rows for forced stands; no row attributes a split to a post-split hand; a genuine unforced leak still books; the chart and the schema are untouched; the fixture is checked in; suite >= floor. Write the report at `.summaries/0.7/RESULT_D3c.md`; the harness folds it into root RESULT.md. Do NOT rewrite root RESULT.md.
COMMIT: fix(D3c): leak rows never flag a forced action
DRIVER: verify

```
