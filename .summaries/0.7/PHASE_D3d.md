# PHASE D3d -- the record's split and forced-action signal, with the save/load round-trip (operator answer D3a-2 = a)

PHASE: D3d. GOAL: `DeviationRecord` cannot say "this stand was forced" or "this hand was split", so no leak rule can act on it. Add the two signals, make them survive save/load, and migrate serialized shoes. DEPENDS_ON: none. D3c consumes this. Exemplar: `.summaries/0.6/PHASE_C1b.md` (a schema-and-round-trip investigation).
THE GROUND TRUTH: `DeviationRecord` (`include/GameRecord.hpp:14-24`) has NINE fields -- `playerValue, dealerUpValue, wasSoft, wasPair, pairValue, actionTaken, correctAction, bet, won` -- and NO split flag and NO forced-action flag. The signals exist elsewhere: `Hand::isSplitAce()` / `splitAceNeedsMoreCards()` (`include/Hand.hpp:22,24`, member `:72`), and the replay record carries `isSplit` (`include/Replay.hpp:72`). So the split-ace case -- an ace split that receives a ten is FORCED to stand, and standing on 21 is not a leak -- is inexpressible today. This item is the schema ONLY: the fields, the writer that fills them from the hand, the save/load round-trip, and a migration for shoes already serialized.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. never count tests as the gate.
- Point-in-time claims: `git cat-file -e <sha>:<path>`, never `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: the two new fields APPEND to `DeviationRecord`; the existing nine keep their order and their names -- a renumbered field is a broken save.
- NEW FIELDS MUST DEFAULT SAFE on load: a shoe serialized before this item loads with `isSplit = false, forcedAction = false` and loses NOTHING. An unknown key must not throw.
- NO leak-rule change in this item: `leakDeviationsFromShoes` and `formatLeakRows` are D3c's. This item ships the signal, not the policy.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`; `persistsProgress()` is the ONE write predicate.
- NEVER touch `~/.local/share/blackjack/saves/` in a test; NO per-test `$HOME` guard (isolation is process-scope, `test_support::IsolatedHome`).
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (at c815905). The floor is the harness's, not the coder's; it COUNTS tests, the `-R "<tag>"` check RUNS them (trap 32).
```step0
ORDER: 10
ITEM: D3d
TITLE: The record's split and forced-action signal, with the save/load round-trip and a migration
GOAL: `DeviationRecord` has nine fields and NO split flag and NO forced-action flag, so no leak rule can act on either. APPEND `isSplit` and `forcedAction`, fill them from the hand that produced the record, make them survive save/load, and migrate shoes serialized before this item. Ship the SIGNAL only: no leak policy here -- D3c consumes it.
SCOPE:
  - include/GameRecord.hpp
  - src/GameRecord.cpp
  - src/PlayerProfile.cpp
  - src/StatsDashboard.cpp
  - src/Replay.cpp
  - include/Hand.hpp
  - tests/test_game_record_roundtrip.cpp
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D3d.md
DO_NOT_TOUCH:
  - src/GameRenderer.cpp
  - src/InputHandler.cpp
  - src/StrategyTrainer.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 4200  # medium round: two fields, a writer, a round-trip, a migration
READ_BUDGET: include/GameRecord.hpp whole (5,399 tok) -- DeviationRecord :14-24, RoundRecord, ShoeRecord. include/Hand.hpp RANGE (670 tok): grep -n 'splitAce|isSplitAce|splitAceNeedsMoreCards' +/-25 x2 ~= 500. include/Replay.hpp RANGE (4,205 tok): grep -n 'isSplit' +/-25 x2 ~= 400 (anchor :72). src/PlayerProfile.cpp RANGE (4,776 tok): grep -n 'DeviationRecord|to_json|from_json|deviations' +/-35 x3. src/StatsDashboard.cpp RANGE (20,046 tok): grep -n 'DeviationRecord|recordDeviation' +/-35 x2. NEVER open src/GameRenderer.cpp (28,825), src/Game.cpp (27,522), src/InputHandler.cpp (20,641), include/nlohmann/json.hpp (~229,993 tok -- BIGGER THAN THE CODER'S WHOLE WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl Estimated read 8,429 tok.
FIRST_RED_TEST: tests/test_game_record_roundtrip.cpp, red first, tagged `Record:split:`. (a) Build a `DeviationRecord` for a SPLIT hand and for a FORCED stand (an ace split that received a ten), serialize, deserialize, and assert both flags survive EXACTLY -- today red, the fields do not exist; (b) the nine existing fields round-trip unchanged, in the same order, with the same values; (c) a shoe serialized BEFORE this item (a checked-in fixture with the nine keys only) loads with `isSplit = false, forcedAction = false` and loses no existing value -- the migration, proven; (d) an unknown extra key in the JSON does not throw; (e) the writer fills the flags from the hand, not from a guess: a seeded split-ace hand produces `isSplit = true, forcedAction = true`, and an ordinary 15-vs-2 stand produces `false, false`. Print the serialized record before and after into RESULT_D3d.md.
MILESTONES:
  - 1. The test is red and prints the nine-key record.
  - 2. RESULT_D3d.md carries a `SCHEMA:` line: the record's fields in order, old and new, and the migration rule.
  - 3. The nine existing fields keep their names, order and types -- a renumbered field is a broken save.
  - 4. NO leak policy is added: `leakDeviationsFromShoes` and `formatLeakRows` are byte-identical after this item.
  - 5. The pre-existing fixture is checked in, not generated at test time -- the migration must be tested against a real old record.
  - 6. POSTCHECK 1 greps GameRecord.hpp for `forcedAction`: do not write that token in a comment there.
OPEN_DECISIONS: Record in RESULT_D3d.md (a) whether `forcedAction` is ONE flag or names the cause (split-ace / one-card-only / dealer-forced) -- D3c's rule reads this field, so name the choice and its consequence, and (b) whether the flags ride on `DeviationRecord` only, or on `RoundRecord` too. OPERATOR DECISION (2026-11-28): D3a-2 = (a): the schema fields (isSplit, forcedAction) are THIS item's job, with the save/load round-trip and a migration for serialized shoes. The signals already exist at include/Hand.hpp:22,24,72 and include/Replay.hpp:72. The profile stays untouched.
POSTCHECK:
  # RED TODAY: grep -n forcedAction include/GameRecord.hpp is empty
  - bash -c 'grep -q forcedAction include/GameRecord.hpp && echo "the forced-action signal is a named field"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Record:split:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the round-trip cases are GREEN, not merely registered"'
  # RED TODAY: no pre-existing fixture to migrate from
  - bash -c 'test -f tests/fixtures/record_pre_split.json && echo "a pre-item record is checked in, so the migration is tested for real"'
  # RED TODAY: RESULT.md carries no SCHEMA: line
  - bash -c 'grep -q "^SCHEMA:" RESULT.md && echo "the field list, old and new, is on the record"'
  # FLOOR, not the gate: it counts tests, green at baseline (trap 32). Floor measured at c815905, never by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the nine-key record, and are green; both flags round-trip; the nine existing fields are unchanged; a pre-item record loads with safe defaults and loses nothing; an unknown key does not throw; the writer fills the flags from the hand; no leak policy added; suite >= floor. Write the report at `.summaries/0.7/RESULT_D3d.md` -- the harness folds it into root RESULT.md. Do NOT rewrite root RESULT.md.
COMMIT: feat(D3d): the record carries isSplit and forcedAction, with a save/load migration
DRIVER: verify
```
