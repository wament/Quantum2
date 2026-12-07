# PHASE E4c -- the game speed does not pace the table: every seat acts in one beat, so a count cannot be followed (critiques.md:26)

PHASE: E4c. GOAL: make the SPEED setting mean "how fast the table plays": each seat's action and
each card reveal land with a beat between them, the beat scales with the speed, and a player can
watch the shoe develop. MEASURE FIRST -- the pacing constants exist, so the finding is *which*
beat is missing. DEPENDS_ON: none. Exemplar: `.summaries/0.6/PHASE_C1b.md` (investigate-then-name).

THE GROUND TRUTH (measured at `3441873`): the operator says "the players hit instantaneously and
you cannot count naturally. We want the npcs to take their actions with a pause in between ... and
then they can speed it up with the speed setting."
- The action beat EXISTS for NPCs: `src/RoundEngine.cpp:167-196` -- a seat with
  `activePlayerIndex > 0` (or an auto-playing speed) draws its delay from the ONE timing table
  (`GameTiming::npcActionDelay(gameSpeed)`, tournament tempo overriding), counts `npcActionTimer`
  down by `deltaTime`, and acts at zero. The table is `include/Constants.hpp:14-50`:
  `NPC_SLOW 2.0`, `NPC_NORMAL 1.0`, `NPC_FAST 0.3`, `NPC_AUTOPLAY 0.15`, `NPC_HYPER 0.05`.
- The INITIAL DEAL is not paced at all: `src/Game.cpp:2200-2230` loops every seat and sets each
  seat's bet and deals the opening cards inside one engine step, so the whole table appears in one
  frame -- the "instantaneous" the operator sees before they can read anything.
- The reveal beat is a RENDER tween, not an engine beat: `GameTiming::animationScale(speed)`
  (`include/Constants.hpp:98-110`: Slow 2.0, Normal 1.0, Fast 0.4, AutoPlay 0.3, Hyper/Gamer 0.0)
  and `GameTiming::animationDisabled` (:113) -- at Hyper/Gamer the cards appear with no animation,
  and the deal animation never delays the NEXT seat's action.
- The dealer's reveal IS paced (`GameTiming::dealerRevealInterval`, used at `src/Game.cpp:2777-2795`)
  and the summary overlay is paced -- the two beats that exist are the dealer's, not the seats'.
- `tests/test_deal_timing.cpp` (17,478 tok) pins the existing timings; no case measures the
  SEAT-to-SEAT beat, and none measures the initial deal. Prove it:
  `grep -n "npcActionTimer\\|npcActionDelay" tests/test_deal_timing.cpp` -> no seat-to-seat
  interval case; `grep -rn "Pace:npc:" tests/` -> EMPTY.

HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Read discipline (measured 2026-12-07 from 70 recorded rounds): the strongest single
  driver of a long round is how many files the round keeps opening -- files_opened
  correlates +0.80 with the round-time residual (median 146 opens per round, p90 260;
  coder input median 7.0M tokens, p90 13.4M). Cap yourself near 120 opens, then WRITE:
  reading is not progress, and the round that reads 260 files is the round that times out.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" -E "Bench|Slow" 2>&1 | tail -4 |
  grep -q "100% tests passed"`. Never count tests as the gate.
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- MEASURE BEFORE CODING and put the transcript in the report: for each `GameSpeed`, drive
  `RoundEngine::update(deltaTime)` on a headless `Game(true)` with 5 seats and print the
  (timestamp, seat, action) log. The report's first table is that log at Normal, Fast and Slow,
  BEFORE the change. A round that starts editing without the log has not found the defect.
- ONE TIMING TABLE: every new beat is a function of `GameSpeed` in the
  `GameTiming` table (`include/Constants.hpp`), next to the existing ones. No new literal delay at
  a call site, and no second timer beside `npcActionTimer`.
- Do NOT change the AUTOPLAY tiers' contract: `GameTiming::isAutoPlaying` (AutoPlay/Hyper/Gamer)
  means continuous automation and `animationDisabled` means no animation. The fix paces the
  watchable tiers (Slow/Normal/Fast) and keeps AutoPlay/Hyper/Gamer at least as fast as today --
  pin both sides.
- No determinism loss: the seat order, the RNG and the settled results are identical at every
  speed -- the beat is presentation and engine pacing, never a rule change. Assert the same seeded
  round produces the same log of actions at Normal and at Hyper.
- ASCII. Append, never insert. No public-signature, enum, data-shape, serialization change.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor `-ge 867` (measured by the harness at `3441873`, 2026-12-07). Not the coder's number.

```step0
ORDER: 13
ITEM: E4c
TITLE: the speed setting paces the table -- a beat between seat actions and card reveals, from the ONE timing table
GOAL: Measure the table's real beats at each speed, name the missing one (the initial deal and the
DO_NOT_TOUCH:
  - src/StrategyTrainer.cpp
  - include/StrategyTrainer.hpp
  - src/InputHandler.cpp
  - src/Tournament.cpp
  - tests/test_tournament_mode.cpp
  - tests/test_practice_drill.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - RESULT.md
  - any METRICS.jsonl
  - build/
