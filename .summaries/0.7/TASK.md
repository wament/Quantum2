# TASK: D3d — append `isSplit` + `forcedAction` to `DeviationRecord`, fill them from the hand, round-trip them, migrate pre-item shoes

## Files in scope
- `include/GameRecord.hpp`
- `include/Serialization.hpp`
- `src/Game.cpp`
- `tests/test_game_record_roundtrip.cpp`
- `tests/fixtures/record_pre_split.json`
- `CMakeLists.txt`
- `.summaries/0.7/RESULT_D3d.md`

**DROPPED from the manifest's SCOPE**
- `src/GameRecord.cpp` — **the file does not exist** (`ls src/GameRecord.cpp` → No such file; `GameRecord.hpp` is header-only inline logic). A declared literal file that cannot be written fails `scope_complete`, so it is dropped, not skipped.
- `src/PlayerProfile.cpp` — the save/load schema lives in the ADL `to_json`/`from_json` hooks in `include/Serialization.hpp`; `PlayerProfile.cpp` writes no `DeviationRecord` field (its `save()` only recomputes record-derivable career counters, `src/PlayerProfile.cpp:198-236`). Declaring it demands an edit that must not happen.
- `src/StatsDashboard.cpp` — milestone 4 requires `leakDeviationsFromShoes` and `formatLeakRows` to stay **byte-identical**; D3c (ORDER 11) owns that file. This item ships the signal, not the policy.
- `src/Replay.cpp` — the replay record already carries `isSplit` (`include/Replay.hpp:72`); nothing in this item writes it.
- `include/Hand.hpp` — read-only. The signals (`isSplit()`, `isSplitAce()`, `splitAceNeedsMoreCards()`) already exist; the writer **reads** them, it must not modify them.
- `RESULT.md` (repo root) — the report goes in `.summaries/0.7/RESULT_D3d.md`; the harness folds that fragment into root `RESULT.md` after the leg and before the postchecks. Root `RESULT.md` is ONE shared file: rewriting it erases predecessor rounds' reports.

