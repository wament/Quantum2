# PHASE B5 — `IDEAS.md` #8: Practice Tool (S)

Source section: `.summaries/0.5/NEXT_STEPS.md:641-699` (range-read; 16.5k whole). Shared
rules: `PHASE_B.md`.

**Two rounds.** B5a is the rename plus the chooser state machine -- small, mechanical, and
fully pinned by `--print-layout`. B5b is the `HUDState` mask and `DrillScorer`, which is
where the real risk lives (the counting branch drives the real betting path). Splitting them
keeps B5a's read inside budget: **the rename touches `src/GameRenderer.cpp`, 21.2k tokens**,
and that file must be range-read, never opened.

**The rename is one string.** Measured at `df2959d`: `"Practice Basic Strategy"` appears
**exactly once**, in the menu-label switch in `src/GameRenderer.cpp`
(`case MenuOption::StrategyTrainer:`). Everything keyed off the row is an **enum**, not a
label, and stays unchanged: `MenuOption::StrategyTrainer` (row identity, geometry index,
hover hit-test), `AppMode::StrategyTrainer` (the state machine), and the `--print-layout`
row key `StrategyTrainer` -- **so the visual-check scripts keep working across this
rename.** Nothing in the profile stores a label; no schema is touched.

```step0
ORDER: 1
ITEM: B5a
TITLE: Rename the row to Practice Tool and add the chooser state machine
GOAL: Change the one menu-label string so the row reads "Practice Tool", add the chooser (Counting | Basic Strategy) as a state machine, and update every comment in tools/visual_check/ that names the renamed row in the same commit. No mask, no scorer -- that is B5b.
SCOPE:
  - src/GameRenderer.cpp
  - include/StrategyTrainer.hpp
  - src/StrategyTrainer.cpp
  - tests/test_practice_chooser.cpp
  - CMakeLists.txt
  - tools/visual_check
  - .summaries/0.4/IDEAS.md
  - .summaries/0.5/NEXT_STEPS.md
DO_NOT_TOUCH:
  - include/HUDState.hpp
  - src/HUD.cpp
  - include/Game.hpp
  - src/Game.cpp
  - include/LayoutDump.hpp
  - tests/test_layout_dump.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.4/first_handoff.md
  - .summaries/0.4/LEDGER.md
TIMEOUT: 4200  # per-agent leg; medium round
READ_BUDGET: src/GameRenderer.cpp by range ONLY (21.2k whole): grep -n 'Practice Basic Strategy' then +/-20 lines, and grep -n 'case MenuOption::' for the switch shape. include/StrategyTrainer.hpp whole (small). tools/visual_check/README.md by range ONLY (4.9k). Strike NEXT_STEPS.md B5 by range 641-699. Mark IDEAS.md #8 by range. NEVER open src/GameRenderer.cpp whole, src/Game.cpp (19.9k), include/nlohmann/json.hpp (225k), IDEAS.md whole. Target: <=10k tokens read.
FIRST_RED_TEST: tests/test_practice_chooser.cpp, red first, as a state machine: it lands on the chooser; it advances to exactly ONE branch; it cannot be skipped; Escape returns to the menu; and NO shoe is dealt while the chooser is up.
MILESTONES:
  - 1. The chooser test is red.
  - 2. The label string is changed in the one place; the row reads "Practice Tool".
  - 3. The row identity did not move: --print-layout=1600x900 still prints `main 5 StrategyTrainer` (the key is the enum, never the label). world-Y is layout-derived and shifts with menu spacing (420.00 at df2959d, 450.00 now), so the check asserts the row's identity, not a pinned Y.
  - 4. The chooser is a state, not a new AppMode -- record the A9 #10 answer in RESULT.md first.
  - 5. Every comment in tools/visual_check/ naming the renamed row is updated in THIS commit, and no coordinate is taken from a comment.
  - 6. The click that chooses a branch does not also act inside the branch.
OPEN_DECISIONS: ANSWERED by the operator (2026-11-20): A9 #10 = a STATE inside the tool, NOT a new AppMode -- the counting branch shares the tool's machine and the menu row's identity stays stable, so AppMode gains NO new enumerator anywhere in B5 (a postcheck locks the count at 16: the 15 measured at be6c369 plus `Simulation`, which B4c appended under A9 #5 -- a pinned global count must name the sanctioned additions, or the next sanctioned mode landing trips it and the audit dispatches a round to "repair" work that is fine). Record the answer in RESULT.md with that reason; do NOT re-open it. Still open for the planner to answer in RESULT.md: do the three counting sub-drills stay, or ship one (bet-to-edge is the valuable one) with the mask built general?
POSTCHECK:
  - bash -c 'n=$(grep -rn "Practice Basic Strategy" src include tools | wc -l); echo "old label left in src/include/tools: $n (must be 0)"; test "$n" -eq 0'
  - bash -c 'grep -rn "Practice Tool" src/GameRenderer.cpp | grep -q . && echo "the row label is the new string"'
  - bash -c './build/Blackjack2 --print-layout=1600x900 2>/dev/null | grep -qP "^main\t5\tStrategyTrainer\t" && echo "row 5 key and label unchanged -- the dump key is the enum, never the label (world-Y is layout-derived and moves with menu spacing, so it is not pinned)"'
  - bash -c 'grep -rn "MenuOption::StrategyTrainer" src include | wc -l | grep -qv "^0$" && grep -rn "AppMode::StrategyTrainer" src include | wc -l | grep -qv "^0$" && echo "the enums are untouched: row identity and state machine intact"'
  - bash -c 'n=$(sed -n "/enum class AppMode/,/};/p" include/Game.hpp | grep -cE "^ +[A-Z][A-Za-z]+,?$"); echo "AppMode enumerators: $n (15 at be6c369 + Simulation, appended by B4c under A9 #5 = 16; A9 #10 answered STATE so B5 adds NONE -- if this reads 17, B5 grew the enum)"; test "$n" -eq 16'
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 508 at df2959d)"; test "$n" -ge 508'
DONE_WHEN: The chooser test went red first and is green by name (lands, one branch, unskippable, Escape, no shoe dealt); the label is changed in exactly one place; --print-layout shows row 5 unchanged at the same world Y with the new label; the enums are byte-unchanged; every visual_check comment naming the row is updated in the same commit; the A9 #10 answer is recorded. Record the proof in RESULT.md -- run no harness command.
COMMIT: feat(B5a): rename the trainer row to Practice Tool (one string) and add the Counting|Basic-Strategy chooser
DRIVER: verify
```

