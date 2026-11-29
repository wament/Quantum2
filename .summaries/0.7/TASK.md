# TASK: D3a — reproduce the impossible leak rows from a recorded shoe, name the wrong field, fix the split path of the reconstruction (one item only)

## Files in scope
- src/StatsDashboard.cpp
- include/StatsDashboard.hpp
- tests/test_leak_report.cpp
- tests/fixtures/leak_split.json
- .summaries/0.7/RESULT_D3a.md

**DROPPED from the manifest's SCOPE**
- src/ActionEV.cpp — the pricing/grouping side is exonerated: `leakReportFor` prices whatever it is handed, and 0.6 C1b already recorded the string side as faithful. This round changes no EV, no grouping key, no suppression floor.
- include/ActionEV.hpp — the `Leak` struct's 10 fields are the reference the verdict reads; no field is added, renamed or reordered, so the header is not written.
- include/GameRecord.hpp — operator decision D3a-2 = (a): a schema change is its OWN item (D3d). `DeviationRecord` keeps its 9 fields and `HandOutcome` gains no split flag here.
- include/BasicStrategy.hpp — the chart is not negotiable; the operator's two "wrong-looking" rows (9,9 vs 2; soft 19 vs 6) are correct by the chart, so nothing in the advisor's interface moves.
- CMakeLists.txt — no new test TU: `tests/test_leak_report.cpp` is already registered at `CMakeLists.txt:278`, and `catch_discover_tests(Blackjack2Tests)` at `:358-359` turns every new `TEST_CASE` name into a ctest test on rebuild. Declaring it would demand a no-op edit (the C2a comment-only-diff failure mode).

## Read first
Locate code by **function name**, not by line: the manifest's citations (`:523-624`, `:640-649`) have drifted. Measured at HEAD `46bed66`, the reader is `statsdashboard::leakDeviationsFromShoes` at `src/StatsDashboard.cpp:727-826`, the pair probe at `:783-794`, `appendSituationLabel` at `:844-853`, `formatLeakRows` at `:876-894`.
- .summaries/0.7/PHASE_D3a.md lines 1-68 — this item's manifest: HARD_RULES, SCOPE, FIRST_RED_TEST, the 5 milestones, POSTCHECK, DONE_WHEN, the OPERATOR DECISION line
- src/StatsDashboard.cpp lines 706-915 — the reader under test: the exclusions, the `atDecision` walk, the pair probe, the label builder, the row builder
- src/StatsDashboard.cpp lines 1-46 — the includes and `handFromCards`, the `Hand` reconstruction the reader already uses
- include/StatsDashboard.hpp lines 1-75 — the `namespace statsdashboard` reader declaration (where the guard is appended) and `Tab` (append-only, last value `Leaks`)
- include/StatsDashboard.hpp lines 231-262 — the Leaks tab's API: `setLeakShoes`, `leakRows`, `formatLeakRows`, the two labels
- include/ActionEV.hpp lines 1-85 — the `HandSituation` / `Leak` field lists and the suppression floor: the fields the verdict names
- include/ActionEV.hpp lines 184-219 — `SPLIT_EV`, the `'P'`-on-a-non-pair caller-error note, the grouping contract
- src/ActionEV.cpp lines 1-149 — `actionEV` (the `'P'` gate at `:45-56`), `leakDollars`, `leakReportFor`: read to prove this file needs no change
- include/BasicStrategy.hpp lines 1-62 — the advisor's two overloads: the interface that must stay byte-identical
- src/BasicStrategy.cpp lines 1-165 — the HARD / SOFT / PAIRS / SURRENDER tables and the pair branch: the rule the "correct-by-chart" rows are cited against
- include/GameRecord.hpp lines 1-30 — `DeviationRecord`'s 9 fields (the schema this round must NOT widen)
- include/GameRecord.hpp lines 130-232 — `HandOutcome` (cards, actions, playerIndex, wager), `RoundRecord`, `ShoeMode`, `ShoeRecord`: the shape the fixture must take
- include/Hand.hpp lines 1-80 — `getValue`, `isSoft`, `canSplit`, `isSplitAce`, `size`, `getCard`: the splittability question
- src/Hand.cpp lines 1-80 — `Hand::canSplit()`'s exact rule (2 cards, equal blackjack value): the gate `handIsSplittable` must mirror
- src/HandEvaluator.cpp lines 1-125 — `evaluateHands`: proof that `outcome.cards` is the FINISHED hand and `outcome.actions` is that hand's own play vector
- src/Game.cpp lines 1869-1935 — `Game::split()`: where `'P'` is pushed into the ORIGINAL hand's vector and the new hand starts empty — the reason a split row's total is the post-split hand
- tests/test_leak_report.cpp lines 1-110 — the fixtures/shoe builders and `printEvidence`, the evidence printer to reuse
- tests/test_leak_report.cpp lines 470-754 — C1b's 4 landed `Leaks:impossible:` cases: the verdict to confirm, the byte-frozen assertions to keep green
- tests/fixtures/leak_impossible.json lines 1-30 — the fixture shape (records + cards/actions) the new shoe fixture mirrors
- CMakeLists.txt lines 270-292 — the test-TU list, to confirm `tests/test_leak_report.cpp` is registered and no registration edit is needed
- include/GameRules.hpp lines 25-50 — `doublesAfterSplitAllowed`, `maxSplitHands`, `surrenderEnabled()`: the rules the advisor's `'M'`/`'R'` answers read