## Read first
- `.summaries/0.7/PHASE_D3d.md` lines 1-64 — this item's manifest: HARD_RULES, milestones, FIRST_RED_TEST, postchecks, DONE_WHEN
- `include/GameRecord.hpp` lines 14-26 — `DeviationRecord`'s nine fields, the struct being appended to
- `include/Serialization.hpp` lines 1-40 — the file's shape and the `using json = nlohmann::json` alias; the hooks are `inline` free functions here
- `include/Serialization.hpp` lines 105-235 — `to_json`/`from_json` for `HandOutcome`, `RoundRecord`, `ShoeRecord`: the additive-read convention (`j.value(key, default)`), the `j.at()` strictness of the nested reads, and the exact key set a pre-item shoe must carry
- `include/Hand.hpp` lines 10-73 — `isSplitAce()` :22, `splitAceNeedsMoreCards()` :24, `isSplit()` :63, members `split`/`splitAce` :71-72 (READ ONLY)
- `src/Hand.cpp` lines 60-140 — `isSplitAce()`, `splitAceNeedsMoreCards()`, `setSplit(value, cardValue)` (sets `splitAce` only when `cardValue == 11`), `isSplit()` (READ ONLY)
- `src/Game.cpp` lines 1758-1790 — `Game::hit()`: the split-ace forced stand (refuses the hit, pushes `"S"`, auto-finishes) and the auto-finish at 21 (READ ONLY)
- `src/Game.cpp` lines 1810-1835 — `Game::doubleDown()`'s refusals: split ace :1823, double-after-split :1831 (READ ONLY)
- `src/Game.cpp` lines 1890-1935 — `Game::split()`: `logStrategyDeviation('P')` at :1902 fires **before** `setSplit(true, …)` at :1914/:1926 — the reason the split play's own record is not flagged
- `src/Game.cpp` lines 1991-2056 — `Game::logStrategyDeviation()`: the ONE writer of `DeviationRecord` in live play (:2032-2050) — **this is the file and the site to change**
- `src/RoundEngine.cpp` lines 118-152 — a split hand's single permitted card and the auto-finish of a split ace (:143) (READ ONLY)
- `src/HandEvaluator.cpp` lines 40-60 — how `HandOutcome` is built from the FINISHED hand (READ ONLY; `HandOutcome` gains no field this round)
- `src/HandEvaluator.cpp` lines 105-135 — the `won` stamping on `game.handDeviations_` (READ ONLY; the flags ride along by value, no change needed)
- `src/StatsDashboard.cpp` lines 700-760 — the reader's header comment: `DeviationRecord` is not serialized into the profile; the leak ledger is rebuilt from shoes (READ ONLY, byte-identical)
- `src/StatsDashboard.cpp` lines 835-870 — the rebuild site that fills the nine fields from a recorded hand: the two new fields must default false here, and this block must not be edited (READ ONLY)
- `src/BasicStrategy.cpp` lines 8-55 — `HARD`/`SOFT` tables: pick test hands from these rows, never from a guess (READ ONLY)
- `src/BasicStrategy.cpp` lines 56-110 — `PAIRS` (A,A row = all `Y`) and `getRecommendedAction`'s fall-through default (`playerValue >= 17 ? 'S' : 'H'`) (READ ONLY)
- `include/Replay.hpp` lines 60-80 — `HandSnapshot::isSplit` :72, the existing precedent for the flag's name and meaning
- `include/Game.hpp` lines 160-215 — `testPlayer(int)`, `currentRoundRecordForTest()`, the test seams the writer test drives
- `include/Game.hpp` lines 265-280 — `setGameRulesForTest` (READ ONLY)
- `tests/test_advisor_feedback.cpp` lines 1-60 — the headless `Game(true)` + `test_support::start_round` pattern and how `stats.recentDeviations.back()` is read
- `tests/test_max_split_hand_rules.cpp` lines 1-62 — the `to_json`/`from_json` round-trip + absent-key-defaults pattern to copy, and the split-aces deal order to reuse
- `tests/test_max_split_hand_rules.cpp` lines 121-163 — the proven four-aces deal sequence (READ ONLY)
- `tests/test_leak_report.cpp` lines 1-60 — includes and the hand-built `DeviationRecord` helper
- `tests/test_leak_report.cpp` lines 480-540 — the fixture-from-disk pattern: `fs::path(__FILE__).parent_path() / "fixtures" / …` (the binary runs from `build/`)
- `tests/fixtures/leak_impossible.json` lines 1-33 — the nine field names as JSON keys, with `actionTaken`/`correctAction` as **one-character strings** — the fixture's key names and value types must match this
- `tests/test_support.hpp` lines 60-130 — `make_card`, `start_round`, `tickFrame`, `temp_path`
- `CMakeLists.txt` lines 225-300 — the EXPLICIT test source list (no glob); register the new TU here

Estimated read ≈ 16,700 tokens, BY RANGE ONLY. Never open `include/nlohmann/json.hpp` (~230,000 tok, bigger than the whole window → HTTP 400), `src/GameRenderer.cpp`, `src/InputHandler.cpp`, `src/Game.cpp` beyond the three ranges, `src/StatsDashboard.cpp` beyond the two ranges, `.summaries/0.4/CONTEXT.md`, `.summaries/0.6/METRICS.jsonl`, `CONTEXT.md`, `NEXT_STEPS.md`.

