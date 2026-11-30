# TASK: D6b — Counting drill: hide the count behind `C`, reveal on demand, and give the drill 3 speeds of its own (1x/2x/4x) that never touch `GameSpeed`

## Files in scope
- `include/StrategyTrainer.hpp`
- `src/StrategyTrainer.cpp`
- `src/InputHandler.cpp`
- `include/LayoutDump.hpp`  ← **ADDED** to the manifest's scope: the `--print-layout` table is header-only, and milestone 5 (the reveal control resolves by name) cannot be met from `src/GameRenderer.cpp`
- `tests/test_practice_drill.cpp`
- `.summaries/0.7/RESULT_D6b.md`  ← write the round's report HERE, not the repo-root `RESULT.md`

**DROPPED from the manifest's SCOPE**
- `include/Constants.hpp` — operator decision D6b-3 forbids a new `GameSpeed` value; the 3 drill speeds are multipliers on `DRILL_ROUND_SECONDS`, which lives at `include/StrategyTrainer.hpp:194`. This file is read-only this round (read range cited below).
- `src/GameRenderer.cpp` — the Counting branch owns its whole screen inside `StrategyTrainer::draw()` (`src/StrategyTrainer.cpp:353-414`, which `return`s at `:414`); `GameRenderer` only dispatches `AppMode::StrategyTrainer` (`src/GameRenderer.cpp:149`) and needs no edit. The `--print-layout` rows come from `include/LayoutDump.hpp`.
- `tests/test_counting_box_label.cpp` — the U5 cases assert `Game::trueCountStatusLabel()`, which this round does not touch; the new "the label names the scale" assertion rides in `tests/test_practice_drill.cpp` (the shipped case at `:626-643` already covers the label).
- `CMakeLists.txt` — `tests/test_practice_drill.cpp` is ALREADY registered (`CMakeLists.txt:303`, verified this round); every new case rides in that one TU, so the file is never written.

