# PHASE E1d -- ONE simulation engine: the Lab stops pricing hands with a stub ladder and runs `Simulator` (operator DECISION 2026-12-07, answer E1b-4, "give me more context... we should consolidate them")

PHASE: E1d. GOAL: the Simulation Lab's numbers come from the tree's real engine (`Simulator` /
`SimResult`), by implementing `simlab::fromResult()`, and the Lab's own fake pricing ladder is
removed -- one engine, two front-ends. DEPENDS_ON: E1b (E1b fixes the Lab's ruin/plot SEMANTICS
and its labels; E1d replaces the number SOURCE. E1b runs first, night A; E1d is night C).
Exemplar: `.summaries/0.6/PHASE_C1b.md` (investigate-then-name), `.summaries/0.7/PHASE_D4b.md`
(wiring a real engine into a surface).

THE GROUND TRUTH (measured at `3441873`) -- this is the answer to the operator's E1b-4 question,
and the answer is: there are TWO engines and the Lab is wired to the fake one.
- The Lab's own file header says so, and is STALE: `src/SimLabSurface.cpp:8` -- "B4b is NOT in
  this tree (no Simulator.hpp / SimResult), so demoSummary() fills the aggregate". `include/
  Simulator.hpp` IS in this tree: `SimResult` at `:83-110` carries `seed, decks,
  startingBankroll, policy, policyArgument, hands, shoes, games, StopReason stop, ruinCount, net,
  wagered, peak, maxDrawdown, finalBankroll, realisedEdge, riskOfRuin`, and `src/Simulator.cpp:531`
  fills `percentiles` from `percentileFan` (`:299`) over each shoe's final bankroll.
- The seam was left for exactly this and never implemented: `src/SimLabSurface.cpp:620-625` --
  "The one seam left for B4b. It is a declaration-only stub today", i.e.
  `simlab::fromResult(const SimResult&)`. `include/SimLabSurface.hpp:12` says the only place the
  shape changes is that function.
- What the Lab prices with instead: a two-card stub ladder, `src/SimLabSurface.cpp:533`
  (`else if (dealerCard == 11 || dealerCard >= 9)`) -- no shoe, no draws. That is the source of
  "+1,225 on a 1,000-chip run" (critiques.md:33).
- The Lab ADMITS it is demo data on screen: `src/SimLabSurface.cpp:126` -- "When B4b lands,
  fromResult() sets demo = false and this line loses the label".
- The real engine is complete and already runs a screen: `Simulator` (`include/Simulator.hpp:161-182`)
  offers `runAll()` (synchronous, the tests' path) and `start()/step()/pollProgress()/join()`
  (the chunked path, with `liveGamesForTest()` to prove one live engine at a time), driven by
  `SimConfig` (`include/Simulator.hpp:71` seeds `startingBankroll` from
  `Constants::GameConfig::STARTING_BANKROLL`).
- The Lab's aggregate already has the fields: `RunSummary` (`include/SimLabSurface.hpp:51-96`)
  carries `realisedEdge, riskOfRuin, expectedHandsToDouble, varianceBandLow/High, convergence[],
  band[], convergenceFront/Back, realTimeEstimateSeconds` -- the same headline numbers
  `SimResult` computes, so `fromResult()` is a mapping, not a redesign.
Prove it before writing: `grep -n "declaration-only stub" src/SimLabSurface.cpp`, `grep -n
"dealerCard == 11" src/SimLabSurface.cpp`, `grep -n "struct SimResult" include/Simulator.hpp`.

HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Read discipline (measured 2026-12-07 from 70 recorded rounds): the strongest single
  driver of a long round is how many files the round keeps opening -- files_opened
  correlates +0.80 with the round-time residual (median 146 opens per round, p90 260;
  coder input median 7.0M tokens, p90 13.4M). Cap yourself near 120 opens, then WRITE:
  reading is not progress, and the round that reads 260 files is the round that times out.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" -E "Bench|Slow" 2>&1 | tail -4 |
  grep -q "100% tests passed"`. Never count tests as the gate.
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable).
- APPEND, never INSERT: `SimResult`, `SimConfig`, `RunSummary`, `Row`, `Slot` keep their fields
  (append only); `AppMode`, `MenuOption`, `RoundState`, `Tab` keep theirs; the Lab's row/slot
  layout (`include/SimLabSurface.hpp:103-124`) is byte-identical -- E1b owns the plot and the
  labels, this item owns the SOURCE of the numbers.