## Do exactly
1. **Write the failing test FIRST and confirm it is red.** Create `tests/test_game_record_roundtrip.cpp`, register it in `CMakeLists.txt` (the explicit list, near line 278), and write five cases whose **TEST_CASE names begin `Record:split: `** (the gate runs `ctest -R`, which matches names, not tags):
   - **`Record:split: a split hand's record round-trips isSplit and forcedAction`** ← the named red test. It sets `rec.isSplit = true; rec.forcedAction = true;`, serializes with `nlohmann::to_json`, reads it back with `nlohmann::from_json`, and asserts both flags survive exactly. **Red today because `DeviationRecord::isSplit` / `::forcedAction` do not exist → the TU does not compile → `ctest --test-dir build -R "Record:split:"` matches nothing.** Capture that output as the red-first evidence; do NOT weaken the test to make it compile.
   - `Record:split: the nine existing fields round-trip unchanged and the two new ones append` — the nine keys survive by name and value; `static_assert(offsetof(DeviationRecord, isSplit) > offsetof(DeviationRecord, won))` and `offsetof(…, forcedAction) > offsetof(…, isSplit)` prove APPEND, not INSERT (a renumbered field is a broken save).
   - `Record:split: a pre-item record loads with safe defaults and loses nothing` — read `tests/fixtures/record_pre_split.json` through `__FILE__/fixtures`; assert the nine values are exact and `isSplit == false`, `forcedAction == false`; also load the fixture's `shoe` object as a `ShoeRecord` and assert its rounds/hands survive, then `PlayerProfile::save`/`load` it at `test_support::temp_path("record","pre_split")` and assert the shoe is unchanged.
   - `Record:split: an unknown extra key in a record's JSON does not throw` — add `"tomorrowField": 7` to a record object and assert `from_json` succeeds.
   - `Record:split: the writer fills the flags from the hand, not from a guess` — headless `Game(true)` + `test_support::start_round`. (i) Split-ace forced stand: deal `A, 6(dealer up), A, 10(hole), 6, …` → `game.split()` → `test_support::tickFrame(game)` (RoundEngine gives each ace its one card and auto-finishes) → `game.stand()` on hand 0, which is soft 17 (A,6) vs 6: the chart says `D` (`SOFT` A6 row, dealer 6), the engine refuses the double (`src/Game.cpp:1823`) and the hit (`:1768`), so the logged `S` is a deviation with **`isSplit == true, forcedAction == true`**. (ii) The ordinary case: 16 (10+6) vs 10, `game.hit()` → chart says `S` → a deviation with **`isSplit == false, forcedAction == false`**. Read both from `game.testPlayer(0).getStats().recentDeviations.back()`.
   Print the serialized record JSON **before and after** the round-trip (stdout, `printEvidence` style) — paste that print into the report.
2. **Write `.summaries/0.7/RESULT_D3d.md`** (that file, NOT root `RESULT.md`) with a line starting at column 0 `SCHEMA:` giving the record's field list **old and new, in order** (the nine, then `isSplit`, then `forcedAction`), the JSON key names, the read rule (`j.value(key, default)`), and the migration rule (a shoe/record serialized before this item loads with `isSplit = false, forcedAction = false` and loses nothing). Include the two OPEN_DECISIONS answers (below) and the before/after serialized record.
3. **Append the two fields** to `DeviationRecord` (`include/GameRecord.hpp:14-25`): `bool isSplit = false;` then `bool forcedAction = false;` after `won`. The nine existing fields keep their names, order and types. The token `forcedAction` must appear as a **real field declaration** — postcheck 1 greps this file for it, so do not satisfy the grep with a comment.
4. **Add `to_json(json&, const DeviationRecord&)` / `from_json(const json&, DeviationRecord&)`** to `include/Serialization.hpp` (next to the `HandOutcome` hooks, :109-145). Write the nine keys in the struct's order, then `isSplit` and `forcedAction`, all written unconditionally. `actionTaken`/`correctAction` are `char`: write them as **one-character strings** (`std::string(1, s.actionTaken)`) and read them as strings (`j.value("actionTaken", std::string{})`, take `.front()` when non-empty) — that is the existing fixture convention (`tests/fixtures/leak_impossible.json`) and it keeps an old file readable. Read the two new keys with `j.value("isSplit", false)` / `j.value("forcedAction", false)`. Do not touch `to_json(PlayerStats&)` — the profile gains no key.
5. **Fill the flags from the hand** in `Game::logStrategyDeviation` (`src/Game.cpp:2032-2050`), the one live writer:
   - `record.isSplit = hand.isSplit();`
   - `record.forcedAction = (hand.isSplitAce() && !hand.splitAceNeedsMoreCards()) || playerValue == 21 || hand.isBust();` — the three causes, each naming its site: the split-ace forced stand (hit refused `src/Game.cpp:1768-1775`, double refused `:1823-1828`), the engine's auto-finish at 21 (`:1785-1788`, `src/RoundEngine.cpp:143`), and a finished bust hand.
