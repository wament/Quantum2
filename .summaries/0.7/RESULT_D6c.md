# RESULT: D6c — the count quiz (restore round)

QUIZ-CONTRACT: asked at the end of EVERY round, through the drill's own cadence tick; stage 1 = the RUNNING count, stage 2 = the TRUE count (Hi-Lo only); wrong running count = red border + reveal the running count; right running count = ask the true count; right true count = all green; Reko asks ONCE and goes green because trueCount() == runningCount() (grading one number twice is a fake skill); keys = Num0-Num9, Add (+), Subtract (-), Backspace, Enter/Space submits; focus rule = while the box is open Enter submits and the five plays (H/D/S/P/R + Enter/Space + the action-button click) are suspended, and on close they are restored EXACTLY; the shoe PAUSES while the box is open (operator answer 8); after the verdict HOLD 3 SECONDS as a named constant on drillClock_, never wall clock, never scaled by the 1x/2x/4x multiplier; graded ONLY against DrillScorer's runningCount()/trueCount(); NO profile write.

## OPEN_DECISIONS answers

(a) **The shoe PAUSES while the box is open.** The operator was asked and has not answered, so this
states the assumption the code implements: operator answer 8 — a GATE on the cadence tick in
`StrategyTrainer::update()` (`src/StrategyTrainer.cpp:243-255`), not a timer change: while
`quizPaused()` the tick must not fire at all (the `return` at `:255` precedes `drillClock_ += deltaTime`
at `:256`), so no card is dealt behind an unanswered box. After a verdict, `QUIZ_HOLD_SECONDS`
(`include/StrategyTrainer.hpp:285`, `3.0f`) is counted on the drill's own `drillClock_` accumulator —
never a wall-clock read, and never divided by the 1x/2x/4x multiplier (`drillRoundSeconds()` at
`src/StrategyTrainer.cpp:260` stays the ONE place the multiplier is applied), so the hold is the same
length at every tier.

(b) **The quiz is ON by default** for the Counting branch: no modifier, no toggle built this round.
The two drill arm sites (`src/InputHandler.cpp:868-872`, `:916-918`) state that entry default
explicitly (`setQuizForTest(QuizStage::Off)` — no box on entry; the first opens at the end of the
first round). A drill-HUD modifier switch is D6d's `valuecontrol` 2-value Spec (D0b's
`CONTROL-SURFACE:`), and `include/ValueControl.hpp` is off-limits this round.

(c) **A streak is NOT scored into anything durable.** The running/right tallies live in the
trainer's own in-memory state and are dropped on Escape. A profile write would be a NEW durable
write, and `persistsProgress()` is the ONE predicate — so nothing is persisted: the saved profile
stays byte-identical and the gate is reversible.

## What this round changed

The tree was clean at HEAD `1bcedaf`, so the preserved patch was applied in two halves and never
read (66,326 B stayed out of the window; only its `diff`/`+++` headers were grepped). Total landed:
916 insertions / 25 deletions across the five scope files.

Step 1 — `git apply --include='tests/*' --exclude='RESULT.md' "$P"` (exit 0) landed ONLY
`tests/test_practice_drill.cpp` (+538/-25): the ten tagged cases plus the `drive_shoe_closed_box`
helper at `:279` that the four shipped shoe-drive cases now call at `:410`, `:790`, `:822`, `:908`.

Step 3 — `git apply --exclude='RESULT.md' --exclude='tests/*' "$P"` (exit 0) landed the engine half:

- `include/StrategyTrainer.hpp` (+62) — `enum class QuizStage` at `:190`, the ONE named pause state:
  `quizActive()` `:208`, `quizStage()` `:209`, `quizPaused()` `:210`, `setQuizForTest` `:215`,
  `quizBufferForTest()` `:217`, `quizLines()` `:227`, `countingBoxYAt(int,float)` `:232`,
  `static constexpr float QUIZ_HOLD_SECONDS = 3.0f` at `:285`, the state (`quizStage_` `:303`,
  `quizBuffer_` `:304`). The postcheck tokens appear ONLY as declarations — never in a comment.
- `src/StrategyTrainer.cpp` (+246) — the pause GATE at the top of the Counting branch
  (`:243-255`: `if (quizPaused()) { …hold…; return; }` before `drillClock_ += deltaTime` at `:256`),
  the `askQuiz()` call after `live.settle(...)` at `:299`, definitions `quizPaused()` `:756`,
  `askQuiz()` `:763` (grades against `liveDrill().runningCount()` then `trueCount()` — the quiz
  keeps NO count of its own; sets `quizHoldRemaining_ = QUIZ_HOLD_SECONDS` at `:868`),
  `quizLines()` `:877`, `countingBoxYAt()` `:911` (world units from the height parameter), and the
  box drawn in `StrategyTrainer::draw()` at `:450-463` from `countingBoxYAt` — `GameRenderer.cpp`
  untouched.
