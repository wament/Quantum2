# TASK: D3c — leak rows never flag a forced action and never accuse a split hand: restore the halted attempt, wire it to D3d's landed signal, and write the report the last leg never produced

## Files in scope
- `src/StatsDashboard.cpp` — the forced-play filter (`forcedActionSkipped`) + the provenance label in `appendSituationLabel`
- `include/StatsDashboard.hpp` — the `forcedActionSkipped` declaration in `namespace statsdashboard`
- `tests/test_leak_report.cpp` — the five `[Leaks][forced]` cases
- `tests/fixtures/leak_forced.json` — the reproducing forced shoe (new file; restore it from the cache copy)
- `.summaries/0.7/RESULT_D3c.md` — the round's report (the harness folds it into root `RESULT.md`; the `FORCED-RULES:` line lives here)

**DROPPED from the manifest's SCOPE**
- `CMakeLists.txt` — the suite is an explicit source list and `tests/test_leak_report.cpp` is already registered at `CMakeLists.txt:280`; every new case goes in that existing TU, so this file is read-only this round and must show no diff. Declaring it would make `scope_complete` demand a change that must not happen.

## Read first
(≈81,700 chars ≈ 20,400 tokens total; read NOTHING outside this list. `src/Game.cpp`, `src/BasicStrategy.cpp`, `CMakeLists.txt` and the cache files are READ-ONLY — never edit them.)