TIMEOUT: 6900  # model leg-p90 x1.25 (70 recorded rounds; was 4800) -- a measurement round: a log, a pacing change across two engines, the timing pins
READ_BUDGET: include/Constants.hpp BY RANGE ONLY (4,181 tok): lines 1-130 -- the whole `GameTiming`
  namespace (the NPC table, the dealer beats, the summary durations, `animationScale`,
  `animationDisabled`, `isAutoPlaying`). src/RoundEngine.cpp WHOLE (2,436 tok) -- the pacing block
  at :140-210 and the dealer hand-off. src/Game.cpp BY RANGE ONLY (30,866 tok -- NEVER open
  whole): lines 2195-2240 (the initial-deal loop over the seats), lines 2740-2810 (`dealerTurn`'s
  reveal pacing), lines 2060-2120 (the NPC driver and its tournament gate) -- ~7,400 B ~ 1,850 tok.
  tests/test_deal_timing.cpp BY RANGE ONLY (17,478 tok): `grep -n "npcActionDelay\\|
  dealerRevealInterval\\|GameSpeed::" tests/test_deal_timing.cpp` +/-25 -- the pinned timings,
  ~2,500 tok. tests/test_game.cpp WHOLE (4,288) -- the headless driver style. tests/test_support.hpp
  WHOLE (3,050). CMakeLists.txt BY RANGE: lines 220-285. .summaries/0.6/PHASE_C1b.md WHOLE
  (~2,000) -- the investigation format. Estimated read 16,700 tok. NEVER open
  src/GameRenderer.cpp (29,725), src/InputHandler.cpp (27,820), src/StrategyTrainer.cpp (20,040),
  include/Game.hpp (18,845), include/nlohmann/json.hpp (~230,000), .summaries/0.4/CONTEXT.md,
  any METRICS.jsonl.
FIRST_RED_TEST: tests/test_npc_pacing.cpp, red first, tagged `Pace:npc:`, driving
  `RoundEngine::update(deltaTime)` with a fixed dt on a headless `Game(true)` with 5 seats and a
  seeded shoe, logging (sim-time, seat, action):
  (a) at NORMAL, consecutive seat actions are separated by at least the table's beat -- today the
  INITIAL DEAL emits 5 seats' opening cards inside one step: print that block in the red run;
  (b) the beat is STRICTLY ORDERED by speed: Slow > Normal > Fast > AutoPlay (the measured seconds
  printed in a table); (c) AutoPlay, Hyper and Gamer complete a hand in no more wall-time than
  today (the automation contract is not slowed); (d) the same seed produces the same action log at
  Normal and at Hyper (pacing changes presentation, never the game); (e) the dealer's existing
  reveal beat is unchanged (its pinned cases stay green).
MILESTONES:
  - 1. The report's FIRST section is the measured BEFORE log at Slow/Normal/Fast. The
    `Pace:npc:` cases are RED before the change and GREEN after.
  - 2. Every new beat is a named `GameTiming` value keyed by `GameSpeed`;
    `git diff` shows no new delay literal at a call site, and no second timer beside
    `npcActionTimer`.
  - 3. `tests/test_deal_timing.cpp` is unedited and green; if a pinned value had to move, the item
    is STOPPED and the number reported, not edited into the test.
  - 4. The auto-play tiers' timings are pinned by new cases (the automation contract survives).
  - 5. POSTCHECK 1 greps include/Constants.hpp for the new beat's name: do not write that token in
    a comment there.
