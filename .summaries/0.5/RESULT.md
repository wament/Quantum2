# RESULT: B4a -- extract the BetPolicy seam (Flat / Kelly / RekoRamp / BasicStrategyNoCount + a separate strategy axis)

Round: A1b (B4a). HEAD `97f3f02` untouched (no git commands run). Tree left dirty on purpose -- the dirty tree IS the
evidence; the driver commits the measured round.

## 1. What changed (file:line)

### New files (created)
- `include/BetPolicy.hpp` (154 lines) -- the seam's interface.
  - `:38` `enum class BetPolicyId { Flat, Kelly, RekoRamp, BasicStrategyNoCount }` (append-only, documented at `:18`).
  - `:47` `const char* betPolicyName(BetPolicyId);`
  - `:63` `int clampBet(int wager, int minBet, int maxBet, int bankroll);` -- the ONE clamp, declared here so the
    BasicStrategy wrappers use the same function (no second clamp in the tree).
  - `:76` `class BetPolicy` -- `rawBetFor(float,int,int)`, `betFor(float,int,int,int)`, `id()`, virtual dtor defaulted.
  - `:90` `class Flat` / `:104` `class Kelly` / `:118` `class RekoRamp` / `:131` `class BasicStrategyNoCount`.
  - `:149` `enum class StrategyPolicy { BasicOnly, CountAwareDeviations }` + `:155` `strategyPolicyName` -- a
    SEPARATE axis, documented as a label this round (no deviation tables written, `getRecommendedAction` untouched).
- `src/BetPolicy.cpp` (181 lines) -- the implementations.
  - `:33` `clampBet` -- the shared clamp, external linkage on purpose.
  - `:41` `betPolicyName`, `:53` `strategyPolicyName` (ASCII names).
  - `:70/:75` `Flat::betFor` / `Flat::rawBetFor`; `:96/:104` `Kelly::betFor` / `Kelly::rawBetFor` (the extracted
    formula byte-for-byte); `:137/:144` `RekoRamp::betFor` / `rawBetFor`; `:167/:172` `BasicStrategyNoCount`.
- `tests/test_bet_policy.cpp` (239 lines) -- ten named cases, tags `[Betting][Policy]` (see §4).

### Existing files (edited)
- `include/BettingHandler.hpp:6` `#include "BetPolicy.hpp"`; `:32` the new policy-taking overload
  `calculateOptimalBet(float trueCount, const BetPolicy& policy, int bankroll, int minBet, int maxBet) const`.
  The pre-extraction signature at `:26` is unchanged -- `src/Game.cpp:1578` still compiles against it.
- `src/BettingHandler.cpp:8-11` doc note; `:32` the counting-style overload keeps its exact signature and body shape
  (Reko -> `RekoRamp`, Hi-Lo -> `Kelly(kellyFraction)`) but reaches the numbers through the policy; `:57` the
  policy-taking overload forwards to `policy.betFor(...)`. No betting formula remains in this file.
- `include/BasicStrategy.hpp:22-27` and `:42-47` -- doc comments now say the logic lives in `BetPolicy`
  (`BetPolicyId::Kelly` / `BetPolicyId::RekoRamp`) and that the function is the compatibility entry point. Signatures
  unchanged.
- `src/BasicStrategy.cpp:2` `#include "BetPolicy.hpp"`; `:167-182` `calculateKellyBet` is now a thin wrapper
  (`Kelly(kellyFraction).rawBetFor(...)` + `clampBet(..., -1)`); `:222-230` `calculateRekoBet` is the same over
  `RekoRamp(baseBet)`. The formula bodies are gone -- they live only in `src/BetPolicy.cpp`.
- `CMakeLists.txt:88` `src/BetPolicy.cpp` in `target_sources(Blackjack2 ...)`; `:149` `src/BetPolicy.cpp` in
  `add_executable(Blackjack2Tests ...)`; `:246` `tests/test_bet_policy.cpp` in the test source list (explicit, not a
  glob).

## 2. Policy identity list (what #5 / #9 extend -- append-only)

| BetPolicyId | betPolicyName | constructor arguments | sizing |
|---|---|---|---|
| `Flat` | `"Flat"` | `explicit Flat(int stake = 0)`; `stake <= 0` = the table minimum | fixed stake, count ignored |
| `Kelly` | `"Kelly"` | `explicit Kelly(float fraction = 0.33f)` | `TC < 2 -> minBet`; `edge = 0.005f*(TC-1)-0.0005f`; `edge <= 0 -> minBet`; `raw = fraction * (edge / Constants::BLACKJACK_VARIANCE) * bankroll`, truncated to int |
| `RekoRamp` | `"RekoRamp"` | `explicit RekoRamp(int unit = 0)`; `unit <= 0` = one unit is `minBet` | `TC <= 0 -> 1 unit`, `0 < TC < 2 -> 2 units`, else `1 + floor(TC)` units, x unit |
| `BasicStrategyNoCount` | `"BasicStrategyNoCount"` | none (`= default`) | always the table minimum, count ignored |

