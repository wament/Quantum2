PROMPT-CONTRACT: the prompt fires on a PURE STRIDE over the drill's own dealt state -- round ordinal (handsPlayed()+2)/3 asks when it is odd, no RNG, no OS draw, no clock -- capped at MAX_PROMPTS_PER_HAND = 2 prompts per hand; the five click targets are the boxes in buttonActions() order H/D/S/P/R, geometry from promptBoxes(w,h) in WORLD units, resolved BY NAME as prompt_box_0..4 plus prompt_ask in the counting section of --print-layout; a right click paints GREEN on the clicked box, a wrong click paints RED on the clicked box AND GREEN on the truth.

# D6d — the NPC "what should I do?" prompt on the Counting drill

## What changed (file:line)

All six files were restored from the preserved attempt
`/home/william-ament/.cache/hetero_phase/halted/D6d-20261130-235228/work.patch` (46,862 B, 872 insertions,
6 files) -- not rewritten. `git apply --3way` split it into the test half (1 conflict) and the engine half
(7 conflicts); every region was resolved keep-both with the TASK's script, plus the two hand edits the
TASK names. Nothing was reformatted, renamed or re-commented.

- `include/StrategyTrainer.hpp`
  - `:298-357` public seam block -- `togglePrompt()`, `setPromptOnForTest(bool)`, `promptPaused()`,
    `promptActive()`, `promptLines()`, `promptIndexAt(x,y,w,h)`, `maybeOpenPrompt(drill::DrillScorer&)`,
    `promptBoxes(float w, float h) const` (the declaration the postcheck greps).
  - `:395-406` private `inline static` state appended AFTER the D6c block -- `promptOn_ = false`,
    `promptState_`, `promptHand_`, `promptsThisHand_`, `promptSeat_`, `promptCorrect_`,
    `promptClicked_`, `promptBoxColours_[5]`, `MAX_PROMPTS_PER_HAND = 2`.
- `src/StrategyTrainer.cpp`
  - `:7` `#include "ValueControl.hpp"` (the D6e duplicate at the old `:12` was deleted -- see cosmetics).
  - `:396-397` the cadence gate `if (promptPaused()) return;` -- placed AFTER the D6c quiz gate (which
    stays first and byte-identical) and BEFORE `drillClock_ += deltaTime`, so an open prompt holds the
    drill still without touching any timer and without being scaled by the 1x/2x/4x multiplier.
  - `:425-426` the trigger `if (promptOn_) maybeOpenPrompt(live);` -- after `dealTableRound()`, before `settle()`.
  - `:612-634` the five prompt boxes in `draw()`, and `:636-652` the HUD switch drawn from the authored Spec.
  - `:914-917` `countingScreenLines()` appends `promptLines()` AFTER the footer (append-only).
  - `:1116-1150` the modifier and its doors; `:1153-1200` `promptPaused()`/`promptActive()`;
    `:1203-1227` `clickPrompt(int)`; `:1228-1280` `maybeOpenPrompt()`; `:1282-1326` `promptBoxes()`;
    `:1327-1343` `promptIndexAt()`; `:1344-1381` `promptLines()`.
  - `:1273-1274` the ONE truth: `BasicStrategy::getRecommendedAction(acted.playerValue, acted.dealerUpValue,
    acted.hasAce, acted.isPair, acted.pairValue)` -- exactly one call per prompt, stored in `promptCorrect_`.
    `include/BasicStrategy.hpp` and `src/BasicStrategy.cpp` are byte-identical (never opened, never edited).
- `include/LayoutDump.hpp`
  - `:349-367` the `counting` section appends `prompt_box_0..4` and `prompt_ask` rows AFTER the D6c
    `prompt`/`box`/`border` rows -- geometry only, read from a default-constructed trainer, so the rows
    resolve with the modifier OFF and no existing row changes a byte.