- ONE ENGINE, ONE RNG: the Lab must call `Simulator` (never construct a second table loop);
  `Deck::shuffleWithSeed` via `SimConfig.seed`; seed PINNED in every gate; `liveGamesForTest()`
  proves exactly one live engine and that none persists after join().
- THE EDGE GATE IS THE POINT: E1b-1's operator-approved gate (100,000 hands, |realised edge| <=
  2.5%, pinned seed) becomes measurable only after this item. Print the measured edge and the
  wagered denominator (`SimResult::wagered`), and the hand count the run ACTUALLY settled.
- No window, no thread starvation: if the Lab runs chunked, `step()` advances one chunk per frame
  and the run is finite; a gate may use `runAll()` (the tests' synchronous path).
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `-ge 867` (measured at `3441873`). FLOOR, not the feature gate.

```step0
ORDER: 21
ITEM: E1d
TITLE: implement simlab::fromResult() and run Simulator -- delete the Lab's stub pricing ladder
GOAL: `simlab::fromResult(const SimResult&)` becomes a real mapping from the engine's result to
  `RunSummary`; the Lab's run calls `Simulator` (chunked on screen, `runAll()` in tests) with the
  Lab's own knobs mapped to `SimConfig`; the two-card stub ladder stops pricing hands; the on-screen
  "demo" label disappears because `demo` is now false by the data path, not by a string edit.
SCOPE:
  - src/SimLabSurface.cpp
  - include/SimLabSurface.hpp
  - src/Simulator.cpp
  - include/Simulator.hpp
  - tests/test_sim_lab_surface.cpp
  - tests/test_simulator.cpp
  - CMakeLists.txt
  - .summaries/0.8/RESULT_E1d.md
DO_NOT_TOUCH:
  - src/GameRenderer.cpp
  - src/InputHandler.cpp
  - src/Game.cpp
  - include/Game.hpp
  - include/nlohmann/json.hpp
  - src/StrategyTrainer.cpp
  - .summaries/0.4/CONTEXT.md
  - RESULT.md
  - any METRICS.jsonl
  - build/
TIMEOUT: 7800  # model leg-p90 x1.25 (70 recorded rounds; was 5400) -- large-medium: a mapping, a run path, a deletion, and two test files' fixtures
READ_BUDGET: include/Simulator.hpp WHOLE (2,763 tok) -- SimConfig, SimResult, the class surface.
  include/SimLabSurface.hpp WHOLE (3,400) -- RunSummary, Row, Slot, PlotFrame, the series
  functions. src/SimLabSurface.cpp BY RANGE ONLY (7,521 tok -- read these ranges, not the file):
  lines 1-40 (the stale header comment), lines 100-140 (the demo label), lines 500-660 (the stub
  ladder + the fromResult stub, ~6,400 B ~1,600 tok). src/Simulator.cpp BY RANGE ONLY (7,874):
  lines 290-340 (`percentileFan`), lines 480-560 (the shoe-end collection + the result fill),
  lines 590-640 (the snapshot reset). tests/test_sim_lab_surface.cpp BY RANGE ONLY (13,124 tok --
  NEVER open whole): the fixture rows it builds for RunSummary (locate with
  `grep -n "RunSummary\|realisedEdge\|demo" tests/test_sim_lab_surface.cpp`, read +/- 20 lines).
  tests/test_simulator.cpp BY RANGE ONLY (6,091): the seeded `runAll` cases (locate with
  `grep -n "runAll\|seed" tests/test_simulator.cpp`). tests/test_support.hpp WHOLE (3,050).
  include/Constants.hpp BY RANGE (4,181): lines 300-340 (STARTING_BANKROLL). CMakeLists.txt BY
  RANGE: lines 220-285. Estimated read 14,000 tok. NEVER open include/Game.hpp (18,845),
  include/nlohmann/json.hpp (~230,000), src/GameRenderer.cpp (29,725), src/InputHandler.cpp
  (27,820), .summaries/0.4/CONTEXT.md, any METRICS.jsonl.
FIRST_RED_TEST: tests/test_sim_lab_surface.cpp (extend, keep its cases green), tagged
  `SimLab:engine:`. Assert: (a) `fromResult()` maps a CONSTRUCTED `SimResult` field-by-field into
  `RunSummary` (net, wagered, hands, shoes, ruinCount, peak, maxDrawdown, realisedEdge,
  riskOfRuin, percentiles) -- print the mapping table; (b) a seeded `Simulator::runAll()` at
  100,000 hands has |realisedEdge| <= 2.5% (the operator's E1b-1 window) with the seed PINNED, and
  the report prints the measured edge, `wagered`, and the settled hand count; (c) the Lab's demo
  flag is FALSE on a real run, so the on-screen demo label is gone (assert the flag, not the
  string); (d) the stub ladder is gone from the pricing path -- the report prints
  `grep -n "dealerCard == 11" src/SimLabSurface.cpp` as EMPTY, and `liveGamesForTest()` is 1 during
  a run and 0 after join(); (e) ruin is REPORTED (`ruinCount`, the hand it died on) and never
  silently refills (E1b-2's operator call: stop, report, count, reset for the plot spike).
MILESTONES:
  - 1. The `SimLab:engine:` cases went RED first (the tag matches zero tests today) and are GREEN
    after, with the red transcript quoted.
  - 2. The stale file header (`src/SimLabSurface.cpp:8`) is corrected in the same commit -- the
    next reader must not be told `Simulator.hpp` is absent.
  - 3. One engine: the Lab constructs no table/deck loop of its own; the 0.5 simulator screen's
    behaviour is byte-identical (`git diff -- src/Simulator.cpp` shows additions only, and its
    tests stay green unedited).
  - 4. The Lab's plot series (`convergenceSeries`) is fed by the mapped data and the axis label
    E1b set ("Net (chips)") -- cross-check E1b's `CURVE-SOURCE:` line and quote it.
  - 5. POSTCHECK 1/2 grep src/SimLabSurface.cpp and include/SimLabSurface.hpp for tokens: do not
    write those tokens in comments there.
OPEN_DECISIONS: Record, do not invent. (D1) on-screen run mode: chunked (`start/step/join`, with
  the progress lines the 0.5 screen prints -- percentile band, time-to-double, hands/s) or the
  synchronous `runAll()` (simple, freezes the window on a long run); (D2) the stub ladder:
  DELETE, or keep `demoSummary()` as a test fixture (name the test that needs it --
  `tests/test_sim_lab_surface.cpp` builds RunSummary rows today); (D3) the Lab's knobs mapped to
  `SimConfig` (decks, starting bankroll, bet policy + argument, hands/shoes, seed): keep every
  knob the screen shows, and say what happens to a knob the engine has no equivalent for; (D4) the
  run's time estimate (`RunSummary::realTimeEstimateSeconds`): calibrate from measured `step()`
  throughput once per run, and print the calibration; (D5) does the Lab keep its own run history
  (`SimLabHistory`) across the engine swap, and does the history record the seed; (D6) the
  100,000-hand gate: keep the run time inside the leg (state the measured wall-clock of the gate
  run) -- if it exceeds 10 minutes, name the hand count you gated at and the seed, and flag it for
  the operator rather than silently shrinking his window; (D7) the "two front-ends" question: keep
  the 0.5 simulator screen AND the Lab (one engine, two UIs), or fold one into the other (a UI
  decision, not an engine one -- record both costs).

POSTCHECK:
  # RED TODAY: fromResult is a declaration-only stub
  - bash -c 'grep -q "declaration-only stub" src/SimLabSurface.cpp && exit 1; grep -q "SimResult" src/SimLabSurface.cpp && echo "the Lab maps a real SimResult"'
  # RED TODAY: the Lab prices hands with the two-card stub ladder
  - bash -c '! grep -q "dealerCard == 11" src/SimLabSurface.cpp && echo "the stub pricing ladder is gone"'
  # RED TODAY: the Lab never constructs the real engine
  - bash -c 'grep -q "Simulator" src/SimLabSurface.cpp && grep -q "runAll\\|->step()\\|.step()" src/SimLabSurface.cpp && echo "the Lab runs Simulator"'
  # RED TODAY: the stale header comment claims Simulator.hpp is absent
  - bash -c '! grep -q "no Simulator.hpp" src/SimLabSurface.cpp && echo "the file header tells the truth"'
  # RED TODAY: the tagged group does not exist
  - bash -c 'ctest --test-dir build -R "SimLab:engine:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the engine-mapping cases are GREEN, not merely registered"'
  # RED TODAY: RESULT.md carries no ENGINE-CONSOLIDATED: line
  - bash -c 'grep -q "^ENGINE-CONSOLIDATED:" RESULT.md && echo "the one-engine contract is on the record"'
  # FLOOR, NOT THE FEATURE GATE
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 867 at 3441873)"; test "$n" -ge 867'
DONE_WHEN: `simlab::fromResult()` maps a real `SimResult` field-by-field; the Lab runs
  `Simulator` (one live engine, proven with `liveGamesForTest()`); the stub ladder is deleted; the
  demo flag is false by data; the seeded 100,000-hand run's |edge| <= 2.5% with the seed printed;
  ruin is reported, never refilled; the stale header comment is corrected; the 0.5 simulator
  screen is untouched; suite >= floor. Write `.summaries/0.8/RESULT_E1d.md`; do NOT rewrite root
  RESULT.md.
COMMIT: feat(E1d): the Simulation Lab runs the real Simulator engine -- the stub ladder is gone
DRIVER: verify
```


---

OPERATOR DECISION (2026-12-07, ROUND 2) -- GROUP 6 is ANSWERED; the calls above are CLOSED.
- **Q19: yes** -- the Lab runs **chunked** (`Simulator::start()/step()/pollProgress()/join()`) with
  the progress lines the 0.5 simulator screen prints (percentile band, time-to-double, hands/s).
  A 100,000-hand synchronous run freezes the window, so `runAll()` stays the TESTS' path only.
  `step()` advances ONE chunk per frame; the gate may use `runAll()` headless.
- **Q20: yes** -- **delete the stub pricing path.** Keep `demoSummary()` ONLY as a fixture, and
  only if a named test needs it: `grep -n "demoSummary" tests/test_sim_lab_surface.cpp` and list
  the callers in the report. If a test needs a constructed `RunSummary`, build it from a
  constructed `SimResult` through `fromResult()` instead -- that is the better fixture, and it
  tests the mapping on the way.
  RUBRIC: one engine (`liveGamesForTest()` 1 during a run, 0 after join());
`grep -n "dealerCard == 11" src/SimLabSurface.cpp` EMPTY; the stale header comment at `:8`
corrected; the seeded 100,000-hand run's |edge| <= 2.5% with the seed, `wagered` and the settled
hand count printed; ruin REPORTED (`ruinCount`, the hand it died on) and never silently refilled;
the 0.5 simulator screen byte-identical (`src/Simulator.cpp` additions only, its tests green
unedited). If the 100,000-hand gate exceeds 10 minutes of wall clock, report the measured time and
the hand count you gated at -- do NOT quietly shrink the operator's window.

