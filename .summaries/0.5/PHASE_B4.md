# PHASE B4 — `IDEAS.md` #2: The Simulation Lab, Monte Carlo (L)

Source section: `.summaries/0.5/NEXT_STEPS.md:584-640` (range-read; 16.5k whole). Shared
rules: `PHASE_B.md`.

**Three rounds.** B4a is the `BetPolicy` extraction and **nothing else** — the source is
explicit: *"First commit is the extraction, not the simulation… It lands in this round, as
its own commit, before any simulation code exists."* B4b is the `Simulator` module. B4c is
the surface.

⚠ **The extraction is the shared piece the postponed #5 and #9 want.** Do not do it early
"to be useful" in another round — that is scope creep with a nice name. It lands here.

**Threading: start simple.** One worker thread, N games sequentially, chunked so the UI can
poll. The 0.3 per-instance concurrency spec describes the parallel version — **do not start
there.** Sequential is fast enough for 50k hands and removes every shared-state question.

**The gotcha that decides the design:** the autosave is gated to `AUTO_SAVE_EVERY_HANDS = 5`,
so a 50,000-hand run writes the profile **10,000 times**. The structural answer is
`setPersistsProgress(false)` — which gates the write, history **and** achievement paths
together — **not** a tighter cadence, and **not** a per-path conditional. A per-path
conditional is exactly how this goes wrong.

```step0
ORDER: 1
ITEM: B4a
TITLE: BetPolicy -- the extraction, and nothing else
GOAL: Add include/BetPolicy.hpp / src/BetPolicy.cpp: an interface with betFor(trueCount, bankroll, min, max), shipping Flat, Kelly(fraction), RekoRamp and BasicStrategyNoCount, extracted from the logic already scattered in BettingHandler and BasicStrategy::calculateKellyBet / calculateRekoBet. Strategy policy is SEPARATE (BasicOnly vs CountAwareDeviations) so the cost of playing basic while betting like a counter can be measured. Point the existing call sites at the seam. Write NO simulation code.
SCOPE:
  - include/BetPolicy.hpp
  - src/BetPolicy.cpp
  - tests/test_bet_policy.cpp
  - include/BettingHandler.hpp
  - src/BettingHandler.cpp
  - include/BasicStrategy.hpp
  - src/BasicStrategy.cpp
  - CMakeLists.txt
DO_NOT_TOUCH:
  - src/Game.cpp
  - src/HandEvaluator.cpp
  - src/Deck.cpp
  - include/Deck.hpp
  - src/GameRenderer.cpp
  - include/Serialization.hpp
  - src/PlayerProfile.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.4/first_handoff.md
  - .summaries/0.4/LEDGER.md
TIMEOUT: 4200  # per-agent leg; medium round
READ_BUDGET: include/BettingHandler.hpp whole (1,656) and src/BettingHandler.cpp whole (1,541) -- small, and they are the extraction source. include/BasicStrategy.hpp whole (2,682): calculateKellyBet :22, calculateRekoBet :39, estimateEdgePercent :53. src/BasicStrategy.cpp by range: grep -n 'calculateKellyBet|calculateRekoBet' then +/-30. include/Constants.hpp by range: grep -n 'MINIMUM_BET|MAXIMUM_BET' then +/-10. NEVER open src/Game.cpp (19.9k), src/GameRenderer.cpp (21.2k), include/nlohmann/json.hpp (225k), IDEAS.md whole. Target: <=10k tokens read.
FIRST_RED_TEST: tests/test_bet_policy.cpp, red first: each policy returns a hand-computed bet for a hand-computed (trueCount, bankroll, min, max); the policy boundaries are asserted -- never below MINIMUM_BET, never above MAXIMUM_BET, never above bankroll; and the EXISTING behaviour is unchanged: the extracted policies reproduce what BettingHandler and BasicStrategy produced before the extraction, asserted against the same inputs (this is an extraction, so the numbers must not move).
MILESTONES:
  - 1. The test is red and names the missing header.
  - 2. Flat, Kelly(fraction), RekoRamp, BasicStrategyNoCount all return exact bets.
  - 3. The three boundary rules are asserted by name.
  - 4. Strategy policy is a SEPARATE axis: BasicOnly vs CountAwareDeviations.
  - 5. The existing call sites route through the seam; no duplicated betting logic is left behind.
  - 6. NO Simulator, no SimResult, no threading -- this commit contains zero simulation code.
OPEN_DECISIONS: Record in RESULT.md: the policy identity list (so #5 and #9 can extend it without inventing names) and the exact clamp order (min, max, bankroll) -- the order changes the answer at the boundaries.
POSTCHECK:
  - bash -c 'test -f include/BetPolicy.hpp && test -f src/BetPolicy.cpp && grep -q BetPolicy CMakeLists.txt && grep -q test_bet_policy CMakeLists.txt && echo "policy module and test registered"'
  - bash -c 'grep -q tests/test_bet_policy CMakeLists.txt && echo "the policy test is registered in CMakeLists.txt"'
  - bash -c '! git cat-file -e b524124:include/Simulator.hpp 2>/dev/null && ! git cat-file -e b524124:src/Simulator.cpp 2>/dev/null && echo "no simulation code in the extraction commit b524124 (the source demands this)"'
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 508 at df2959d)"; test "$n" -ge 508'
DONE_WHEN: The test went red first and is green; all four policies price exactly; the three boundary rules are asserted; strategy policy is a separate axis; the old call sites route through the seam with no duplicated logic left; the extraction reproduces the pre-extraction numbers; NO simulation code exists in the commit; the suite is green at or above 508. Record the proof in RESULT.md -- run no harness command.
COMMIT: refactor(B4a): BetPolicy seam -- Flat/Kelly/RekoRamp/BasicStrategyNoCount extracted, separate strategy axis, no simulation code
DRIVER: verify
```