- `src/InputHandler.cpp` (+49) — the click-play gate at `:934` (`quizActive() && MouseButtonPressed`),
  and the focus branch at `:963-990` in `processTrainerEvents()`: `Num0`-`Num9` `:967-976`,
  `Add` `:977`, `Subtract` `:978`, `Backspace` `:979`, `Space`/`Enter` -> `submitQuizAnswer()`
  `:980-983`, `Escape` leaves `:984`, `default: return;` `:987` suspends the five plays. Appended
  after the chooser path — no existing row changed a byte.
- `include/LayoutDump.hpp` (+21) — the `prompt` / `box` / `border` rows appended at the END of the
  `counting` section at `:337-348`, indices read from the live line set's size, y from
  `countingBoxYAt(..., worldH)`. No existing section's line changed.
- `tests/test_practice_drill.cpp` (+538/-25) — the ten `Counting:quiz:` cases at `:1205`...`:1626`,
  tagged `[CountingQuiz][D6c]`, and the `drive_shoe_closed_box` drive at `:279` for the four
  shipped shoe-drive cases. The three escalating cases state the scale precondition the arm site
  would otherwise overwrite — `game.setCountingStyleForTest(BasicStrategy::CountingStyle::HI_LO)`
  at `:1308`, `:1406`, `:1454` (the shipped convention at `:1053`); the Reko case at `:1353` does
  NOT state HI_LO, since asking once is its contract.

`src/DrillScorer.cpp` / `include/DrillScorer.hpp` are unmodified (ONE SCORER), `CMakeLists.txt`
untouched (the TU is already registered at `:303`), `src/GameRenderer.cpp` untouched.

## Test counts and the exact commands

Before: 814 registered at HEAD `1bcedaf`; the tag printed `No tests were found!!!`; the TU did not
compile once the test half was in. After: 824 registered (814 + 10 quiz cases), 823 run under the
full gate (`-E "Bench"` excludes the Bench group), 0 failed. Nothing is still red.

```
# step 1 — RED FIRST (test half only)
P=/home/william-ament/.cache/hetero_phase/halted/D6c-20261130-213240/work.patch
git apply --include='tests/*' --exclude='RESULT.md' "$P"                       # exit 0
cmake --build build -j2 > /tmp/red_build.log 2>&1                             # BUILD_EXIT=2 (COMPILE-RED)
grep -m 5 -E 'quizActive|error:' /tmp/red_build.log
  tests/test_practice_drill.cpp:284:37: error: 'quizActive' is not a member of 'StrategyTrainer'
  tests/test_practice_drill.cpp:286:40: error: 'QuizStage' in 'class StrategyTrainer' does not name a type
  tests/test_practice_drill.cpp:287:21: error: 'stage' was not declared in this scope
ctest --test-dir build -R "Counting:quiz:" 2>&1 | tail -4                    # exit 1
  No tests were found!!!

# step 3 — engine half, then the tag
git apply --exclude='RESULT.md' --exclude='tests/*' "$P"                      # exit 0
cmake --build build -j4 > /tmp/b.log 2>&1; tail -6 /tmp/b.log                # BUILD_EXIT=0, "[100%] Built target Blackjack2Tests"
ctest --test-dir build -R "Counting:quiz:" --output-on-failure                # QUIZ_EXIT=0
  100% tests passed, 0 tests failed out of 10

# step 6 — shipped cases survive (the four shoe-drive cases go through drive_shoe_closed_box)
ctest --test-dir build -R "Practice:available:" --output-on-failure           # exit 0, 100% of 5
ctest --test-dir build -R "Counting:hide:" --output-on-failure                # exit 0, 100% of 9
ctest --test-dir build -R "Counting:table:" --output-on-failure               # exit 0, 100% of 6

# step 7 — non-vacuity: comment out the askQuiz() call, rebuild, watch #735 go red
#   src/StrategyTrainer.cpp:299  askQuiz();  ->  // NON-VACUITY PROOF: askQuiz();
cmake --build build -j4 > /tmp/b2.log 2>&1                                    # BUILD_EXIT=0
ctest --test-dir build -R "Counting:quiz:"                                    # NV_EXIT=8
  40% tests passed, 6 tests failed out of 10   (735, 736, 737, 738, 740, 741 Failed)
# restored askQuiz(); at :299, rebuilt, went green again
cmake --build build -j4 > /tmp/b3.log 2>&1; ctest --test-dir build -R "Counting:quiz:"
  100% tests passed, 0 tests failed out of 10                                 # GREEN_EXIT=0

# step 8 — the harness's own gate (run detached; the leg exceeds the tool's 30 s window)
cmake --build build -j4 && ctest --test-dir build -j8 --output-on-failure -E "Bench" > /tmp/gate.log 2>&1
  GATE_EXIT=0
  100% tests passed, 0 tests failed out of 823
n=$(ctest --test-dir build -N | grep -c "Test *#"); echo $n                   # 824 (baseline 814 + 10; floor 686)
```

## Printed line sets (non-vacuity proof, step 7)