Separate axis: `StrategyPolicy { BasicOnly, CountAwareDeviations }`, names `"BasicOnly"` / `"CountAwareDeviations"`.
Label only this round -- no deviation tables exist, so B4b cannot measure a count-aware playing strength until someone
writes them. `betFor` takes no `StrategyPolicy` argument, so the axis cannot reach the bet; the test proves it.

## 3. Exact clamp order

`clampBet(wager, minBet, maxBet, bankroll)`, defined ONCE at `src/BetPolicy.cpp:33`:
1. floor to `minBet`, 2. cap to `maxBet`, 3. cap to `bankroll` when `bankroll >= 0`.

- `bankroll < 0` means "no bankroll constraint" -- the convention the wrappers use.
- Bankroll-last consequence: with `bankroll < minBet` the seam returns the bankroll, i.e. BELOW the table minimum
  (you cannot bet money you do not have). Asserted: `Kelly(1.0f).betFor(10.0f, 5, 10, 100) == 5`, and the same for
  Flat / RekoRamp / BasicStrategyNoCount. A caller that must honour the felt floor checks it itself (the live escrow
  is `Game::confirmBet`).
- `betFor(tc, br, min, max) == clampBet(rawBetFor(tc, br, min), min, max, br)` -- asserted in the extraction case.

### DECISIONS (recorded, not asked -- this run is headless, no question was asked)

1. **The bankroll has two roles, and the seam spells them apart.** `rawBetFor(trueCount, bankroll, minBet)` is the
   formula half (unclamped); `betFor` is `clampBet(rawBetFor(...), min, max, bankroll)`. The BasicStrategy wrappers and
   `BettingHandler`'s counting-style overload price `rawBetFor` with the REAL bankroll and clamp with `bankroll = -1`,
   because pre-extraction those entry points clamped only to `[minBet, maxBet]` -- the bankroll never capped them.
   Reason it is forced: `tests/test_game.cpp:32-36` ("Kelly bet scales with true count", bankroll 10000) requires the
   formula to see the real bankroll; feeding `-1` into the formula prices every Kelly bet at the minimum and that test
   fails (`10 > 10` was the observed red). So the wrapper suppresses the THIRD CLAMP, not the formula input.
2. **One deviation from the task's hand-computed list, and it is a slip in the task, not in the code.** The task lists
   `Kelly(1.0f).betFor(10.0f, 50, 10, 1000) == 50` annotated "(raw 32481 -> max 100 -> bankroll 50)". With the
   task's OWN formula (`raw = fraction * f* * bankroll`) and `bankroll = 50`, the raw is `1.62 -> 1`, so the answer is
   the floor `10`, not `50`. The annotation assumed a raw computed at a large bankroll. Every other listed value
   reproduces exactly (34, 54, 10, 10, 100, 5, and the whole Reko/Flat/NoCount table). The test asserts the
   formula-consistent values and adds a bankroll-binding case that does not depend on the ambiguity:
   `Kelly(100.0f).betFor(10.0f, 50, 10, 1000) == 50` (raw 162 -> max 1000 -> bankroll 50). The three boundary rules
   are each still asserted by name.
