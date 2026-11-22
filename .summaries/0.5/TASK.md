# TASK: B4b — Simulator module: N headless Games behind the BetPolicy seam, seeded, chunked, byte-identical profile (from the discarded prior attempt, with its 2 compile defects and 2 failing cases repaired)
## Files in scope
- `include/Simulator.hpp`
- `src/Simulator.cpp`
- `tests/test_simulator.cpp`
- `CMakeLists.txt`

All four WILL change — `scope_complete` fails a declared literal file the round never touches. `.summaries/0.5/RESULT.md` is the handoff artifact you write your report into; it is harness-allowed and needs no declaration. Nothing else in the repo is writable.

## Read first
~101k chars ≈ 25k tokens. Read NOTHING outside this list. Do not copy any file out of the repo to read it (a copy is billed as a second read of the same bytes). Read in the order given; the three preserved-attempt files are the highest-value input in the round.

Preserved prior attempt (outside the repo — read it, then write the repo files; do NOT drop these copies into the tree as-is, they carry the defects named below):
- `/home/william-ament/.cache/hetero_phase/halted/B4b-discarded-20261122-160057/untracked/Simulator.hpp` whole (187 L, 9.5k) — the header shape to reuse: `namespace sim`, `SimConfig`/`SimResult`/`StopReason`, forward-declared `class Game;`, out-of-line destructor
- `/home/william-ament/.cache/hetero_phase/halted/B4b-discarded-20261122-160057/untracked/Simulator.cpp` whole (427 L, 19.4k) — the run body; **it does not compile**: `settled` is undeclared at :245 and :271 (the function declares `settledNet` at :204 and never declares `settled`), and `percentileFan` at :143-149 calls `std::sort` on a **const** reference parameter
- `/home/william-ament/.cache/hetero_phase/halted/B4b-discarded-20261122-160057/untracked/test_simulator.cpp` whole (343 L, 15.2k) — the four named cases; **2 of 4 FAILED** last time (41/43 assertions). Start here; repair, do not re-derive.

Spec and rules:
- `.summaries/0.5/ideas/02-the-simulation-lab-monte-carlo.md` lines 55-105 — the idea's Headless test surface (the four cases) and Edge cases & gotchas (autosave amplification, inert achievements, shoe end, hands-vs-real-time)
- `.summaries/0.5/ideas/_rules.md` whole — rules 1, 3, 5, 6, 7 are law here (shoe = seed; one RNG seam; one persist gate; ephemeral results; pure helper)

The seam the module consumes:
- `include/BetPolicy.hpp` lines 36-140 — `BetPolicyId`, the clamp order (floor min → cap max → cap bankroll), the four policy constructors and their argument conventions
- `include/BasicStrategy.hpp` lines 1-25 — `getRecommendedAction(playerValue, dealerUpValue, hasAce, isPair, pairValue)`: the action advice the sim drives hands with

