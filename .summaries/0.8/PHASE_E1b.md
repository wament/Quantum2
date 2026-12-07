# PHASE E1b -- the Simulation Lab prices hands with a stub and refills the seat at ruin (critiques.md:33)

PHASE: E1b. GOAL: make the Lab measure the GAME -- run the hand outcomes through the real engine
the app already ships, make the curve's label match the numbers it plots, and stop re-funding a
ruined bankroll inside the same run. The operator's 1,000-chip run booked +1,225 in 1,000 hands;
blackjack's edge is about -0.5%, and the Lab says otherwise because it is not playing blackjack.
DEPENDS_ON: none. Exemplar: `.summaries/0.6/PHASE_C1b.md` (the investigate-then-name shape).

THE GROUND TRUTH (measured at `3441873`): the Lab's run is `simlab::demoSummary()`
(`src/Game.cpp:696` -> `src/SimLabSurface.cpp:429`), NOT the simulator. Its per-hand model
(`src/SimLabSurface.cpp:503-537`):
- the player's "total" is the raw sum of two `getBlackjackValue()`s -- an Ace is 11, so A+A "busts"
  at 22, and there is no hit, double, split, surrender, push, or dealer play;
- the dealer is one card, and the outcome ladder is
  `total == 21 -> +1.5x`, `total > 21 -> -1x`, `dealerCard == 11 || dealerCard >= 9 -> -1x`,
  `else -> +1x`. A dealer up-card of 2..8 -- roughly 54% of a deck -- LOSES at 1:1. That is a
  multi-percent POSITIVE edge per hand, and over 1,000 hands it is exactly the "more than double
  the initial bankroll" the operator reported.
- ruin is REFUNDED: `if (bankroll <= 0) { ++ruinCount; bankroll = summary.startingBankroll; }`
  (`:541-545`) -- peak, drawdown, edge and the curve all keep running on money the seat never had.
- the plot's strings say one thing and its data says another:
  `l.yText = "bankroll, in chips"` and the legend `"line: bankroll, in chips"` (`:372,:375`)
  while the series is `curve.push_back(bankroll - summary.startingBankroll)` (`:547-549`) -- NET.
- the real engine already exists and is measured: `Simulator::runAll / start / step / join`
  (`include/Simulator.hpp:161-176`) plays the app's OWN `BasicStrategy` chart through the app's own
  engine, and its header block quotes the measured house edge;
  `Constants::BASE_PLAYER_EDGE_PERCENT = -0.5` (`include/Constants.hpp:254`).
  `include/SimLabSurface.hpp:11` says the seam exists for exactly this swap.
Prove it: `grep -n "dealerCard == 11 || dealerCard >= 9" src/SimLabSurface.cpp` -> the stub ladder;
`grep -n "bankroll = summary.startingBankroll" src/SimLabSurface.cpp` -> the refill;
`grep -rn "SimLab:curve:" tests/` -> EMPTY.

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
- ONE ENGINE, ONE RNG: the Lab's run goes through the app's own engine, seeded through
  `Deck::shuffleWithSeed`, with NO second RNG and NO second outcome ladder. Deleting the stub
  ladder is the point of the item; keeping it as a "fast path" is the defect with a new name.
- Do NOT force the variance: the operator said "I don't want to force the variance into that
  window". No clamp, no smoothing, no scaling of the bankroll series. The assertion is about the
  MATH (a long run's realised edge sits at the engine's edge), never about a single short run.
- The 100k-hand convergence and 1M-hand bench tiers stay `[Slow]`/`[Bench]`: a Lab gate must run
  in the gate's time, so the assertion run is bounded and seeded, and its measured numbers are
  printed in the report.
- Determinism: the same seed gives the same run, byte for byte, before and after.
- Append, never insert: `RunSummary`'s fields are appended, never reordered; `history::RunRecord`'s
  saved shape and the share/serialization formats keep their bytes.
- ASCII into sf::Text; world units; the plot's labels stay one source (`plotLabels()`).
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 867` (measured at
  `3441873`, 2026-12-07). The floor is the harness's, NOT a number the coder writes.

```step0
ORDER: 5
ITEM: E1b
TITLE: the Simulation Lab runs the real engine -- real edge, real ruin, and a curve whose label is true
GOAL: Replace `simlab::demoSummary`'s two-card stub outcome ladder with a run through the
  app's own `Simulator` (the ONE engine, seeded, deterministic), map its result into the surface's
  `RunSummary`, make a ruined run STOP and say so (never refill the seat), and make the plotted
  series and `plotLabels()` state the SAME quantity. Publish the measured edge of the operator's
  own configuration in the report.