3. **`rawBetFor` takes `minBet`.** Two policies define their default in terms of it ("stake <= 0 means the table
   minimum", "unit <= 0 means one unit = the minimum"), so the unclamped form needs it. The returned wager is still
   unclamped.

## 4. Red-first proof (captured, not narrated)

The test TU and both targets were registered BEFORE the header existed, so the build failed naming it:

```
$ mv include/BetPolicy.hpp /tmp/betpolicy_hold.hpp && cmake --build build -j8 > /tmp/red.log 2>&1
src/BetPolicy.cpp:12:10: fatal error: BetPolicy.hpp: No such file or directory
include/BettingHandler.hpp:6:10: fatal error: BetPolicy.hpp: No such file or directory
gmake[2]: *** [.../src/BetPolicy.cpp.o] Error 1
gmake[2]: *** [.../src/BettingHandler.cpp.o] Error 1
```
(both `Blackjack2` and `Blackjack2Tests` failed; exit non-zero. Header restored immediately after.)

Test ids written (ten cases, all green at the end):
1. `BetPolicy: Flat prices a fixed stake at every true count`
2. `BetPolicy: Kelly(fraction) prices the exact hand-computed bet`
3. `BetPolicy: RekoRamp prices the exact unit ramp`
4. `BetPolicy: BasicStrategyNoCount ignores the count and bets the floor`
5. `BetPolicy boundary: never below MINIMUM_BET`
6. `BetPolicy boundary: never above MAXIMUM_BET`
7. `BetPolicy boundary: never above bankroll`
8. `BetPolicy: the clamp order is min then max then bankroll, and bankroll-last can go below the minimum`
9. `BetPolicy: the strategy axis (BasicOnly vs CountAwareDeviations) changes no bet`
10. `BetPolicy extraction: the seam reproduces BettingHandler's and BasicStrategy's pre-extraction numbers`

## 5. Non-vacuity proof (a clamp broken, a boundary test red)

Broke the FLOOR of the shared clamp in `src/BetPolicy.cpp:35`
(`std::max(minBet, std::min(maxBet, wager))` -> `std::min(maxBet, wager)`), rebuilt, ran the suite:

```
531/546 Test #538: BetPolicy: Kelly(fraction) prices the exact hand-computed bet ......... ***Failed
535/546 Test #541: BetPolicy boundary: never below MINIMUM_BET .......................... ***Failed
538/546 Test #544: BetPolicy: the clamp order is min then max then bankroll ............. ***Failed
99% tests passed, 3 tests failed out of 546
```
The named boundary test went red, as required. The clamp was restored to
`std::max(minBet, std::min(maxBet, wager))` and the suite is green again (see §6).

## 6. Test count before / after, and the exact commands

Before: **536** (`ctest --test-dir build -N | tail -1` -> `Total Tests: 536`).
After: **546** -- 536 + the 10 new cases. Nothing was weakened, renamed, deleted or re-indented; the four
pre-extraction locks (`tests/test_betting_handler.cpp`, `tests/test_reko_counting.cpp`, `tests/test_game.cpp`,
`tests/test_player.cpp`) are untouched and pass.

```
cmake --build build -j8 > /tmp/b.log 2>&1; tail -4 /tmp/b.log                       # exit 0
ctest --test-dir build -j8 --output-on-failure > /tmp/t.log 2>&1; grep -E 'Failed|tests passed' /tmp/t.log
  -> 100% tests passed, 0 tests failed out of 546                                   # exit 0
ctest --test-dir build -N | tail -1 -> Total Tests: 546
ctest --test-dir build -j4 --output-on-failure > /tmp/t5.log 2>&1; grep -E 'Failed|tests passed' /tmp/t5.log
  -> 100% tests passed, 0 tests failed out of 546                                   # exit 0
cmake -B /tmp/bj_clean -S . ; cmake --build /tmp/bj_clean -j8                      # both exit 0
g++ -std=c++17 -fsyntax-only -I include /tmp/hdr_check.cpp                         # exit 0 (header stands alone)
grep -q BetPolicy CMakeLists.txt            # exit 0
grep -q tests/test_bet_policy CMakeLists.txt # exit 0
```

Hermeticity gate: `md5sum ~/.local/share/blackjack/saves/player_profile.json` is
`ac722a6ae5db5ebbde28fac94239fb09` before and after the suite -- unmoved.

## 7. Still red / still open

- Nothing is red. The suite is green at `-j8` and `-j4`, 546/546, and a fresh configure/build exits 0.
- `StrategyPolicy::CountAwareDeviations` is a LABEL only: no deviation tables exist, so B4b cannot measure a
  count-aware playing strength until someone writes them.
- No simulation code exists, as required: `include/Simulator.hpp`, `src/Simulator.cpp`, `tests/test_simulator.cpp`
  do not exist, and the three new files contain no `Simulator`, no `SimResult`, no `<thread>`, no `std::async`,
  no SFML type, no `Game&`.
- The out-of-scope call sites (`src/Player.cpp:221`, `src/ReplayView.cpp:416`, `src/RoundEngine.cpp:44`,
  `src/InputHandler.cpp:1098`, `src/Game.cpp:1578`) route through the seam TRANSITIVELY via the wrappers -- those
  files were not opened or edited.
- `git status` shows only in-scope edits: `CMakeLists.txt`, `include/BasicStrategy.hpp`, `include/BettingHandler.hpp`,
  `src/BasicStrategy.cpp`, `src/BettingHandler.cpp`, plus the three new files. `.summaries/0.5/LEDGER.md` and
  `.summaries/0.5/TASK.md` were already dirty at dispatch (the harness's own bookkeeping) and this round wrote
  neither. `.summaries/0.4` is byte-identical.
- Proof the operator should run (not run here -- no harness command is run by a round):
  `ctest --test-dir build -N | tail -1` must read `Total Tests: 546`.