## Read first
Repo root is `/home/william-ament/Documents/Quantum2`. Read NOTHING outside this list. Estimated read ≈ 23,750 tokens (measured `wc -c`/4), under the 25,000 cap.
- `.summaries/0.7/PHASE_D6b.md` lines 1-65 (whole, 8,215 B) — this item's manifest: milestones, gates, DONE_WHEN.
- `include/StrategyTrainer.hpp` whole (13,092 B) — where `countRevealed`, `drillSpeed`, the 3-speed enum and the pacing accessor go; `DRILL_ROUND_SECONDS` is at `:194`, `countingScreenLines()` is **static** at `:155`, `drillClock_` at `:193`.
- `include/DrillScorer.hpp` lines 120-200 (4,405 B) — the drill's production read-outs (`countLabel()`, `trueCount()`, `runningCount()`, `shoeIsOver()`, `summaryLines()`); read-only, never edited.
- `src/StrategyTrainer.cpp` lines 1-25 (1,092 B) — `centeredText()`, the only text drawer this screen uses.
- `src/StrategyTrainer.cpp` lines 227-290 (3,950 B) — `update()`: the Counting branch's cadence at `:235-240` (`drillClock_ < DRILL_ROUND_SECONDS`) — the ONE place the multiplier is applied.
- `src/StrategyTrainer.cpp` lines 343-415 (4,425 B) — the Counting branch's draw: `bandTop = h*0.30f`, `lineStep = 34.f` at `:356-357`, seat bands at `:368`, the `return` at `:414`.
- `src/StrategyTrainer.cpp` lines 581-655 (3,893 B) — `countingScreenLines()` (the count line at `:610-611`, the summary join at `:594-601`), `countingDrillActiveForTest()`, and the D6a seams incl. `countingSummaryLines()` at `:652-655`.
- `src/DrillScorer.cpp` lines 388-406 (1,115 B) — `summaryLines()`: the `"End of shoe: Running N True N"` line the hidden form must mask at the shoe's end. Read-only.
- `src/InputHandler.cpp` lines 40-90 (3,362 B) — `returnToMainMenu()` (the exit side, `:47-71`) and `openPracticeToolForTest()` (`:76-79`), the entry door the tests drive.
- `src/InputHandler.cpp` lines 118-140 (877 B) — the drill's `*ForTest()` read-outs; the shape to copy if a read-out is needed.
- `src/InputHandler.cpp` lines 596-655 (2,587 B) — `cycleGameSpeed()`: the main game's ONE speed lever. It must not gain a drill branch.
- `src/InputHandler.cpp` lines 826-951 (6,893 B) — `processTrainerEvents()`: the chooser paths, the drill arm sites (`:858-863`, `:898-903`), the trainer key switch (`:935-950`) where `C` and `F` are free.
- `include/InputHandler.hpp` lines 1-19 (563 B) — the include-order note and the class head.
- `include/InputHandler.hpp` lines 20-75 (4,353 B) — `cycleGameSpeedForTest(int)` at `:30` and `processTrainerEvents` at `:35` are already public: no header edit is needed to drive this round from a test.
- `include/Game.hpp` lines 260-272 (1,017 B) — `gameSpeedForTest()` / `setGameSpeedForTest()`, the seam the both-directions speed assertions use.
- `include/Constants.hpp` lines 1-60 (1,697 B) — `GameSpeed`'s 6 values and the `GameTiming` tables keyed off the last value: proof that NO new value is added. Read-only.
- `include/LayoutDump.hpp` lines 140-205 (4,816 B) — the append-a-section pattern (`simlab`, `tournament`) and the rule that no existing section's line changes a byte.
- `tests/test_layout_dump.cpp` lines 1-40 (1,376 B) — `Row` / `parse()` / `section()`, the by-name resolution the new case copies.
- `tests/test_layout_dump.cpp` lines 150-180 (1,138 B) — a whole section case, the shape to copy.
- `tests/test_practice_drill.cpp` lines 1-115 (4,584 B) — the file's helpers: `keyEvent()` (`:95-99`), `PracticeTool` (`:103-114`), `drill_shoe`, `seat_persisting_human`.
- `tests/test_practice_drill.cpp` lines 203-290 (4,308 B) — the shipped D6a case: the arm-then-drive pattern (`liveDrill().reset()` first, chooser Down/Enter, `game.setAppModeForTest`, `game.update(1.5f)`) and the two-size layout loop.
- `tests/test_practice_drill.cpp` lines 410-475 (2,793 B) — the shipped D6a summary case: it asserts `Running`/`True` appear in `countingScreenLines()`; it must be updated to reveal first, not deleted.
- `tests/test_practice_drill.cpp` lines 620-740 (6,663 B) — the label case (`:626`), the mask case (`:645`), the ASCII case (`:716`): the assertions that must stay green.
- `tests/test_practice_chooser.cpp` lines 420-452 (1,656 B) — the shipped C4a case asserting the count label appears on the screen's lines: it is OUT of scope, so the hidden form MUST keep carrying the label.
- `tests/test_counting_box_label.cpp` whole (2,526 B) — the U5 label contract (`"True Count"` / `"Betting Count (Reko)"`) the revealed line reuses verbatim.
- `include/PracticeChooser.hpp` lines 140-160 (836 B) — `countScaleLabel()`, the scale-naming label the hidden line must keep.
- `include/PresentationLayout.hpp` lines 105-130 (1,521 B) — `isSfmlSafeAscii()`, the U13 guard every new string is asserted with.
- `CMakeLists.txt` lines 295-312 (1,254 B) — proof `tests/test_practice_drill.cpp` is registered at `:303` (read-only; the file is not written).
- NEVER open: `src/GameRenderer.cpp` whole (28,825 tok), `src/Game.cpp` (27,522 tok), `src/InputHandler.cpp` whole (20,641 tok), `include/Game.hpp` whole, `include/nlohmann/json.hpp` (~229,993 tok — opening it dies with HTTP 400), `.summaries/0.4/CONTEXT.md`, `.summaries/0.7/LEDGER.md`, `.summaries/0.7/METRICS.jsonl`, anything under `build/`.