Estimated ranged read ≈ 89,700 chars ≈ 22,400 tokens (cap 25,000 — a project rule, not a fraction of the window). Read NOTHING outside this list. Never open `include/nlohmann/json.hpp` (~229,993 tok, larger than the whole window → HTTP 400), `.summaries/0.4/CONTEXT.md`, `.summaries/0.6/METRICS.jsonl`, `.summaries/0.7/LEDGER.md`, `.summaries/0.7/METRICS.jsonl`, root `RESULT.md`, `src/Game.cpp` whole, `src/StatsDashboard.cpp` whole, `src/InputHandler.cpp`, `src/GameRenderer.cpp`, `src/StrategyTrainer.cpp`.

## Do exactly
1. **Write the failing tests FIRST and confirm they are red.** Append to `tests/test_leak_report.cpp`, tag every case `[Leaks][phase]` (the tag `Leaks:impossible:` is TAKEN by C1b's 4 landed green tests — reusing it makes the gate green at baseline). Name the cases exactly:
   - `Leaks:phase: handIsSplittable is the splittability guard and refuses a non-pair split`
   - `Leaks:phase: a split hand's first decision is priced at the pair it split`
   - `Leaks:phase: no leak row prints a split on a hand that is not a splittable pair`
   - `Leaks:phase: no leak row prints a two-card 21 as a decision`
   - `Leaks:phase: each post-split hand is priced at its own first two cards with no split attributed`
   - `Leaks:phase: the split-ace pair is priced as a split and its forced stand is not a leak`
   - `Leaks:phase: a row whose action is a split names the pair and keeps the total`
   - `Leaks:phase: the rows the chart says are right are priced as correct, not as leaks`
   Create `tests/fixtures/leak_split.json` in the same step (the test reads it through `fs::path(__FILE__).parent_path() / "fixtures"`, the convention at `tests/test_leak_report.cpp:490`): a **recorded Regular shoe** (`mode: "Regular"`, `isContinuation: false`, dealer up-card, `playerIndex: 0`, `wager`) with three rounds — (i) up-card 2, seat 0 with TWO hands: `cards [7,8] actions ["P","S"]` and `cards [7,8] actions ["S"]` (7,7 split, both drew an 8); (ii) up-card 4, seat 0 with TWO hands: `cards [10,10] actions ["P","S"]` and `cards [10,10] actions ["S"]` (split aces, both drew a ten); (iii) up-card 6, seat 0 with TWO hands: `cards [10,10] actions ["P","S"]` and `cards [10,10] actions ["S"]` (tens split vs a 6 — a real leak, priced at the pair). Add one in-code round with NO sibling hand: `cards [7,8] actions ["P"]` (the data anomaly the guard must refuse).
   Run `cmake --build build -j4` and `ctest --test-dir build -R "Leaks:phase:" --output-on-failure`; confirm **RED** (the compile fails on the undeclared `statsdashboard::handIsSplittable`, and `-R` prints `No tests were found!!!`), and paste that red output verbatim into `.summaries/0.7/RESULT_D3a.md` under "Red first". Every case must PRINT, through `printEvidence` (`tests/test_leak_report.cpp:85`), the record's fields (cards, total, soft, pair, pairValue, recorded action, recommended action) **and every produced row verbatim** — the operator's two rows must appear in the red printout.
2. **Milestone 2 — the verdict, written from the red printout, before any production code.** `.summaries/0.7/RESULT_D3a.md` carries one line starting at column 0 with `D3A-VERDICT:` naming which side is wrong — reconstruction / label / both / wording only — and naming the fields. It is an **extension of C1b's landed verdict** (root `RESULT.md` "VERDICT: record-wrong … the two halves are one step out of phase"), not a replacement: C1b aligned the hit/stand phase; the residual is the SPLIT path, where the two cards the reader reads are the POST-SPLIT hand's first two (`src/StatsDashboard.cpp:770-772`) while `actions[0]` is the split `'P'` pushed by `Game::split()` into the original hand's vector. Name the fields (`playerValue`, `wasSoft`, `wasPair`, `pairValue` for the split play) and **rule out the rejected hypothesis with evidence**: `appendSituationLabel` renders faithfully what it is handed (show the pair branch printing `pair N,N` when `wasPair` is true), and `ActionEV::actionEV` refuses `'P'` on a non-pair (`src/ActionEV.cpp:45-56`) — so the string and the pricing are exonerated by the printed rows, not by assertion.
3. **Milestone 3 — the fixture is checked in** at `tests/fixtures/leak_split.json` and is the record the red/green cases are driven from (no hand-built shoe standing in for it).
4. **Milestone 4 — separate an IMPOSSIBLE row from a CORRECT row that reads wrong.** Record in `RESULT_D3a.md`, with the rule cited from `src/BasicStrategy.cpp` (PAIRS row `9,9` = `11 - pairValue` → row 2, dealer 2 → `'Y'` → `'P'`; SOFT row `A9` = `playerValue - 13` → row 7, dealer 6 → `'S'`, and the operator's "soft 19 should be a double" is the `A8`/row-6 `'D'`-vs-6 case, not `A9`), that `9,9 vs 2 → split` and `soft 19 vs 6 → stand` are **CORRECT-BY-CHART**. `BasicStrategy` is not touched, in either file.
5. **Milestone 5 + the minimal fix.** In `src/StatsDashboard.cpp`, define the named symbol `handIsSplittable` (the splittability guard mirroring `Hand::canSplit()`: exactly two cards, equal blackjack values) and declare it in the existing `namespace statsdashboard` block of `include/StatsDashboard.hpp` (append; add `#include "Hand.hpp"` to that header's include block) so a test TU can call it. Then fix the split path in `leakDeviationsFromShoes`: when the recorded play is `'P'`, price that decision at **the pair that was split** — the hand's own first two cards when they are a pair (the resplit case), otherwise this hand's first card paired with the sibling hand's first card of the same round and seat (the initial split, per `Game::split()`) — with `wasPair = true`, `pairValue` = that card's value and `playerValue` = the pair's total; and **refuse the row** when no splittable pair can be reconstructed. Post-split hands keep their own first two cards and are never attributed a split. Do not touch the hit/stand phase walk C1b landed, `leakReportFor`, `leakDollars`, `actionEV`, `HandEvaluator`, `Game`, or the drawing code.
6. **The label, per the operator's answer D3a-1 = (c).** `appendSituationLabel` prints `pair 7,7 (14) vs 2` — the pair named AND the total kept, because the chart that grades the row is keyed on the total. Keep the existing `pair N,N` bytes as the prefix; ASCII only.
7. **Re-run the full suite:** `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure`, then `ctest --test-dir build -R "Leaks:phase:"` (must print `100% tests passed`) and `ctest --test-dir build -R "Leaks:impossible:"` (C1b's 4 cases stay green). Then a clean configure into a fresh dir: `cmake -B /tmp/bj_d3a -S . && cmake --build /tmp/bj_d3a -j4` exits 0. Record every number, the red printout, the green rows, and the two open-decision answers in `.summaries/0.7/RESULT_D3a.md`. Commit with the manifest's message: `fix(D3a): leak rows describe only decisions a player could have faced`.

## Acceptance
- The 8 `Leaks:phase:` cases went **red first** (compile failure + `No tests were found!!!`, pasted) and are **green**: `ctest --test-dir build -R "Leaks:phase:"` → `100% tests passed`.
- No row describes an impossible decision: no `you split` row whose printed total is not a splittable pair, and no row printed as a two-card 21. `"15 vs 2   you split"` and `"soft 21 vs 4   you split"` are gone from the printed rows.
- A split hand's FIRST decision is priced at the pair it split (the tens-vs-6 round yields `pair 10,10 (20) vs 6   you split, stood was right`), and each post-split hand's decisions are priced at its own first two cards with no split attributed to them.
- The evidence print shows, per row, the record's fields (cards, total, soft, pair, pairValue, recorded action, recommended action) so the wrong field is named from the print, not from a guess.
- `tests/fixtures/leak_split.json` is checked in and is the record the cases are driven from.
- `grep -q handIsSplittable src/StatsDashboard.cpp` passes — the guard is a named, testable symbol, called by the reader and asserted directly by a test.
- `.summaries/0.7/RESULT_D3a.md` carries a `D3A-VERDICT:` line at column 0 naming the field(s) and ruling out the rejected hypothesis with evidence; the harness folds it into root `RESULT.md` before the postchecks, so `grep -q "^D3A-VERDICT:" RESULT.md` passes.
- The two correct-by-chart rows are recorded CORRECT-BY-CHART with the rule cited; `include/BasicStrategy.hpp` and `src/BasicStrategy.cpp` are untouched.
- C1b's 4 `Leaks:impossible:` cases stay green; the suite is at or above its starting count (728 at `46bed66`) and `>= 686` (the floor at `c815905`, measured by the harness, never by you); clean fresh-dir configure+build exits 0; the developer's real profile md5 is unchanged across the suite.
- The report is written ONLY in `.summaries/0.7/RESULT_D3a.md`; root `RESULT.md` is not edited.

## Guardrails
- Rule 0: a check with no red state is no check. The four RED checks are the gate; the floor check COUNTS tests and is green at baseline — never treat it as the gate (trap 32).
- ONE item. No D3b, no D3c, no D3d, no other Part A / Part B work, and no "while I'm here" change. Write nothing outside the declared scope.
- APPEND, never INSERT: `Tab`'s last value is `Leaks` — no new tab, no new row field; the new declaration goes at the END of the existing `namespace statsdashboard` block.
- The schema is NOT this item (D3a-2 = (a)): `DeviationRecord` keeps its 9 fields, `HandOutcome` gains nothing. If the audit finds the schema at fault, record the schema fix as its OWN item in `RESULT_D3a.md` — do not widen this one.
- The chart is NOT negotiable: `BasicStrategy` (header and source) stays byte-identical. A row the chart says is correct is CORRECT; if it reads wrong, that is WORDING and goes to OPEN_DECISIONS (the provenance wording and the split-ace forced-stand exclusion are D3c).
- Do not re-litigate C1b's verdict: confirm it, then fix the split path, and write `D3A-VERDICT:` as an extension of it.
- Token discipline: the postcheck greps `src/StatsDashboard.cpp` for `handIsSplittable` — never write that token in a **comment** in that file (definitions and call sites are fine).
- The report is a fragment: never rewrite root `RESULT.md` (ONE shared file; 0.6's C4a round destroyed C2a's and C3b's reports).
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`; `persistsProgress()` is the ONE write predicate. ASCII only into `sf::Text`. NEVER touch `~/.local/share/blackjack/saves/`; NO per-test `$HOME` guard (isolation is process-scope, `test_support::IsolatedHome`).
- The suite is an explicit source list, not a glob — `tests/test_leak_report.cpp` is already registered at `CMakeLists.txt:278`, so add no registration line.
- Do not invent a number: measure it (`ctest -N`, `git rev-parse --short HEAD`, `md5sum`).

## Do NOT touch
- src/GameRenderer.cpp
- src/Game.cpp
- src/InputHandler.cpp
- src/StrategyTrainer.cpp
- include/nlohmann/json.hpp
- .summaries/0.4/CONTEXT.md
- .summaries/0.6/LEDGER.md
- .summaries/0.6/METRICS.jsonl
- src/BasicStrategy.cpp
- include/GameRecord.hpp
- src/HandEvaluator.cpp
- src/Hand.cpp
- include/Hand.hpp
- RESULT.md
- .summaries/0.7/LEDGER.md
- .summaries/0.7/METRICS.jsonl
- .summaries/0.7/PHASE_LEDGER.md

## Carry over
- Measured at HEAD `46bed66` (2026-11-28): suite `728` (`ctest --test-dir build -N | grep -c "Test *#"`), `grep -c "^VERDICT:" RESULT.md` = 2, `handIsSplittable` appears nowhere in the tree, `tests/fixtures/leak_split.json` does not exist, `ctest -R "Leaks:phase:"` → `No tests were found!!!`. All four RED checks are genuinely red.
- The manifest's line citations have drifted: the reader is `src/StatsDashboard.cpp:727-826` (not `:523-624`), the label is `:844-853` (not `:640-649`), `formatLeakRows` is `:876-894`. Cite by function name in anything you write.
- Mechanism confirmed against source: `Game::split()` (`src/Game.cpp:1869-1935`) pushes `"P"` into the ORIGINAL hand's `handActions` slot and gives the new hand an empty vector, and `HandEvaluator::evaluateHands` (`src/HandEvaluator.cpp:49-53`) stamps `outcome.cards` from the finished hand — so `actions[0] == 'P'` is graded against the post-split hand's first two cards. That is the row the operator sees.
- The pair of an initial split is reconstructible from the record: the first card of each of the seat's hands in one round. A round with one hand and a `'P'` action is the anomaly the guard must refuse — that case is the guard's non-vacuity proof.
- The label change is authorized by the operator (D3a-1 = (c), `pair 7,7 (14) vs 2`); it must not break C1b's `row.find("21 vs 10") == npos` / `row.find("20 vs 10") == npos` assertions — the parenthesised total keeps those substrings absent. Verify by running `ctest -R "Leaks:impossible:"`.
- Next round's floor is this round's count (728 + the new cases), not 686; the floor is measured at `c815905` by the harness, never by the coder.
- D3d (the record's split / forced-action signal, with save/load + migration) and D3c (never flag a forced action, never accuse a split hand, the provenance wording) are the follow-on items; anything this round cannot express without a new field goes in `RESULT_D3a.md` as their input, not into this diff.
