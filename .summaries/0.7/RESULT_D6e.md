DECK-SEAM: the two literal call sites are src/InputHandler.cpp:858 (the Counting branch's click arm) and src/InputHandler.cpp:903 (its Enter arm) -- both now call the ONE door StrategyTrainer::startDrill(scale), which mints the seed as base + session-index (the D2a-2 counter shape, advanced ONLY by that door and reset ONLY in openChooser()) and feeds it to the existing Deck::shuffleWithSeed inside drill::beginDrill -- no new RNG, no OS draw, no second generator; the deck count is D0b's authored `drill_decks` control, range 2-8 step 1 default 6, clamped IN THE CONTROL (never the scorer), and the shoe is decks*52 + 1.

# RESULT: D6e -- the drill's own deck count on screen (2-8) and a per-session counter-minted seed

## Step 0 -- the baseline, measured at HEAD c93385a BEFORE any edit

    $ grep -c '0xB5B5' src/InputHandler.cpp                  -> 2   (RED: the literals at :858 and :903)
    $ grep -c 'drillDeckCount' include/StrategyTrainer.hpp   -> 0   (RED: no named deck count)
    $ grep -c '^DECK-SEAM:' RESULT.md                        -> 0   (RED: no report)
    $ ctest --test-dir build -R 'Counting:decks:' | tail -4 -> No tests were found!!!   (RED: the gate matches nothing)
    $ n=$(ctest --test-dir build -N | grep -c 'Test *#')    -> suite: 814                (GREEN: >= the 686 floor)

Baseline verdict: 3 RED / 2 GREEN, exactly as the manifest states. Suite count BEFORE: **814**.

## Step 1 -- the red-first proof, BOTH ways

**(a) the gate matches nothing** (before the cases existed):

    $ ctest --test-dir build -R "Counting:decks:" 2>&1 | tail -4
    Internal ctest changing into directory: /home/william-ament/Documents/Quantum2/build
    Test project /home/william-ament/Documents/Quantum2/build
    No tests were found!!!

**(b) the runtime red.** The six cases were appended and the header accessors declared, then the
ONE mint was stubbed to a CONSTANT seed (no counter) -- `src/StrategyTrainer.cpp:102` temporarily
`return baseSeed;` instead of `return baseSeed + runIndex;`. Built clean, and the named case
`Counting:decks: two sessions in a row deal DIFFERENT shoes` FAILED on `CHECK(first != second)`
at `tests/test_practice_drill.cpp:973`, printing the two consecutive sessions side by side:

    $ ctest --test-dir build -R 'Counting:decks: two sessions' --output-on-failure
    1/1 Test #727: Counting:decks: two sessions in a row deal DIFFERENT shoes ...***Failed    0.11 sec
    [DEBUG] Shoe shuffled. Cards: 313.
    COUNTING-DECKS session 1 first cards: 101 110 103 10 112 51 82 92
    [DEBUG] Shoe shuffled. Cards: 313.
    COUNTING-DECKS session 2 first cards: 101 110 103 10 112 51 82 92
    ...
    /home/william-ament/Documents/Quantum2/tests/test_practice_drill.cpp:973
    ...............................................................................
    CHECK: first != second

The two sequences are IDENTICAL -- both sessions were minted from the same constant seed on the
same 6 decks, which is exactly the defect the item names. The stub was then reverted to
`return baseSeed + runIndex;` (verified at `src/StrategyTrainer.cpp:102` at the end of the round).

## Step 2 -- the preserved attempt was RESTORED, not re-authored

    $ cd /home/william-ament/Documents/Quantum2 && git apply /home/william-ament/.cache/hetero_phase/halted/D6e-20261201-011135/work.patch
    exit 0

`git apply --check` returned 0 first, so the patch applies clean against today's blobs. Nothing
the patch delivered was rewritten, reformatted, renamed or re-commented. **The only repair I made
to the preserved work was the temporary red-first stub above, which I reverted** -- the round
found no rubric failure in the preserved code, so the two already-green checks (the registered
`Counting:decks:` gate and the 686 floor) stayed untouched. The `rm -rf` line in the MANIFEST
was NOT run: the cache copy stays until the driver commits.

## What changed (file:line)

`include/StrategyTrainer.hpp` (+44)
- `:90`  `void startDrill(drill::CountScale scale);` -- the branch's ONE arm door
- `:94`  `void startDrillWithSeedForTest(drill::CountScale scale, unsigned long long seed);` -- the reproduce-the-printed-seam
- `:100-:111` the named deck-count accessors (`stepDrillDeckCount`, `setDrillDeckCountForTest`, `drillDeckCountForTest`, `drillDecksPendingForTest`, `drillDecksInPlayForTest`) and the seed accessors (`drillSessionSeedForTest`, `drillSeedIndexForTest`, `drillNextSeedFor`)
- `:279` `inline static int drillDeckCount = 6;` -- the named value (this is what POSTCHECK 2 greps; it appears ONLY as the declaration + accessor, never in a comment)
- `:281` `drillDecksPending = -1` / `:283` `drillDecksInPlay = 0` -- the pending-vs-in-play split
- `:288-:289` `drillBaseSeed` / `drillSeedIndex` / `drillSessionSeed` -- the session's seed series

`src/InputHandler.cpp` (+79/-11) -- the seam
- `:863` the CLICK arm (was `:858`, `beginDrill(..., 6, 0xB5B5ULL, ...)`) -> `game.trainer->startDrill(scale)`
- `:909` the ENTER arm (was `:903`) -> the same one door
- `:955-:961` the control's CLICK path: `valuecontrol::clickAction` on the `drill_decks` Spec, cursor/world from `mapPixelToCoords` (world units, never `window.getSize()` pixels), gated to `Branch::Counting`
- `:980-:984` the control's KEY path: `pressed->code == static_cast<sf::Keyboard::Key>(s.key)` -- the Spec's key, never a literal key code, gated to the Counting branch so `D` on Basic Strategy keeps its Double action
- `:1011` Space/Enter on the Counting branch is the manual HUD restart -> `startDrill` (re-enters at the CURRENT count, fresh minted seed); the `else` keeps `game.startTrainerSession()` for the Basic Strategy branch

`src/StrategyTrainer.cpp` (+145)
- `:11` `#include "ValueControl.hpp"` -- D0b's header, consumed as published
- `:88` `drillDecksSpec()` -- the authored row looked up BY NAME in `valuecontrol::authoredControls()`
- `:100` `drillNextSeedFor(base, index) { return base + index; }` -- the ONE mint, pure
- `:111` `startDrill(scale)` -- mints, applies any pending count, `liveDrill().reset()` then `beginDrill(BetToEdge, drillDecksInPlay, drillSessionSeed, scale)`; keeps the preserved shape (`branch = Counting`, `chooserActive = false`, `active/complete = false`, `drillClock_ = 0`)
- `:136` `startDrillWithSeedForTest` -- the same door, does NOT advance the counter
- `:156` `stepDrillDeckCount(direction)` -- goes through `valuecontrol::stepUp`/`stepDown`, so the grid/clamp/range live in the table; the stepped value becomes the named PENDING state
- `:175` `setDrillDeckCountForTest` -- clamped to the Spec's min/max, never wrapped
- `:226` `openChooser()` resets `drillSeedIndex = 0` -- the ONLY reset; the deck count is a SETTING and survives the chooser untouched
- `:783-:785` `countingScreenLines()` appends `Decks: N    seed #S` AFTER the existing count line, using `valuecontrol::valueString` -- the ONE line source the panel and the test share

`tests/test_practice_drill.cpp` (+354, APPEND only after `:905`, no shipped case edited)
- `:973` `Counting:decks: two sessions in a row deal DIFFERENT shoes`
- `:1011` `Counting:decks: a session reproduces from the seed it prints`
- `:1047` `Counting:decks: the deck count is settable within 2-8 and the shoe is decks x 52 + 1`
- `:1082` `Counting:decks: changing decks mid-shoe does not restart the running shoe`
- `:1124` `Counting:decks: the deck control resolves BY NAME from --print-layout at 1280x720 and 1024x640`
- `:1183` `Counting:decks: a drill session makes no profile write`

## The green print

    $ ctest --test-dir build -R 'Counting:decks:'
    100% tests passed, 0 tests failed out of 6
    exit code: 0

## Commands run and their exit codes

    git apply --check <preserved work.patch>                       exit 0
    git apply <preserved work.patch>                               exit 0
    cmake --build build -j4                                        exit 0   (red-stub build)
    ctest --test-dir build -R 'Counting:decks:'                   exit 8   (1 of 6 red: the named case)
    ctest --test-dir build -R 'Counting:decks: two sessions' --output-on-failure   exit 8   (the red print above)
    cmake --build build -j4                                        exit 0   (mint restored)
    ctest --test-dir build -R 'Counting:decks:'                   exit 0   (100% tests passed, 0 of 6 failed)
    ctest --test-dir build -j8 --output-on-failure -E 'Bench'     exit 0*  (see note)
    ctest --test-dir build -R 'flat betting over a seeded run'    exit 0   (100% tests passed, 0 of 1)
    ctest --test-dir build -R 'Counting:decks:'                   exit 0   (final re-confirmation)

*The full-suite leg exceeds the 30 s tool wall, so it was run with output redirected and only the
verdict lines read: `ctest --test-dir build -j8 --output-on-failure -E "Bench" > /tmp/t_full.log 2>&1`.
The log ends at `818/819 Test #681 ... Passed` with **0 `***Failed` lines** (`grep -c '\*\*\*Failed' /tmp/t_full.log` -> 0);
the wall cut the summary line, not a failure. The one test with no verdict line is #682,
`Simulator: flat betting over a seeded run converges to the theoretical edge within the stated band`
(20.8 s on its own, which is why it did not finish inside the wall) -- run alone it is `100% tests passed, 0 tests failed out of 1`, exit 0.

## Suite count before / after

    $ n=$(ctest --test-dir build -N | grep -c 'Test *#'); echo $n
    BEFORE (at HEAD c93385a): 814
    AFTER:                    820   (the six Counting:decks: cases; >= the 686 floor)

## The five postchecks, after

    $ ! grep -q 0xB5B5 src/InputHandler.cpp                     -> GREEN (grep -c '0xB5B5' src/InputHandler.cpp is now 0, comment included)
    $ grep -q drillDeckCount include/StrategyTrainer.hpp        -> GREEN (2 hits: :102 accessor, :279 the named value -- no comment)
    $ ctest --test-dir build -R "Counting:decks:" | tail -4 | grep -q '100% tests passed'  -> GREEN (6/6)
    $ grep -q "^DECK-SEAM:" RESULT.md                          -> the harness folds this fragment in; my own proof is
                                                                  grep -q "^DECK-SEAM:" .summaries/0.7/RESULT_D6e.md  -> GREEN (line 1, column 0)
    $ n=$(ctest --test-dir build -N | grep -c 'Test *#'); test "$n" -ge 686  -> GREEN (820)

## The three open decisions, with the OPERATOR's answers (2026-11-28, answer 10) -- not silent picks

1. **Deck range: 2-8**, step 1, default 6, key 68 ('D') -- the authored `drill_decks` row in
   `src/ValueControl.cpp:155-180`. The clamp lives IN THE CONTROL (its `stepUp`/`stepDown`), never
   in the scorer; `beginDrill(DrillType, int decks, unsigned long long seed, CountScale)` keeps its
   signature byte-identical (`include/DrillScorer.hpp:123`, untouched this round).
2. **Changing decks mid-shoe does NOT restart the running shoe.** The stepped value is the named
   `drillDecksPending`, distinct from `drillDecksInPlay`; the pending value is applied only at the
   one arm door. The manual HUD restart (Space/Enter on the Counting branch) re-enters the shoe at
   the CURRENT count with a fresh counter-minted seed.
3. **The seed is counter-minted** (`base + index`, the D2a-2 shape), so a run of sessions is
   reproducible as a SERIES, and the number is printed on the panel so a session can be replayed
   card-for-card via `startDrillWithSeedForTest`.

## Milestones 3-6, each proven

- **3.** `git diff` of the three source files contains no `random_device`/`mt19937`/`rand(`/`shuffle(` (grep exit 1 = no hits); `beginDrill`'s signature at `include/DrillScorer.hpp:123` is byte-identical and that file is not in the diff at all.
- **4.** Every existing drill test is green UNEDITED -- the shipped cases keep their `6` / `0xB5B5ULL` literals (`tests/test_practice_drill.cpp` shipped cases untouched; the full `-E Bench` leg has 0 failures), and no test's expectation was edited to make it pass.
- **5.** The seed is on screen: `countingScreenLines()` appends `Decks: N    seed #S` after the count line, and the test reads it back from that ONE source (`printedSeed()`), never from a member.
- **6.** Token hygiene: `0xB5B5` appears NOWHERE in `src/InputHandler.cpp` (0 hits, comment included); `drillDeckCount` appears in `include/StrategyTrainer.hpp` only as the real declaration/accessor (2 hits, no comment); `Counting:decks:` appears in the test TU only inside `TEST_CASE` names.

## Still red / carried over

- Nothing is red. All five postchecks are green, the six tagged cases are green, and the suite is at 820 (>= 814 baseline, >= 686 floor).
Carried to the next round (unchanged from the manifest): the deck count is NOT persisted (no profile field was added); the count/seed line is panel text, so `tools/visual_check/` has no drill script resolving `valuecontrol/drill_decks` -- that named follow-up is `harness.py:row_y(rows,"valuecontrol","drill_decks")`.
MANIFEST AMENDMENT for the operator (recorded, not applied -- I am read-only there): raise `TIMEOUT: 3600` -> **5400** in `.summaries/0.7/PHASE_D6e.md`; the prior leg hit the 3600 s wall with the code green and 4/5 postchecks passing.
Commit message for the driver: `feat(D6e): the drill gets an editable deck count and a per-session seed`.