```step0
ORDER: 2
ITEM: B5b
TITLE: The HUDState mask and DrillScorer -- a counting drill that bets practice money
GOAL: Add a visibleFields bitmask over HUDState, authored as coherent GROUPS, and a DrillScorer returning hand-computed error and correlation. The counting branch bets from a PRACTICE bankroll seeded fresh, never the career's. Ship the byte-identical-profile test for BOTH branches.
SCOPE:
  - include/HUDState.hpp
  - include/DrillScorer.hpp
  - src/DrillScorer.cpp
  - tests/test_practice_drill.cpp
  - tests/test_drill_scorer.cpp
  - src/HUD.cpp
  - CMakeLists.txt
DO_NOT_TOUCH:
  - src/GameRenderer.cpp
  - include/StrategyTrainer.hpp
  - tests/test_practice_chooser.cpp
  - include/LayoutDump.hpp
  - include/Serialization.hpp
  - src/PlayerProfile.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.4/first_handoff.md
  - .summaries/0.4/LEDGER.md
TIMEOUT: 4200  # per-agent leg; medium round
READ_BUDGET: include/HUDState.hpp whole (4,777 -- the fields are the subject: bankroll, currentBet, runningCount, trueCount, edgePercent, basicStrategyHint, cardsRemaining, countingStyleName). include/BasicStrategy.hpp whole (2,682). src/HUD.cpp by range ONLY (10.2k): grep -n each field name, +/-25 lines. src/Game.cpp by range ONLY (19.9k): grep -n 'bankroll\|startNewShoe' at the sites the drill touches. include/Game.hpp by range ONLY (12.4k). NEVER open them whole, never open include/nlohmann/json.hpp (225k). Target: <=15k tokens read.
FIRST_RED_TEST: tests/test_drill_scorer.cpp and tests/test_practice_drill.cpp, red first: with a given mask, HUDState has exactly the expected fields populated and the rest at defaults; DrillScorer on a synthetic series returns hand-computed error and correlation INCLUDING the all-bets-identical case (correlation is undefined -- decide what you return and test it by name); and the byte-identical-profile test for BOTH branches.
MILESTONES:
  - 1. Both tests red, with the all-bets-identical case named.
  - 2. The mask is a bitmask over HUDState -- NOT a new render path. Build the state, let the existing renderer draw what it is told.
  - 3. The mask is authored as coherent groups: faces hidden implies totals hidden. Per-field masks are the defect.
  - 4. The count stays CORRECT while other things are hidden -- "hide" must not become "don't compute". Assert the count is computed and right with the number hidden.
  - 5. The counting branch bets from a practice bankroll seeded fresh. The mask hides the number; it must not silently reuse the career's money.
  - 6. The screen labels WHICH count is on screen (Reko and Hi-Lo scales differ).
  - 7. drillBest is a practice stat, kept OUT of the career aggregates, under the schema policy.
  - 8. The byte-identical-profile test is green for BOTH branches (rule 5, the one non-negotiable).
OPEN_DECISIONS: Record in RESULT.md: the return value for undefined correlation, and the group names of the mask (so a later round can extend it without inventing fields).
POSTCHECK:
  - bash -c 'grep -q tests/test_drill_scorer CMakeLists.txt && grep -q tests/test_practice_drill CMakeLists.txt && echo "both new tests registered"'
  - bash -c 'grep -qE "visibleFields|FieldGroup" include/HUDState.hpp && echo "the mask exists as a bitmask over HUDState"'
  - bash -c 'grep -rn "practice" tests/test_practice_drill.cpp | grep -qi "byte-identical\|byte_identical\|identical" && echo "the byte-identical profile test names practice"'
  - bash -c '! grep -rn "Drill these" src include tools && echo "the Drill-these seam is still unbuilt (it needs B1 to have shipped)"'
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 508 at df2959d)"; test "$n" -ge 508'
DONE_WHEN: Both tests went red first and are green; the mask is a bitmask over HUDState with no new render path; the group coherence, the count-stays-computed, the practice-bankroll and the count-label assertions are green by name; the byte-identical-profile test is green for BOTH branches; drillBest is out of the career aggregates; the new strings pass isSfmlSafeAscii; the suite is green at or above 508. Record the proof in RESULT.md -- run no harness command.
COMMIT: feat(B5b): Practice Tool counting branch -- HUDState field groups, DrillScorer, practice bankroll, byte-identical profile for both branches
DRIVER: verify
```

**The seam B5 leaves for later:** the **Drill these** button, which feeds off B1's leak
report. It is deliberately unbuilt in both B1 and B5; the round that builds it is the one
that has both features on the tree.