The engine seams (ranges only — `include/Game.hpp` is 66.8k whole):
- `include/Game.hpp` lines 152-235 — `Game(bool headless)`, `setDeck`, `startTestRound(int seats)`, `testPlayer()`, `deckSizeForTest()`, `roundStateForTest()`, `gameStateForTest()`, `shoeGenerationForTest()`, `startNewShoeWithSeedForTest`, `nextRoundForTest`, `setGameRulesForTest`
- `include/Game.hpp` lines 430-440 — `persistsProgress()` / `setPersistsProgress()`: the ONE gate
- `include/Game.hpp` lines 555-570 — `float deltaTime;` is public (reveal pacing reads the member, not the tick argument)
- `include/Game.hpp` lines 990-1015 — `confirmBet()`, `declineInsurance()`, `activeTrueCount()`
- `include/Deck.hpp` whole (3.4k) — `shuffleWithSeed`, `empty()`, `size()`, `reachedCutCard()`: the only RNG seam
- `src/Deck.cpp` lines 155-190 — `Deck::draw()` guards BOTH empty cases: why a long soak ends a shoe instead of crashing
- `src/Game.cpp` lines 1960-2050 — `activeMinBet()` + `confirmBet()`: the felt floor and the escrow, i.e. what a refused bet means for ruin
- `src/Game.cpp` lines 2102-2110 — `declineInsurance()` advances the insurance loop's player index
- `src/Game.cpp` lines 2178-2225 — `npcTakeTurn()`: the exact advice→action mapping (H/S/D/P/R with hit-fallback) the sim's hand driver copies
- `src/Game.cpp` lines 2275-2295 — `afterDraw()` sets `GameState::LastHand` the moment the cut card is reached: the shoe-end signal
- `src/Game.cpp` lines 2490-2540 — the shoe-end branch (`LastHand` → `GameOver`, shoe booked): what a booked shoe means
- `src/RoundEngine.cpp` lines 119-180 — how a hand advances PlayerTurn → DealerTurn → Cleanup, and why autoplay must stay OFF
- `include/Constants.hpp` lines 1-12 and 110-122 — `GameSpeed` and `GameTiming::isAutoPlaying`: leave `gameSpeed` at its `Normal` default (private member; autoplay would auto-bet and auto-advance the shoe and fight the module)
- `include/Constants.hpp` lines 205-260 — `NUM_DECKS`, `AUTO_SAVE_EVERY_HANDS = 5`, `MINIMUM_BET`, `MAXIMUM_BET`, `BASE_PLAYER_EDGE_PERCENT = -0.5`
- `include/Constants.hpp` lines 325-335 — `GameConfig::STARTING_BANKROLL`, `KELLY_FRACTION`
- `include/Player.hpp` lines 40-60 — the autosave counter and `saveWriteCount` (test-visible)
- `include/Player.hpp` lines 84-130 — `setBankroll`, `getBankroll`, `getAvailableBankroll`, `setPersistable`
- `include/Hand.hpp` lines 33-45 — `setBet(int)` / `getBet()`: how the policy's wager reaches the seat
- `tests/test_support.hpp` lines 60-125 — `make_card`, `seed_deck`, `settleRound`
- `tests/test_support.hpp` lines 145-200 — `IsolatedHome` + `profilePath()` for the byte-identical test
- `CMakeLists.txt` lines 80-95, 155-170, 265-290 — the three registration sites (production list, tests list, test-TU list)

NEVER open: `src/Game.cpp` whole (107k chars), `src/GameRenderer.cpp`, `include/Game.hpp` whole, `include/nlohmann/json.hpp`, `.summaries/0.4/IDEAS.md`, `.summaries/0.5/NEXT_STEPS.md`, `.summaries/0.5/CONTEXT.md`-class docs, `.summaries/0.4/CONTEXT.md`.

## Do exactly
1. **Write the failing test FIRST and confirm it is red.** Create `tests/test_simulator.cpp` from the preserved copy (its four `TEST_CASE`s, tags `[Simulator]`), and register **only the test TU** in the `Blackjack2Tests` list at `CMakeLists.txt` ~line 283, next to `tests/test_sim_lab_surface.cpp` — register the TEST before the production TU, so the first build names the missing header (the B6b precedent). Test ids to name in RESULT.md:
   - `"Simulator: a fixed seed reproduces the SimResult bit for bit"` `[Simulator]`
   - `"Simulator: flat betting over a seeded run converges to the theoretical edge within the stated band"` `[Simulator][Convergence]`
   - `"Simulator: ruin, stop conditions and the three policy boundaries"` `[Simulator][Stop]`
   - `"Simulator: a run leaves the saved profile byte-identical"` `[Simulator][Persists]`

   Run `cmake --build build -j4 2>&1 | tail -20` and confirm RED: the compiler must fail on `Simulator.hpp: No such file or directory`. Paste that red output into RESULT.md **before** writing any module code.