- `src/InputHandler.cpp`
  - `:877` and `:928` the two chooser arm sites now state the OFF default (`setPromptOnForTest(false)`)
    alongside the shipped `setQuizForTest(Off)` line -- both kept.
  - `:952-964` the click path resolves an open prompt FIRST and returns, via `promptIndexAt(...)` mirroring
    the shipped `buttonIndexAt` call; `:965-985` the HUD switch clicked through the authored Spec;
    `:1112` the key `case sf::Keyboard::Key::M: game.trainer->togglePrompt(); break;`.
- `src/ValueControl.cpp`
  - `:215-233` `drill_npc_prompt` appended to `authoredControls()` -- `Scope::Drill`, default `0.0` (OFF),
    key `77` ('M'), labels "On"/"Off". Append-only; the three shipped Specs are untouched.
- `tests/test_practice_drill.cpp`
  - `:296-687` the six `[CountingPrompt][D6d]` cases, landed inside the file's second anonymous namespace
    (a side-effect of keep-both -- legal for Catch2, registered fine, left as the TASK says).
  - `:688` the namespace's closing `}` restored (the `=======` separator had consumed it -- see hand edits).

## Hand edits (the two the TASK names)

1. `src/StrategyTrainer.cpp` `draw()` seam: keep-both put the prompt-box statements INSIDE
   `if (quizActive())`. Closed the quiz block with `}` immediately after its last
   `centeredText(window, boxLines[i], ...)` line (now `:612`) and deleted the stray context `}` that
   followed the authored-Spec loop's `break;` -- net zero brace change. Without this the prompt boxes
   draw only while the count box is open. Verified: the `draw()` function's brace balance returns to 0
   at its closing line, and the file compiles.
2. `tests/test_practice_drill.cpp`: the same keep-both consumed HEAD's namespace-closing `}`, leaving the
   TU `+1` unbalanced (`error: expected '}' at end of input`). Re-inserted it at `:688` after the last
   D6d case, which keeps the six cases inside the anonymous namespace exactly as the TASK describes.

Cosmetics done as instructed: the duplicate `#include "ValueControl.hpp"` in `src/StrategyTrainer.cpp`
(one deleted), and the duplicated `D6d:` comment block in `include/LayoutDump.hpp` (one deleted).

## Red BEFORE any production file was touched

Only the test half was landed first (`git apply --3way --include='tests/test_practice_drill.cpp' ...`,
exit 1, one conflict at `:254`, resolved keep-both). Both red proofs, verbatim:

```
$ ctest --test-dir build -R "Counting:prompt:" 2>&1 | tail -4
Internal ctest changing into directory: /home/william-ament/Documents/Quantum2/build
Test project /home/william-ament/Documents/Quantum2/build
No tests were found!!!
```

```
$ cmake --build build -j4 > /tmp/red.log 2>&1; echo exit=$?; grep -m 5 -E 'prompt' /tmp/red.log
exit=2
/home/william-ament/Documents/Quantum2/tests/test_practice_drill.cpp:307:30: error: 'promptOn' is not a member of 'StrategyTrainer'
  307 |     REQUIRE(StrategyTrainer::promptOn() == false);
```

The named red test id: `Counting:prompt: a seeded hand with the modifier ON fires at least one prompt
naming the situation and the five actions` (`[CountingPrompt][D6d]`).

## Test count before / after

- Before (dispatch, HEAD `80d4935`): **836**
- After: **842** (`ctest --test-dir build -N | grep -c "Test *#"` -> `842`; +6, exactly the new cases)
- Floor check (686) untouched, still green.

## Commands run and exit codes

```
git apply --3way --include='tests/test_practice_drill.cpp' <patch>            exit=1  (1 conflict, by design)
git apply --3way --exclude='tests/test_practice_drill.cpp' <patch>           exit=1  (7 conflicts, by design)
cmake --build build -j4 > /tmp/b.log 2>&1                                   exit=0
ctest --test-dir build -R "Counting:prompt:" > /tmp/p.log 2>&1             exit=0  (100% tests passed, 0 failed out of 6)
ctest --test-dir build -N | grep -c "Test *#"                               842
git ls-files -u | wc -l                                                     0
grep -rn '<<<<<<<|>>>>>>>' src include tests                                no matches (exit=1)
./build/Blackjack2Tests -s -v high "[CountingPrompt]" > /tmp/p.log 2>&1    exit=0
```

