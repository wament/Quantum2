# TASK: D6c — restore the preserved count-quiz work, resolve the ONE InputHandler conflict, and land a GREEN gate (the 3 RED checks, nothing else)

## Files in scope
- `include/StrategyTrainer.hpp`
- `src/StrategyTrainer.cpp`
- `src/InputHandler.cpp`
- `include/LayoutDump.hpp`
- `tests/test_practice_drill.cpp`
- `.summaries/0.7/RESULT_D6c.md`

**DROPPED from the manifest's SCOPE**
- `src/GameRenderer.cpp` — the Counting panel and the count box are drawn by `StrategyTrainer::draw()` (the box block reads `quizLines()` / `countingBoxYAt()`); GameRenderer is not on the path. Both preserved patches touch it zero times (verified: neither `work.patch` carries a `diff --git a/src/GameRenderer.cpp` header). Declaring it would make `scope_complete` demand a change to a file that must not move.
- `src/DrillScorer.cpp` — ONE SCORER means the quiz reads the scorer's existing `runningCount()` / `trueCount()`; it changes nothing in the scorer. Neither patch touches it.
- `include/DrillScorer.hpp` — read-only reference for the coder (it is in the read list as a range), no edit. Neither patch touches it.
- `CMakeLists.txt` — `tests/test_practice_drill.cpp` is already registered at `CMakeLists.txt:303`; the quiz cases live in that existing TU, so the explicit source list does not change. Neither patch touches it.
- Added to scope (widening, recorded): `include/LayoutDump.hpp` — milestone 5 requires the box, its border state and its prompt to resolve BY NAME from `--print-layout`; the `counting` section is emitted by `layoutdump::dump()` in that header, and both preserved patches write it.