- `/home/william-ament/.cache/hetero_phase/halted/D3c-20261129-142841/MANIFEST.txt` (whole, 1.4k) — why the last leg FAILED: `scope_complete,read_budget,coder_finished_clean`, and the one red postcheck was the missing report
- `/home/william-ament/.cache/hetero_phase/halted/D3c-20261129-142841/untracked/tests/fixtures/leak_forced.json` (whole, 4.2k) — the checked-in-quality fixture for the forced shoe; restore it verbatim, do not paraphrase
- `/home/william-ament/.cache/hetero_phase/halted/D3c-20261129-142841/work.patch` (whole, 25.1k) — the prior attempt: the filter, the label, the five tagged cases. It is the work to restore, not to rewrite
- `src/StatsDashboard.cpp` lines 700-985 — the whole leak path: the reader walk (`leakDeviationsFromShoes` 727-872), the splittability guard (879-882), D3b's `leakSourceExcluded` (887-890), `appendSituationLabel` (908-923), `formatLeakRows` (946-964), `leakRows`/`leakTotal` (966-982)
- `src/StatsDashboard.cpp` lines 25-50 — the file-local `handFromCards` the reader prices each play with
- `include/StatsDashboard.hpp` lines 36-62 — the `statsdashboard` namespace block where `forcedActionSkipped` is declared, next to `handIsSplittable` and `leakSourceExcluded`
- `include/StatsDashboard.hpp` lines 245-275 — the Leaks tab API (`setLeakShoes`, `leakRows`, `formatLeakRows`): one formatter, no second
- `include/GameRecord.hpp` lines 14-33 — `DeviationRecord`: D3d LANDED `isSplit`/`forcedAction` at :30-31 (the prior patch's "not landed" comment is now false)
- `include/GameRecord.hpp` lines 142-160 — `HandOutcome`: the shape the reader walks, and why it carries NO forced/split flag
- `include/Hand.hpp` lines 15-80 — the signals: `isSplitAce()` :22, `splitAceNeedsMoreCards()` :24, `isBust()`/`getValue()`/`canSplit()`
- `include/ActionEV.hpp` lines 55-80 — `struct Leak` (the fields the row builder may read; no new field, file is out of scope)
- `include/ActionEV.hpp` lines 210-225 — `leakReportFor`: ranking + the one-cent floor, untouched
- `src/Game.cpp` lines 1795-1830 — the three FORCED sites: split-ace forced stand :1804, bust finish :1818, auto-finish at 21 :1823
- `src/Game.cpp` lines 2076-2092 — where D3d stamps `record.isSplit` / `record.forcedAction` (:2086-2087) — the signal's definition, cited in the report
- `src/BasicStrategy.cpp` lines 95-165 — the rules-aware chart the rows are graded by (SOFT/PAIRS/SURRENDER/HARD dispatch); read to cite rows, change nothing
- `tests/test_leak_report.cpp` lines 1-56 — includes and `namespace fs`
- `tests/test_leak_report.cpp` lines 580-625 — the test-side `handFromCards` the new cases assert the guard with
- `tests/test_leak_report.cpp` lines 795-940 — `splitFixturePath`/`readSplitShoe` (the fixture-reading pattern to copy) and `printHandEvidence` (prints every produced row verbatim — use it, do not reinvent it)
- `tests/test_leak_report.cpp` lines 960-1160 — the D3a `[Leaks][phase]` cases, including the two that assert the row bytes `pair 10,10 (20) vs 6` at :1002 and :1134 (the patch updates both to the provenance form)
- `tests/test_leak_report.cpp` lines 1837-1860 — the last case, asserting the `16 vs 10` row bytes survive
- `tests/fixtures/leak_split.json` lines 1-60 — the fixture shape (rounds/hands/cards/actions/wager/note) the new fixture must match
- `CMakeLists.txt` lines 276-282 — proof that `tests/test_leak_report.cpp` is already registered (read-only)

## Do exactly
1. **Write the failing test FIRST and confirm it is red.** Restore the prior attempt's five tagged cases into `tests/test_leak_report.cpp` (from `work.patch`) and restore the fixture with `cp -a /home/william-ament/.cache/hetero_phase/halted/D3c-20261129-142841/untracked/tests/fixtures/leak_forced.json tests/fixtures/leak_forced.json`. FIRST_RED_TEST = **`Leaks:forced: a split ace that received a card books no leak for its forced stand`** (`[Leaks][forced]`): it is red today because `statsdashboard::forcedActionSkipped` does not exist (the TU will not compile) and, once it compiles, the ledger prices the forced stand as `soft 17 vs 6   you stood, doubled was right   $0.04 at $ 100`. Run `cmake --build build -j4 && ctest --test-dir build -R "Leaks:forced:" --output-on-failure 2>&1 | tee /tmp/d3c_red.log` and **keep the printed accusing rows** — they are the "before" evidence.
2. **Apply the filter, per PLAY, not per hand.** `git apply --3way /home/william-ament/.cache/hetero_phase/halted/D3c-20261129-142841/work.patch` — it lands with conflicts in all three files because D3b/D3d moved the context. Resolve by keeping BOTH sides (D3b's `leakSourceExcluded` block AND D3c's `forcedActionSkipped` block). Then `grep -n '<<<<<<<\|>>>>>>>' src/StatsDashboard.cpp include/StatsDashboard.hpp tests/test_leak_report.cpp` must print nothing. The named rule is `statsdashboard::forcedActionSkipped(const Hand& atPlay, char played, bool splitAceHand)`, called inside the play walk right after the splittability guard, returning true for (i) `atPlay.getValue() == 21`, (ii) `splitAceHand && played == 'S'`, (iii) `atPlay.isBust()`.
3. **Fix the two stale comments** (the prior patch wrote them before D3d landed). In `include/StatsDashboard.hpp` and `src/StatsDashboard.cpp`, replace every claim that `DeviationRecord` has nine fields / that D3d "has not landed" with the truth: the signal exists at `include/GameRecord.hpp:30-31` and is stamped at `src/Game.cpp:2086-2087`; the reader derives locally because it walks `ShoeRecord`/`HandOutcome` (`include/GameRecord.hpp:142-160`), which carries no such flag. Do not add a second filter and do not touch `include/GameRecord.hpp`.
4. **Provenance label** (operator decision 2026-11-28, answer 4): in `appendSituationLabel`, a row whose `actionTaken == 'P'` renders the pair BEFORE the total it became — `split 7,7 -> 14 vs 9`, `split A,A -> 21` (pairValue 11 renders as `A`, never `11`). A pair-flagged play that is NOT a split keeps its existing `pair N,N (T) vs D` bytes. ASCII only. `formatLeakRows` stays the ONE builder; `ActionEV.hpp` is out of scope, so the `hand N` child-index half of the operator's example is NOT built this round — record that in the report as the follow-up it is.
5. **Milestone: the report.** Write `.summaries/0.7/RESULT_D3c.md` (NOT root `RESULT.md`) containing: a line starting at column 0 with `FORCED-RULES:` naming every rule and the signal each reads with file:line; every produced row **verbatim, before and after** (paste the `printHandEvidence` output); the restore commands used and what was repaired; the manifest amendment (`TIMEOUT 3600 → 5400`, both prior legs overran); and the two OPEN_DECISIONS answers — (a) the wording of any produced row that is correct-by-chart yet reads as an accusation, quoted exactly, with the chart row that produced it, and (b) any cause of a forced action D3d's signal cannot express, named as a follow-up item (the reader rebuilds from `HandOutcome`, which has no `isSplit`/`forcedAction`; the split-ace forced stand is only inferable from cards).
6. **Milestone: the ledger is NOT silenced.** Confirm case (e) — `Leaks:forced: an unforced deviation still books exactly one row` — books the 7,7-vs-9 split AND its 15-vs-9 child AND the 16-vs-10 leak. A filter that empties the ledger is a bug, not a win.
7. **Re-run the FULL suite**: `cmake --build build -j4 && ctest --test-dir build --output-on-failure`, then `ctest --test-dir build -N | grep -c "Test *#"` (expect 787 → 792; floor 686 is the harness's, never yours to chase). Then the four gates: `grep -q forcedActionSkipped src/StatsDashboard.cpp`; `ctest --test-dir build -R "Leaks:forced:" 2>&1 | tail -4 | grep -q "100% tests passed"`; `test -f tests/fixtures/leak_forced.json`; `grep -q "^FORCED-RULES:" .summaries/0.7/RESULT_D3c.md`. Leave the tree with only the five scope files modified; commit nothing.

## Acceptance
- The five `[Leaks][forced]` cases went **red first**, printed the accusing rows verbatim, and are green: `ctest -R "Leaks:forced:"` reports `100% tests passed`.
- **Zero rows for a forced action**: no row for the split-ace stand, none for a stand recorded at 21, none for a play recorded on a bust hand.
- **No row attributes a split to a post-split hand**; every split row names the pair it was priced at, pair-before-total, ASCII-safe, and survives `truncateLeakRow` un-cut.
- **A genuine unforced leak still books** (7,7-vs-9 split, its 15-vs-9 child, 16-vs-10) — the ledger is not silenced.
- `forcedActionSkipped` exists as a named, called symbol in `src/StatsDashboard.cpp` (not in a comment); `tests/fixtures/leak_forced.json` is checked in; `.summaries/0.7/RESULT_D3c.md` carries a column-0 `FORCED-RULES:` line naming every rule and the signal it reads.
- `BasicStrategy` and `include/GameRecord.hpp` are byte-identical; full suite green at ≥ its starting count.

## Guardrails
- The chart is NOT negotiable: `BasicStrategy::getRecommendedAction` stays byte-identical. A row the chart says is correct is CORRECT — if it reads wrong, that is WORDING, and it goes in the report, not into the tables.
- READ the signal, do NOT redefine it: `include/GameRecord.hpp` is D3d's. A cause it cannot express is a named follow-up in the report, never a widening of D3d.
- Append, never insert: no new `Tab`, no new `DeviationRecord` field, no new `ActionEV::Leak` field, no second formatter, no second filter.
- A POSTCHECK greps a file for a token: never write `FORCED-RULES:` at column 0 in root `RESULT.md` by hand, and never write `forcedActionSkipped` only in a comment.
- ASCII only into `sf::Text`; world units, never window pixels; one engine, one RNG (headless `Game(true)`, `Deck::shuffleWithSeed`); `persistsProgress()` is the one write predicate; never touch `~/.local/share/blackjack/saves/`; no per-test `$HOME` guard.
- No on-screen check this round: `tools/visual_check/check_leak_legibility.py` measures ink and truncation, not row text, and is out of scope — leave it alone.
- Report discipline: write ONLY `.summaries/0.7/RESULT_D3c.md`; root `RESULT.md` is one shared file and rewriting it erases predecessors.
- No git mutation (no commit, no checkout, no stash); the harness commits. Keep `git status --porcelain` limited to the five scope files.
- Do not start any other Part A/Part B item; do not "while I'm here" anything.

## Do NOT touch
- include/GameRecord.hpp
- src/GameRenderer.cpp
- src/Game.cpp
- src/InputHandler.cpp
- include/nlohmann/json.hpp
- .summaries/0.4/CONTEXT.md
- .summaries/0.6/LEDGER.md
- .summaries/0.6/METRICS.jsonl
- src/BasicStrategy.cpp, include/BasicStrategy.hpp, include/ActionEV.hpp, src/ActionEV.cpp, CMakeLists.txt, tools/visual_check/check_leak_legibility.py, RESULT.md (root)

## Carry over
- The prior leg's code was GOOD (gate True, 736→741, 4/5 postchecks green); it FAILED on `scope_complete` because `.summaries/0.7/RESULT_D3c.md` was declared and never written — the report is this round's deliverable, not an afterthought.
- `git apply` (no `--3way`) fails on this patch: D3b's `leakSourceExcluded` and D3d's record stamping moved the context. Use `--3way` and keep both sides.
- Operator: raise this item's `TIMEOUT` in `.summaries/0.7/PHASE_D3c.md` from 3600 to 5400 — legs ran 3943 s and 4802 s; the report is what gets lost when a leg overruns.
- Follow-up named in the report: carry `isSplit`/`forcedAction` onto `HandOutcome`/`RoundRecord` so the from-shoes reader reads the signal instead of re-deriving it from cards.
- Follow-up named in the report: the operator's full `split 7,7 -> hand 1: 15 vs 2, stood` parent+child form needs a hand index on `ActionEV::Leak` (out of scope here); this round ships the pair-before-total provenance only.
- Suite is 787 at `4d94149`; expect 792 after this round. The 686 floor is measured at `c815905` by the harness, never by the coder.