6. **Check in `tests/fixtures/record_pre_split.json`** — a real pre-item artifact, not generated at test time: a `"record"` object carrying **exactly the nine keys** (no `isSplit`, no `forcedAction`, actions as one-character strings) plus a `"shoe"` object in the exact `ShoeRecord` wire shape (all six `RoundRecord` keys via `j.at()`, and every required `HandOutcome` key — read `include/Serialization.hpp:105-235` for the set).
7. **Answer the OPEN_DECISIONS in the report, naming the choice and its consequence:** (a) `forcedAction` is **ONE bool**, not a cause enum — its meaning is "the engine left the player no legal alternative at that moment". Consequence: D3c's rule can skip forced plays, and the cause stays derivable from the record it already carries (`isSplit` + `wasSoft` + `playerValue == 21`), which is exactly what D3c's wording rule needs for `split A,A -> 21, stand (forced)`; if D3c ever needs a cause it cannot derive, that is a new appended field, not a renumbering. (b) The flags ride on **`DeviationRecord` only** — `RoundRecord`/`HandOutcome`/`ShoeRecord` gain no field, so a saved shoe's bytes are unchanged and the profile stays untouched. Consequence: a leak row's parent-pair provenance per hand (`split 7,7 -> hand 1: 15 vs 9`) is not readable from the shoe; D3c reads `rec.isSplit`/`rec.pairValue`, and a per-hand parent field is a named follow-up, not this round.
8. **Prove no leak policy landed**: `git diff --stat src/StatsDashboard.cpp include/StatsDashboard.hpp src/BasicStrategy.cpp` prints nothing.
9. **Re-run the full suite**: `cmake --build build -j4 && ctest --test-dir build --output-on-failure`, then `ctest --test-dir build -N | grep -c "Test *#"` (started at **736** at `ad46a25`; never finish below the starting count), then the four RED checks: `grep -q forcedAction include/GameRecord.hpp`; `ctest --test-dir build -R "Record:split:" 2>&1 | tail -4 | grep -q "100% tests passed"`; `test -f tests/fixtures/record_pre_split.json`; `grep -q "^SCHEMA:" RESULT.md` (the harness appends your fragment into root `RESULT.md` — check it after the append, and never rewrite root `RESULT.md` yourself).

