# PHASE D6b -- Counting drill: hide the count, and give the drill its own 3 speeds (critiques.md:16)

PHASE: D6b. GOAL: the count is hidden while the user tracks it, revealed on demand to verify, and the drill has 3 speeds of its own that do NOT touch the main game's speed setting. DEPENDS_ON: D6a. Exemplar: `.summaries/0.6/PHASE_C4a.md`.
THE GROUND TRUTH: the count is printed on screen from the first card. `StrategyTrainer::countingScreenLines()` at `src/StrategyTrainer.cpp:508-545` emits `live.countLabel() + ": " + std::to_string(live.trueCount()) + "   (running " + std::to_string(live.runningCount()) + ")"` at `:525-526`, and the screen draws those lines at `:314-330` -- so the number the drill exists to train is handed to the user immediately. Speed: the app has ONE speed, `GameSpeed` (`include/Constants.hpp:2-105`, cycled by `cycleGameSpeed()` at `src/InputHandler.cpp:506-560`), shared with the main game; the drill has no speed of its own. The operator wants 3 drill speeds that are SEPARATE from the main game's setting, so the drill needs its own stored value -- not a read of `game.gameSpeed`, and not a write to it.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. never count tests as the gate.
- Point-in-time claims: `git cat-file -e <sha>:<path>`, never `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: `GameSpeed`'s last value keys the speed tables in `include/Constants.hpp` -- do NOT add a value for this item; the drill's 3 speeds are a SEPARATE enum, appended, not a new `GameSpeed`.
- ONE ENGINE, ONE RNG: the drill runs on the SAME engine and NPC driver as D6a; a drill speed scales the drill's pacing only. A drill session must not touch the profile: the ONE predicate is `persistsProgress()`.
- WORLD UNITS, never window pixels; the reveal control's label resolves by name from `--print-layout` at 1280x720 and 1024x640. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (at c815905). The floor is the harness's, not the coder's; it COUNTS tests, the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 17
ITEM: D6b
TITLE: Counting drill -- count hidden by default, revealed on demand, with 3 drill-only speeds
GOAL: The drill's whole point is that the user tracks the count in their head. Hide the number by default, reveal it on demand so the user can check it, and give the drill 3 speeds of its own. The main game's speed setting must be untouched in both directions: entering the drill must not change it, and changing it must not change the drill.
SCOPE:
  - src/StrategyTrainer.cpp
  - include/StrategyTrainer.hpp
  - include/Constants.hpp
  - src/GameRenderer.cpp
  - src/InputHandler.cpp
  - tests/test_practice_drill.cpp
  - tests/test_counting_box_label.cpp
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D6b.md
DO_NOT_TOUCH:
  - src/StatsDashboard.cpp
  - src/Replay.cpp
  - src/SimLabSurface.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 4200  # medium round: pure accessor + input + pacing
READ_BUDGET: include/StrategyTrainer.hpp whole (2,858 tok). include/Constants.hpp whole (4,182 tok) -- the GameSpeed tables at :2-105. tests/test_counting_box_label.cpp whole (632 tok). src/StrategyTrainer.cpp RANGE (6,110 tok): grep -n 'countingScreenLines|countLabel|trueCount|Branch::Counting' +/-40 x3 ~= 1,200. src/InputHandler.cpp RANGE (20,641 tok): grep -n 'cycleGameSpeed|StrategyTrainer|GameSpeed' +/-40 x2 ~= 900 (: :506-560). src/GameRenderer.cpp RANGE (28,825 tok): grep -n 'StrategyTrainer|counting' +/-35 x2. tests/test_practice_drill.cpp RANGE (5,817 tok): grep -n 'TEST_CASE' +/-20 x2. NEVER open src/GameRenderer.cpp, src/Game.cpp (27,522), src/InputHandler.cpp, include/nlohmann/json.hpp (~229,993 tok -- BIGGER THAN THE CODER'S WHOLE WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl Estimated read 11,116 tok.
FIRST_RED_TEST: tests/test_practice_drill.cpp, red first, tagged `Counting:hide:`. Assert on the PURE line accessor, no window: (a) with the count hidden (the default) the emitted lines carry NO running count and NO true count -- today they do, at `:525-526`; (b) after the reveal control fires, the lines DO carry the labelled count, and the label names the scale (Reko vs Hi-Lo) as C4a's rule requires; (c) revealing again hides it, and the hidden form carries no digits; (d) the drill's speed is SEPARATE: setting a drill speed leaves the main speed byte-equal, and setting the main speed leaves the drill's unchanged -- assert BOTH directions; (e) the drill's 3 speeds yield 3 distinct, ordered, finite, positive pacing values. Print the hidden and revealed line sets into RESULT_D6b.md when (a) is red.
MILESTONES:
  - 1. The test is red and prints the lines with the count visible.
  - 2. RESULT_D6b.md carries a `REVEAL-CONTRACT:` line naming the default state, the reveal key, and the 3 speeds with their pacing values.
  - 3. The drill's speed lives on the drill, not in `GameSpeed`, and NO new `GameSpeed` value is added.
  - 4. Entering and leaving the drill leaves the main game's speed exactly as it was -- assert the round-trip.
  - 5. The reveal control's label resolves by name from `--print-layout` at 1280x720 and 1024x640.
  - 6. POSTCHECK 1 greps StrategyTrainer.hpp for `countRevealed`: do not write that token in a comment there.
OPEN_DECISIONS: Record in RESULT_D6b.md (a) the reveal key, (b) whether the count auto-reveals at the shoe end, and (c) the 3 speed names and their pacing values -- the operator said "3 speed modes" without naming them. OPERATOR DECISION (2026-11-28): D6b-1 = (a) the key is C, named in the footer. D6b-2 = (a) 'the count should stay hidden until the player manually reveals it' -- the ONE exception is D6c's quiz reveal after a WRONG answer, which D6c owns. D6b-3 = (c) 1x / 2x / 4x multipliers on the existing base pacing DRILL_ROUND_SECONDS = 0.5f (include/StrategyTrainer.hpp:170, consumed at src/StrategyTrainer.cpp:237-240) -- so 0.5 / 0.25 / 0.125 s. The 3-second quiz hold (answer 8) is NOT scaled by the multiplier. NO new GameSpeed value.
POSTCHECK:
  # RED TODAY: grep -n countRevealed include/StrategyTrainer.hpp is empty
  - bash -c 'grep -q countRevealed include/StrategyTrainer.hpp && echo "the count visibility is a named, testable state"'
  # RED TODAY: grep -n drillSpeed include/StrategyTrainer.hpp is empty
  - bash -c 'grep -q drillSpeed include/StrategyTrainer.hpp && echo "the drill has its own speed, separate from GameSpeed"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Counting:hide:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the hide/reveal and speed cases are GREEN, not merely registered"'
  # RED TODAY: RESULT.md carries no REVEAL-CONTRACT: line
  - bash -c 'grep -q "^REVEAL-CONTRACT:" RESULT.md && echo "the default, the key and the 3 speeds are on the record"'
  # FLOOR, not the gate: it counts tests, green at baseline (trap 32). Floor measured at c815905, never by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the visible count, and are green; the default lines carry no count; the reveal shows the labelled count and hides again; the drill's 3 speeds are distinct, ordered and separate from `GameSpeed` in both directions; no new `GameSpeed` value; the reveal control resolves by name on screen; suite >= floor. Write the report at `.summaries/0.7/RESULT_D6b.md`; the harness folds it into root RESULT.md before the postchecks. Do NOT rewrite root RESULT.md.
COMMIT: feat(D6b): counting drill hides the count behind a reveal key, with 3 own speeds
DRIVER: verify

```