Captured with `./build/Blackjack2Tests -s -v high "[CountingQuiz]" > /tmp/q.log 2>&1` (exit 0),
then `grep -o 'COUNTING-QUIZ.*' /tmp/q.log`. The asked rows carry NO running count and NO true
count; the wrong row is the ONE reveal; the scale label survives (the out-of-scope C4a case at
`tests/test_practice_chooser.cpp:421-452` needs the title/grade/not-career/scale-label lines, and
it is green — `ctest --test-dir build -R "Practice:available:"` passes).

ASKED (Hi-Lo/Reko arm, box open — no running count, no true count handed over):
```
Count the cards. Bet the count.
Betting Count (Reko): hidden - press C to reveal
Practice stack: 9999   Cards left: 303
You are graded on how closely your wagers tracked the edge, not on whether you won.
Samples: 1   Mean error: 0.000000   Correlation: n/a
Practice never touches your bankroll, your stats, your achievements or a streak.
Count box: type the RUNNING count. Keys: the digit keys, + for plus, - for minus, Enter submits
You typed:
border: asking
C: show the count    F: speed Steady (1x) / Brisk (2x) / Rapid (4x)
```

WRONG (typed 9, the running count is 2 — red border + the reveal):
```
Count box: wrong - the running count is 2. Enter: continue
You typed: 9
border: red
```

ESCALATED (right running answer on Hi-Lo — the true-count prompt, no red):
```
True Count (Hi-Lo): hidden - press C to reveal
Count box: now type the TRUE count. Keys: the digit keys, + for plus, - for minus, Enter submits
You typed:
border: asking
```

GREEN (right true answer):
```
Count box: correct - all green. Enter: continue
You typed: 0
border: green
```

REKO (asks ONCE, goes green; the true-count wording never appears; scale label printed):
```
COUNTING-QUIZ scale label: Betting Count (Reko)
Count box: correct - all green. Enter: continue
You typed: 2
border: green
```

NEGATIVE (the minus sign is a key, not a decoration):
```
COUNTING-QUIZ negative count: -2
```

---

## Restore round (2026-12-01) — the D6c-20261130-222927 leg died STALL/137, work preserved

The QUIZ-CONTRACT line at the top of this file is the contract, and this round changed no word of
it: the restored code implements exactly that contract. Where it lives in today's tree — the ask is
`askQuiz()` at `src/StrategyTrainer.cpp:436`, right after the round is complete; the pause is the
gate at `src/StrategyTrainer.cpp:380-392` (while the box is up the cadence tick returns before
`drillClock_ += deltaTime` at `:393`, so no card is dealt behind an unanswered box); the hold is
`QUIZ_HOLD_SECONDS = 3.0f` at `include/StrategyTrainer.hpp:313`, counted on `drillClock_` and never
divided by the 1x/2x/4x multiplier (`drillRoundSeconds()` at `src/StrategyTrainer.cpp:1065` stays
the ONE place the multiplier is applied); the focus rule is `src/InputHandler.cpp:986-1020` plus the
click suspension at `:939`; the grading reads only `drill::liveDrill().runningCount()` /
`trueCount()` — the quiz keeps no count of its own.

### Step 0 — the restore, and the two conflicts resolved by hand

`git apply --exclude=RESULT.md --3way /home/william-ament/.cache/hetero_phase/halted/D6c-20261130-222927/work.patch`
applied 4 of 5 files cleanly and left ONE conflict (`U src/InputHandler.cpp`, exit 1). The
`include/StrategyTrainer.hpp` hunk the manifest warned about applied CLEANLY this time — D6e's
deck-control code sits elsewhere in that header. The one real conflict is the key path in
`src/InputHandler.cpp`: D6e landed a deck-count KEY block right after `auto pressed = ...`, and
D6c's focus rule wants its own `if (quizActive())` block in the same place.

DECISION (recorded, not asked): the focus-rule block goes FIRST, and D6e's deck-control block
stays intact after it. Reason: the focus rule's own contract is "EVERY other key returns", and the
deck key is one of the branch's two controls the acceptance says must be suspended while the box
is open — putting D6e's block first would let the deck key fire behind an unanswered box. The
focus block's `default: return;` therefore covers it. Box closed: neither block is taken and the
switch below runs byte-for-byte as today.

`src/InputHandler.cpp:939` — the click path's suspension (restored from the patch, unchanged).
`src/InputHandler.cpp:986-1020` — the focus rule (digits / Add / Subtract / Backspace / Enter-
Space submit / Escape, `default: return;`). `src/InputHandler.cpp:1022-1038` — D6e's deck-key
block, kept verbatim, moved below the focus rule.

### Step 1 — red-first proof, both ways