## Read first
Ranges are **post-restore** (measured on the tree after step 0 below: `include/StrategyTrainer.hpp` 371 lines, `src/StrategyTrainer.cpp` 1185, `src/InputHandler.cpp` 2118, `include/LayoutDump.hpp` 354, `tests/test_practice_drill.cpp` 2079). Re-derive each with the named `grep -n` and read the stated span. Total ≈ 71,750 chars ≈ **17,940 tokens** (project cap 18,694 — rule 1: a bigger window does not fix a reading round, it enlarges it). **Never open a file whole outside these ranges.** The two `work.patch` files (33,183 B and 68,419 B) are NEVER read — step 0 applies them mechanically.
- `.summaries/0.7/PHASE_D6c.md` lines 1-14 — the item's own ground truth and HARD_RULES (ONE SCORER, Reko asks once, the focus seam, world units, the floor-vs-gate rule).
- `.summaries/0.7/PHASE_D6c.md` lines 43-63 — FIRST_RED_TEST, the six MILESTONES, OPEN_DECISIONS (the operator's answer 8), POSTCHECK, DONE_WHEN.
- `/home/william-ament/.cache/hetero_phase/halted/D6c-20261130-222927/MANIFEST.txt` whole — the base attempt: died STALL/exit 137 with 5/5 postchecks green; carries the restore commands.
- `/home/william-ament/.cache/hetero_phase/halted/D6c-20261201-155358/work.patch` — **do not read**; its `MANIFEST.txt` (whole) records why the second leg failed: 5/5 postchecks green, **gate red**, read_budget 217%, coder died mid-round.
- `.summaries/0.7/RESULT_D6c.md` lines 1-27 — the `QUIZ-CONTRACT:` line (column 0, keep it byte-identical) and the three open-decision answers you are continuing, not rewriting.
- `.summaries/0.7/RESULT_D6c.md` lines 175-243 — the prior restore record: the conflict decision (focus rule FIRST, D6e's deck block below it) and the repair of the gate's one red test.
- `include/StrategyTrainer.hpp` lines 215-340 — the quiz's ONE named state: `enum class QuizStage`, `quizActive()` (the postcheck token, a **declaration** at `:236`), `quizPaused()`, `askQuiz()`, `submitQuizAnswer()`, `appendQuizKey()`, `quizBackspace()`, `setQuizForTest`, `quizLines()`, `countingBoxYAt()`, `QUIZ_HOLD_SECONDS = 3.0f`, the inline statics.
- `src/StrategyTrainer.cpp` lines 370-445 — the pause GATE in `update()` (the `return` precedes `drillClock_ += deltaTime`) and the `askQuiz()` call after the round settles.
- `src/StrategyTrainer.cpp` lines 570-615 — the box drawn in `draw()`: the border colour per stage, world units from `countingBoxYAt`.
- `src/StrategyTrainer.cpp` lines 880-1110 — the quiz definitions: `askQuiz`, `appendQuizKey`, `quizBackspace`, `submitQuizAnswer` (grades against `drill::liveDrill().runningCount()` then `trueCount()`), `quizLines()`, `countingBoxYAt()`, `quizHoldSeconds()`.
- `src/InputHandler.cpp` lines 925-1045 — the click suspension, the focus rule (digits / `Add` / `Subtract` / `Backspace` / Enter-Space submit / Escape, `default: return;`), D6e's deck-key block, and the five-play switch that must run byte-for-byte when the box is closed.
- `include/LayoutDump.hpp` lines 318-354 — the `counting` section's `prompt` / `box` / `border` rows appended at its END; y from `countingBoxYAt`.
- `include/DrillScorer.hpp` lines 118-150 — `beginDrill(..., CountScale)`, `trueCount()`, `runningCount()` — the ONE scorer (read-only).
- `tests/test_practice_drill.cpp` lines 250-300 — the file's own helpers: `type_into_box` (`:259`) and `drive_shoe_closed_box` (`:279`), the drive the pause forces on every raw cadence loop.
- `tests/test_practice_drill.cpp` lines 690-712 — the D6a seat case the pause starves (the rewired drive at `:702`).
- `tests/test_practice_drill.cpp` lines 1005-1032 — `arm_and_deal`, the D6e drive the pause starves.
- `tests/test_practice_drill.cpp` lines 1575-1630 — the FIRST_RED_TEST case: the ask, and the assertion that the emitted lines carry NO answer.
- `tests/test_practice_drill.cpp` lines 1817-1953 — the focus-rule case (both directions) and the pause/hold case: the case that came back red in the last gate.
- `tests/test_practice_drill.cpp` lines 1954-1998 — the by-name layout case at 1280x720 and 1024x640.
- `tests/test_practice_drill.cpp` lines 2028-2079 — the no-profile-write case (`persistsProgress()`, byte-identical profile).

## Do exactly
0. **Restore mechanically — do not rewrite, do not tidy.** `cd /home/william-ament/Documents/Quantum2`, then, in this order (verified against today's tree at HEAD `8b400b3`):
   - `P1=/home/william-ament/.cache/hetero_phase/halted/D6c-20261130-222927/work.patch` and `P2=/home/william-ament/.cache/hetero_phase/halted/D6c-20261201-155358/work.patch`
   - `git apply --include='tests/*' --exclude='RESULT.md' "$P1"` → **exit 0** (lands the ten tagged cases + the drives; this is the RED state).
   - `git apply --exclude='tests/*' --exclude='RESULT.md' --3way "$P1"` → **exit 1 by design**: 4 files apply cleanly, ONE conflict `UU src/InputHandler.cpp` (markers at 986 / 1002 / 1036).
   - `git apply --exclude='RESULT.md' "$P2"` → **exit 0** (lands the test-side repairs: the gate's one red test at `:1895`, the non-vacuity half, the rewired drives). It changes **nothing** in `src/InputHandler.cpp` — the conflict is still yours.
   - **NEVER** apply a `RESULT.md` hunk and **NEVER** open or edit repo-root `RESULT.md`.
   - Resolve the ONE conflict: keep the **D6c focus-rule block** (`>>>>>>> theirs` side) **FIRST**, then D6e's deck-key block (`<<<<<<< ours` side) below it separated by one blank line, then the untouched `switch`. Reason (already on the record at `RESULT_D6c.md:197-202`): the focus rule's contract is "EVERY other key returns", so the deck key must not fire behind an unanswered box.
   - **Clear the unmerged index stages** — this is what killed the whole C queue on 2026-12-01 (commit `4025f49`): `git add src/InputHandler.cpp && git reset -q -- src/InputHandler.cpp`, then `git ls-files -u | wc -l` must print **0** and `grep -rn '^<<<<<<<' src include tests` must print **nothing**.
   - **Never run the `rm -rf` line** in either MANIFEST.txt — the cache copy is the only other copy of this work.
   - `cmake --build build -j4 > /tmp/b.log 2>&1; tail -3 /tmp/b.log` → exit 0.
1. **Write the failing test FIRST and confirm it is red.** Test id: **`Counting:quiz: at a round end the quiz is asked and the emitted lines carry no answer`** (`tests/test_practice_drill.cpp:1581`, tag `[CountingQuiz][D6c]`, name carries `Counting:quiz:`). Prove it red **before** the engine half is in, and paste both outputs into the report: (a) `ctest --test-dir build -R "Counting:quiz:" 2>&1 | tail -4` → `No tests were found!!!`; (b) `cmake --build build -j4` → compile-red, `grep -m 3 -E 'quizActive|QuizStage' /tmp/red_build.log` → `'quizActive' is not a member of 'StrategyTrainer'`. Then finish step 0 and prove non-vacuity: comment out `askQuiz()` at `src/StrategyTrainer.cpp:436`, rebuild, `ctest --test-dir build -R "Counting:quiz:"` → `40% tests passed, 6 tests failed out of 10`; restore the call, rebuild, `100% tests passed, 0 tests failed out of 10`.
2. **Write the report fragment EARLY, before the long suite** (the last leg died before it wrote, and the fold had no body). Append this round's section to `.summaries/0.7/RESULT_D6c.md`; keep the `QUIZ-CONTRACT:` line at line 3 byte-identical (the harness folds this file into root `RESULT.md`, which is what makes the `^QUIZ-CONTRACT:` check green — it is green today and must stay green).
3. **Milestone 1-2 record** — the report prints the ASKED / WRONG / ESCALATED / GREEN / REKO / NEGATIVE line sets captured with `./build/Blackjack2Tests -s -v high "[CountingQuiz]" > /tmp/q.log 2>&1; grep -o 'COUNTING-QUIZ.*' /tmp/q.log`, and answers the three open decisions: (a) the shoe **PAUSES** while the box is open (operator answer 8) — a gate on the cadence tick, not a timer change; (b) the quiz is **ON by default** for the Counting branch, no modifier, no toggle built this round; (c) **no streak is scored into anything durable** — say plainly that a profile write would be a NEW durable write and is deliberately not built.
4. **Milestone 3 — ONE scorer.** The answer is graded only against `drill::liveDrill().runningCount()` / `trueCount()`. The quiz keeps NO count of its own. Wrong running count → `QuizStage::Wrong` + the reveal row naming the running count; right → `QuizStage::True` (Hi-Lo) → right → `QuizStage::Green`. Reko: `trueCount() == runningCount()`, so ask ONCE and go green — assert the true-count wording never appears, and print the scale label.
5. **Milestone 4 — the five plays suspended and RESTORED exactly.** Box open: `Num0`-`Num9`, `Add`, `Subtract`, `Backspace` edit the buffer; Enter/Space submits; H/D/S/P/R, `C`, `F`, the deck key and the action-button click reach nothing (assert through the read-out they MOVE — `shoeRemaining()`, `printedSeed()`, `printedDecks()` — so the check is non-vacuous). Box closed: the switch runs byte-for-byte as today. **Append, never INSERT; do not reorder, do not add a case, do not reformat.** The case at `:1817` asserts both directions; the box-closed half asserts **today's** Enter behaviour (D6e's manual restart re-enters a FRESH shoe at the deck count in play: `shoeRemaining() == decksInPlay * 52 + 1` AND `!= shoeBefore`) — that repair is already in the restore at `:1895`; verify it, do not re-litigate it.
6. **Milestone 5 — the box resolves BY NAME.** The `prompt` / `box` / `border` rows sit at the END of the `counting` section in `include/LayoutDump.hpp` with y from `countingBoxYAt` — the same source `draw()` asks. No existing section's line changes a byte (that is what keeps `tests/test_layout_dump.cpp`, `tests/test_daily_summary.cpp`, `tests/test_tournament_mode.cpp` green). Assert at 1280x720 and 1024x640.
7. **Milestone 6 — the postcheck token.** `quizActive` in `include/StrategyTrainer.hpp` is a **declaration** (`:236`), never a comment. Do not write `quizActive`, `Counting:quiz:` or `QUIZ-CONTRACT` into a comment in a file a postcheck greps.
8. **Re-run the full suite DETACHED** — the leg exceeds the tool's 30 s window and this is exactly what livelocked one coder and killed another mid-round: `cmake --build build -j4 > /tmp/b.log 2>&1 && ctest --test-dir build -j8 --output-on-failure -E "Bench" > /tmp/gate.log 2>&1 &` then poll `tail -3 /tmp/gate.log`. Finish with `ctest --test-dir build -R "Counting:quiz:" 2>&1 | tail -4`, `-R "Counting:"`, `-R "Counting:table:"`, `-R "Counting:decks:"`, `-R "Practice:available:"` (the out-of-scope case at `tests/test_practice_chooser.cpp:421-452` needs the panel's title/grade/not-career/scale-label lines), and `n=$(ctest --test-dir build -N | grep -c "Test *#")`. Record every count, the printed line sets, and the repair in `.summaries/0.7/RESULT_D6c.md`.

## Acceptance
- The tagged cases went **red first**, printed the line sets, and are green; the quiz is asked with **no answer shown**; a wrong running count goes red **and reveals** the running count; a right one escalates to the true count and a right answer there is all green; **Reko asks once**; a **negative** count grades; the five plays are **suspended and restored**; the box, its border state and its prompt resolve **by name** at 1280x720 and 1024x640; **no profile write**; **ONE scorer**; suite at or above the starting count.
- `grep -q quizActive include/StrategyTrainer.hpp` → green on a declaration.
- `ctest --test-dir build -R "Counting:quiz:" 2>&1 | tail -4 | grep -q "100% tests passed"` → green: the cases RUN, not merely register.
- `grep -q "Counting:quiz:" tests/test_practice_drill.cpp` → green on TEST_CASE names.
- `grep -q "^QUIZ-CONTRACT:" RESULT.md` → stays green (already green at baseline via the fold; the coder never opens root `RESULT.md`).
- `n=$(ctest --test-dir build -N | grep -c "Test *#")` → stays green: baseline **826** today, floor 686 at c815905, measured by the harness, never by you.
- **The gate is GREEN**: `cmake --build build -j4 && ctest --test-dir build -j8 --output-on-failure -E "Bench"` exits 0 with `100% tests passed`. Last round the postchecks were 5/5 green and the round still FAILED on `gate_passed` — the gate, not the postchecks, is what this round is judged on.
- `git ls-files -u` prints nothing; no conflict marker survives; the tree is left dirty as the evidence and **nothing is committed**.

## Guardrails
- Rule 0: every POSTCHECK names what makes it RED TODAY — do not weaken, narrow, replace or remove any check, and do not touch the two already-green ones.
- Gates RUN cases (`-R "<tag>"` + `100% tests passed`); counting tests is never the gate (trap 32).
- ONE SCORER: graded against `DrillScorer`'s `runningCount()` / `trueCount()` via `drill::liveDrill()`; the quiz NEVER keeps its own count.
- Reko asks ONCE — assert the second question is never asked when `trueCount() == runningCount()`.
- The focus rule is the seam: box open = Enter submits and the five plays suspend; box closed = restored EXACTLY. APPEND, never INSERT — the trainer row table and `Branch` are append-only; **no new `AppMode`**, no new `GameSpeed` value.
- The quiz is SCORED STATE, not a write: `persistsProgress()` is the ONE predicate; the byte-identical-profile case is not optional. NEVER touch `~/.local/share/blackjack/saves/`. No per-test `$HOME` guard — the process-scope guard covers everything. A test crossing a shoe boundary re-seeds the deck.
- WORLD UNITS, never window pixels; the box, its border state and its prompt resolve BY NAME at 1280x720 and 1024x640. ASCII only into `sf::Text` — a minus sign `-`, not a Unicode dash.
- READ_BUDGET: the list above is the whole budget (~17,940 tok). Never open `src/GameRenderer.cpp` (120,445 B), `src/Game.cpp` (123,467 B), `include/Game.hpp` (75,382 B), `include/nlohmann/json.hpp`, `include/InputHandler.hpp` whole, root `RESULT.md`, `.summaries/0.4/CONTEXT.md`, any `METRICS.jsonl`, either `work.patch`, or `.summaries/0.7/RESULT_D6c.md` whole (21,400 B — read only the ranges listed).
- Run the suite detached and poll; never block a tool call on a full-suite run, and never leave a tool call running past its window.
- One item only: no D6d, no D6e, no "while I'm here" work. Manifest amendments recorded, not hidden: SCOPE widened with `include/LayoutDump.hpp`; SCOPE dropped `src/GameRenderer.cpp`, `src/DrillScorer.cpp`, `include/DrillScorer.hpp`, `CMakeLists.txt` (see the drop block); TIMEOUT raised 5400 → 7200 (the two prior legs ran 6,884 s and 3,387 s); **no POSTCHECK and no DO_NOT_TOUCH entry removed or narrowed** — one entry added (root `RESULT.md`).

## Do NOT touch
- `src/StatsDashboard.cpp`
- `src/Replay.cpp`
- `src/SimLabSurface.cpp`
- `include/ValueControl.hpp`
- `include/nlohmann/json.hpp`
- `.summaries/0.4/CONTEXT.md`
- `.summaries/0.6/LEDGER.md`
- `.summaries/0.6/METRICS.jsonl`
- (added this round) repo-root `RESULT.md` — the harness folds `.summaries/0.7/RESULT_D6c.md` into it after the leg and before the postchecks; a round that rewrote it destroyed its predecessors' reports.

## Carry over
- Restore = P1 tests-only (exit 0) → P1 engine `--3way` (exit 1, ONE conflict) → P2 (exit 0, no InputHandler change) → resolve by hand → `git add src/InputHandler.cpp && git reset -q -- src/InputHandler.cpp` so `git ls-files -u` is empty. The harness's `preserve_and_clean` crashed on an unmerged path (commit `4025f49`); leaving stages 1/2/3 behind kills the queue.
- Never run the `rm -rf` line in either MANIFEST.txt — the cache copies are the only other copy of this work.
- Prior legs: 20261130-222927 died STALL (transcript idle 720 s) / exit 137; 20261201-155358 died `finish=error` mid-round with 5/5 postchecks green and **gate red** on `Counting:quiz: with the box open...` → `313 == 305`. Both failures were mechanical, not the code.
- The pause starves every raw `game.update()` loop in the shipped cases: a box opens at the end of the first round and the gate returns before `drillClock_ += deltaTime`. The rewired drives (`drive_shoe_closed_box` at `:279`, call sites `:410`, `:702`, `:794`, `:826`, `:912`, and `arm_and_deal` at `:1015`) are the established fix — "the drive changes, the contract does not".
- `QUIZ_HOLD_SECONDS = 3.0f` (`include/StrategyTrainer.hpp:313`) is the ONE named pause state D6d's prompt shares — D6d must reuse `quizPaused()` / the stage, not mint a second pause. The hold is NOT scaled by the 1x/2x/4x multiplier; `drillRoundSeconds()` stays the only place the multiplier is applied.
- Open decisions on the record in `RESULT_D6c.md`: (a) the shoe PAUSES (operator answer 8); (b) the quiz is ON for the Counting branch, no modifier (a HUD switch is D6d's `valuecontrol` shape, and `include/ValueControl.hpp` is off-limits); (c) NO streak, NO profile field — a profile write would be a NEW durable write.
- `Count Checked` (deferred by D4b to D6c) is NOT booked here — no achievement, no durable write.
- Suite baseline at round start: **826** (`ctest --test-dir build -N | grep -c "Test *#"`); the restore adds the 10 tagged cases. Report your own measured before/after. HEAD is `8b400b3`; `.summaries/0.7/LEDGER.md` and `.summaries/0.7/PHASE_LEDGER.md` are pre-dirty by the driver, not by this round.
