# TASK: B4a — extract the BetPolicy seam (Flat / Kelly / RekoRamp / BasicStrategyNoCount + a separate strategy axis) and point the existing call sites at it; write NO simulation code

## Files in scope
- `include/BetPolicy.hpp` (new)
- `src/BetPolicy.cpp` (new)
- `tests/test_bet_policy.cpp` (new)
- `include/BettingHandler.hpp`
- `src/BettingHandler.cpp`
- `include/BasicStrategy.hpp`
- `src/BasicStrategy.cpp`
- `CMakeLists.txt`
- `.summaries/0.5/RESULT.md` (the round's report; harness bookkeeping, not code)

Everything else is off-limits. All eight code files above WILL be changed (the three new ones by creation, the other five by routing through the seam) — `scope_complete` fails a declared literal file the round never touches.

## Read first
- `include/BettingHandler.hpp` lines 1-28 (whole) — the seam's wiring point; `calculateOptimalBet`'s signature is called by `src/Game.cpp:1578`, which is untouchable, so it must survive unchanged
- `src/BettingHandler.cpp` lines 1-30 (whole) — the current dispatch: Reko → `calculateRekoBet(tc, minBet, minBet, maxBet)`, Hi-Lo → `calculateKellyBet`
- `include/BasicStrategy.hpp` lines 1-55 (whole) — `CountingStyle`, `calculateKellyBet` :22, `calculateRekoBet` :39, `estimateEdgePercent` :53
- `src/BasicStrategy.cpp` lines 160-281 — the exact bodies being extracted: `calculateKellyBet` :166, `calculateRekoBet` :227, `computeTrueCount` :265, `estimateEdgePercent` :273
- `include/Constants.hpp` lines 228-258 — `MINIMUM_BET = 10`, `MAXIMUM_BET = 1000`, `BLACKJACK_VARIANCE = 1.37f`, the edge calibration
- `include/Constants.hpp` lines 325-335 — `GameConfig::KELLY_FRACTION = 0.33f` (the fraction the live call sites pass)
- `tests/test_betting_handler.cpp` lines 1-83 (whole) — the pre-existing equality lock: handler output == `BasicStrategy` output; these must stay green untouched
- `tests/test_reko_counting.cpp` lines 30-70 — the Reko unit/clamp numbers that must not move
- `tests/test_game.cpp` lines 12-47 — the Kelly threshold / scaling / cap numbers that must not move
- `tests/test_player.cpp` lines 211-235 — `determineRoundBet` equality against `calculateKellyBet` (bankroll 10000, min 10, max 1000)
- `src/Player.cpp` lines 215-225 — call site (READ ONLY, out of scope): `determineRoundBet` → `calculateKellyBet`
- `src/ReplayView.cpp` lines 408-425 — call site (READ ONLY, out of scope): the Kelly overlay
- `src/RoundEngine.cpp` lines 38-50 — call site (READ ONLY, out of scope): auto-play betting
- `src/InputHandler.cpp` lines 1094-1102 — call site (READ ONLY, out of scope): the Left-arrow auto-Kelly binding
- `CMakeLists.txt` lines 80-100 — the app's `target_sources` list (add `src/BetPolicy.cpp` beside `src/BettingHandler.cpp` :85)
- `CMakeLists.txt` lines 141-150 — the test binary's source list (add `src/BetPolicy.cpp` beside `src/BettingHandler.cpp` :145)
- `CMakeLists.txt` lines 230-245 — where `tests/test_*.cpp` entries end (add `tests/test_bet_policy.cpp`)
- `.summaries/0.5/ideas/02-the-simulation-lab-monte-carlo.md` lines 38-50 — the seam's required shape (`betFor(trueCount, bankroll, min, max)`, the four policies, the separate strategy axis) and lines 67-74 (the boundary rules)
- `.summaries/0.5/ideas/_rules.md` lines 11-36 and 48-72 — rules 1-3 (seed seam, no second RNG), rule 5 (non-persisting predicate), rule 7 (pure helper, no window, no `Game&`)
- `.summaries/0.5/context_concise.md` lines 196-291 — the rules every change inherits + the conventions to preserve
- `.summaries/0.5/context_concise.md` lines 291-370 — the environment traps and the build/test recipes

Do NOT open `src/Game.cpp`, `src/GameRenderer.cpp`, `include/nlohmann/json.hpp`, `.summaries/0.4/IDEAS.md`, `.summaries/0.4/CONTEXT.md`, `.summaries/0.5/NEXT_STEPS.md`, `.summaries/0.5/LEDGER.md`. Measured state at dispatch: HEAD `97f3f02`, suite **536/536** (`ctest --test-dir build -N | tail -1` → `Total Tests: 536`), tree clean except the pre-dirty `.summaries/0.5/LEDGER.md`.

## Do exactly
1. **Write the failing test FIRST and confirm it is red.** Create `tests/test_bet_policy.cpp` (Catch2, `#include <catch2/catch_all.hpp>` + `#include "BetPolicy.hpp"`, tags `[Betting][Policy]`) with these named cases, register it in `CMakeLists.txt` (test source list) and add `src/BetPolicy.cpp` to both targets, then `cmake --build build -j8` and **capture the red output**: the build must fail naming the missing `BetPolicy.hpp`. Test ids to write:
   - `BetPolicy: Flat prices a fixed stake at every true count`
   - `BetPolicy: Kelly(fraction) prices the exact hand-computed bet`
   - `BetPolicy: RekoRamp prices the exact unit ramp`
   - `BetPolicy: BasicStrategyNoCount ignores the count and bets the floor`
   - `BetPolicy boundary: never below MINIMUM_BET`
   - `BetPolicy boundary: never above MAXIMUM_BET`
   - `BetPolicy boundary: never above bankroll`
   - `BetPolicy: the strategy axis (BasicOnly vs CountAwareDeviations) changes no bet`
   - `BetPolicy extraction: the seam reproduces BettingHandler's and BasicStrategy's pre-extraction numbers`
   Prove non-vacuity at the end: break one clamp in `src/BetPolicy.cpp`, watch the boundary test go red, restore it.
2. **Create `include/BetPolicy.hpp`** — pure: no SFML type, no `Game&`, no `Deck&`, no RNG, no filesystem. Contents:
   - `enum class BetPolicyId { Flat, Kelly, RekoRamp, BasicStrategyNoCount };` (append-only: new policies are appended, never inserted) + `const char* betPolicyName(BetPolicyId);`
   - `class BetPolicy { public: virtual ~BetPolicy() = default; virtual int betFor(float trueCount, int bankroll, int minBet, int maxBet) const = 0; virtual BetPolicyId id() const = 0; };`
   - `class Flat : public BetPolicy` — `explicit Flat(int stake = 0)`; `stake <= 0` means "the table minimum"; returns the stake clamped, count ignored.
   - `class Kelly : public BetPolicy` — `explicit Kelly(float fraction = 0.33f)`; the extracted `calculateKellyBet` body.
   - `class RekoRamp : public BetPolicy` — `explicit RekoRamp(int unit = 0)`; `unit <= 0` means "one unit = `minBet`"; the extracted `calculateRekoBet` body.
   - `class BasicStrategyNoCount : public BetPolicy` — always the table minimum, count ignored (the baseline that measures what counting buys).
   - `enum class StrategyPolicy { BasicOnly, CountAwareDeviations };` + `const char* strategyPolicyName(StrategyPolicy);` — a **separate axis**, documented as a label this round: **write no deviation tables**, change no `getRecommendedAction` behaviour.
3. **Create `src/BetPolicy.cpp`** with one shared clamp, in this documented order: **(1) floor to `minBet`, (2) cap to `maxBet`, (3) cap to `bankroll` when `bankroll >= 0`** (a negative bankroll means "no bankroll constraint"). Kelly keeps the formula byte-for-byte: `trueCount < 2.0f → minBet`; `playerEdge = 0.005f*(trueCount-1.0f) - 0.0005f`; `playerEdge <= 0 → minBet`; `rawBet = fraction * (playerEdge / Constants::BLACKJACK_VARIANCE) * bankroll`; truncate to `int`; then clamp. RekoRamp keeps `TC <= 0 → 1 unit`, `0 < TC < 2 → 2 units`, `else 1 + floor(TC)` units × unit, then clamp. Hand-computed expectations for the test (assert exact ints; every value sits ≥0.07 from an integer, so float truncation is safe):
   - `Kelly(0.33f).betFor(4.0f, 10000, 10, 100000) == 34` (edge 0.0145 → f* 0.0105839 → 34.927 → 34)
   - `Kelly(0.33f).betFor(2.0f, 50000, 10, 100000) == 54` (edge 0.0045 → 54.197 → 54)
   - `Kelly(0.33f).betFor(1.9f, 10000, 10, 1000) == 10` (below the TC 2 threshold)
   - `Kelly(0.5f).betFor(3.0f, 2000, 10, 500) == 10` (raw 6 → **min** clamp)
   - `Kelly(1.0f).betFor(10.0f, 1000000, 10, 100) == 100` (raw 32481 → **max** clamp)
   - `Kelly(1.0f).betFor(10.0f, 50, 10, 1000) == 50` (raw 32481 → max 100 → **bankroll** 50)
   - `RekoRamp().betFor(tc, 100000, 10, 1000)`: `0.0→10`, `-3.5→10`, `0.1→20`, `1.9→20`, `2.0→30`, `3.7→40`; `betFor(49.0f, 100000, 10, 100) == 100`
   - `Flat().betFor(9.9f, 10000, 10, 1000) == 10`; `Flat(25).betFor(9.9f, 10000, 10, 1000) == 25`; `Flat(25).betFor(0.0f, 10000, 10, 1000) == 25`
   - `BasicStrategyNoCount().betFor(9.9f, 10000, 10, 1000) == 10` and `== 10` at `tc = -6.0f`
   - Degenerate boundary (assert it, it is the clamp-order answer): `Kelly(1.0f).betFor(10.0f, 5, 10, 100) == 5` — the bankroll cap is **last** and can land below the table minimum, because you cannot bet money you do not have.
4. **Assert the strategy axis is independent**: for each of the four bet policies, `betFor(tc, bankroll, min, max)` is identical under `StrategyPolicy::BasicOnly` and `StrategyPolicy::CountAwareDeviations` (the axis never reaches the bet), and `strategyPolicyName` returns ASCII `"BasicOnly"` / `"CountAwareDeviations"`.
5. **Route the existing call sites through the seam, leaving no duplicated betting logic.** In `src/BettingHandler.cpp`, `calculateOptimalBet(...)` keeps its exact signature and body shape: Reko → `RekoRamp` policy, Hi-Lo → `Kelly(kellyFraction)` policy. Add a policy-taking overload in `include/BettingHandler.hpp` (`calculateOptimalBet(float trueCount, const BetPolicy& policy, int bankroll, int minBet, int maxBet) const`) so B4b can drive the seam directly. In `src/BasicStrategy.cpp`, `calculateKellyBet` and `calculateRekoBet` become **thin wrappers** over `Kelly(kellyFraction)` / `RekoRamp(baseBet)` passing `bankroll = -1` (unbounded) so every pre-extraction number is byte-identical; update the doc comments in `include/BasicStrategy.hpp` (:22, :39) to say the logic now lives in `BetPolicy` and the wrapper is the compatibility entry point. This is what makes the out-of-scope call sites (`src/Player.cpp:221`, `src/ReplayView.cpp:416`, `src/RoundEngine.cpp:44`, `src/InputHandler.cpp:1098`, `src/Game.cpp:1578`) route through the seam **transitively, without touching those files**.
6. **Register everything in `CMakeLists.txt`**: `src/BetPolicy.cpp` in `target_sources(Blackjack2 ...)` and in `add_executable(Blackjack2Tests ...)`, and `tests/test_bet_policy.cpp` in the test list (the suite is an explicit source list, not a glob).
7. **Re-run the full suite**: `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure`, then `ctest --test-dir build -N | tail -1`. Baseline is 536; finish green at ≥ 536 + the new cases. Also `cmake -B /tmp/bj_clean -S . && cmake --build /tmp/bj_clean -j8` exits 0 (an incremental build hides a non-compiling header).
8. **Write `.summaries/0.5/RESULT.md`** with: the **policy identity list** (`BetPolicyId` values + `betPolicyName` strings + the constructor arguments each takes, so #5/#9 extend it without inventing names), the **exact clamp order** (min → max → bankroll, with the bankroll-last consequence at `bankroll < minBet` and the `-1` = unbounded convention the wrappers use), the red-first proof (the captured build error + the test names), the non-vacuity proof (which clamp you broke, which test went red), and the before/after test count. Run no harness command; run no `git` command.

## Acceptance
- `tests/test_bet_policy.cpp` went **red first** (build failure naming the missing `BetPolicy.hpp`) and is green at the end, with the nine named cases above.
- All four policies price the exact hand-computed bets listed in step 3; the three boundary rules (never below `MINIMUM_BET`, never above `MAXIMUM_BET`, never above `bankroll`) are each asserted **by name**.
- `StrategyPolicy` (`BasicOnly` / `CountAwareDeviations`) exists as a separate axis and is asserted to change no bet; no deviation tables were written.
- `BettingHandler::calculateOptimalBet` and `BasicStrategy::calculateKellyBet` / `calculateRekoBet` route through `BetPolicy`; **no betting formula remains duplicated** in `src/BettingHandler.cpp` / `src/BasicStrategy.cpp`.
- The pre-extraction numbers did not move: `tests/test_betting_handler.cpp`, `tests/test_reko_counting.cpp`, `tests/test_game.cpp`, `tests/test_player.cpp` pass **unmodified** (they are in Do NOT touch).
- No simulation code exists: `include/Simulator.hpp` and `src/Simulator.cpp` do not exist, and `include/BetPolicy.hpp` / `src/BetPolicy.cpp` / `tests/test_bet_policy.cpp` contain no `Simulator`, no `SimResult`, no `<thread>`, no `std::async`, no SFML type, no `Game&`.
- `grep -q BetPolicy CMakeLists.txt` and `grep -q tests/test_bet_policy CMakeLists.txt` both succeed.
- Suite green at `-j8` and at `-j4`, count ≥ 536 (postcheck floor 508), clean configure into a fresh directory exits 0, developer profile md5 unmoved across the suite.
- `RESULT.md` records the policy identity list and the clamp order. Tree left with only the in-scope edits (the driver commits the measured round).

## Guardrails
- **One item only.** B4a is the extraction and nothing else: no `Simulator`, no `SimResult`, no threading, no Lab surface, no `StatsDashboard` tab, no `AppMode` value, no IDEAS.md/NEXT_STEPS.md/context_concise.md edits.
- **Pure module (rule 7):** `include/BetPolicy.hpp` has no SFML window type, no `Game&`, no `Deck&`, no I/O, so a test TU can reach it.
- **No second RNG (rule 3):** this module touches no RNG at all; do not seed, shuffle, or draw anything.
- **Extraction, not rewrite:** the numbers must not move. Do not "improve" the Kelly edge model, the Reko tiers, `MINIMUM_BET`/`MAXIMUM_BET`, `BLACKJACK_VARIANCE`, or `GameConfig::KELLY_FRACTION`.
- **Do not weaken, rename, delete or re-indent an existing test** to make the suite pass; a wrapper that changes a number is a defect, not a test to edit.
- **Enums append, never insert:** `BetPolicyId` and `StrategyPolicy` are new; any future value is appended, and any range bound names the **last** value.
- **ASCII only** in every string this round writes (names, comments, test tags).
- **Register tests explicitly** — an unregistered TU looks like coverage and is nothing.
- **Layout/SFML/schema rules do not apply** — this round draws nothing and writes no profile field; do not add one.
- **Never mutate git** (`git add` / `commit` / `amend` / `checkout`) — it erases your own edits from the harness's scope measurement. Never write `TASK.md`. Never run a `hetero_*.py` command.
- Keep the tree's only edits inside `## Files in scope`; `.summaries/0.4` must stay byte-identical.

## Do NOT touch
- `src/Game.cpp`
- `src/HandEvaluator.cpp`
- `src/Deck.cpp`
- `include/Deck.hpp`
- `src/GameRenderer.cpp`
- `include/Serialization.hpp`
- `src/PlayerProfile.cpp`
- `include/nlohmann/json.hpp`
- `.summaries/0.4/CONTEXT.md`
- `.summaries/0.4/first_handoff.md`
- `.summaries/0.4/LEDGER.md`
- `src/Player.cpp` (call site routes transitively via `BasicStrategy::calculateKellyBet`; do not edit it)
- `src/ReplayView.cpp` (same)
- `src/RoundEngine.cpp` (same)
- `src/InputHandler.cpp` (same)
- `include/Game.hpp` (`Game::calculateOptimalBet`'s signature is the contract; it is unchanged this round)
- `tests/test_betting_handler.cpp`, `tests/test_reko_counting.cpp`, `tests/test_game.cpp`, `tests/test_player.cpp` (the pre-extraction regression lock — they must pass untouched)
- `include/Constants.hpp` (read-only: `MINIMUM_BET`, `MAXIMUM_BET`, `BLACKJACK_VARIANCE`, `GameConfig::KELLY_FRACTION`)
- `include/Simulator.hpp`, `src/Simulator.cpp`, `tests/test_simulator.cpp` (B4b's; must not exist after this round)
- `.summaries/0.5/NEXT_STEPS.md`, `.summaries/0.5/LEDGER.md`, `.summaries/0.5/TASK.md`, `.summaries/0.5/context_concise.md`, `.summaries/0.4/IDEAS.md`, `.summaries/0.5/ideas/` (docs are updated by the operator after the round is measured, never by this round)

## Carry over
- B4b consumes the seam through `BettingHandler::calculateOptimalBet(tc, const BetPolicy&, bankroll, min, max)` and by constructing `Flat/Kelly/RekoRamp/BasicStrategyNoCount` directly; `id()` + `betPolicyName()` is the identity list #5 and #9 extend.
- Clamp order is **min → max → bankroll**; `bankroll < 0` means unbounded, and the wrappers `BasicStrategy::calculateKellyBet` / `calculateRekoBet` pass `-1`, which is why every pre-extraction number is unchanged.
- Consequence to remember: with `bankroll < minBet` the seam returns the bankroll, i.e. **below the table minimum** — a caller that must honour the felt floor has to check it (the live escrow is `Game::confirmBet`).
- `StrategyPolicy::CountAwareDeviations` is a **label only** this round: no deviation tables exist, so B4b cannot measure a count-aware playing strength until someone writes them.
- `Player`'s progressive strategies (Fibonacci / Paroli / Martingale) are **not** in the seam — they size off internal state (`Player::calculateNextBet`), not the true count; B4b must not expect them behind `betFor`.
- `Flat(stake)` is what `BettingStrategy::Flat`'s base bet maps to; `RekoRamp(unit)` takes an explicit spread unit for #5, `unit <= 0` = one unit is the table minimum.
- Suite baseline for the next round: **536** at HEAD `97f3f02` (the 508 floor in the postchecks is stale-low; do not quote it as current).