```step0
ORDER: 2
ITEM: B4b
TITLE: Simulator -- N headless Games, deterministic, no SFML types at all
GOAL: Add include/Simulator.hpp / src/Simulator.cpp: owns N headless Games, a BetPolicy, and an aggregate SimResult (hands, shoes, net, realised edge, peak, max drawdown, ruin count, percentile array, convergence series sampled every k hands). One worker thread, N games sequentially, chunked so the UI can poll. No SFML types at all, so it links into the test binary trivially.
SCOPE:
  - include/Simulator.hpp
  - src/Simulator.cpp
  - tests/test_simulator.cpp
  - CMakeLists.txt
DO_NOT_TOUCH:
  - include/BetPolicy.hpp
  - src/BetPolicy.cpp
  - tests/test_bet_policy.cpp
  - src/Deck.cpp
  - include/Deck.hpp
  - src/GameRenderer.cpp
  - include/Serialization.hpp
  - src/PlayerProfile.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.4/first_handoff.md
  - .summaries/0.4/LEDGER.md
TIMEOUT: 5400  # per-agent leg; large round
READ_BUDGET: include/BetPolicy.hpp whole (the seam B4a shipped -- it is the input). include/Deck.hpp whole (3,449) and src/Deck.cpp whole (6,310) for the shuffleWithSeed seam and the empty-shoe guards. include/Game.hpp by range ONLY (12.4k): grep -n 'setPersistsProgress|startNewShoe|class Game' then +/-25. include/GameRecord.hpp by range for the aggregate fields. include/Constants.hpp by range: grep -n 'AUTO_SAVE_EVERY_HANDS|MINIMUM_BET|MAXIMUM_BET' then +/-10. NEVER open src/Game.cpp (19.9k), src/GameRenderer.cpp (21.2k), include/nlohmann/json.hpp (225k), IDEAS.md whole. Target: <=15k tokens read.
FIRST_RED_TEST: tests/test_simulator.cpp, red first, four named cases: (1) a fixed seed reproduces a SimResult EXACTLY, bit for bit; (2) flat betting over a large run converges to the theoretical edge within a stated, generous band, with the seed FIXED so it is deterministic and not flaky; (3) ruin detection, stop conditions and the policy boundaries (never below MINIMUM_BET, never above MAXIMUM_BET, never above bankroll); (4) a simulated run leaves the saved profile BYTE-IDENTICAL.
MILESTONES:
  - 1. The four cases are red and name the missing header.
  - 2. Every run takes a seed AND PRINTS it, through Deck::shuffleWithSeed -- a second RNG means the Lab measures a shoe the game cannot produce.
  - 3. setPersistsProgress(false) is the gate for the whole run -- write, history AND achievement paths together. NOT a tighter cadence, NOT a per-path conditional.
  - 4. A shoe end is a STOP CONDITION, not an error (Deck::draw() guards both empty cases, so a long soak ends the shoe instead of crashing).
  - 5. The convergence series is sampled every k hands and the percentile array is computed.
  - 6. One worker thread, sequential games, chunked so progress is pollable. No parallel version.
  - 7. The result reports hands AND an estimated real-time equivalent -- a sim that never pauses plays faster than a human.
OPEN_DECISIONS: Record in RESULT.md: the stated convergence band and the seed that pins it; the chunk size for progress polling; the real-time estimate's assumptions (hands per hour).
POSTCHECK:
  - bash -c 'test -f include/Simulator.hpp && test -f src/Simulator.cpp && grep -q Simulator CMakeLists.txt && grep -q test_simulator CMakeLists.txt && echo "module and test registered"'
  - bash -c 'grep -q tests/test_simulator CMakeLists.txt && echo "the sim test is registered in CMakeLists.txt"'
  - bash -c 'test -f include/Simulator.hpp && ! grep -rn "SFML" include/Simulator.hpp && echo "no SFML types in the header"'
  - bash -c 'test -f src/Simulator.cpp && ! grep -rnE "std::mt19937|std::random_device|std::shuffle" src/Simulator.cpp && echo "no second RNG engine: every shuffle goes through the app seam"'
  - bash -c 'ctest --test-dir build -R "^Simulator:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the named Simulator cases are GREEN, not merely registered (Bench+Slow excluded: the 1M observation ~27 min and the 100k convergence ~96s run in special testing, not the gate)"'
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 508 at df2959d)"; test "$n" -ge 508'
DONE_WHEN: The four named cases went red first and are green; the seed is printed and the result is bit-for-bit reproducible; the convergence band is stated and passes with a fixed seed; ruin, stop conditions and the three policy boundaries are asserted; the profile is byte-identical after a run; setPersistsProgress(false) is the only gate; a shoe end is a stop condition; no SFML in the header and no second RNG engine; the suite is green at or above 508. Record the proof in RESULT.md -- run no harness command.
COMMIT: feat(B4b): Simulator module -- N headless Games behind the BetPolicy seam, seeded and printed, byte-identical profile
DRIVER: verify
```