## Do exactly
1. **Write the failing tests FIRST and confirm they are red.** Append nine cases to `tests/test_practice_drill.cpp`, every `TEST_CASE` name starting with `Counting:hide:` and tagged `[CountingHide][D6b]` (the tag is what the gate RUNS):
   - `Counting:hide: the count is hidden by default and the emitted lines carry no count` — arm the drill (`drill::liveDrill().reset()` then `beginDrill(...)`), call `StrategyTrainer::countingScreenLines()`, and assert the line carrying `live.countLabel()` contains **no digit** and that no line contains `"(running "`. Today this is red: `src/StrategyTrainer.cpp:610-611` emits `label + ": " + std::to_string(trueCount()) + "   (running " + std::to_string(runningCount()) + ")"`.
   - `Counting:hide: C reveals the labelled count and C again hides it` — after the reveal, the count line carries `live.countLabel()` **and** `std::to_string(live.trueCount())` (the label names the scale, per C4a's rule); toggling again restores the digit-free form.
   - `Counting:hide: the count stays hidden at the shoe's end` — drive `game.update(1.5f)` until `trainer.shoeIsOver()`, and assert the panel's count-bearing summary line is masked while hidden (the Penetration / Hands played / Practice stack lines stay).
   - `Counting:hide: the drill's 3 speeds are distinct, ordered, positive and finite` — `trainer.drillRoundSeconds()` at the 3 speeds is `0.5f / 0.25f / 0.125f` (1x/2x/4x on `DRILL_ROUND_SECONDS`), strictly decreasing, `> 0`, `std::isfinite`, ratio exactly 1:2:4.
   - `Counting:hide: setting a drill speed leaves the main game's speed byte-equal` — `game.gameSpeedForTest()` identical before and after every drill-speed change.
   - `Counting:hide: cycling the main game's speed leaves the drill's pacing unchanged` — `input.cycleGameSpeedForTest(1)` x5, asserting `trainer.drillRoundSeconds()` never moves.
   - `Counting:hide: entering and leaving the drill leaves the main speed exactly as it was` — set a known main speed, enter the drill through `openPracticeToolForTest()` + Down + Enter, run frames, Escape, assert the speed is byte-equal (the round-trip, milestone 4).
   - `Counting:hide: the reveal control resolves by name from --print-layout at 1280x720 and 1024x640` — add `#include "GameRenderer.hpp"` and `#include "LayoutDump.hpp"` to this TU **after** `Game.hpp` (the include-order rule at `tests/test_layout_dump.cpp:19-24`), then resolve the new `counting` section's `count` and `reveal` keys by name at both sizes and assert each y is inside `[0, h]` and that the reveal row's label names the key `C`.
   - `Counting:hide: the footer names the reveal key and every new string is ASCII` — the last live line names `C`, and every emitted line passes `PresentationLayout::isSfmlSafeAscii`.
   These reference `StrategyTrainer::countRevealed()`, `setCountRevealedForTest(bool)`, `toggleCountRevealed()`, `DrillSpeed`, `drillSpeed()`, `setDrillSpeed()`, `cycleDrillSpeed(int)`, `drillRoundSeconds()`, `countingLineYAt(int, float)` — none exist, so the TU will not compile. Confirm red and paste the output into `.summaries/0.7/RESULT_D6b.md`:
   `cmake --build build -j2 2>&1 | grep -m3 countRevealed` and `ctest --test-dir build -R "Counting:hide:" 2>&1 | tail -4` (must match nothing).
2. **`.summaries/0.7/RESULT_D6b.md` first, with the contract line** (milestone 2). It must contain ONE line starting at column 0 (the harness folds this fragment into root `RESULT.md` before the postchecks, and the check greps `^REVEAL-CONTRACT:` there):
   `REVEAL-CONTRACT: hidden by default; C reveals/hides (named in the footer); no auto-reveal at the shoe's end; speeds Steady 1x = 0.5s, Brisk 2x = 0.25s, Rapid 4x = 0.125s on DRILL_ROUND_SECONDS = 0.5f; F cycles the drill's speed; the 3-second quiz hold is NOT scaled (D6c owns it); NO new GameSpeed value.`
   Also record the three OPEN_DECISIONS answers (a) the reveal key = `C`, named in the footer (operator D6b-1); (b) the count does NOT auto-reveal at the shoe's end — it stays hidden until the player reveals it (operator D6b-2), the ONE exception being D6c's quiz reveal after a WRONG answer, which D6c owns and must not be built here; (c) the 3 speed names and their pacing values as above (operator D6b-3). Paste the printed hidden/revealed line sets in (step 6 proves them non-vacuous).
3. **`include/StrategyTrainer.hpp`** — add, in code (never only in a comment, milestone 6):
   - `enum class DrillSpeed { Steady = 0, Brisk = 1, Rapid = 2 };` — a SEPARATE enum, appended; `GameSpeed` gains NO value.
   - `DrillSpeed drillSpeed_ = DrillSpeed::Steady;` plus `DrillSpeed drillSpeed() const`, `void setDrillSpeed(DrillSpeed)`, `void cycleDrillSpeed(int direction)`, and `float drillRoundSeconds() const` (returns `DRILL_ROUND_SECONDS / multiplier`, multipliers 1/2/4).
   - The count visibility, following the shipped shape of `countingScreenLines()` (it is **static** and reads the drill through `drill::liveDrill()`, so the visibility state is a shared module-scope state, exactly like the drill singleton): `static bool countRevealed();`, `static void toggleCountRevealed();`, `static void setCountRevealedForTest(bool);` backed by `inline static bool countRevealed_ = false;` (C++17 inline member; the tests target is C++20).
   - `static float countingLineYAt(int index, float h);` — the ONE line-geometry source (`h * 0.30f + index * 34.f`), used by `draw()` and by `LayoutDump.hpp`.
   Keep the D6a header convention (`:161-163`): the doc comments must NOT name `countRevealed` / `drillSpeed` — the token must exist only in the declarations.
4. **`src/StrategyTrainer.cpp`** —
   - `update()` (`:235-240`): replace the bare `DRILL_ROUND_SECONDS` comparison with `drillRoundSeconds()`. Nothing else in `update()` moves; the drill stays on the ONE engine and the ONE shoe.
   - `countingScreenLines()` (`:586-628`): when `countRevealed_` is false, emit `live.countLabel() + ": hidden - press C to reveal"` in place of the `:610-611` line — the label stays (the shipped C4a case at `tests/test_practice_chooser.cpp:420-452` requires it), the digits go. When revealed, emit today's line verbatim. Append ONE footer line naming the controls, ASCII, e.g. `"C: show the count    F: speed Steady (1x)"` / `"C: hide the count    F: speed Rapid (4x)"`. On the shoe-over path (`:594-601`) keep every summary line from `live.summaryLines()` verbatim when revealed; when hidden, replace only the `"End of shoe: Running N True N"` line with `"End of shoe: the count is hidden - press C to reveal"` and keep the Penetration / Hands played / Practice stack lines. Do NOT touch `countingSummaryLines()` (`:652-655`) — it is the drill's own seam.
   - `draw()` (`:353-414`): take the line y from `countingLineYAt(i, h)`; keep the seat bands, the dealer card and the `return` at `:414` exactly as they are.
5. **`src/InputHandler.cpp`** — in `processTrainerEvents()` (`:826-951`), add ONE key case per key, each naming its action, in the Counting branch's key path: `Key::C` → `game.trainer->toggleCountRevealed()`; `Key::F` → `game.trainer->cycleDrillSpeed(1)`. `C` and `F` are unbound in this handler (verified: `Key::C` is bound only at `:1443`/`:1981`, in other handlers; `Key::F` appears nowhere in the repo). At BOTH drill arm sites (`:858-863` and `:898-903`) set the count hidden (`setCountRevealedForTest(false)`) and leave the drill speed at its default. **Never read or write `game.gameSpeed` from the drill path** — do not touch `cycleGameSpeed()` (`:603-653`), `adjustValue()` (`:659-674`) or the wheel scrub (`:1682-1720`).
6. **`include/LayoutDump.hpp`** — append ONE new section at the END of `dump()` (after the `progress` block, `:271-302`), keyed `counting`, emitting `count` (the count line, index 1) and `reveal` (the footer line, the last index of the live line set) via `StrategyTrainer::countingLineYAt(i, worldH)` and `StrategyTrainer::countingScreenLines().size()`; add `#include "StrategyTrainer.hpp"` (safe: `Game.hpp` only forward-declares it, and `src/GameRenderer.cpp:13` already includes both). No existing section's line changes a byte — that is what keeps `tests/test_layout_dump.cpp`, `tests/test_daily_summary.cpp` and `tests/test_tournament_mode.cpp` green.
7. **Update the shipped D6a summary case** (`tests/test_practice_drill.cpp:410-473`) so it reveals the count first (`StrategyTrainer::setCountRevealedForTest(true)`) before asserting `Running`/`True` appear in `countingScreenLines()`. Do not delete it, and do not weaken its penetration/hands assertions.
8. **Prove non-vacuity, then re-run the full suite.** Flip the default to revealed, watch `Counting:hide: the count is hidden by default...` go red, capture the printed hidden/revealed line sets into `RESULT_D6b.md`, restore the default and watch it go green. Then `cmake --build build -j4 && ctest --test-dir build --output-on-failure`, then `ctest --test-dir build -R "Counting:hide:" 2>&1 | tail -4` (must read `100% tests passed`), then `n=$(ctest --test-dir build -N | grep -c "Test *#")` and record `$n` (baseline measured this round: **805** at HEAD `7509d76`; floor 686 at `c815905`). Finish with `git status --porcelain` showing only the six scope files.

## Acceptance
- The nine `Counting:hide:` cases went **red first** (compile-red on `countRevealed`), printed the visible count, and are **green** — `ctest --test-dir build -R "Counting:hide:"` prints `100% tests passed`.
- The default panel lines carry **no** running count and **no** true count, and the hidden count line carries the scale label with **no digits**.
- `C` reveals the labelled count; `C` again hides it; the hidden form carries no digits.
- The count stays hidden at the shoe's end (the summary's count line is masked; Penetration / Hands played / Practice stack stay).
- The drill's 3 speeds are distinct, ordered, positive, finite (`0.5 / 0.25 / 0.125` s) and **separate from `GameSpeed` in both directions**: setting a drill speed leaves `game.gameSpeedForTest()` byte-equal, cycling the main speed leaves `drillRoundSeconds()` unchanged, and entering + leaving the drill round-trips the main speed exactly.
- **No new `GameSpeed` value** (`include/Constants.hpp` unmodified; its last value is still `Gamer`).
- The reveal control's label resolves **by name** from `--print-layout` at 1280x720 and 1024x640.
- `grep -q countRevealed include/StrategyTrainer.hpp` and `grep -q drillSpeed include/StrategyTrainer.hpp` both hit **declarations**, not comments.
- `.summaries/0.7/RESULT_D6b.md` carries the `REVEAL-CONTRACT:` line at column 0 (the harness folds it into root `RESULT.md`; root `RESULT.md` is NOT rewritten).
- Suite at or above the starting count (805) and at or above the 686 floor; the tree is clean apart from the six scope files.

