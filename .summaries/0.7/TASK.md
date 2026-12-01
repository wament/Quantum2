# TASK: D6c — restore the preserved count-quiz work, make the 4 RED checks green, and finish the focus rule

## Files in scope
- `include/StrategyTrainer.hpp`
- `src/StrategyTrainer.cpp`
- `src/InputHandler.cpp`
- `include/LayoutDump.hpp`
- `tests/test_practice_drill.cpp`
- `.summaries/0.7/RESULT_D6c.md`

**DROPPED from the manifest's SCOPE**
- `src/GameRenderer.cpp` — the Counting panel is drawn by `StrategyTrainer::draw()` (the panel loop reads `countingScreenLines()`); the box's rows/border come from that same source, so GameRenderer is never on the path. The preserved patch never touched it.
- `src/DrillScorer.cpp` — ONE SCORER means the quiz reads the scorer's existing `runningCount()` / `trueCount()` (`include/DrillScorer.hpp:144-145`); it changes nothing in the scorer. The preserved patch never touched it.
- `include/DrillScorer.hpp` — same reason: read-only reference for the coder, no edit. Declaring it would make `scope_complete` demand a change to a file that must not move.
- `CMakeLists.txt` — `tests/test_practice_drill.cpp` is already registered (`CMakeLists.txt:303`); the quiz cases go into that existing TU, so the source list does not change.

## Read first
The preserved attempt is at `/home/william-ament/.cache/hetero_phase/halted/D6c-20261130-222927`. Its `work.patch` is 68,419 chars — **never read the patch file**; restore it mechanically (step 0) and then read the working tree. Ranges below are post-restore; re-derive the line numbers with the named `grep -n` and read the stated span. Total ≈ 70,000 chars ≈ 17,600 tokens (project cap 18,694 — do not exceed it, and never open a file whole outside these ranges).
- `.summaries/0.7/PHASE_D6c.md` lines 1-65 — the item's own contract: ground truth, HARD_RULES, FIRST_RED_TEST, milestones, open decisions, DONE_WHEN.
- `.summaries/0.7/RESULT_D6c.md` lines 1-40 — the prior report's `QUIZ-CONTRACT:` line and its three open-decision answers; this is the record you are continuing, not rewriting.
- `/home/william-ament/.cache/hetero_phase/halted/D6c-20261130-222927/MANIFEST.txt` whole — the restore commands and why the leg died (STALL, exit 137; 5/5 postchecks green, gate None).
- `include/StrategyTrainer.hpp` — `grep -n 'QuizStage' include/StrategyTrainer.hpp`, read that line to +95 — the quiz's ONE named state, its accessors, `QUIZ_HOLD_SECONDS`, the inline statics, and the box-geometry door.
- `include/DrillScorer.hpp` lines 60-75 and 130-150 — `CountScale` (Reko vs Hi-Lo), `beginDrill`, and the scorer's `trueCount()` / `runningCount()` / `dealCardForTest` — the ONE scorer the quiz grades against.
- `src/StrategyTrainer.cpp` — `grep -n 'void StrategyTrainer::update'`, read +95 — the cadence tick, the quiz gate (the shoe pauses) and the 3-second hold on `drillClock_`.
- `src/StrategyTrainer.cpp` — `grep -n 'void StrategyTrainer::askQuiz'`, read +150 — the ask / append / backspace / submit / stage-transition block; this is where the answer is compared to the scorer.
- `src/StrategyTrainer.cpp` — `grep -n 'countingScreenLines'`, read +85 — the ONE line source: the asked rows must carry NO running count and NO true count, and the box's prompt / typed / border rows are appended here.
- `src/StrategyTrainer.cpp` — `grep -n 'countingBoxYAt'`, read +20 — the box's world-unit geometry, the same source `draw()` and the layout dump ask.
- `src/InputHandler.cpp` — `grep -n 'setQuizForTest'`, read -6..+12 at each of the two arm sites — where the quiz's entry state is armed (click path and Enter path).
- `src/InputHandler.cpp` — `grep -n 'quizActive'`, read -8..+50 — the focus rule: digits / `Add` / `Subtract` / `Backspace` / Enter feed the box, every other key returns, the click path is suspended; box closed = the switch below runs untouched.
- `src/InputHandler.cpp` — `grep -n 'toggleCountRevealed'`, read +45 — the drill's key switch: the five plays (H/D/S/P/R), the reveal key, the speed key. These are what must be suspended and restored EXACTLY.
- `include/LayoutDump.hpp` — `grep -n 'quizActive'`, read -30..+30 — the `counting` section's box rows (prompt / box / border) appended at the END of the section; no existing line changes a byte.
- `tests/test_practice_drill.cpp` lines 1-52 — includes (`LayoutDump.hpp`, `test_support.hpp`) and the file's own rule-5 comment.
- `tests/test_practice_drill.cpp` — `grep -n '^namespace'`, read +68 — the file's helpers (seeded drill start, shoe driver, isolated-home pattern) the quiz cases must reuse.
- `tests/test_practice_drill.cpp` — `grep -n 'Counting:hide: the count is hidden by default'`, read +45 — the closest existing shape: a pure, headless, seeded case that asserts the emitted lines carry no count.
- `tests/test_practice_drill.cpp` — `grep -n 'Counting:quiz:'` (first hit), read +300 — the prior attempt's quiz cases: the ask, the wrong/reveal, the escalation, Reko-asks-once, the negative count, the focus rule. Read these before writing a single new line.