Full-suite and group verdicts are appended below once the detached leg finishes (see "Suite leg").

## Suite leg (detached, run after the report was written)

```
cmake --build build -j4 > /tmp/b.log 2>&1; echo exit=$?; tail -3 /tmp/b.log   exit=0  ([100%] Built target Blackjack2Tests)
setsid sh -c 'ctest --test-dir build -j8 --output-on-failure -E "Bench" > /tmp/gate.log 2>&1; echo exit=$? > /tmp/gate_exit.txt' &
  -> /tmp/gate_exit.txt: exit=0
  -> /tmp/gate.log: 841 lines "Passed", 0 lines "Failed", Total Test time (real) = 40.31 sec
```

Group verdicts (verdict lines only):

```
ctest --test-dir build -R "Counting:prompt:"    100% tests passed, 0 tests failed out of 6    (exit=0)
ctest --test-dir build -R "Counting:"           100% tests passed, 0 tests failed out of 37   (31 shipped D6a/b/c/e + 6 new, all green UNEDITED)
ctest --test-dir build -R "Practice:available:" 100% tests passed, 0 tests failed out of 5
ctest --test-dir build -N | grep -c "Test *#"   842
```

Shipped group counts confirmed inside the 37: `Counting:quiz:` 10/10, `Counting:hide:` 9/9,
`Counting:table:` 6/6, `Counting:decks:` 6/6 -- all green UNEDITED.

## Non-vacuity proof (step 10)

`maybeOpenPrompt(live);` at `src/StrategyTrainer.cpp:426` was replaced with a no-op, rebuilt
(`cmake --build build -j4`, exit=0), and the tagged group went red:

```
33% tests passed, 4 tests failed out of 6
  718 - Counting:prompt: a seeded hand with the modifier ON fires at least one prompt ... (Failed)
  719 - Counting:prompt: the prompt's correct action equals BasicStrategy::getRecommendedAction ... (Failed)
  720 - Counting:prompt: clicking the correct box is green; clicking a wrong box is red ... (Failed)
  722 - Counting:prompt: the prompt sequence is reproducible from the seed (Failed)
```

The call was restored byte-for-byte, rebuilt (exit=0), and the group is green again:
`100% tests passed, 0 tests failed out of 6`. The two cases that stay green with the call disabled are
the OFF case (byte-identity -- correctly independent of the trigger) and the BY-NAME geometry case
(geometry is read with the modifier OFF -- correctly independent of firing).

## The prompt, the truth and the click result (printed by the cases)

```
COUNTING-PROMPT asked seat=Carol value=15 dealer=8
COUNTING-PROMPT line: What should I do? Seat Carol holds 15, dealer shows 8
COUNTING-PROMPT line: Choose one: Hit / Double / Stand / Split / Surrender
COUNTING-PROMPT truth=H stored=H
COUNTING-PROMPT click wrong index=1 correct index=0
COUNTING-PROMPT verdict: You chose D. Correct: H -- the play basic strategy prescribes.
COUNTING-PROMPT verdict: Red on your box, green on the one that is right.
COUNTING-PROMPT seeded hands: 3
```

The truth is `H` for hard 15 vs dealer 8 -- the chart's answer, obtained from the ONE primitive.

## The four open decisions (three already answered by the operator -- recorded, not re-decided)

- (a) **The toggle lives on the Counting drill's HUD as a D0b 2-value Spec** -- `drill_npc_prompt`,
  `Scope::Drill`, default `0` = OFF, key 'M' (77) -- resolved BY NAME at 1280x720 and 1024x640. NOT a
  chooser row; `include/PracticeChooser.hpp` and the row table are not written this round (operator answer 9).
