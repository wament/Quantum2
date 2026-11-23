# TASK: C1b — reproduce the "'21 vs 10, you hit and stand was right'" leak row, print the evidence, NAME the broken side

## Files in scope
- `tests/test_leak_report.cpp`
- `tests/fixtures/leak_impossible.json`
- `src/StatsDashboard.cpp`
- `RESULT.md` (repo root — the postcheck greps `RESULT.md` with cwd = repo root; it does not exist today, that is why the check is RED)
- `.summaries/0.6/RESULT.md` is the handoff artifact (always allowed) — write the same report there too.
- Everything else is off-limits. `CMakeLists.txt`, `include/ActionEV.hpp`, `src/ActionEV.cpp`, `include/GameRecord.hpp`, `include/StatsDashboard.hpp` are DROPPED from scope: this round writes none of them (the test TU is already registered at `CMakeLists.txt:269`; the reader fix and the tests need no header change). Declaring a file you never touch is a `scope_complete` FAIL — the prior round died on exactly that.

## Read first
Restore-by-command, not by reading: the prior attempt's test additions and the reader fix are applied with `git apply` (verified to apply cleanly, both split and whole). Do NOT read the preserved patch, the preserved fixture, or the halted dir's files — applying them costs zero window.
- `.summaries/0.6/PHASE_C1b.md` lines 15-58 — this item's manifest block: milestones, first-red-test, postchecks, done-when
- `src/StatsDashboard.cpp` lines 265-470 — the leak reader `leakDeviationsFromShoes` (the rebuild under test, body at 321-365), `setLeakData`/`setLeakShoes`, `appendSituationLabel`, `actionWord`, `formatLeakRows`, `leakRows()`
- `include/StatsDashboard.hpp` lines 20-45 and 150-235 — the two feed paths and `leakRowsForTest()`, the accessor the tests drive
- `include/ActionEV.hpp` lines 45-105 and 195-218 — `HandSituation`, `Leak`, the epsilon floor, the three declarations
- `src/ActionEV.cpp` whole — `actionEV` / `leakDollars` / `leakReportFor`: the grid row maps and the suppression floor that decide whether a row survives
- `include/GameRecord.hpp` lines 10-30 and 130-160 — the nine `DeviationRecord` fields, and `HandOutcome` (`cards`, `actions`, `wager`) the reader rebuilds them from
- `src/HandEvaluator.cpp` lines 30-70 — where `HandOutcome::cards` is stamped from the FINISHED hand (the discriminator)
- `src/Game.cpp` lines 1625-1665 and 1852-1905 — `hit()`/`stand()`: `logStrategyDeviation` fires BEFORE `dealCardToPlayer`, and the live record's `playerValue` is the hand at the decision (the ruled-out suspect)
- `include/Hand.hpp` whole and `src/Hand.cpp` lines 1-60 — `getValue()` / `isSoft()`, the same object the reader rebuilds
- `include/BasicStrategy.hpp` lines 1-30 — the two `getRecommendedAction` signatures (the advisor's own call)
- `include/GameRules.hpp` lines 10-70 — the default rules the grids are read under (H17, DAS on)
- `include/Card.hpp` whole — `Card{value, suit}` construction for the fixture shoe
- `include/PresentationLayout.hpp` lines 110-125 — `isSfmlSafeAscii`, asserted on every rendered row
- `tests/test_leak_report.cpp` lines 1-115 and 400-442 — the existing helpers (`regularShoeWithTheLeak`, the 16-vs-10 record) and the last existing case, so the new cases sit beside them
- `tests/test_decision_fork.cpp` lines 55-85 — the fixture-via-`__FILE__` convention (the test binary runs from `build/`)
- `CMakeLists.txt` lines 260-275 — confirm `tests/test_leak_report.cpp` is already in the source list; edit nothing
- `.summaries/0.6/NEXT_STEPS_06.md` lines 36-60 — the verdict-token convention (`VERDICT:` for C1b) and the build-dir-sync note the `-R` gate depends on

Estimated read ≈ 14,600 tokens. NEVER open: `include/nlohmann/json.hpp` (230,000 tok — larger than the whole window, HTTP 400), `src/Game.cpp` outside the two ranges, `src/GameRenderer.cpp`, `tests/test_analytics.cpp` (47,621 B — the prior round's biggest read, it bought nothing), `build/` logs, `.summaries/0.4/CONTEXT.md`, `.summaries/0.5/NEXT_STEPS.md`, `.summaries/0.5/LEDGER.md`.

## Do exactly
1. **Write the failing test FIRST and confirm it is red.** The four cases exist in the preserved attempt; restore ONLY the test half and the fixture, not the fix:
   - `git apply --include='tests/*' /home/william-ament/.cache/hetero_phase/halted/C1b-20261123-150731/work.patch`
   - `cp -a /home/william-ament/.cache/hetero_phase/halted/C1b-20261123-150731/untracked/tests/fixtures/leak_impossible.json tests/fixtures/leak_impossible.json`
   - `cmake --build build -j8` then `./build/Blackjack2Tests "[impossible]" > /tmp/leak_red.log 2>&1; tail -40 /tmp/leak_red.log`
   Confirm RED and name the ids: `Leaks:impossible: no leak row recommends hit or double on a hard 21`, `Leaks:impossible: no leak row recommends double on a hard 20`, `Leaks:impossible: the recorded hand's total is the total the player saw when they chose`, `Leaks:impossible: the fixture record reproduces the row from the shipped code`. They are red because the shipped reader returns **zero** rows for the fixture's first record (it rebuilds 21 from the finished hand, takes the LAST action `'S'`, and `'S' == correct` → the hand containing the mistake is never priced), and because the reader's `playerValue` is 21 where the player chose at 20.
2. **Capture the printed evidence while it is red.** The cases print, per row, the source record's fields (`playerValue`, `dealerUpValue`, `wasSoft`, `wasPair`, `pairValue`, `actionTaken`, `correctAction`, `bet`) and the rendered row verbatim, for both paths (fixture fields fed straight to `setLeakData`, and the same record as a recorded shoe through `setLeakShoes`), plus the discriminator line `EVIDENCE[discriminator] rebuilt-from-finished-hand=… total-at-decision=…`. Paste that block into `RESULT.md` **before** touching any code.
3. **Write `RESULT.md` NOW, not at the end** (the coder leg is killed at a 2,700 s wall; the prior leg died with the work done and the report unwritten). Repo-root `RESULT.md` AND `.summaries/0.6/RESULT.md`, both containing, at column 0:
   - `VERDICT: <record-wrong | string-wrong | both | wording> — <the field names>`
   - `RULED-OUT: <the hypothesis the evidence kills> — <the measurement that kills it>`
   - `OPEN_DECISIONS:` — the wording question for the operator (see Carry over).
   Derive the verdict from the printed evidence, not from this brief. The two candidates, stated as questions: (a) the reader's rebuilt `DeviationRecord` pairs `playerValue`/`wasSoft`/`wasPair`/`pairValue` read from `HandOutcome::cards` (the **finished** hand, stamped at `src/HandEvaluator.cpp:51`) with `actionTaken` read from `HandOutcome::actions` (the **decision**) — a one-step offset that turns "hit 20 → 21" into a row about a 21; (b) the live recording path. The live path reads the hand at the decision, before `dealCardToPlayer` (`src/Game.cpp:1638` then `:1640`), so its record says 20 — measure it, and if it is clean say so and open **no** schema item.
4. **Apply the fix** (the smallest consistent with the verdict, already written in the preserved attempt — do not rewrite it): `git apply --include='src/*' /home/william-ament/.cache/hetero_phase/halted/C1b-20261123-150731/work.patch`. It walks the recorded plays — the deal is the first two cards, every later card belongs to the play before it (hit and double deal one card; stand, split, surrender do not) — and prices each play at the total the cards in hand add up to at that moment.
5. **Re-run the full suite**: `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure -E "Bench"`, then `ctest --test-dir build -N | tail -1` and `ctest --test-dir build -R "Leaks:impossible:" 2>&1 | tail -4`. Record the counts in `RESULT.md`.
6. Update `RESULT.md` with the final counts, the verdict, the ruled-out hypothesis, and the OPEN_DECISIONS line. Leave the four files in scope changed and nothing else. Do NOT `rm -rf` the halted cache dir — the queue owns it.

## Acceptance
- The tagged cases went **red first**, printed the rows, and are green.
- `RESULT.md` (repo root) carries a `VERDICT:` line at column 0 naming record-wrong / string-wrong / BOTH / WORDING, with the field names.
- `tests/fixtures/leak_impossible.json` is checked in — the minimal reproducing record, not a paraphrase.
- `grep -q "^RULED-OUT:" RESULT.md` passes: the ruled-out hypothesis is on the record with the measurement that rules it out.
- Suite ≥ baseline (619 at dispatch; floor 608 is the harness's, measured at `af48711` — never write a floor number into `RESULT.md`).
- Proof is in `RESULT.md`. Run no harness command.

## Guardrails
- Gates RUN their cases: `ctest --test-dir build -R "<tag>"` is the feature gate. Counting tests is never the gate (trap 32). A `-R` that matches nothing is RED, not green — the build dir must be rebuilt so `catch_discover_tests` re-discovers.
- Point-in-time claims are `git cat-file -e <sha>:<path>`, never `! test -f <path>` (trap 31).
- The gate's own token must not appear in a comment in the file it greps: do NOT write the token `impossible` in a comment in `src/StatsDashboard.cpp`.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`; a session that must not touch the profile uses the one predicate `persistsProgress()`. This round touches neither — the tests are pure reader/formatter tests.
- WORLD UNITS, never window pixels. ASCII only into `sf::Text` (the tests assert `isSfmlSafeAscii` on every row). NEVER touch `~/.local/share/blackjack/saves/`. No per-test `$HOME` guard.
- APPEND, never INSERT: `Tab`'s last value is `Leaks` (`include/StatsDashboard.hpp:53-60`); same for `AppMode`, `MenuOption`, `ShoeMode`.
- Read budget ≈ 25,000 tokens; ranged reads only. The prior round read 43,303 tok and died with the work done.
- Do not remove, reword or narrow a POSTCHECK or a DO_NOT_TOUCH entry; SCOPE may grow if you discover a file you must write — record it in `RESULT.md`.
- One item only. No "while I'm here" work in the formatter, the layout, the Progress tab, or any other C1 item.

## Do NOT touch
- `src/GameRenderer.cpp`
- `include/Game.hpp`
- `src/PlayerProfile.cpp`
- `include/Serialization.hpp`
- `include/nlohmann/json.hpp`
- `.summaries/0.4/CONTEXT.md`
- `.summaries/0.5/NEXT_STEPS.md`
- `.summaries/0.5/LEDGER.md`
- `tests/test_analytics.cpp` (added this round: 47,621 B, the prior round's largest read, zero value here)
- `include/StatsDashboard.hpp`, `include/ActionEV.hpp`, `src/ActionEV.cpp`, `include/GameRecord.hpp`, `CMakeLists.txt` (added this round: dropped from scope because this round writes none of them)

## Carry over
- If the live recording path is at fault, the schema fix is its own item — record that in `RESULT.md`, do NOT widen this item.
- If a row is CORRECT but reads confusingly (it names the hand total, not the action), say so and put the wording change in `OPEN_DECISIONS` for the operator.
- The reader's fix changes the ledger's row set: C1d (profits smoothing / Hands) and C1a's row pitch both read `formatLeakRows` output — re-measure, do not assume the old row count.
- The coder leg wall is 2,700 s (`HETERO_LEG_WALL_SECONDS`); `RESULT.md` is written at step 3, before any code, so a killed leg still leaves a verdict on the record.
- The halted dir `/home/william-ament/.cache/hetero_phase/halted/C1b-20261123-150731` is the queue's to remove; leave it.
