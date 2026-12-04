# PHASE C1b -- LEAK-DATA INVESTIGATION: "'21 vs 10', you hit and stand was right" (critiques.MD:7)

PHASE: C1b. GOAL: reproduce the symptom and name which side is broken. DEPENDS_ON: C1a (layout) not required; B5b landed green. Exemplar: `.summaries/0.5/PHASE_B4.md`.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. Never count tests as the gate.
- Point-in-time claims are `git cat-file -e <sha>:<path>`, NEVER `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4. Coder window 131,072 tok (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: Tab's last value today is `Leaks` (include/StatsDashboard.hpp:53-60); same rule for AppMode and MenuOption.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`. A session that must not touch the profile uses the ONE predicate `persistsProgress()`.
- WORLD UNITS, never window pixels. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No per-test $HOME guard.
- A POSTCHECK that greps a file for a token: that token must NOT be written in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 608` (measured by the harness at af48711). The floor is the harness's, NOT a number the coder writes -- a coder that picks its own floor has no floor. The floor COUNTS tests; the `-R "<tag>"` check is what RUNS them (trap 32).

```step0
ORDER: 2
ITEM: C1b
TITLE: LEAK-DATA INVESTIGATION -- is the leak code recording hands wrong, or is the advice string built from the wrong fields
GOAL: Nobody hits a 21 and nobody doubles a 20, so a leak row that asks it is a mis-recorded DeviationRecord, a row built from the wrong fields, or a correct row that reads wrong. Reproduce it, print the evidence, and NAME which. Do not guess a fix.
SCOPE:
  - tests/test_leak_report.cpp
  - src/ActionEV.cpp
  - include/ActionEV.hpp
  - src/StatsDashboard.cpp
  - include/StatsDashboard.hpp
  - include/GameRecord.hpp
  - CMakeLists.txt
  - .summaries/0.6/RESULT_C1b.md
DO_NOT_TOUCH:
  - src/GameRenderer.cpp
  - include/Game.hpp
  - src/PlayerProfile.cpp
  - include/Serialization.hpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.5/NEXT_STEPS.md
  - .summaries/0.5/LEDGER.md
TIMEOUT: 4200  # investigation round
READ_BUDGET: include/ActionEV.hpp whole (4,281 tok) -- the Leak struct is the field list under test. src/ActionEV.cpp whole (1,318). src/StatsDashboard.cpp BY RANGE ONLY (file 14,136 tok): grep -n 'appendSituationLabel|formatLeakRows|setLeakData|setLeakShoes' then +/-40 (anchors :367 :373 :382 :414) ~= 800 tok. tests/test_leak_report.cpp whole (8,132). include/GameRecord.hpp BY RANGE ONLY (file 5,400 tok): grep -n 'DeviationRecord' then +/-30, twice ~= 600 tok. NEVER open src/Game.cpp (26,860), src/GameRenderer.cpp (27,599), include/nlohmann/json.hpp (230,000 tok -- LARGER THAN THE CODER'S WHOLE 131,072-tok WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md. Estimated read 12,413 tok.
FIRST_RED_TEST: tests/test_leak_report.cpp, red first, tagged `Leaks:impossible:`. Build a DeviationRecord by hand for a hard 21 vs dealer 10 and for a hard 20, run the leak report, and PRINT the produced rows verbatim into .summaries/0.6/RESULT_C1b.md. Assert the impossible rows are absent: no row may recommend hit/double on a hard 21, and none may recommend an action BasicStrategy forbids at that total. The test prints, per row, the source record's fields (player total, dealer upcard, recorded action, recommended action) so the round can see WHICH field is wrong.
MILESTONES:
  - 1. The test is red and prints the offending row.
  - 2. .summaries/0.6/RESULT_C1b.md states the verdict in one line: RECORD wrong, STRING wrong, BOTH, or WORDING only -- naming the fields.
  - 3. The minimal reproducing record is checked in as a fixture, not paraphrased.
  - 4. The fix is the smallest consistent with the verdict; the ruled-out hypothesis is recorded with the evidence that rules it out.
  - 5. POSTCHECK 3 greps StatsDashboard.cpp for `impossible`: do not write that token in a comment there.
OPEN_DECISIONS: If the recording path is the fault, the schema fix belongs in its own item -- record that in .summaries/0.6/RESULT_C1b.md, do NOT widen this item. If a row is CORRECT but reads confusingly (it names the hand total, not the action), say so and put the wording change in OPEN_DECISIONS for the operator.
POSTCHECK:
  # RED TODAY: RESULT.md carries no verdict line
  - bash -c 'grep -q "^VERDICT:" RESULT.md && echo "verdict (record-wrong / string-wrong / both / wording) is on the record"'
  # RED TODAY: no fixture for the reproducing record
  - bash -c 'test -f tests/fixtures/leak_impossible.json && echo "the minimal reproducing record is checked in"'
  # RED TODAY: the tagged cases do not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Leaks:impossible:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the reproducing cases are GREEN, not merely registered"'
  # FLOOR, NOT THE FEATURE GATE: this counts tests and is green at baseline by design; the feature gate is the `-R "<tag>"` check above, which RUNS the cases (trap 32). The floor is the harness's, measured at af48711, never written by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 608 at af48711)"; test "$n" -ge 608'
DONE_WHEN: The tagged cases went red first, printed the rows, and are green; .summaries/0.6/RESULT_C1b.md carries a VERDICT: line naming record-wrong / string-wrong / BOTH / WORDING with the field names; the fixture is checked in; suite >= baseline. Proof in .summaries/0.6/RESULT_C1b.md -- run no harness command. Write the report at `.summaries/0.6/RESULT_C1b.md` -- the harness folds that file into the repo-root RESULT.md after the leg and BEFORE the postchecks, so every POSTCHECK grepping root RESULT.md for this item's token sees it. Do NOT rewrite the repo-root RESULT.md: it is one shared file, and a round that rewrites it can erase its predecessors' reports (on this slate C4a's round destroyed C2a's and C3b's).
COMMIT: fix(C1b): leak data -- reproduce "'21 vs 10'", name the broken field, smallest fix
DRIVER: verify
```