SCOPE:
  - src/SimLabSurface.cpp
  - include/SimLabSurface.hpp
  - src/Game.cpp
  - src/Simulator.cpp
  - include/Simulator.hpp
  - tests/test_sim_lab_curve.cpp
  - CMakeLists.txt
  - .summaries/0.8/RESULT_E1b.md
DO_NOT_TOUCH:
  - src/GameRenderer.cpp
  - include/PresentationLayout.hpp
  - src/ChartPrimitives.cpp
  - include/ChartPrimitives.hpp
  - tests/test_sim_lab_surface.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - RESULT.md
  - any METRICS.jsonl
  - build/
TIMEOUT: 8700  # model leg-p90 x1.25 (70 recorded rounds; was 5400) -- the biggest leg in 0.8: an engine swap behind a seam + a measured-edge case
READ_BUDGET: src/SimLabSurface.cpp WHOLE (7,521 tok) -- the run, the rows, the labels, the rubric.
  include/SimLabSurface.hpp WHOLE (3,400) -- `RunSummary`, the seam's own comment at :11.
  include/Simulator.hpp WHOLE (2,762) -- `SimConfig`, `SimResult`, the ONE-engine rule.
  src/Simulator.cpp BY RANGE ONLY (7,874 tok): lines 100-260 -- the hand loop, the wagered
  denominator, the bankroll and shoe accounting (~6,000 B ~ 1,500 tok). src/Game.cpp BY RANGE ONLY
  (30,866 tok -- NEVER open whole): lines 614-700 -- the Lab's seed, run-start and
  `completeSimulationLabRun` (~3,500 B ~ 875 tok). include/Constants.hpp BY RANGE: lines 240-270,
  `BASE_PLAYER_EDGE_PERCENT = -0.5` at :254. tests/test_sim_lab_surface.cpp BY RANGE ONLY
  (13,124 tok): `grep -n "convergence\\|realisedEdge\\|ruinCount" tests/test_sim_lab_surface.cpp`
  +/-25 lines each -- the pinned summary cases that must stay green. tests/test_support.hpp WHOLE
  (3,050). CMakeLists.txt BY RANGE: lines 220-285. .summaries/0.6/PHASE_C1b.md WHOLE (~2,000) --
  the investigation format. Estimated read 20,900 tok. NEVER open src/GameRenderer.cpp (29,725),
  src/InputHandler.cpp (27,820), include/Game.hpp (18,845), include/nlohmann/json.hpp (~230,000),
  .summaries/0.4/CONTEXT.md, any METRICS.jsonl.
FIRST_RED_TEST: tests/test_sim_lab_curve.cpp, red first, tagged `SimLab:curve:`:
  (a) MEASURE, then assert: a seeded Lab run with the operator's configuration --
  `BetPolicyId::BasicStrategyNoCount`, 1,000-chip start, 10,000 hands -- reports a realised edge
  inside a stated window around the engine's own edge (`Constants::BASE_PLAYER_EDGE_PERCENT`,
  -0.5%); print the measured number BEFORE the fix so the report shows the fantasy edge (the
  operator's +122% on 1,000 chips is the symptom) and after it;
  (b) a run whose seat is ruined STOPS (hands played <= the requested count, `ruinCount` is 1, and
  the booked bankroll is 0 -- the run never continues on a re-funded stack);
  (c) the plotted series and `plotLabels()` state the SAME quantity: the label says bankroll and
  the data is bankroll, or the label says net and the data is net -- asserted from the pair, never
  by reading the string alone;
  (d) the same seed gives the identical series (determinism survives the swap);
  (e) the hand outcomes include at least one push, one double and one split across the run (the
  stub cannot produce them -- this is the proof the Lab is playing the game, not pricing two cards).

MILESTONES:
  - 1. The `SimLab:curve:` cases are RED before the change and GREEN after, and the report carries
    the BEFORE edge number (the measured percent, from the stub) next to the AFTER number.
  - 2. The stub ladder is GONE: `grep -c "dealerCard == 11 || dealerCard >= 9" src/SimLabSurface.cpp`
    is 0, and no equivalent outcome comparison was added anywhere in `src/`.
  - 3. The Lab's run is the app's engine: the Lab path contains no `shoe.draw()` outcome pricing of
    its own; the run is `Simulator` (synchronous `runAll` for the test path, the chunked
    `start/step` for the screen) behind the seam.
  - 4. `tests/test_sim_lab_surface.cpp` is unedited and green: the summary rows, the history
    aggregate and the plot's rubric entry keep their contract (the fields the surface DRAWS are
    appended, never reordered).
  - 5. POSTCHECK 1 greps src/SimLabSurface.cpp for a comparison token: do not write that token in a
    comment there.