## Do exactly
0. **Restore, do not rewrite.** `cd /home/william-ament/Documents/Quantum2 && git apply --exclude=RESULT.md --3way /home/william-ament/.cache/hetero_phase/halted/D6c-20261130-222927/work.patch`. Two hunks are known to conflict against today's tree (`include/StrategyTrainer.hpp` near the `countingSeatRects` / `drillClock_` block, `src/InputHandler.cpp` near the `MouseButtonPressed` click path) because D6e landed after the patch was taken — resolve those two by hand from the surrounding context, keeping D6e's deck-control code intact. **Never** apply the `RESULT.md` hunk and **never** edit repo-root `RESULT.md`. Then `cmake --build build -j4` and confirm the tree compiles.
1. **Write the failing test FIRST and confirm it is red.** Test id: `Counting:quiz: at a round end the quiz is asked and the emitted lines carry no answer` (in `tests/test_practice_drill.cpp`, tag `[CountingQuiz]`, name carries `Counting:quiz:`). Pure, headless, seeded (`startDrillWithSeedForTest`), `test_support::IsolatedHome`, no window. It drives one round to its end, then asserts `quizActive()` is true and that `countingScreenLines()` contains the box's prompt row and **no** line carrying the running count or the true count. Prove it red two ways and paste both outputs into the report: (a) the gate — `ctest --test-dir build -R "Counting:quiz:" 2>&1 | tail -4` prints `No tests were found!!!`; (b) the runtime — `./build/Blackjack2Tests "Counting:quiz: at a round end*"` fails on the no-answer assertion. If the restored code already satisfies it, break the ask (comment out the `askQuiz()` call in `update()`), watch it go red, restore it, and record that as the red-first proof.
2. **Write the report fragment EARLY, before the long suite.** In `.summaries/0.7/RESULT_D6c.md`, keep/refresh the `QUIZ-CONTRACT:` line (one line, starting at column 0, no leading space): when it is asked, the two stages, the Reko single-ask rule, the key set, the focus rule, the pause and the 3-second hold. The harness folds this file into root `RESULT.md` after the leg; the prior D0b leg was SIGTERM'd before it wrote its fragment and the fold had no body — write it first.
3. **ONE scorer.** The answer is graded only against `drill::liveDrill().runningCount()` / `trueCount()`. The quiz keeps NO count of its own — no counter, no shoe read, no second scorer. Wrong running count → stage `Wrong` + the reveal line naming the running count; right → stage `True` (Hi-Lo) → right → stage `Green`. Reko: `trueCount() == runningCount()`, so ask ONCE and go green — assert the true-count wording never appears, and print the scale label.
4. **The pause and the hold.** The stage IS the pause: while the stage is not `Off`, the cadence tick in `update()` must not fire at all (return before `drillClock_ += deltaTime`), so no card is dealt behind an unanswered box. After a verdict, count `QUIZ_HOLD_SECONDS` (3.0f, a named constant) on `drillClock_` — never a wall-clock read, never divided by the 1x/2x/4x drill multiplier. Assert the hold's length is identical at every speed tier.
5. **The focus rule, both directions.** Box open: digits `Num0`-`Num9`, `Add`, `Subtract`, `Backspace` edit the buffer; Enter/Space submits the answer; the five plays (H/D/S/P/R), the reveal key `C`, the speed key `F` and the action-button click reach nothing. Box closed: the existing switch runs byte-for-byte as today — append the branch, do not reorder, do not insert a case, do not reformat. Case (f) asserts both halves.
6. **Negative counts.** `Subtract` is a key, not a decoration: a seeded shoe that ends below zero must be enterable as `-2` and grade correctly.
7. **The box resolves BY NAME.** Append the box's prompt / typed / border rows to the `counting` section at the END of `layoutdump::dump()` (no existing line changes a byte), with y from `countingBoxYAt` — the same source `draw()` asks. Assert them at 1280x720 and 1024x640.
8. **No write.** The quiz is scored state: assert a full ask/answer/hold cycle leaves the saved profile byte-identical, via `persistsProgress()`.
9. **Re-run the full suite** detached (the leg exceeds the tool's 30 s window — this is what livelocked the last coder): `cmake --build build -j4 && ctest --test-dir build -j8 --output-on-failure -E "Bench" > /tmp/gate.log 2>&1 &`, then poll `tail` on the log. Finish with `ctest --test-dir build -N | grep -c "Test *#"` (baseline today is 826; the 686 floor is the harness's, never chase it) and `ctest --test-dir build -R "Counting:quiz:" 2>&1 | tail -4` → `100% tests passed`. Record the counts, the printed ASKED/WRONG/ESCALATED/GREEN/REKO/NEGATIVE line sets, and the three open-decision answers in `.summaries/0.7/RESULT_D6c.md`.

