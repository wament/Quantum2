# TASK: D6d — restore the NPC "what should I do?" prompt on the Counting drill; make the 4 RED checks green and nothing else
## Files in scope
- src/StrategyTrainer.cpp
- include/StrategyTrainer.hpp
- src/InputHandler.cpp
- tests/test_practice_drill.cpp
- include/LayoutDump.hpp
- src/ValueControl.cpp
- .summaries/0.7/RESULT_D6d.md

**DROPPED from the manifest's SCOPE**
- include/PracticeChooser.hpp — the operator answered (2026-11-28, answer 9) that the toggle lives ON THE COUNTING DRILL'S HUD as a D0b switch, not a chooser row; the row table is not written this round.
- src/GameRenderer.cpp — the prompt's boxes, its ask line and its HUD switch are drawn by `StrategyTrainer::draw()` (the branch owns its whole screen, `src/StrategyTrainer.cpp:500-610`); the renderer is not written.
- include/BasicStrategy.hpp — the truth is CONSUMED as published (`getRecommendedAction`); the chart is byte-identical (HARD_RULE "ONE TRUTH").
- CMakeLists.txt — `tests/test_practice_drill.cpp` is already registered at `CMakeLists.txt:303` and this round adds no translation unit; a declared file that is never changed is a `scope_complete` FAIL (that is exactly one of the prior leg's three FAIL reasons).

## Read first
(16 ranged reads, ~66,700 chars ≈ 16,700 tok — under the 18,694-tok project cap. The patch file is 46,862 B: NEVER read it whole; `git apply --stat` and `grep -n '^diff --git' <patch>` only. NEVER open src/GameRenderer.cpp, src/Game.cpp, include/Game.hpp, src/StatsDashboard.cpp, include/nlohmann/json.hpp, anything under build/, or any `.summaries/` ledger.)
- include/StrategyTrainer.hpp lines 160-300 — the public seam block: `buttonActions`/`buttonRects`/`buttonIndexAt`, `countingScreenLines`, `countingSeats`, the quiz accessors, `countingLineYAt`, `countingSeatRects`
- include/StrategyTrainer.hpp lines 300-330 — the private `inline static` state block (`countRevealed_`, `quizStage_`/`quizBuffer_`/`quizHoldRemaining_`, `drillDeckCount`) = where the prompt's state appends
- src/StrategyTrainer.cpp lines 355-450 — the Counting cadence: the D6c pause gate, `drillClock_`, `dealTableRound()`, `settle()`, `askQuiz()` = the trigger + gate sites
- src/StrategyTrainer.cpp lines 500-610 — `draw()`'s Counting branch: panel lines, seat bands, the D6c quiz-box block, the `return` = the draw seam
- src/StrategyTrainer.cpp lines 690-790 — `buttonActions`/`buttonRects`/`buttonIndexAt` and the head of `countingScreenLines()`
- src/StrategyTrainer.cpp lines 840-940 — the tail of `countingScreenLines()` (`quizLines()` then `footer`) and the head of `quizPaused()`/`askQuiz()`
- src/StrategyTrainer.cpp lines 1050-1112 — `countingBoxYAt()` and the `drillRoundSeconds()` region = the append point for the prompt definitions
- src/InputHandler.cpp lines 831-935 — the two chooser arm sites (the `setCountRevealedForTest(false)` / `setQuizForTest(Off)` lines) = where the OFF default is stated
- src/InputHandler.cpp lines 935-1080 — the click path (quiz click suspension, the D6e deck-control click), the D6c focus rule, the D6e deck key, the five-play switch = the click/key seams
- include/LayoutDump.hpp lines 300-354 — the `counting` section (the `count`/`reveal` rows and the D6c `prompt`/`box`/`border` rows) = the append point for `prompt_box_N`/`prompt_ask`
- src/ValueControl.cpp lines 150-235 — `authoredControls()`: the three authored Specs, append-only = where `drill_npc_prompt` appends
- include/DrillScorer.hpp lines 85-135 — `SeatAction` (`playerValue`, `dealerUpValue`, `hasAce`, `isPair`, `pairValue`, `action`) and `SeatView` = the inputs the truth is read from
- include/BasicStrategy.hpp lines 1-25 — the `getRecommendedAction` signature: the ONE truth, called once per prompt
- tests/test_practice_drill.cpp lines 1-60 — the TU's include block and the layout-row helper head
- tests/test_practice_drill.cpp lines 250-300 — `type_into_box` / `drive_shoe_closed_box`: the D6c helper block, i.e. the test TU's conflict region
- tests/test_practice_drill.cpp lines 2028-2079 — the last shipped case = the append point

## Do exactly
State measured by the planner at dispatch, HEAD `80d4935`: suite **836** (`ctest --test-dir build -N | grep -c "Test *#"`); `grep -c promptBoxes include/StrategyTrainer.hpp` = 0; `grep -c 'Counting:prompt:' tests/test_practice_drill.cpp` = 0; `grep -c '^PROMPT-CONTRACT:' RESULT.md` = 0. All four RED checks are red today — the tree was force-restored, so the prior attempt is NOT on disk. The floor check (836 ≥ 686) is green at baseline: do not rebuild, rewrite or tidy it.

The prior attempt is preserved at `/home/william-ament/.cache/hetero_phase/halted/D6d-20261130-235228/work.patch` (46,862 B, 872 insertions, 6 files). The planner verified it: `git apply --3way` on the whole patch exits 1 with **8 conflict regions** — `include/LayoutDump.hpp` 1, `include/StrategyTrainer.hpp` 1, `src/InputHandler.cpp` 2, `src/StrategyTrainer.cpp` 3, `tests/test_practice_drill.cpp` 1; `src/ValueControl.cpp` applies clean. Every conflict is "ours = the D6c/D6e additions, theirs = the D6d additions" in the same place, so **keep BOTH sides** everywhere. Its FAIL reasons were `scope_complete` (the report fragment and `CMakeLists.txt` declared and never written), `read_budget`, `coder_finished_clean` — and its only red postcheck was the `PROMPT-CONTRACT:` grep, because the leg died before writing the fragment. The code is not the defect. Restore it; do not rewrite, reformat, rename or re-comment it.

1. **Write the failing test FIRST and confirm it is red.** Land ONLY the test half:
   `cd /home/william-ament/Documents/Quantum2 && git apply --3way --include='tests/test_practice_drill.cpp' /home/william-ament/.cache/hetero_phase/halted/D6d-20261130-235228/work.patch`
   Resolve its ONE conflict (the region at ~`:254`) with the keep-both script in step 2 — for this file keep-both is exactly right and needs no hand edit (the six cases land inside the file's anonymous namespace, which is legal for Catch2; do NOT "tidy" it). Then prove red BOTH ways and paste both outputs into the report:
   - `ctest --test-dir build -R "Counting:prompt:" 2>&1 | tail -4` → `No tests were found!!!`
   - `cmake --build build -j4 > /tmp/red.log 2>&1; grep -m 5 -E 'prompt' /tmp/red.log` → the compile red naming the missing prompt symbols.
   **The named red test id: `Counting:prompt: a seeded hand with the modifier ON fires at least one prompt naming the situation and the five actions`** (`[CountingPrompt][D6d]`). Record the red BEFORE touching any production file.
2. **Land the engine half and resolve the conflicts mechanically.**
   `git apply --3way --exclude='tests/test_practice_drill.cpp' <the same patch>` (exit 1 by design). Then keep-both on every region with this script, run once per conflicted file:
   ```
   python3 - /home/william-ament/Documents/Quantum2/src/StrategyTrainer.cpp <<'EOF'
   import sys
   p=sys.argv[1]; s=open(p).read().split('\n'); out=[]; i=0
   while i < len(s):
       if s[i].startswith('<<<<<<<'):
           i+=1; ours=[]
           while not s[i].startswith('======='): ours.append(s[i]); i+=1
           i+=1; theirs=[]
           while not s[i].startswith('>>>>>>>'): theirs.append(s[i]); i+=1
           i+=1; out+=ours+theirs
       else: out.append(s[i]); i+=1
   open(p,'w').write('\n'.join(out))
   EOF
   ```
   Run it on `src/StrategyTrainer.cpp`, `include/StrategyTrainer.hpp`, `include/LayoutDump.hpp`, `src/InputHandler.cpp`. Keep-both is correct for 7 of the 8 regions (the two arm sites keep `setQuizForTest(Off)` AND `setPromptOnForTest(false)`; the cadence keeps the D6c quiz gate FIRST then `if (promptPaused()) return;`; the header keeps the D6c state then the D6d state; the dump keeps the D6c box rows then the D6d `prompt_box_N`/`prompt_ask` rows).
   **The ONE region that needs a hand edit: `src/StrategyTrainer.cpp`, the `draw()` seam (the region whose ours side starts `if (quizActive())`).** Keep-both puts the prompt-box draw statements INSIDE the `if (quizActive())` block. Read ~14 lines at that seam, close the quiz block with `}` immediately after its last `centeredText(window, boxLines[i], …)` line, and delete the now-stray context `}` that follows the authored-Spec draw loop's `break;` (net zero brace change). The symptom if you skip it: the prompt boxes draw only while the count box is open.
   Then `grep -rn '^<<<<<<<\|^>>>>>>>' src include tests` prints NOTHING, and clear the unmerged index the way the D6c round learned to: `git add <each resolved path> && git reset -q -- <each resolved path>`; `git ls-files -u | wc -l` prints **0**.
   Cosmetic, do it: `src/StrategyTrainer.cpp` ends up with `#include "ValueControl.hpp"` twice (line ~6 from the patch, line ~11 from D6e) — delete one. The restored `include/LayoutDump.hpp` block carries its comment twice — delete the duplicate comment.
3. **Milestone 2 — the contract on the record.** Write `.summaries/0.7/RESULT_D6d.md` (that path, NOT the repo-root `RESULT.md`, which is one shared file — never open or rewrite it). Its FIRST non-blank line is `PROMPT-CONTRACT:` at column 0, one line, stating: the trigger rule (a pure stride over the drill's own dealt state — every other table round asks, no RNG, no OS draw, no clock), the cadence cap (`MAX_PROMPTS_PER_HAND = 2`), the click targets (the five boxes in `buttonActions()` order H/D/S/P/R, geometry from `promptBoxes(w,h)` in world units, resolved BY NAME as `prompt_box_0..4` + `prompt_ask`), and the two colour states (right click = green on the clicked box; wrong click = red on the clicked box AND green on the truth). Write the report BEFORE the long suite leg — that is the deliverable the prior leg died without.
4. **Milestone 3 — ONE truth.** `maybeOpenPrompt()` calls `BasicStrategy::getRecommendedAction(acted.playerValue, acted.dealerUpValue, acted.hasAce, acted.isPair, acted.pairValue)` exactly once per prompt and stores it in `promptCorrect_`. No second strategy table; `include/BasicStrategy.hpp` and `src/BasicStrategy.cpp` byte-identical.
5. **Milestone 4 — OFF is provably inert.** With the modifier off, `promptLines()` returns empty, so `countingScreenLines()` emits today's lines byte-for-byte with the footer last, and the cadence tick is not gated. Case (d) asserts byte-identity plus the same `handsPlayed()`/`cardsDealt()`.
6. **Milestone 5 — no new RNG.** The trigger reads `live.handsPlayed()`, `live.cardsDealt()`, `live.runningCount()`, `live.seats()`; the sequence reproduces from the shoe's existing seed. No `random_device`/`mt19937`/`rand(`/`shuffle(` on the path.
7. **Milestone 6 — token hygiene.** `promptBoxes` appears in `include/StrategyTrainer.hpp` ONLY as the real declaration; `Counting:prompt:` appears in `tests/test_practice_drill.cpp` ONLY in `TEST_CASE` names; `PROMPT-CONTRACT:` appears in no comment.
8. **Answer the four open decisions in the report** (the operator has already answered three — record the answer, do not re-decide): (a) the toggle lives on the Counting drill's HUD as a D0b 2-value Spec (`drill_npc_prompt`, `Scope::Drill`, default 0 = OFF, key 'M'/77), resolved BY NAME at 1280x720 and 1024x640 — NOT a chooser row; (b) the prompt is NOT scored beyond the red/green light; (c) NO persistence — no profile field, no practice stat, the drill's existing practice stack is untouched, `persistsProgress()` is the ONE predicate; (d) the cadence cap is 2 prompts per hand.
9. **Re-run the full suite, detached** (it exceeds the 30 s tool wall): `cmake --build build -j4 > /tmp/b.log 2>&1; tail -3 /tmp/b.log`, then `setsid sh -c 'ctest --test-dir build -j8 --output-on-failure -E "Bench" > /tmp/gate.log 2>&1; echo exit=$? > /tmp/gate_exit.txt' &` and poll only `grep -E 'tests passed|Failed' /tmp/gate.log`. Also run, and paste the verdict lines: `ctest --test-dir build -R "Counting:prompt:"`, `ctest --test-dir build -R "Counting:"` (the D6b/D6c/D6e/D6a groups must stay green UNEDITED), `ctest --test-dir build -R "Practice:available:"`, `ctest --test-dir build -N | grep -c "Test *#"`.
10. **Prove non-vacuity**: comment out the `maybeOpenPrompt(live);` call, rebuild, watch the tagged cases go red, restore, rebuild green. Paste both numbers.
11. Print the prompt, the truth and the click result into the report (the cases already `std::cout` them: `./build/Blackjack2Tests -s -v high "[CountingPrompt]" > /tmp/p.log 2>&1; grep -o 'COUNTING-PROMPT.*' /tmp/p.log`).
12. Leave the tree DIRTY (the evidence) and commit nothing. Do NOT run the `rm -rf` line in the cache's MANIFEST.txt. Run no harness command. Write no file outside the scope list.

## Acceptance
(DONE_WHEN, verbatim from the manifest) The tagged cases went red first and are green; a seeded hand fires a prompt; the truth equals the chart; right and wrong clicks give the two colour states; OFF is byte-identical; the sequence is seeded; the boxes resolve by name, non-overlapping, at both sizes; suite ≥ floor. Concretely, all four RED checks green and the floor untouched:
- `bash -c 'grep -q promptBoxes include/StrategyTrainer.hpp && echo "the prompt boxes are a named, testable accessor"'` → green on a DECLARATION, not a comment.
- `bash -c 'ctest --test-dir build -R "Counting:prompt:" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the prompt cases are GREEN, not merely registered"'` → 6 of 6.
- `bash -c 'grep -q "Counting:prompt:" tests/test_practice_drill.cpp && echo "the cases are tagged and named"'` → green, TEST_CASE names only.
- `bash -c 'grep -q "^PROMPT-CONTRACT:" RESULT.md && echo "the trigger, the targets and the colours are on the record"'` → the harness folds `.summaries/0.7/RESULT_D6d.md` into root `RESULT.md` after the leg and before the postchecks; the coder's own proof is `grep -q "^PROMPT-CONTRACT:" .summaries/0.7/RESULT_D6d.md`.
- floor (already green, do not chase it): `n=$(ctest --test-dir build -N | grep -c "Test *#"); test "$n" -ge 686` — 836 at dispatch; the count only rises by the 6 new cases.
- Every shipped drill group green UNEDITED: `Counting:quiz:` 10/10, `Counting:hide:` 9/9, `Counting:table:` 6/6, `Counting:decks:` 6/6, `Practice:available:` 5/5.
- `git ls-files -u` empty; no conflict marker survives; `git status --porcelain` names only the seven scope files plus the harness's own `.summaries/0.7/{LEDGER,PHASE_LEDGER,METRICS.jsonl,TASK}` (pre-dirty, never opened).
- **Manifest amendment, recorded for the operator (the coder cannot apply it):** `TIMEOUT: 4200` → **5400** in `.summaries/0.7/PHASE_D6d.md` — the prior leg used 3,498.6 s and died writing the report; and SCOPE is widened to `include/LayoutDump.hpp` + `src/ValueControl.cpp` and narrowed by the four drops above. No POSTCHECK and no DO_NOT_TOUCH entry was removed or narrowed.

## Guardrails
- ONE TRUTH: the correct action is `BasicStrategy::getRecommendedAction`, called once per prompt and stored. The prompt NEVER keeps its own strategy table, and the chart is byte-identical.
- OFF BY DEFAULT, and stated at both arm sites: with the modifier off, the drill behaves EXACTLY as D6c/D6e left it — the emitted lines are byte-identical.
- Randomness is SEEDED: the prompt fires from the drill's existing seed path, never an OS draw, never a clock. APPEND, never INSERT: the trainer row table and `practice::Branch` are append-only; NO new `AppMode`, `MenuOption`, `Tab`, `ShoeMode`, `Branch` or `GameSpeed` value.
- The prompt is NOT scored and NOT persisted (operator answer 9): no profile field, no practice stat; the drill's existing practice stack is untouched. `persistsProgress()` is the ONE predicate.
- With the modifier ON the shoe PAUSES until the user decides for the NPC (operator answer 8) — a GATE on the cadence tick that returns before `drillClock_ += deltaTime`, never a timer change, never scaled by the drill's 1x/2x/4x multiplier. It coexists with the D6c quiz gate; the D6c gate stays first and byte-identical.
- WORLD UNITS, never window pixels: every box derives from the `w`/`h` parameters; every target resolves BY NAME from `--print-layout` at 1280x720 and 1024x640, pairwise non-overlapping. ASCII only into `sf::Text`.
- Restore, do not rewrite: the preserved code implements the contract. Reformatting, renaming, re-commenting or "tidying" it is how three already-green postchecks go red again.
- A token a POSTCHECK greps is never written into a comment in the grepped file.
- Never touch `~/.local/share/blackjack/saves/`. No per-test `$HOME` guard — `test_support::IsolatedHome` only.
- Do not add a per-test HOME guard, do not run the harness, do not mutate git (no commit/add/checkout/reset/stash), do not open a full build/test log (redirect, read verdict lines only).

## Do NOT touch
- src/StatsDashboard.cpp
- src/Replay.cpp
- src/SimLabSurface.cpp
- include/ValueControl.hpp
- include/nlohmann/json.hpp
- .summaries/0.4/CONTEXT.md
- .summaries/0.6/LEDGER.md
- .summaries/0.6/METRICS.jsonl
Also off-limits by rule, not by the manifest: `src/BasicStrategy.cpp`, `include/DrillScorer.hpp`, `src/DrillScorer.cpp`, `include/PracticeChooser.hpp`, `src/GameRenderer.cpp`, `include/Game.hpp`, `include/InputHandler.hpp`, `CMakeLists.txt`, `include/Constants.hpp`, `tests/test_practice_chooser.cpp`, `tests/test_layout_dump.cpp`, and every shipped `TEST_CASE` in `tests/test_practice_drill.cpp` (the D6a/D6b/D6c/D6e cases and the `drive_shoe_closed_box` / `type_into_box` helpers stay byte-identical — the prompt is a new state, not a repair of them).

## Carry over
- Suite at dispatch: **836** (HEAD `80d4935`). The next round's floor is this round's count, not 686.
- The prompt's five boxes use `promptIndexAt(px,py,windowW,windowH)` at the click site, mirroring the shipped `buttonIndexAt` call at `src/InputHandler.cpp:1041`; the geometry itself is world-unit. A future A3-style coordinate pass should convert both together — do not convert one and leave the other.
- `countingScreenLines()` appends `promptLines()` AFTER the footer, so with the modifier ON the footer is no longer `lines.back()` and the `--print-layout` `reveal` row's index shifts. OFF is byte-identical; a future round that needs the footer last with the prompt ON must re-derive the index.
- The six restored cases sit inside `tests/test_practice_drill.cpp`'s second anonymous namespace (a side-effect of keep-both on the conflict). Legal for Catch2, registered fine — leave it.
- The HUD switch's key is 'M' (77) from the authored Spec; 'D' is taken by the deck-count row and by `submitAction('D')`, 'C'/'F' by the reveal and speed controls.
- `tools/visual_check/` has no drill script; the named follow-up is `harness.py:row_y(rows,"valuecontrol","drill_npc_prompt")` and the `counting` section's `prompt_box_N` / `prompt_ask` rows.
- The D6c quiz box and the D6d prompt can both be open on the same round end (the prompt fires at `dealTableRound()`, the quiz asks after `settle()`). The click path resolves the prompt first and returns; the keyboard focus rule runs before the prompt's key. If the operator wants one ask per round end, that is a new item, not this one.
- Commit message for the driver: `feat(D6d): the NPC what-should-I-do drill modifier`.