2. **Write `include/Simulator.hpp`** in `namespace sim` (top level; do NOT reuse `simlab` — that header is out of scope). Reuse the preserved header's shape verbatim: `SimConfig` (seed, hands, shoes, decks, startingBankroll, `BetPolicyId`, policyArgument, sampleStride, chunkHands, handsPerHour), `SimResult` (seed, hands, shoes, games, stop, ruinCount, net, wagered, peak, maxDrawdown, finalBankroll, realisedEdge, riskOfRuin, convergence, percentiles, betDistribution, sampleStride, chunkHands, handsPerHour, realTimeEstimateSeconds), `StopReason{Hands,Shoes,Ruin,Exhausted}`, `kPercentilePercentages{5,25,50,75,95}`, `kChunkHands = 250`, `kHandsPerHour = 60`, `kShoeSeedStride = 1000003ULL`, and `class Simulator` holding `std::vector<std::unique_ptr<Game>>` (**`Game` is non-movable** — a vector of `Game` will not compile). Forward-declare `class Game;`; the destructor is out-of-line in the .cpp.
   **The header must not contain the substring `SFML` anywhere, not even in a comment** — postcheck 3 greps the whole file and fails on a hit. Write "no window type, no graphics-library type". It must not `#include "Game.hpp"` (that header pulls the graphics library in); `Constants.hpp` and `BetPolicy.hpp` are fine.
3. **Write `src/Simulator.cpp`** (it compiles into `Blackjack2`, which is **C++17** — no designated initializers, no C++20-only syntax; only the test target is C++20). Add it to **BOTH** source lists in `CMakeLists.txt`. Repair the two known compile defects from the preserved copy:
   - declare the per-chunk hand counter (`std::size_t settled = 0;` at the top of `runChunk`) — the preserved file uses `settled` at :245 and :271 and never declares it;
   - make `percentileFan` take its values **by value** (`std::vector<long long> values`) so `std::sort` sorts a copy — the preserved signature is a const reference.