## Acceptance
- The tagged cases went **red first**, printed the line sets, and are green; the quiz is asked with **no answer shown**; a wrong running count goes red **and reveals** the running count; a right one escalates to the true count and a right answer there is all green; **Reko asks once**; a **negative** count grades; the five plays are **suspended and restored**; the box, its border state and its prompt resolve **by name** at 1280x720 and 1024x640; **no profile write**; **ONE scorer**; suite at or above the starting count.
- `grep -q quizActive include/StrategyTrainer.hpp` passes on a **declaration**, not a comment.
- `ctest --test-dir build -R "Counting:quiz:" 2>&1 | tail -4 | grep -q "100% tests passed"` passes — the cases RUN green, not merely registered.
- `grep -q "Counting:quiz:" tests/test_practice_drill.cpp` passes on a TEST_CASE name.
- `grep -q "^QUIZ-CONTRACT:" RESULT.md` passes — via the harness folding `.summaries/0.7/RESULT_D6c.md` in; the coder never opens root `RESULT.md`.
- Suite count `>= 686` (floor at c815905, measured by the harness, not by you).
- The four RED checks above go green and the already-green floor check stays green; nothing else moves.

## Guardrails
- Rule 0: every POSTCHECK names what makes it RED TODAY — do not weaken, narrow or replace any check.
- Gates RUN cases (`-R "<tag>"` + `100% tests passed`); counting tests is never the gate (trap 32).
- ONE SCORER: graded against `DrillScorer`'s `runningCount()` / `trueCount()`; the quiz NEVER keeps its own count.
- Reko asks ONCE — assert the second question is never asked when `trueCount() == runningCount()`.
- The focus rule is the seam: box open = Enter submits and the five plays suspend; box closed = restored EXACTLY. APPEND, never INSERT — the trainer row table and `Branch` are append-only; **no new `AppMode`**, no new `GameSpeed` value.
- The quiz is SCORED STATE, not a write: `persistsProgress()` is the ONE predicate; the byte-identical-profile test is not optional.
- WORLD UNITS, never window pixels; the box, its border colour and its prompt resolve BY NAME from `--print-layout` at 1280x720 and 1024x640. ASCII only into `sf::Text` — a minus sign `-`, not a Unicode dash.
- A POSTCHECK greps a file for a token: do NOT write `quizActive` / `Counting:quiz:` / `QUIZ-CONTRACT` in a comment in the file it greps.
- NEVER touch `~/.local/share/blackjack/saves/`. No per-test `$HOME` guard — the process-scope guard covers everything. A test crossing a shoe boundary re-seeds the deck.
- READ_BUDGET: the list above is the whole budget (~17,600 tok). Never open `src/GameRenderer.cpp`, `src/Game.cpp`, `include/nlohmann/json.hpp`, `.summaries/0.4/CONTEXT.md`, `.summaries/0.6/METRICS.jsonl`, `.summaries/0.7/METRICS.jsonl`, the 68 KB `work.patch`, or root `RESULT.md`.
- One item only: no D6d, no D6e, no "while I'm here" work. Do not commit; leave the tree dirty as the evidence.
- Manifest amendments this round (recorded, not hidden): SCOPE widened with `include/LayoutDump.hpp` (the box rows must resolve by name — the prior attempt already wrote it); SCOPE dropped `src/GameRenderer.cpp`, `src/DrillScorer.cpp`, `include/DrillScorer.hpp`, `CMakeLists.txt` (none is on the path — see the drop block); TIMEOUT raised 5400 → 7200 (the two prior legs ran 7,127 s and 3,387 s); no POSTCHECK and no DO_NOT_TOUCH entry removed or narrowed.