OPEN_DECISIONS: Record in .summaries/0.8/RESULT_E4c.md (a) the beat the operator is asking for --
  seat-to-seat action, per-card reveal, or both -- with the measured BEFORE numbers; (b) the target
  seconds per seat at Normal (the operator wants to be able to COUNT, so name a number a human can
  follow and tie it to the table); (c) does the speed setting scale the DEAL animation too, at the
  cost of the 0.7 rule that the deal animation scale is keyed to `gameSpeed`; (d) is there a
  fourth "for counting" tier, or does Slow become the counting tier (the drill already has its own
  Steady/Brisk/Rapid trio, `F` key). Do not decide silently.
POSTCHECK:
  # RED TODAY: no GameTiming entry exists for the seat-to-seat / initial-deal beat this item names
  - bash -c 'grep -qE "dealBeat|seatBeat|initialDealInterval" include/Constants.hpp && echo "the new beat is in the ONE timing table"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Pace:npc:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the pacing cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Pace:npc:" tests/test_npc_pacing.cpp && echo "the cases are tagged and named"'
  # RED TODAY: the shipped timing pins are the contract -- they must survive unedited
  - bash -c 'ctest --test-dir build -R "Timing|Deal" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the shipped deal-timing cases are still green"'
  # RED TODAY: RESULT.md carries no PACE-CONTRACT: line
  - bash -c 'grep -q "^PACE-CONTRACT:" RESULT.md && echo "the measured beats and their speed scale are on the record"'
  # FLOOR, NOT THE FEATURE GATE: it counts tests and is green at baseline by design (trap 32)
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 867 at 3441873)"; test "$n" -ge 867'
DONE_WHEN: The BEFORE log is in the report; the `Pace:npc:` cases went red first and are green; the
  table's beats are visible at Slow/Normal/Fast and strictly ordered by speed; AutoPlay/Hyper/Gamer
  are no slower than today; the seeded action log is identical across speeds; the shipped timing
  pins are green and unedited. Write the report at `.summaries/0.8/RESULT_E4c.md` -- the harness
  folds it into root RESULT.md before the postchecks. Do NOT rewrite root RESULT.md.
COMMIT: fix(E4c): the speed setting paces the table -- measured beats, from the one timing table
DRIVER: verify
```

  seat-to-seat reveal are candidates), and pace it from the GameTiming table so Slow/Normal/Fast
  differ in a player-visible way and AutoPlay/Hyper/Gamer stay fast. Publish the pacing contract.
SCOPE:
  - include/Constants.hpp
  - src/Game.cpp
  - src/RoundEngine.cpp
  - tests/test_npc_pacing.cpp
  - CMakeLists.txt
  - .summaries/0.8/RESULT_E4c.md

---

OPERATOR DECISION (2026-12-07) -- answered in `.summaries/0.8/DECISIONS_08.md`, applied here.
- **E4c-1 (the BLOCKER): answered "yes" to the recommendation** -- measure the seat-to-seat beat
  first (it EXISTS: `GameTiming::npcActionDelay`, Slow 2.0 / Normal 1.0 / Fast 0.3 / AutoPlay 0.15
  / Hyper 0.05, `include/Constants.hpp:14-50`, used at `src/RoundEngine.cpp:167-196`), then add the
  beat the tree does NOT have (the initial deal, `src/Game.cpp:2200-2230`).
- **E4c-2: yes** -- Normal stays 1.0 s/seat with the deal beat added; Slow is the counting tier;
  print the measured round time before/after.
- **E4c-3: REPLACED, and this is the operative answer.** "no, it is just the pause time in between
  actions. we should also give a 5 second pause after the inital deal." So:
  (a) DO NOT touch `GameTiming::animationScale` -- the animation scale contract stays byte-identical
  (assert it); (b) the speed setting means PAUSE TIME between actions, nothing else; (c) ADD a
  5-second pause after the initial deal (his number, at Normal). The report must state how 5 s is
  derived at the other tiers -- the honest reading is the same factor as `npcActionDelay` (Normal
  1.0 -> 5.0 s, Slow 2.0 -> 10 s, Fast 0.3 -> 1.5 s, AutoPlay 0.15 -> 0.75 s, Hyper 0.05 -> 0.25 s),
  and it must print that table and assert it. If 5 s at Slow (10 s) is unacceptable, say so in the
  report and propose the number -- do not silently ship a different one.
- **E4c-4: yes** -- no new speed tier; Slow is the counting tier and the footer says so in words.
SCOPE CHANGE: the animation-scale step is REMOVED from the rubric (it is now a
  "prove it is untouched" check); the 5 s deal pause is the headline requirement.