OPEN_DECISIONS: Record in .summaries/0.8/RESULT_E1b.md, with the measured numbers, (a) the edge
  window to assert (the operator says "+- ~2%" for blackjack; a 10,000-hand seeded run's realised
  edge has real variance, so name the window AND the hand count that keeps the gate inside the
  suite's time); (b) ruin: stop the run and show it, stop and report the peak, or keep running with
  the seat dead -- the operator's complaint is the SILENT refill, so name what the screen says;
  (c) the curve's quantity: bankroll (the label stays) or net (the data stays) -- the 0.7 D8b rubric
  scored this plot against the label, so the answer moves the audit; (d) does the 0.5 B4b
  simulator's progress UI (percentiles, time-to-double) come to the Lab with the swap, and if it is
  a second round, name it. Do not decide silently.
POSTCHECK:
  # RED TODAY: the Lab prices hands with a two-card stub ladder, not the engine
  - bash -c 'test "$(grep -c "dealerCard == 11 || dealerCard >= 9" src/SimLabSurface.cpp)" = "0" && echo "the stub outcome ladder is gone"'
  # RED TODAY: ruin is refunded inside the run (two uses of the starting bankroll: init + refill)
  - bash -c 'test "$(grep -c "bankroll = summary.startingBankroll" src/SimLabSurface.cpp)" = "1" && echo "the mid-run refill is gone (one use, the initialisation)"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "SimLab:curve:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the lab curve cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "SimLab:curve:" tests/test_sim_lab_curve.cpp && echo "the cases are tagged and named"'
  # RED TODAY: RESULT.md carries no CURVE-SOURCE: line
  - bash -c 'grep -q "^CURVE-SOURCE:" RESULT.md && echo "the curve source, label and edge window are on the record"'
  # FLOOR, NOT THE FEATURE GATE: it counts tests and is green at baseline by design (trap 32)
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 867 at 3441873)"; test "$n" -ge 867'
DONE_WHEN: The `SimLab:curve:` cases went red first and are green; the Lab's run is the app's own
  engine and reports an edge at the engine's edge (the measured numbers are in the report); ruin
  stops the run and is reported; the plotted series and its label state one quantity; the run is
  deterministic per seed; `tests/test_sim_lab_surface.cpp` is unedited. Write the report at
  `.summaries/0.8/RESULT_E1b.md` -- the harness folds it into root RESULT.md before the postchecks.
  Do NOT rewrite root RESULT.md.
COMMIT: fix(E1b): the Simulation Lab runs the real engine -- real edge, honest ruin, true curve label
DRIVER: verify
```


---

OPERATOR DECISION (2026-12-07) -- answered in `.summaries/0.8/DECISIONS_08.md`, applied here.
- **E1b-1: yes** -- name the hand count AND the window together: 100,000 hands, |realised edge| <=
  2.5%, seed PINNED and printed.
- **E1b-2: (a) + (c), plus the plot's spike** -- "a + c and reset the bankroll, showing a sharp
  spike on the graph". So: STOP the run and report the hand it died on (a); count busts across the
  run's seeds and report the bust rate (c); and when a seed busts, RESET the plotted bankroll line
  so the curve shows the spike (the operator wants the ruin visible, not smoothed away). Print the
  measured ruin count, the hand index, and the spike's two points.
- **E1b-3: yes** -- plot NET, label the axis "Net (chips)"; keep a bankroll line only if the axis
  says bankroll.
- **E1b-4: he asked for context and said "we should consolidate them."** The context, measured
  (full text in `ANSWERS_08.md`): the Lab is running a FAKE engine --
  `src/SimLabSurface.cpp:8` claims `Simulator.hpp` is not in the tree (it is),
  `src/SimLabSurface.cpp:620-625` is the unimplemented `simlab::fromResult()` stub, `:533` is the
  two-card stub ladder, and `:126` labels the on-screen data as demo. The real engine
  (`include/Simulator.hpp:161-182`, `SimResult` at `:83-110`, percentiles at
  `src/Simulator.cpp:531`) is complete and drives the 0.5 simulator screen. The consolidation is
  **its own item, `PHASE_E1d.md` (night C)**.
SCOPE CHANGE for E1b: keep the Lab RUNNING on its current data path (E1d replaces the source);
E1b fixes the RUIN semantics, the plot series/label, and the mid-run reset, and its edge gate is
the SAME window E1d will assert on the real engine -- write the gate so it can move to
`SimLab:engine:` when E1d lands.