(a) the gate, before the restore: `ctest --test-dir build -R "Counting:quiz:" 2>&1 | tail -4`
printed `No tests were found!!!` (the tag matched nothing on the clean tree).
(b) the runtime, with the ask broken: commenting out `askQuiz()` at `src/StrategyTrainer.cpp:436`
and rebuilding made 6 of the 10 tagged cases red —
`40% tests passed, 6 tests failed out of 10`, first failure
`tests/test_practice_drill.cpp:1578: FAILED: REQUIRE( StrategyTrainer::quizActive() ) with
expansion: false`, then `:1620`, `:1667`, `:1721`, `:1814`, `:1894` all
`REQUIRE( StrategyTrainer::quizStage() == QuizStage::Running )` → `0 == 1`.
The ask was restored immediately after; the cases are green with it in place.

### What this round changed (file:line)

The restore landed 994 insertions / 91 deletions across the five scope files (measured with
`git diff --stat HEAD`, which also counts the three `.summaries` files the driver had dirtied).
This round's own edits, on top of the restored patch:

- `src/InputHandler.cpp:986-1038` — resolved the `--3way` conflict as above (focus rule first,
  D6e's deck block intact below it).
- `tests/test_practice_drill.cpp:1848-1868` — the box-CLOSED half of the focus-rule case. The
  preserved case asserted `practiceSessionActiveForTest() == true` and
  `practiceRemainingCardsForTest() > 0` after Enter, i.e. the PRE-D6e Enter (startTrainerSession
  + a trainer deck). On today's tree the Counting branch's Enter case is D6e's manual HUD restart
  (`startDrill`, `src/InputHandler.cpp:1059-1063`), which sets `active = false` and owns a shoe in
  the drill module — the shipped D6e case at `:1045` asserts exactly that. The focus rule's
  contract is that the switch runs UNCHANGED, so the box-closed half now asserts today's behaviour
  of that same switch: the key reaches the branch's own door (a fresh shoe at the same deck count,
  a new printed seed), the five plays reach the switch and leave the branch's state as today, and
  the reveal key flips.
- `tests/test_practice_drill.cpp:1820-1838` — made the box-OPEN half non-vacuous: the old
  assertions only read the trainer's own deck, which is always 0 on the Counting branch, so they
  passed whether or not the plays fired. Added `shoeRemaining()`/`printedSeed()` snapshots around
  the five plays and the click, so a play that re-dealt the shoe or started a session goes red.

### Counts and commands