## Acceptance
- The `Record:split:` cases went **red first** (the TU did not compile; `-R "Record:split:"` matched nothing), printed the nine-key record, and are green — `-R "Record:split:"` reports **100% tests passed**, not "no tests matched".
- Both flags round-trip through `to_json`/`from_json` exactly, and through a file save/load.
- The nine existing fields are unchanged in name, order, type and value — the `offsetof` asserts show the two new fields **append**.
- A pre-item record and a pre-item shoe, read from the checked-in `tests/fixtures/record_pre_split.json`, load with `isSplit = false, forcedAction = false` and lose no existing value.
- An unknown extra key does not throw.
- The writer fills the flags from the hand: the split-ace forced stand yields `isSplit = true, forcedAction = true`; an ordinary 16-vs-10 hit yields `false, false`.
- **No leak policy added**: `leakDeviationsFromShoes` and `formatLeakRows` are byte-identical; `src/StatsDashboard.cpp`, `include/StatsDashboard.hpp`, `src/BasicStrategy.cpp` untouched.
- `.summaries/0.7/RESULT_D3d.md` exists, carries a `SCHEMA:` line at column 0 (fields old and new, in order, plus the migration rule), the before/after serialized record, and both OPEN_DECISIONS answers; root `RESULT.md` is not rewritten.
- Suite at or above the starting count (736 at `ad46a25`; the 686 floor at `c815905` is the harness's, never yours to chase by editing tests).

## Guardrails
- Read budget ≈ 16,700 tokens, BY RANGE ONLY, the list above and nothing else; the 25,000-token cap is a project rule, not a fraction of the window — a bigger window does not fix a reading round, it enlarges it.
- **APPEND, never INSERT**: the two fields go after `won`; the nine keep their names, order and types. A renumbered field is a broken save.
- **New fields default safe on load**: `j.value(key, default)`; a shoe serialized before this item loads with `false/false` and loses nothing; an unknown key must not throw. Known trap: `j.value()` does NOT cover a **wrong-typed** key — do not put a wrong-typed `isSplit` in the fixture; that is not this item.
- **No leak-rule change here.** This item ships the SIGNAL; D3c consumes it. Do not add a filter, a label, a row, or a `Tab`.
- ONE ENGINE, ONE RNG: headless `Game(true)`, `test_support::start_round`/`setDeck`; `persistsProgress()` is the ONE write predicate. No display, no audio.
- NEVER write `~/.local/share/blackjack/saves/` in a test; use `test_support::temp_path` / `IsolatedHome`; **no per-test `$HOME` guard** (isolation is process-scope).
- A POSTCHECK greps `include/GameRecord.hpp` for `forcedAction`: the token must be a real field, and must not be planted in a comment to satisfy a grep.
- Point-in-time claims use `git cat-file -e <sha>:<path>`, never `! test -f <path>` (trap 31). Gates RUN their cases; counting tests is not a gate (trap 32).
- Register the new TU in `CMakeLists.txt` — the suite is an explicit source list, not a glob; an unregistered TU looks like coverage and is nothing.
- ASCII only in any string that reaches `sf::Text` or the report.
- One item only: no other Part A/B item, nothing written outside the declared scope. TIMEOUT 4200.

## Do NOT touch
- src/GameRenderer.cpp
- src/InputHandler.cpp
- src/StrategyTrainer.cpp
- include/nlohmann/json.hpp
- .summaries/0.4/CONTEXT.md
- .summaries/0.6/LEDGER.md
- .summaries/0.6/METRICS.jsonl

plus, added by this plan (each path exists in the tree):
- RESULT.md
- src/StatsDashboard.cpp
- include/StatsDashboard.hpp
- src/BasicStrategy.cpp
- include/Hand.hpp
- src/HandEvaluator.cpp
- src/Replay.cpp
- src/PlayerProfile.cpp

## Carry over
- D3c (ORDER 11) should read `rec.forcedAction` / `rec.isSplit` in `forcedActionSkipped` instead of re-deriving from `Hand` — the signal now exists on the record.
- `forcedAction` is ONE bool; the cause is derivable from `isSplit` + `wasSoft` + `playerValue == 21`. A cause the record cannot express is a NEW appended field, never a renumbering.
- The `'P'` record has `isSplit == false`: `logStrategyDeviation('P')` fires at `src/Game.cpp:1902`, before `setSplit(true, …)` at `:1914`/`:1926`. `isSplit` means "this play was made on a hand produced by a split"; the split play's own record carries `wasPair`/`pairValue`.
- `DeviationRecord` is still NOT part of the saved profile (`to_json(PlayerStats&)` writes no deviations key); its serialization is standalone, and the leak ledger is still rebuilt from recorded shoes (`src/StatsDashboard.cpp:709-727`).
- The manifest's `src/GameRecord.cpp` does not exist; the writer is `Game::logStrategyDeviation` (`src/Game.cpp:1991-2056`) and the schema is `include/Serialization.hpp`, not `src/PlayerProfile.cpp`.
- Suite is 736 at `ad46a25`; floor 686 at `c815905`. Root `RESULT.md` is one shared file — the harness appends `.summaries/0.7/RESULT_D3d.md` into it after the leg and before the postchecks.