4. **Drive hands with basic strategy, not always-stand.** Per hand: `nextRoundForTest()` → price with `policy_->betFor(game.activeTrueCount(), seat.getAvailableBankroll(), Constants::MINIMUM_BET, Constants::MAXIMUM_BET)` → `seat.hands[0].setBet(wager)` → `confirmBet()`; then a bounded loop (cap ~40) that answers `RoundState::OfferInsurance` with `declineInsurance()` and, on `RoundState::PlayerTurn`, maps `BasicStrategy::getRecommendedAction(hand.getValue(), dealer.getDealerUpCard().getBlackjackValue(), hand.isSoft(), pair?, pairValue)` onto `hit()/stand()/doubleDown()/split()/surrender()` with a hit fallback, exactly the `npcTakeTurn` mapping at `src/Game.cpp:2178-2225`; then settle with `game.deltaTime = 100.0f` and a bounded `advanceTurnState(100.0f)` loop while the state is PlayerTurn/DealerTurn. **Always-stand is what made the last convergence case fail**: it prices the run at a house edge far from `BASE_PLAYER_EDGE_PERCENT`, so the stated band was unreachable.
5. **Seed, and print it.** Every run takes a seed; each shoe's seed is `config.seed ^ (shoeIndex * kShoeSeedStride)`, applied through `Game::startNewShoeWithSeedForTest` → `Deck::shuffleWithSeed`. Print the seed with the result via `Logger::info()` (ASCII only). `src/Simulator.cpp` must contain **no** `std::mt19937`, `std::random_device` or `std::shuffle` — postcheck 4 greps for them.
6. **`setPersistsProgress(false)` is the whole gate**, set on each `Game(true)` immediately after construction, before anything runs, so the write, history and achievement paths are off together. No tighter autosave cadence, no per-path `if`, no `setPersistable(false)` as the gate (it is a sibling, not a substitute).
7. **One headless Game per shoe, sequentially; a shoe end is a STOP CONDITION of the shoe, not of the run.** Detect it from `gameStateForTest() == GameState::LastHand` (or a `shoeGenerationForTest()` change), book the shoe (bankroll, percentile input, `++shoes`), retire the engine, and continue with the next derived seed until a run stop condition (hands / shoes / ruin) fires. **Never deal past the cut card**: the empty-deck path (`Game::handleEmptyDeck` → `Deck::reshuffleWithRemaining`) reshuffles from an OS seed and destroys reproducibility.
8. **Ruin**: at the top of a hand, `seat.getBankroll() < Constants::MINIMUM_BET` → `++ruinCount`, `stop = StopReason::Ruin`, end the run. A `confirmBet()` that leaves `hands[0].getBet() != wager` is the same condition (the table refused the stake).
9. **Sample the convergence series every `sampleStride` hands** and **compute the percentile array** of the final bankroll across booked shoes (fixed set `{5,25,50,75,95}`, linear interpolation so one shoe answers every percentile). `peak` = running peak starting at `startingBankroll`; `maxDrawdown` = its largest deficit. `realisedEdge = 100*net/wagered`; `realTimeEstimateSeconds = 3600*hands/handsPerHour`.
10. **One worker thread, sequential, chunked so the UI can poll.** Synchronous `runAll()` (what the tests use — no timing flake) plus `start()` (spawns the ONE `std::thread` running the same chunk loop), `step()` (one chunk on the calling thread), `pollProgress()` (snapshot of live counters), `join()`. `std::thread` is new to this repo; it links on GCC 13.3 without a `Threads::Threads` target — if the link genuinely fails, add `find_package(Threads REQUIRED)` + `Threads::Threads` to `CMakeLists.txt` (in scope) and say so in RESULT.md. **No parallel version, no per-instance concurrency.**
11. **Fix the two failing cases by deciding which side is wrong, in writing.** For the convergence case: the sampling SD of the realised edge at 20,000 hands staked at `Flat(10)` is ≈0.8 pp, so the preserved ±0.6 pp band around `BASE_PLAYER_EDGE_PERCENT` is a coin flip. State the band as **±1.5 pp around `Constants::BASE_PLAYER_EDGE_PERCENT`** with seed `0xB4B00001ULL`, 20,000 hands, `Flat(10)`; MEASURE the realised edge, print it, and record the measured value. If the measurement falls outside, widen to the smallest 0.5-pp multiple that contains it and record why. For the ruin/stop case: assert the module's documented semantics (immediate ruin at bankroll 5 → `ruinCount == 1`, `stop == Ruin`, `hands == 0`, `finalBankroll == 5`). **Never delete an assertion** — replace it with one that asserts the documented behaviour, and record the decision in RESULT.md.
12. **Re-run the full suite**: `cmake --build build -j4 && ctest --test-dir build --output-on-failure`, then `ctest --test-dir build -N | tail -1` (baseline **608** at `6ba1e28`; never finish below the count you started). Prove the header compiles from scratch: `cmake -B /tmp/bj_sim_clean -S . && cmake --build /tmp/bj_sim_clean -j4` (an incremental build hides a non-compiling header). Record every number in RESULT.md; run no `hetero_*` command.

## Acceptance
- The four named cases went **red first** (the compiler names the missing header) and are green; the ids are recorded in RESULT.md.
- A fixed seed reproduces a `SimResult` bit for bit, and the seed is printed with the result.
- The convergence band is **stated** (±1.5 pp around `BASE_PLAYER_EDGE_PERCENT`, seed `0xB4B00001ULL`, 20,000 hands, `Flat(10)`) and passes with the seed fixed — deterministic, not flaky; the measured realised edge is recorded.
- Ruin detection, all three stop conditions and the three policy boundaries (never below `MINIMUM_BET`, never above `MAXIMUM_BET`, never above bankroll) are asserted by name.
- A simulated run leaves the saved profile **byte-identical**, with the non-vacuity phases present (a persisting session writes before, the sim writes nothing, the gate is reversible so the next ordinary session writes again).
- `setPersistsProgress(false)` is the only gate; a shoe end is a stop condition; the convergence series is sampled every `k` hands and the percentile array is computed; one worker thread, sequential, chunked; hands AND the real-time estimate are reported.
- `include/Simulator.hpp` contains no `SFML` substring; `src/Simulator.cpp` contains no `std::mt19937` / `std::random_device` / `std::shuffle`.
- `src/Simulator.cpp` is registered in **both** source lists and `tests/test_simulator.cpp` in the test list of `CMakeLists.txt`.
- The build is **green** (the last attempt's postchecks read green over a red build — that is the failure this round must not repeat), the four `[Simulator]` cases pass under `ctest`, and the suite is green at **≥ 608**, clean configure into a fresh directory exits 0, developer profile md5 unmoved, tree clean.
- RESULT.md records the three open decisions: the stated convergence band + the seed that pins it, the chunk size for progress polling (250 hands), and the real-time estimate's assumption (60 hands/hour at a live table, stated as an estimate, never the sim's wall clock).