```step0
ORDER: 3
ITEM: B4c
TITLE: The Lab surface -- convergence plot, results screen, the A9 mode answer
GOAL: Put the Lab on screen: run setup (rules + spread + hand count), progress poll, and a results screen with the convergence plot, realised edge, risk of ruin, expected time to double and the variance band. Answer A9 decision #5 in RESULT.md first. Ship the on-screen check. Mark IDEAS.md #2 Built in place.
SCOPE:
  - src/GameRenderer.cpp
  - include/ChartPrimitives.hpp
  - include/StatsDashboard.hpp
  - src/StatsDashboard.cpp
  - include/Game.hpp
  - src/Game.cpp
  - tools/visual_check/check_simulation_lab.py
  - tests/test_sim_lab_surface.cpp
  - CMakeLists.txt
  - .summaries/0.4/IDEAS.md
  - .summaries/0.5/NEXT_STEPS.md
DO_NOT_TOUCH:
  - include/Simulator.hpp
  - src/Simulator.cpp
  - tests/test_simulator.cpp
  - include/BetPolicy.hpp
  - src/BetPolicy.cpp
  - src/Deck.cpp
  - include/Serialization.hpp
  - src/PlayerProfile.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.4/first_handoff.md
  - .summaries/0.4/LEDGER.md
TIMEOUT: 4200  # per-agent leg; medium round
READ_BUDGET: include/ChartPrimitives.hpp whole (small -- frame, range, scaleY, polyline, drawdownBands, bucketExtremes; note runningPeaks does NOT exist, per the A8a audit). include/StatsDashboard.hpp whole (small). src/StatsDashboard.cpp by range (6.9k). src/GameRenderer.cpp by range ONLY (21.2k): grep -n 'Simulation|drawChart' then +/-25. include/Game.hpp by range ONLY (12.4k): grep -n 'enum class AppMode' then +/-30. Strike NEXT_STEPS.md B4 by range 584-640. Mark IDEAS.md #2 by range. NEVER open GameRenderer.cpp whole, IDEAS.md whole (33.7k), NEXT_STEPS.md whole (16.5k), include/nlohmann/json.hpp. Target: <=15k tokens read.
FIRST_RED_TEST: tests/test_sim_lab_surface.cpp, red first: the results screen's rows come from SimResult's own data (one source of truth for draw and test); the seed is displayed with the result so a run can be re-run or argued about; the hands count and the real-time estimate are both displayed; every new string passes isSfmlSafeAscii.
MILESTONES:
  - 1. The surface test is red.
  - 2. Answer A9 #5 in RESULT.md: a mode (AppMode::Simulation) or a dashboard panel -- the source leans mode, matching the project's rule. Also: main menu, or behind the dashboard as "advanced"?
  - 3. Append, never insert: AppMode and Tab numeric order drive dispatch and label tables.
  - 4. The convergence plot uses ChartPrimitives on the world-units basis (A3's rule) -- never window pixels.
  - 5. The seed is printed next to the result on screen.
  - 6. Results are ephemeral by default: NO simulations array on the profile.
  - 7. The on-screen check resolves rows BY NAME from --print-layout, runs on :97, at a size other than 1600x900.
OPEN_DECISIONS: ANSWERED by the operator (2026-11-20): A9 #5 = a MODE, not a dashboard panel -- the project's rule is that a thing with its own state machine owns a mode, and the Lab has one (setup, run, progress, results). Record the answer in RESULT.md with that reason; do NOT re-open it. Menu placement: APPEND the row, never insert -- AppMode and Tab numeric order drive dispatch and the label table. Do NOT answer #12 (deferred with the postponed #10).
POSTCHECK:
  - bash -c 'test -f tools/visual_check/check_simulation_lab.py && echo "the on-screen check ships with the feature"'
  - bash -c '! grep -rn "simulations" include/Serialization.hpp && echo "no simulations array reached the schema (results are ephemeral by default)"'
  - bash -c 'grep -rni "seed" src/GameRenderer.cpp | grep -qi "sim" && echo "the seed is displayed with the result"'
  - bash -c 'grep -n "Built" .summaries/0.4/IDEAS.md | grep -qi "simulation" && echo "IDEAS.md marks #2 Built"'
  - bash -c 'grep -q "Simulation" include/Game.hpp && echo "A9 #5 honoured (operator answer: a MODE): AppMode carries the Lab, it is not a dashboard panel"'
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 508 at df2959d)"; test "$n" -ge 508'
DONE_WHEN: The surface test went red first and is green; the results screen renders from SimResult's data; the seed, hands count and real-time estimate are displayed; the plot uses ChartPrimitives in world units; no schema array was added; the on-screen check runs on :97 resolving rows by name at a size other than 1600x900; the suite is green at or above 508, clean at -j4/-j8, 10x soak clean, profile md5 unmoved, clean configure into a fresh directory exits 0; the A9 #5 answer is recorded; IDEAS.md marks #2 Built. Record the proof in RESULT.md -- run no harness command.
COMMIT: feat(B4c): Simulation Lab surface -- convergence plot from SimResult, seed printed with the result, IDEAS.md #2 Built
DRIVER: verify
```

**Deliberately not built in B4:** the parallel version (the 0.3 per-instance concurrency
spec, later); "save this run" (a `simulations` array, and probably unnecessary); the
bet-spread designer (#5, postponed -- B4a's seam is what it will want).