- (b) **The prompt is NOT scored beyond the red/green light.** No score, no critique, no edge change from
  the prompt; the light is the whole output.
- (c) **NO persistence** -- no profile field, no practice stat, the drill's existing practice stack is
  untouched; `persistsProgress()` is the ONE predicate and is unchanged (operator answer 9).
- (d) **The cadence cap is 2 prompts per hand** (`MAX_PROMPTS_PER_HAND = 2`), enforced in
  `maybeOpenPrompt()` against `promptsThisHand_`, which resets when `handsPlayed()` changes.

Decisions I had to make myself (no question asked -- this run is headless): none of the architecture was
mine. The restored patch fixed the shape; the only judgement calls were the two hand edits above and the
order of the two gates, both of which the TASK prescribes (D6c gate first, then `if (promptPaused()) return;`).

## Milestones

- **M1 red-first**: done, both proofs pasted above, recorded before any production file was touched.
- **M2 contract on the record**: the `PROMPT-CONTRACT:` line above, written before the long suite leg.
- **M3 ONE truth**: one `getRecommendedAction` call per prompt, stored in `promptCorrect_`; no second table;
  the chart files byte-identical.
- **M4 OFF is provably inert**: `promptLines()` returns empty when `!promptOn_` (`:1349-1350`), so
  `countingScreenLines()` emits today's lines byte-for-byte; `promptPaused()` is false when the modifier
  is off, so the tick is not gated. Case (d) asserts byte-identity plus the same `handsPlayed()`/`cardsDealt()`.
- **M5 no new RNG**: the trigger reads only `live.handsPlayed()`, `live.cardsDealt()`, `live.runningCount()`,
  `live.seats()`; no `random_device`/`mt19937`/`rand(`/`shuffle(` on the path. Case (e) asserts the sequence
  reproduces from the shoe's existing seed.
- **M6 token hygiene**: `promptBoxes` appears in `include/StrategyTrainer.hpp` only as the real declaration
  (`:357`); `Counting:prompt:` appears in `tests/test_practice_drill.cpp` only in the six `TEST_CASE` names
  (`:302,:376,:413,:478,:543,:593`); `PROMPT-CONTRACT:` appears in no comment in any grepped file
  (`grep -c` = 0 across all six).

## Guardrails held

OFF by default and stated at both arm sites; the pause is a gate that returns before `drillClock_ +=
deltaTime`, never a timer change, never scaled by the speed multiplier; world units only (every box from
the `w`/`h` parameters); ASCII only into `sf::Text`; append-only everywhere (no new `AppMode`,
`MenuOption`, `Tab`, `ShoeMode`, `Branch` or `GameSpeed` value); the prompt is not scored and not
persisted. No git mutation, no harness run, no file outside the scope list written.

## Still red / known follow-ups

- Nothing red. `git ls-files -u` is empty, no conflict marker survives, and `git status --porcelain` names
  only the six scope files plus the harness's own pre-dirty `.summaries/0.7/{LEDGER,PHASE_LEDGER,METRICS.jsonl,TASK}`.
- Manifest amendment for the operator (the coder cannot apply it): `TIMEOUT: 4200` -> `5400` in
  `.summaries/0.7/PHASE_D6d.md`; SCOPE widened to `include/LayoutDump.hpp` + `src/ValueControl.cpp` and
  narrowed by the four drops. No POSTCHECK or DO_NOT_TOUCH entry was removed or narrowed.
- Carried over, unchanged: with the modifier ON the footer is no longer `lines.back()` (the `--print-layout`
  `reveal` row's index shifts); the D6c quiz box and the D6d prompt can both be open on the same round end;
  `tools/visual_check/` has no drill script yet -- the named follow-up is `harness.py:row_y(rows,"valuecontrol","drill_npc_prompt")`
  and the `counting` section's `prompt_box_N`/`prompt_ask` rows.
- Commit message for the driver: `feat(D6d): the NPC "what should I do?" drill modifier`.