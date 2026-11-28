# PHASE D3a -- Leak report: rows that describe an impossible hand (critiques.md:10)

PHASE: D3a. GOAL: reproduce the impossible leak rows, name which field is wrong, and fix the reconstruction so a leak row only ever describes a decision a player could actually have faced. DEPENDS_ON: none. Exemplar: `.summaries/0.6/PHASE_C1b.md` (the investigation shape) and `.summaries/0.5/PHASE_B4.md`.
THE GROUND TRUTH: the leak ledger is REBUILT from serialized shoes by `statsdashboard::leakDeviationsFromShoes` (`src/StatsDashboard.cpp:523-624`). It walks `outcome.actions` starting from the FIRST TWO CARDS of the FINISHED hand (`:571-576`), For a SPLIT hand those two cards are the POST-SPLIT hand's first two cards, while `actions[0]` is the split `'P'` -- so a 7+8 hand that was split records as "15, you split", and a split hand whose first two cards total 21 records as "soft 21, you split". `appendSituationLabel` (`:640-649`) prints the bare total when `wasPair` is false, which is why the row reads "15 vs 2, you split, stood was right". Exclusions ALREADY present: `mode != Regular` (`:533`), `isContinuation` (`:535`), `playerIndex != 0` (`:551`), insurance/surrender (`:557`). The operator's other two examples -- 9,9 vs 2 (split) and soft 19 vs 6 (stand) -- are what `BasicStrategy::getRecommendedAction` returns, so this item must separate an IMPOSSIBLE row from a CORRECT row that reads wrong.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. Never count tests as the gate.
- Point-in-time claims are `git cat-file -e <sha>:<path>`, NEVER `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4; coder window 131,072 tok (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: `Tab`'s last value is `Leaks` (`include/StatsDashboard.hpp:59-66`) -- append only, no new tab. `DeviationRecord` keeps its 9 fields: the schema fix, if the audit needs one, is its OWN item.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`; the ONE predicate `persistsProgress()` decides profile writes.
- WORLD UNITS, never window pixels; legibility asserted at 1280x720 and 1024x640. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No $HOME guard per test.
- A POSTCHECK that greps a file for a token: that token must NOT be written in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (measured at c815905, 2026-11-28). The floor is the harness's, not the coder's; it COUNTS tests, the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 6
ITEM: D3a
TITLE: Leak report -- reproduce the impossible rows, name the wrong field, fix the reconstruction
GOAL: A leak row must describe a decision a player could actually have faced. Reproduce "15 vs 2, you split" and "soft 21 vs 4, you split" from a real recorded shoe, print the evidence, and NAME which field is wrong -- then apply the smallest fix consistent with the verdict. Do not guess a fix, and do not bend the strategy chart.
SCOPE:
  - src/StatsDashboard.cpp
  - include/StatsDashboard.hpp
  - src/ActionEV.cpp
  - include/ActionEV.hpp
  - include/GameRecord.hpp
  - include/BasicStrategy.hpp
  - tests/test_leak_report.cpp
  - tests/fixtures/leak_split.json
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D3a.md
DO_NOT_TOUCH:
  - src/GameRenderer.cpp
  - src/Game.cpp
  - src/InputHandler.cpp
  - src/StrategyTrainer.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 5400  # investigation + fix round
READ_BUDGET: include/ActionEV.hpp whole (4,281 tok) -- the Leak struct is the field list under test. src/ActionEV.cpp whole (1,318) -- the split gate at :47-55. include/BasicStrategy.hpp whole (879). src/StatsDashboard.cpp BY RANGE ONLY (file 20,046 tok): grep -n 'leakDeviationsFromShoes|appendSituationLabel|formatLeakRows|atDecision|wasPair' then +/-45, four times ~= 1,800 tok (anchors :523 :571 :640). include/GameRecord.hpp BY RANGE ONLY (file 5,399 tok): grep -n 'struct DeviationRecord|RoundRecord|playerHands|actions' then +/-30, three times ~= 900 tok. tests/test_leak_report.cpp BY RANGE ONLY (file 8,132 tok): grep -n 'TEST_CASE' then +/-20, twice ~= 900 tok. NEVER open src/GameRenderer.cpp (28,825), src/Game.cpp (27,522), src/InputHandler.cpp (20,641), include/nlohmann/json.hpp (~229,993 tok -- BIGGER THAN THE CODER'S WHOLE WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl. Estimated read 10,078 tok.
FIRST_RED_TEST: tests/test_leak_report.cpp, red first, tagged `Leaks:impossible:`. Build the shoes headlessly (a seeded Regular shoe containing a SPLIT hand 7,8 vs 2, and a split hand whose first two cards total 21 vs 4), run `leakDeviationsFromShoes` -> `leakReportFor` -> `formatLeakRows`, and PRINT every produced row verbatim into RESULT_D3a.md. Assert no row describes an impossible decision: no "you split" row whose printed total is not a splittable pair, and no row printed as a two-card 21. Assert a split hand's FIRST decision is priced at the PAIR it split, and each post-split hand's decisions are priced at its own first two cards with no split attributed to them. Print, per row, the record's fields (cards, total, soft, pair, pairValue, recorded action, recommended action) so the round sees WHICH field is wrong.
MILESTONES:
  - 1. The test is red and prints the offending rows verbatim.
  - 2. RESULT_D3a.md carries a `VERDICT:` line: RECONSTRUCTION wrong, LABEL wrong, BOTH, or WORDING only -- naming the fields, and naming the evidence that rules out the rejected hypothesis.
  - 3. The minimal reproducing record is checked in as tests/fixtures/leak_split.json.
  - 4. The rows the chart says are RIGHT (9,9 vs 2; soft 19 vs 6) are recorded CORRECT-BY-CHART with the rule cited. Do NOT bend `BasicStrategy` to match a reading; put any wording change in OPEN_DECISIONS.
  - 5. POSTCHECK 1 greps StatsDashboard.cpp for `handIsSplittable`: do not write that token in a comment there.
OPEN_DECISIONS: Record in RESULT_D3a.md (a) whether a row whose recorded action is a split must name the pair ("pair 7,7") instead of a bare total, and (b) if the SCHEMA is at fault, the schema fix as its OWN item -- do not widen this one.
POSTCHECK:
  # RED TODAY: grep -n handIsSplittable src/StatsDashboard.cpp is empty
  - bash -c 'grep -q handIsSplittable src/StatsDashboard.cpp && echo "the splittability guard is a named, testable symbol"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Leaks:impossible:" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the impossible-row cases are GREEN, not merely registered"'
  # RED TODAY: no fixture for the reproducing record
  - bash -c 'test -f tests/fixtures/leak_split.json && echo "the minimal reproducing record is checked in"'
  # RED TODAY: RESULT.md carries no VERDICT: line
  - bash -c 'grep -q "^VERDICT:" RESULT.md && echo "the verdict (reconstruction / label / both / wording) is on the record"'
  # FLOOR, not the feature gate: it counts tests, green at baseline (trap 32); the gate is the -R check. Floor measured at c815905, never written by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the rows verbatim, and are green; no row describes an impossible decision; the fixture is checked in; the verdict line names the field and rules out the rejected hypothesis with evidence; `BasicStrategy` is untouched; suite >= floor. Write the report at `.summaries/0.7/RESULT_D3a.md`; the harness folds it into root RESULT.md before the postchecks. Do NOT rewrite root RESULT.md.
COMMIT: fix(D3a): leak rows describe only decisions a player could have faced
```