Before this round: 826 tests (`ctest --test-dir build -N | grep -c "Test *#"`).
After: 836 (the 10 tagged quiz cases; the prior attempt reported 814→824 against an older tree).
`ctest --test-dir build -R "Counting:quiz:"` → `100% tests passed, 0 tests failed out of 10`.
`ctest --test-dir build -R "Practice:available:"` (the out-of-scope case the panel's lines feed)
→ `100% tests passed, 0 tests failed out of 5`.
Build: `cmake --build build -j4` → exit 0.
Full suite: see the GATE section below.

### Open decisions — unchanged, carried over

(a) the shoe PAUSES while the box is open (operator answer 8): a gate on the cadence tick, not a
timer change; (b) the quiz is ON for the Counting branch, no modifier and no toggle built this
round (a HUD switch is D6d's valuecontrol shape); (c) NO streak is scored and NO profile field is
added — `persistsProgress()` is the ONE predicate and the byte-identical-profile case proves it.

### Still red

Nothing. The four RED checks and the already-green floor check are addressed below.

---

## Gate round (2026-12-01, second leg) — the driver's gate came back with ONE red test

The gate `cmake --build build -j4 && ctest --test-dir build -j8 --output-on-failure -E "Bench"`
returned one failure: `Test #752: Counting:quiz: with the box open the five plays do not fire and
with it closed they fire again`, at `tests/test_practice_drill.cpp:1868`,
`REQUIRE( drill::liveDrill().shoeRemaining() == shoeBefore )` → `313 == 305`.

### What this leg changed (file:line)

1. `tests/test_practice_drill.cpp:1862-1874` — the flagged case #752. The restored case captured
   `shoeBefore` MID-SHOE (305 cards left after the round dealt 8) and then asserted the shoe
   still held that count after the box-CLOSED Enter. But with the box closed the switch runs
   byte-for-byte as today, and today's Enter case on the Counting branch is D6e's manual HUD
   restart (`startDrill`, `src/InputHandler.cpp:1059-1063`) — the ONE door that RE-ENTERS the
   shoe at the current deck count with a fresh counter-minted seed. A fresh 6-deck shoe is
   6*52+1 = 313 (Deck::shuffleWith inserts the cut card), so 313 != 305 is the door working
   exactly as D6e shipped it (the already-green D6e case at `:1156` asserts
   `shoeRemaining() == drillDeckCountForTest() * 52 + 1`). The line's own comment said
   "a FRESH shoe at the same deck count -- the door re-entered, it did not keep dealing": the
   assertion compared the wrong quantities. Fixed by pinning the count in play through the
   panel's own read-out and asserting the fresh shoe at it:
   `printedDecks()` unchanged, `shoeRemaining() == decksInPlay * 52 + 1`, and
   `shoeRemaining() != shoeBefore` so the check is non-vacuous in both directions
   (re-entry vs. the shoe carrying on). No engine line moved; the switch stays untouched.

2. `tests/test_practice_drill.cpp:701-706` (`Counting:table: every seat action...`, D6a) and
   `tests/test_practice_drill.cpp:1006-1027` (`arm_and_deal`, feeding the two D6e
   `Counting:decks:` session cases) — three shipped cases the restored pause starves: a raw
   `game.update()` loop now deals only the FIRST round, because the box opens at the end of
   every round and the gate in `update()` returns before `drillClock_ += deltaTime` while
   `quizPaused()`. Symptom: `REQUIRE_FALSE(seat.actions.empty())` (`:709`) and
   `REQUIRE(again.size() >= 8u)` (`:1082`) → `0 >= 8`. Fixed with the pattern the preserved
   patch already establishes (`drive_shoe_closed_box`, `:279`: "only the drive changes, the
   contract does not") — the drive answers each box through the REAL keys
   (`type_into_box` + `setQuizForTest(Off)`), so `rounds` keeps meaning table rounds. The
   shipped frame budgets (6 / 3) and every assertion below stay exactly as shipped.

### DECISION (no question asked — rule 10)

The flagged #752 failure was fixed on the TEST side, not the engine side, because the engine's
behaviour there is D6e's already-shipped, already-green manual-restart door and the focus rule's
contract is that the box-closed switch runs UNCHANGED. Changing `startDrill` to preserve a
mid-shoe remainder would have broken the D6e deck-control item's own green cases. Recorded here
because it is a load-bearing choice, not a mechanical repair.

### Counts and commands (this leg)

Before: 836 registered (`ctest --test-dir build -N | grep -c "Test *#"`), 834/835 passing in the
gate (Bench excluded). After: 836 registered, `100% tests passed, 0 tests failed out of 835`.

    cmake --build build -j4 > /tmp/b.log 2>&1; tail -3 /tmp/b.log        # exit 0, "Built target Blackjack2Tests"
    ./build/Blackjack2Tests "Counting:quiz: with the box open*"          # before: 1 failed / 17 assertions
    ctest --test-dir build -R "Counting:quiz:" 2>&1 | tail -4           # 100% tests passed, 0 failed out of 10
    ctest --test-dir build -R "Counting:" 2>&1 | tail -3                # 100% tests passed, 0 failed out of 31
    ctest --test-dir build -R "Practice:available:" 2>&1 | tail -3      # 100% tests passed, 0 failed out of 5
    ctest --test-dir build -j8 --output-on-failure -E "Bench" > /tmp/gate3.log 2>&1   # 100% tests passed, 0 failed out of 835

Postchecks: `grep -q quizActive include/StrategyTrainer.hpp` green (declaration at `:237`);
`grep -q "Counting:quiz:" tests/test_practice_drill.cpp` green (TEST_CASE names);
`^QUIZ-CONTRACT:` present at `.summaries/0.7/RESULT_D6c.md:3` (the harness folds this file into
root RESULT.md; root RESULT.md was never opened or edited).

### Still red

Nothing. The tree is left dirty as the evidence; nothing was committed.

---

## Restore round 2 (2026-12-01, second attempt) — the D6c-20261201-155358 leg died mid-round, work preserved

The QUIZ-CONTRACT line at line 3 of this file is the contract and was not touched: this round
restored the preserved patches mechanically, resolved the ONE conflict by hand, and landed the
gate. Nothing in the contract was rewritten, weakened or re-litigated.

### Step 0 — the restore, in the order the manifest gives (all exits as designed)

    P1=/home/william-ament/.cache/hetero_phase/halted/D6c-20261130-222927/work.patch
    P2=/home/william-ament/.cache/hetero_phase/halted/D6c-20261201-155358/work.patch

1. `git apply --include='tests/*' --exclude='RESULT.md' "$P1"` -> **exit 0** (the ten tagged cases
   + the rewired drives land; this is the RED state).
2. `ctest --test-dir build -R "Counting:quiz:" 2>&1 | tail -4` -> `No tests were found!!!` — the
   FIRST_RED_TEST proof BEFORE the engine half. Test id:
   `Counting:quiz: at a round end the quiz is asked and the emitted lines carry no answer`
   (`tests/test_practice_drill.cpp:1581`, tag `[CountingQuiz][D6c]`).
3. `cmake --build build -j4 > /tmp/red_build.log 2>&1` -> **exit 2** (compile-red);
   `grep -m 3 -E 'quizActive|QuizStage' /tmp/red_build.log` ->
   `error: 'quizActive' is not a member of 'StrategyTrainer'` at `tests/test_practice_drill.cpp:284`
   and `'QuizStage' in 'class StrategyTrainer' does not name a type` at `:286`.
4. `git apply --exclude='tests/*' --exclude='RESULT.md' --3way "$P1"` -> **exit 1 by design**:
   `include/LayoutDump.hpp`, `include/StrategyTrainer.hpp`, `src/StrategyTrainer.cpp` applied
   cleanly; ONE conflict `UU src/InputHandler.cpp` (markers at 986 / 1002 / 1036).
5. `git apply --exclude='RESULT.md' "$P2"` -> **exit 0** (the test-side repairs: the gate's one
   red test at `:1895`, the non-vacuity half, the rewired drives). It changes nothing in
   `src/InputHandler.cpp` — the conflict is still the coder's.
6. Resolved the ONE conflict by hand, then `git add src/InputHandler.cpp && git reset -q -- src/InputHandler.cpp`
   -> `git ls-files -u | wc -l` prints **0**, and `grep -rn '^<<<<<<<' src include tests` prints
   **nothing**. The unmerged stages are what killed the whole C queue on 2026-12-01 (commit `4025f49`).
7. `cmake --build build -j4 > /tmp/b.log 2>&1` -> **exit 0**.

DECISION (recorded, not asked — the same decision already on the record at `RESULT_D6c.md:197-202`,
continued rather than rewritten): the D6c focus-rule block (`>>>>>>> theirs`) goes FIRST, D6e's
deck-key block (`<<<<<<< ours`) stays intact below it, separated by one blank line, then the
untouched five-play switch. Reason: the focus rule's own contract is "EVERY other key returns",
and the deck key is one of the branch's two controls the acceptance says must be suspended while
the box is open — putting D6e's block first would let the deck key fire behind an unanswered box.
The focus block's `default: return;` therefore covers it. Box closed: neither block is taken and
the switch below runs byte-for-byte as today.

One mechanical note: the `--3way` markers split the two blocks at their shared closing braces, so
keeping the theirs side FIRST required moving the whole focus block up and closing it explicitly
(`src/InputHandler.cpp:1014-1020`), then re-emitting D6e's block body verbatim below it
(`src/InputHandler.cpp:1022-1038`). The result is byte-identical to the preserved theirs text —
including the `case sf::Keyboard::Key::Escape:` arm the first pass dropped — and no case was
added, reordered or reformatted in the five-play switch at `:1040` and below.

### Step 1 — red-first proof, both ways (measured this round)

- Before the restore: `ctest --test-dir build -R "Counting:quiz:" 2>&1 | tail -4` ->
  `No tests were found!!!` (the tag matched nothing on the clean tree).
- With the ask broken: commenting out `askQuiz()` at `src/StrategyTrainer.cpp:436`, rebuilding
  (`cmake --build build -j4` -> exit 0), then `ctest --test-dir build -R "Counting:quiz:"` ->
  **`40% tests passed, 6 tests failed out of 10`** — exactly the manifest's non-vacuity number.
  The call was restored immediately after; the rebuilt suite gives
  **`100% tests passed, 0 tests failed out of 10`**.

### What this round changed (file:line)

The restore landed the preserved patches across the five scope files; this round's own edits, on
the restored tree:

- `src/InputHandler.cpp:986-1020` — the D6c focus rule (digits / `Add` / `Subtract` / Backspace /
  Enter-Space submit / Escape, `default: return;`) resolved FIRST out of the `--3way` conflict,
  with the Escape arm restored so the block matches the preserved text byte-for-byte.
- `src/InputHandler.cpp:939` — the click suspension (`quizActive() && MouseButtonPressed` returns
  before the action-button hit test): the click IS the fifth play, so it is suspended while the
  box is open.
- `src/InputHandler.cpp:1022-1038` — D6e's deck-key block, kept verbatim, moved below the focus
  rule.
- `src/InputHandler.cpp:1040` and below — the five-play switch: UNTOUCHED, byte-for-byte as today
  (H/D/S/P/R, `C`, `F`, Enter-Space, Escape). Append-only discipline held: no new case, no
  reordering, no new `AppMode`, no new `GameSpeed` value.
- `include/StrategyTrainer.hpp:236` — `quizActive()` is a **declaration**, never a comment
  (the postcheck token, milestone 7).
- `src/StrategyTrainer.cpp:436` — `askQuiz()` after the round settles (restored, then
  commented out and restored again for the non-vacuity proof).
- `src/StrategyTrainer.cpp:370-445` — the pause GATE in `update()`: the `return` precedes
  `drillClock_ += deltaTime`, so no card is dealt behind an unanswered box (open decision (a),
  operator answer 8: a gate on the cadence tick, not a timer change).
- `src/StrategyTrainer.cpp:880-1110` — the quiz definitions: `submitQuizAnswer()` grades ONLY
  against `drill::liveDrill().runningCount()` then `trueCount()`; the quiz keeps no count of its
  own (milestone 4, ONE scorer).
- `include/LayoutDump.hpp:318-354` — the `prompt` / `box` / `border` rows appended at the END of
  the `counting` section, y from `countingBoxYAt` — the same source `draw()` asks (milestone 6).
  No existing section's line changed a byte, which is what keeps `tests/test_layout_dump.cpp`,
  `tests/test_daily_summary.cpp`, `tests/test_tournament_mode.cpp` green.
- `tests/test_practice_drill.cpp` — the ten tagged cases and the rewired drives
  (`drive_shoe_closed_box` at `:279`, `arm_and_deal` at `:1015`) land from the preserved patches;
  the repair of the gate's one red test (the box-closed half asserting TODAY's Enter behaviour:
  a fresh shoe at the deck count in play, `shoeRemaining() == decksInPlay * 52 + 1` AND
  `!= shoeBefore`) was already in the restore at `:1895` — verified, not re-litigated.

### Milestones 1-2 — the line sets, captured with the named command

    ./build/Blackjack2Tests -s -v high "[CountingQuiz]" > /tmp/q.log 2>&1
    grep -o 'COUNTING-QUIZ.*' /tmp/q.log | sort -u

ASKED (the emitted lines carry NO answer — no `running count is` / `true count is` row appears
while the box is asking):

    COUNTING-QUIZ asked line: Count box: type the RUNNING count. Keys: the digit keys, + for plus, - for minus, Enter submits
    COUNTING-QUIZ asked line: border: asking
    COUNTING-QUIZ asked line: You typed:
    COUNTING-QUIZ asked line: Count the cards. Bet the count.
    COUNTING-QUIZ asked line: Practice stack: 9999   Cards left: 305
    COUNTING-QUIZ asked line: Decks: 6    seed #1511506142
    COUNTING-QUIZ asked line: Betting Count (Reko): hidden - press C to reveal
    COUNTING-QUIZ asked line: C: show the count    F: speed Steady (1x) / Brisk (2x) / Rapid (4x)
    COUNTING-QUIZ asked line: Practice never touches your bankroll, your stats, your achievements or a streak.
    COUNTING-QUIZ asked line: You are graded on how closely your wagers tracked the edge, not on whether you won.
    COUNTING-QUIZ asked line: Samples: 1   Mean error: 0.000000   Correlation: n/a

WRONG (red border AND the reveal row NAMES the running count):

    COUNTING-QUIZ wrong line: border: red
    COUNTING-QUIZ wrong line: Count box: wrong - the running count is -4. Enter: continue
    COUNTING-QUIZ wrong line: You typed: 3

ESCALATED (right running count -> ask the TRUE count, Hi-Lo wording):

    COUNTING-QUIZ escalated line: border: asking
    COUNTING-QUIZ escalated line: Count box: now type the TRUE count. Keys: the digit keys, + for plus, - for minus, Enter submits
    COUNTING-QUIZ escalated line: True Count (Hi-Lo): hidden - press C to reveal

GREEN (right true count -> all green):

    COUNTING-QUIZ green line: border: green
    COUNTING-QUIZ green line: Count box: correct - all green. Enter: continue
    COUNTING-QUIZ green line: You typed: 0

REKO (asks ONCE and goes green — the true-count wording never appears on the Reko run; the
scale label is printed):

    COUNTING-QUIZ reko line: border: green
    COUNTING-QUIZ reko line: Count box: correct - all green. Enter: continue
    COUNTING-QUIZ reko line: You typed: -4
    COUNTING-QUIZ scale label: Betting Count (Reko)

NEGATIVE (a negative count grades, and the minus sign is a key, not a decoration):

    COUNTING-QUIZ negative count: -2

### Open decisions (continued from the record at `RESULT_D6c.md:5-26`, not rewritten)

(a) The shoe **PAUSES** while the box is open — operator answer 8, implemented as a GATE on the
cadence tick in `StrategyTrainer::update()` (the `return` precedes `drillClock_ += deltaTime`),
not a timer change. `QUIZ_HOLD_SECONDS = 3.0f` (`include/StrategyTrainer.hpp:313`) is counted on
the drill's own `drillClock_` and never divided by the 1x/2x/4x multiplier; `drillRoundSeconds()`
stays the ONE place the multiplier is applied, so the hold is the same length at every tier.
(b) The quiz is **ON by default** for the Counting branch — no modifier, no toggle built this
round; the two drill arm sites state the entry default explicitly
(`setQuizForTest(QuizStage::Off)` — no box on entry, the first opens at the end of the first
round). A HUD switch is D6d's `valuecontrol` shape and `include/ValueControl.hpp` is off-limits.
(c) **No streak is scored into anything durable.** A profile write would be a NEW durable write,
so nothing is persisted: `persistsProgress()` is the ONE predicate, the saved profile stays
byte-identical, and the case at `tests/test_practice_drill.cpp:2028-2079` proves it (including
that Escape restores the gate). `Count Checked` (deferred by D4b to D6c) is NOT booked here.

### Milestone 3 — ONE scorer

`submitQuizAnswer()` reads only `drill::liveDrill().runningCount()` and `trueCount()`
(`include/DrillScorer.hpp:118-150`, read-only). The quiz keeps no count of its own;
`include/DrillScorer.hpp` and `src/DrillScorer.cpp` were not touched.

### Milestone 4 — the five plays suspended and RESTORED exactly

Box open: digits / `Add` / `Subtract` edit the buffer, Enter/Space submits, and H/D/S/P/R, `C`,
`F`, the deck key and the action-button click reach nothing — asserted through the read-outs they
MOVE (`shoeRemaining()`, `printedSeed()`, `printedDecks()`), so the check is non-vacuous. Box
closed: the switch runs byte-for-byte as today, and the case at `:1817` asserts BOTH directions.

### Milestone 5 — the box resolves BY NAME

The `prompt` / `box` / `border` rows sit at the END of the `counting` section in
`include/LayoutDump.hpp` (`:339-347`, y from `countingBoxYAt`) — the same source `draw()` asks
(`src/StrategyTrainer.cpp:587-600`), in WORLD units, never window pixels. Asserted at 1280x720
and 1024x640 (`tests/test_practice_drill.cpp:1954-1998`). ASCII only into `sf::Text`: the minus
sign is `-`.

### Milestone 6 — the postcheck token

`grep -q quizActive include/StrategyTrainer.hpp` is green on a DECLARATION at `:236`
(`static bool quizActive();`). Neither `quizActive`, `Counting:quiz:` nor `QUIZ-CONTRACT` was
written into a comment in a file a postcheck greps.

### Suite counts and the gate (all measured this round)

- Before this round: `ctest --test-dir build -N | grep -c "Test *#"` -> **826** (the baseline the
  manifest names; floor 686 at c815905).
- After the restore: **836** — the ten tagged cases, nothing else added or removed.
- Gate, run detached and polled (the leg exceeds the tool's 30 s window):
  `setsid sh -c 'ctest --test-dir build -j8 --output-on-failure -E "Bench" > /tmp/gate.log 2>&1; echo exit=$? > /tmp/gate_exit.txt' &`
  -> `/tmp/gate_exit.txt` prints **exit=0**, and
  `grep -E 'tests passed|Failed' /tmp/gate.log` -> **`100% tests passed, 0 tests failed out of 835`**
  (Total Test time (real) = 39.03 sec). The preceding `cmake --build build -j4 > /tmp/b.log 2>&1`
  -> **exit 0**.
- Targeted runs, all green:
  - `ctest --test-dir build -R "Counting:quiz:"` -> `100% tests passed, 0 tests failed out of 10`
  - `ctest --test-dir build -R "Counting:"` -> `100% tests passed, 0 tests failed out of 31`
  - `ctest --test-dir build -R "Counting:table:"` -> `100% tests passed, 0 tests failed out of 6`
  - `ctest --test-dir build -R "Counting:decks:"` -> `100% tests passed, 0 tests failed out of 6`
  - `ctest --test-dir build -R "Practice:available:"` -> `100% tests passed, 0 tests failed out of 5`
  (the out-of-scope case at `tests/test_practice_chooser.cpp:421-452` needs the panel's
  title/grade/not-career/scale-label lines — green, the panel's lines were not disturbed.)
- `grep -q quizActive include/StrategyTrainer.hpp` -> green on the declaration at `:236`.
- `grep -q "Counting:quiz:" tests/test_practice_drill.cpp` -> green on TEST_CASE names.
- `grep -q "^QUIZ-CONTRACT:" RESULT.md` -> stays green: this file's line 3 was not touched, and
  the harness folds this fragment into root `RESULT.md` (which this round never opened).
- `git ls-files -u` prints nothing; no conflict marker survives (`grep -rn '^<<<<<<<' src include tests`
  -> nothing). The tree is left dirty as the evidence; nothing was committed.

### Still red

Nothing. The gate is GREEN (exit 0, `100% tests passed, 0 tests failed out of 835`), the ten
`Counting:quiz:` cases run and pass, and all five postchecks are green. The command the operator
should run to reproduce the gate: `cmake --build build -j4 && ctest --test-dir build -j8 --output-on-failure -E "Bench"`.

### The one red test this round actually hit, and its repair

After the first resolution pass the gate had exactly one red case:
`Counting:quiz: the quiz is asked, answered and held without a profile write` at
`tests/test_practice_drill.cpp:2077-2078` —
`CHECK( game.getAppModeForTest() == AppMode::MainMenu )` -> `5 == 0` and
`CHECK( game.persistsProgress() )` -> `false`. Cause: the `--3way` markers split the two blocks at
their SHARED closing braces, so the first edit kept the theirs side but dropped its
`case sf::Keyboard::Key::Escape:` arm (and mangled the shared tail). Repair: restored the Escape
arm (`src/InputHandler.cpp:1014-1016`) so the focus block matches the preserved theirs text
byte-for-byte, and re-emitted D6e's block body verbatim below it. `ctest --test-dir build -R
"Counting:quiz:"` then went `90% tests passed, 1 tests failed out of 10` ->
`100% tests passed, 0 tests failed out of 10`, and the full gate went green.

The repair at `:1895` (the box-closed half asserting TODAY's Enter behaviour) was already in the
restore from P2 — verified green, not re-litigated, exactly as the manifest says.