## Guardrails
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state → no check.
- Gates RUN their cases: `ctest --test-dir build -R "Counting:hide:" 2>&1 | tail -4 | grep -q "100% tests passed"`. Never count tests as the gate. The `-ge 686` floor is the harness's, not the coder's, and it only COUNTS tests (trap 32).
- APPEND, never INSERT: `GameSpeed`'s last value keys the speed tables in `include/Constants.hpp` — do NOT add a value. The drill's 3 speeds are a SEPARATE enum, appended.
- ONE ENGINE, ONE RNG: the drill runs on the SAME engine and NPC driver as D6a; a drill speed scales the drill's pacing ONLY. A drill session must not touch the profile: the ONE predicate is `persistsProgress()`. The 3-second quiz hold (D6c's answer 8) is NOT scaled by the multiplier — do not build it.
- WORLD UNITS, never window pixels; the reveal control's label resolves by name from `--print-layout` at 1280x720 and 1024x640. ASCII only into `sf::Text`. NEVER touch `~/.local/share/blackjack/saves/`.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file (`countRevealed`, `drillSpeed` in `include/StrategyTrainer.hpp`).
- READ_BUDGET is `wc -c`/4 and must stay under ~25,000 tokens: read the ranges cited, nothing else.
- The report goes in `.summaries/0.7/RESULT_D6b.md`. Root `RESULT.md` is ONE shared file — do NOT rewrite it (on the 0.6 slate a round that rewrote it destroyed two predecessors' reports).
- One item only: D6b. No D6c/D6d work, no "while I'm here" changes, no edits outside the six scope files.

## Do NOT touch
- `src/StatsDashboard.cpp`
- `src/Replay.cpp`
- `src/SimLabSurface.cpp`
- `include/nlohmann/json.hpp`
- `.summaries/0.4/CONTEXT.md`
- `.summaries/0.6/LEDGER.md`
- `.summaries/0.6/METRICS.jsonl`

Additional paths this round must leave alone (added by the planner, all verified to exist):
- `include/Constants.hpp` — no new `GameSpeed` value; read-only.
- `include/DrillScorer.hpp` and `src/DrillScorer.cpp` — the count masking is display-only, in `countingScreenLines()`; the drill's own `summaryLines()` (`src/DrillScorer.cpp:391-405`) stays verbatim.
- `tests/test_practice_chooser.cpp` — the shipped C4a case (`:420-452`) asserts the count label is on the screen's lines; the hidden form must keep the label so it stays green.
- `CMakeLists.txt` — `tests/test_practice_drill.cpp` is already registered at `:303`.
- `RESULT.md` (repo root) — the harness folds the fragment in; never rewrite it.
- `include/Game.hpp`, `src/Game.cpp`, `src/GameRenderer.cpp`, `include/ValueControl.hpp`, `tools/visual_check/` — no edit this round.

## Carry over
- D6c owns the quiz reveal after a WRONG answer (operator D6b-2's ONE exception) and the 3-second post-answer hold; that hold is NOT scaled by the 1x/2x/4x multiplier — D6c reads `drillRoundSeconds()` and applies the hold separately.
- `countRevealed_` is a shared module-scope state (mirrors `drill::liveDrill()`): every case must set it explicitly at the top, exactly like the shipped `drill::liveDrill().reset(); // arm before asserting (the static is shared across the binary)`.
- `C` = reveal, `F` = cycle the drill's speed; both are named in the footer line `countingScreenLines()` appends, and both are consumed inside `processTrainerEvents()`'s Counting path.
- The `counting` section of `--print-layout` (keys `count`, `reveal`) is the seam D6c's quiz box appends its own keys to — append, do not edit the two existing lines.
- The shipped D6a summary case (`tests/test_practice_drill.cpp:410-473`) now reveals first; a later round that changes the shoe-end contract must keep that reveal call in place.
- Measured this round: HEAD `7509d76`, suite **805** registered, D6a landed at `393a021` (6/6 postchecks green, verdict FAIL on `read_budget` only) — keep the read list to the cited ranges.