## Do NOT touch
- `src/StatsDashboard.cpp`
- `src/Replay.cpp`
- `src/SimLabSurface.cpp`
- `include/ValueControl.hpp`
- `include/nlohmann/json.hpp`
- `.summaries/0.4/CONTEXT.md`
- `.summaries/0.6/LEDGER.md`
- `.summaries/0.6/METRICS.jsonl`
- (also off-limits, added this round) repo-root `RESULT.md` — the harness folds your fragment into it; a round that rewrote it destroyed its predecessors' reports.

## Carry over
- The restore is `git apply --exclude=RESULT.md --3way` of `halted/D6c-20261130-222927/work.patch`; two hunks conflict (StrategyTrainer.hpp near `countingSeatRects`/`drillClock_`, InputHandler.cpp near the `MouseButtonPressed` path) because D6e landed after the patch — resolve by hand, keep D6e's deck-control code.
- Do NOT run the `rm -rf` line in that MANIFEST.txt; the cache copy is the only other copy of this work until the driver commits.
- The prior legs died on a coder STALL (transcript idle 720 s) and exit 137, not on the code — 5/5 postchecks were green both times. Run the suite detached into `/tmp/gate.log` and poll; never block a tool call on a full-suite run.
- `QUIZ_HOLD_SECONDS = 3.0f` is the ONE named pause state D6d's prompt shares — D6d must reuse `quizPaused()`/the stage, not mint a second pause.
- The 3-second hold is NOT scaled by the drill's 1x/2x/4x multiplier; `drillRoundSeconds()` stays the only place the multiplier is applied.
- Open decisions recorded in `RESULT_D6c.md`: (a) the shoe PAUSES while the box is open (operator answer 8) — a gate on the cadence tick, not a timer change; (b) the quiz is ON for the Counting branch, no modifier and no toggle built this round (a HUD switch is D6d's valuecontrol shape); (c) NO streak is scored and NO profile field is added — a profile write would be a NEW durable write and is deliberately not built.
- `Count Checked` (deferred by D4b to D6c) is NOT booked here — no achievement, no durable write.
- The out-of-scope case at `tests/test_practice_chooser.cpp:421-452` (`Practice:available:`) needs the panel's title/grade/not-career/scale-label lines to survive — keep those lines, and check `-R "Practice:available:"` stays green.
- Suite baseline at round start: 826 tests (`ctest --test-dir build -N | grep -c "Test *#"`); the prior attempt reported 814→824. Report your own measured before/after.