## Guardrails
- **No second RNG engine, no parallel game engine.** Every shuffle goes through `Deck::shuffleWithSeed` (rule 3); point the existing headless `Game(true)` at the question.
- **Rule 5**: one predicate gates the run; the byte-identical-profile test ships with it.
- **Rule 6**: results are ephemeral — no schema change, no `simulations` array, no profile field.
- **Sequential only.** The 0.3 per-instance concurrency spec is not this round.
- Register the test TU explicitly: the suite is an explicit source list, not a glob; an unregistered TU looks like coverage and is nothing.
- Tests run under process-scope HOME isolation; **never add a per-test HOME guard**.
- Every string that could reach `sf::Text` (the seed line, the real-time line) is ASCII (U13).
- No `AppMode` / `Tab` / `MenuOption` change — B4c shipped the Lab mode; append, never insert, and that is not this round.
- `src/Simulator.cpp` is C++17-clean (it builds into `Blackjack2`, which stays on C++17).
- No mutating git (`status`/`diff`/`log` only). Never write `TASK.md`. Never run a harness command; the DONE_WHEN proof is **recorded** in RESULT.md.
- Read budget is binding: a file listed as "never open" is not opened; whole-file reads outside the declared scope stay under 25,000 tokens.
- Do not "while I'm here" anything: no B4c rewiring, no B5/B6 work, no Part A item, no edit to `PHASE_B4.md` (its B4a postcheck asserts the absence of this item's deliverable — that is the operator's manifest decision, trap 31, not yours).

## Do NOT touch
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
- include/SimLabSurface.hpp
- src/SimLabSurface.cpp
- tests/test_sim_lab_surface.cpp
- include/Game.hpp
- src/Game.cpp
- main.cpp

## Carry over
- `simlab::fromResult(const SimResult&)` stays a commented stub at `src/SimLabSurface.cpp:421-429`; filling it and pointing `Game::advanceSimulationLab` at the real run is a **later** round — `SimLabSurface.*` and `Game.*` are out of scope here, so the Lab keeps running on `simlab::demoSummary` and prints `DEMO (run engine B4b pending)`.
- Suite count at round start: **608** at `6ba1e28` (the manifest's 508 floor is stale-low; the brief's 533 is stale too).
- Launch this item with `--item-timeout >= 16200`: at the launcher's hard-coded 12600 the gate has **zero** slack (5400+5400+900+900), which is how a round dies with no measurement (trap 26). TIMEOUT stays 5400 — raising it raises the required wall.
- `PHASE_B4.md:64` (B4a's postcheck `! test -f include/Simulator.hpp`) goes RED the moment this item lands — trap 31, an open manifest decision for the operator; do not edit the phase file.
- Record in RESULT.md: the convergence band + pinning seed + measured realised edge, the chunk size, the hands-per-hour assumption, and the wall time of the 20,000-hand convergence test (keep it under ~10 s so the suite stays near 12 s serial).
- `Game` is non-movable and `Game(true)` builds no replay/HUD; the Simulator owns its own `unique_ptr<Game>` set and must never reach into `Game`'s Lab members.
