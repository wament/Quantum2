# TASK: B1a — add the pure `ActionEV` module (published infinite-deck EV table, supplied below as data) plus `leakDollars` and a ranked `leakReportFor`, with an exhaustive table test that goes red first

## Files in scope
- include/ActionEV.hpp
- src/ActionEV.cpp
- tests/test_action_ev.cpp
- CMakeLists.txt
- .summaries/0.5/RESULT.md  (the handoff answer file; write it, it is not scope-enforced)

## Read first
- `.summaries/0.5/TASK.md` lines 1-1 — you are reading it; stop after it, everything you need is here
- `include/BasicStrategy.hpp` lines 1-54 — the advisor signature you must reuse, and the pure-header shape to copy
- `src/BasicStrategy.cpp` lines 1-165 — the HARD/SOFT/PAIRS/SURRENDER table **indexing convention** your EV tables must match (dealer column = `up-2`; soft row = `value-13`; pair row = `11-pairValue`), and the rules gates (`doublesAfterSplitAllowed`, `surrenderEnabled()`)
- `include/GameRecord.hpp` lines 1-30 — `DeviationRecord`'s 9 fields, the input to `leakDollars`
- `include/GameRules.hpp` lines 1-45 — `SurrenderType` (note: the off value is `None`, not `Off`) and `GameRules::surrenderEnabled()`
- `include/Constants.hpp` lines 205-260 — `NUM_DECKS`, `MINIMUM_BET = 10`, `MAXIMUM_BET`, `BLACKJACK_PAYOUT`
- `CMakeLists.txt` lines 78-235 — the two explicit source lists (`target_sources(Blackjack2 …)` at 80, `add_executable(Blackjack2Tests …)` at 139) and the test-file list at 176-228; the suite is an explicit list, not a glob
- `tests/test_history_browser.cpp` lines 1-40 — the pure-module test TU pattern (Catch2, no window, one TEST_CASE per behaviour, comment block naming the seam)
- `.summaries/0.5/ideas/03-leak-report-pricing-your-mistakes-in-dolla.md` lines 1-97 — the idea: pitch, design detail, headless test surface, gotchas
- `.summaries/0.5/ideas/_rules.md` lines 1-80 — the eight inherited rules (rule 4 names the mode; rule 7 extract-then-test; rule 6 schema)
- NEVER open: `src/Game.cpp`, `src/GameRenderer.cpp`, `src/HandEvaluator.cpp`, `include/Game.hpp`, `include/nlohmann/json.hpp`, `.summaries/0.4/IDEAS.md`, `.summaries/0.5/NEXT_STEPS.md`, `.summaries/0.5/CONTEXT.md`. Everything you need about those files is stated under "Answer first" below.

## Answer first — write this at the top of RESULT.md **before** your first `apply_patch`
(a) **The career ledger is derived from recorded shoes at read time, NOT from `recentDeviations`.** Cite the two sites: `src/Game.cpp:1351-1353` (push, then `if (stats.recentDeviations.size() > 10) stats.recentDeviations.erase(stats.recentDeviations.begin());`) and `src/HandEvaluator.cpp:194` (`dstats.recentDeviations.clear();` at the shoe boundary, re-filled from `handDeviations_`). Third fact, state it too: `DeviationRecord` is **not serialized at all** — `src/PlayerProfile.cpp:206` records that the strategy-deviation trackers "stay exactly as they were on the in-memory profile". So a career number can only be rebuilt from `PlayerProfile::getLongHistory()` → `ShoeRecord::rounds` → `RoundRecord::playerHands[]` → `HandOutcome::actions` / `cards` / `wager`, re-advised through `BasicStrategy::getRecommendedAction`. **B1a does not build that reader** — `leakReportFor` takes a `const std::vector<DeviationRecord>&`; the from-shoes reader is B1b's.
(b) **Suppression epsilon: `kLeakEpsilonDollars = 0.01f` (one cent), applied to `std::fabs(dollars)` of the hand-level leak.** Why that value: the table minimum is `Constants::MINIMUM_BET = 10`, the published EVs resolve to 1e-6 per unit, so a cent floor at the minimum bet suppresses per-unit deltas below 0.001 — exactly the "the book is indifferent" cases — while the smallest real basic-strategy leak (11 vs A, stand instead of double: 0.776/unit = $7.76) survives by 776×.
(c) **EV reference set, by name and edition:** *Expected Returns in Infinite-Deck Blackjack*, Wizard of Odds Appendix 1 (M. Shackleford), page `wizardofodds.com/games/blackjack/appendix/1/`, **last updated 2026-08-03**; conditions as printed: dealer stands on soft 17, infinite deck, double after split allowed, split up to three times except aces, one card to split aces, player EV −0.511734%. The numbers are transcribed below — **copy them, do not derive them.** A previous B1a round died deriving this table in `/tmp/ev/*.py` scratch scripts; that is the dead end this round must not repeat.

## Do exactly
1. **Write the failing test FIRST and confirm it is red.** Create `tests/test_action_ev.cpp` containing the seven named cases in "Test ids" below, register it in `CMakeLists.txt` (test list, after `tests/test_hetero_smoke.cpp` at line 228) and register `src/ActionEV.cpp` in **both** source lists (the app list at 80-118 and the test list at 140-174 — mirror how `src/ChartPrimitives.cpp` appears in both). Build and run: `cmake --build build -j4 && ctest --test-dir build -R "ActionEV" --output-on-failure`. Confirm **red** and record the exact compiler output in RESULT.md — it must name the missing header (`ActionEV.hpp: No such file or directory`). That is milestone 1. Do not write any module code before this red is recorded.
2. **Milestone 2 — the table.** Write `include/ActionEV.hpp`: `#pragma once`, includes only `"GameRules.hpp"`, `"GameRecord.hpp"`, `<vector>`, `<limits>`, `<cmath>`, `<string>`. Declare, in namespace `ActionEV`, `inline constexpr` arrays (C++17 inline variables) exactly in this shape, and `src/ActionEV.cpp` for the functions. Then run the exhaustive table test to green.
3. **Milestone 3 — `leakDollars`.** Get the exact-price case and the lucky-deviation case green, by name.
4. **Milestone 4 — `leakReportFor`.** Rank by dollars descending with `std::stable_sort` on `a.dollars > b.dollars` (stability is the tie-break; do not add a secondary key), and get the tie-break test green.
5. **Milestone 5 — grouping.** Group consecutive records into one hand-level leak: a new group starts when `wasPair == false`, or when `(dealerUpValue, pairValue)` differs from the open group's. Sum the per-play deltas into one `Leak` with `plays` counted. Get the split test green.
6. **Milestone 6 — suppression.** Drop any hand-level leak with `std::fabs(dollars) < kLeakEpsilonDollars`. Get the suppression test green.
7. **Re-run the full suite:** `cmake --build build -j4 && ctest --test-dir build --output-on-failure`, then `ctest --test-dir build -N | tail -1`. Then a clean configure into a fresh dir: `cmake -B /tmp/bj_clean_b1a -S . && cmake --build /tmp/bj_clean_b1a -j4` (an incremental build hides a non-compiling header). Record every number in RESULT.md. Run no harness command; never write `TASK.md`.

### The module's shape (write it exactly; the test depends on these names)
```cpp
namespace ActionEV {
struct HandSituation {           // the decision inputs, mirroring DeviationRecord
    int playerValue = 0; int dealerUpValue = 0;
    bool wasSoft = false; bool wasPair = false; int pairValue = 0;
};
struct Leak {
    float dollars = 0.f;         // positive = money lost
    int playerValue = 0; int dealerUpValue = 0;
    bool wasSoft = false; bool wasPair = false; int pairValue = 0;
    char actionTaken = 0; char correctAction = 0;
    int stake = 0; int plays = 1;
};
constexpr float kLeakEpsilonDollars = 0.01f;
constexpr float kSurrenderEV = -0.5f;   // forfeit half the wager, per unit staked

// dealer column index = dealerUpValue - 2, valid 2..11 (11 = Ace), same as BasicStrategy
inline constexpr float HARD_HIT_EV[18][10];    // hard totals 4..21, row = total - 4
inline constexpr float HARD_STAND_EV[18][10];  // hard totals 4..21
inline constexpr float HARD_DOUBLE_EV[18][10]; // hard totals 4..21
inline constexpr float SOFT_HIT_EV[8][10];     // soft 13..20, row = playerValue - 13  (same row map as BasicStrategy::SOFT)
inline constexpr float SOFT_STAND_EV[8][10];
inline constexpr float SOFT_DOUBLE_EV[8][10];
inline constexpr float SPLIT_EV[10][10];       // pairValue 2..10 -> row pairValue-2; pairValue 11 (aces) -> row 9

float actionEV(const HandSituation& s, char action, const GameRules& rules);
float leakDollars(const DeviationRecord& rec, const GameRules& rules);
std::vector<Leak> leakReportFor(const std::vector<DeviationRecord>& deviations, const GameRules& rules);
}
```
Rules for `actionEV` (all EVs are **per unit staked**, before the bet is applied):
- `'S'`, `'H'`, `'D'` read the hard grid when `!wasSoft`, the soft grid when `wasSoft` (soft 13..20; a soft 21 reaches the hard 21 row, matching the advisor's branch).
- `'P'` reads `SPLIT_EV`; if `!wasPair`, return the `'H'` EV (caller error, documented in the header comment).
- `'R'` returns `kSurrenderEV` when `rules.surrenderEnabled()`, and `std::numeric_limits<float>::quiet_NaN()` when it is not. Out-of-range `dealerUpValue` (<2 or >11) returns NaN for every action.
- `leakDollars` = `(actionEV(correct) − actionEV(taken)) × stake`, **positive = money lost**. `stake = rec.bet`, doubled to `2 * rec.bet` when `rec.actionTaken == 'D'` (doubling changes the stake — price total wagered). If **either** EV is NaN, return `0.0f`. `leakDollars` must **not** read `rec.won` — the price is the EV delta, never the outcome.
- `leakReportFor` groups, sums, drops `fabs(dollars) < kLeakEpsilonDollars`, then `std::stable_sort` descending by `dollars`.

### The published reference data (Appendix 1, transcribed; columns are dealer 2 3 4 5 6 7 8 9 10 A)
Fill the hard grid rows 4..21. The source publishes one "0-16" stand row: use it for every hard total 4..16. The source publishes hit/double rows 4..20; **derive** row 21 as `HARD_HIT_EV[17] = -1.0f` (any card busts 21) and `HARD_DOUBLE_EV[17] = -2.0f` (two units staked, lost) and say so in the header comment.
```
STAND 0-16 : -0.292784 -0.252250 -0.211063 -0.167193 -0.153699 -0.475375 -0.510518 -0.543150 -0.540430 -0.666951
STAND 17   : -0.152975 -0.117216 -0.080573 -0.044941  0.011739 -0.106809 -0.381951 -0.423154 -0.419721 -0.478033
STAND 18   :  0.121742  0.148300  0.175854  0.199561  0.283444  0.399554  0.105951 -0.183163 -0.178301 -0.100199
STAND 19   :  0.386305  0.404363  0.423179  0.439512  0.495977  0.615976  0.593854  0.287597  0.063118  0.277636
STAND 20   :  0.639987  0.650272  0.661050  0.670360  0.703959  0.773227  0.791815  0.758357  0.554538  0.655470
STAND 21   :  0.882007  0.885300  0.888767  0.891754  0.902837  0.925926  0.930605  0.939176  0.962624  0.922194

HIT 4  : -0.114913 -0.082613 -0.049367 -0.012380  0.011130 -0.088279 -0.159334 -0.240666 -0.289198 -0.253077
HIT 5  : -0.128216 -0.095310 -0.061479 -0.023979 -0.001186 -0.119447 -0.188093 -0.266615 -0.313412 -0.278575
HIT 6  : -0.140759 -0.107291 -0.072917 -0.034916 -0.013006 -0.151933 -0.217242 -0.292641 -0.337749 -0.304147
HIT 7  : -0.109183 -0.076583 -0.043022 -0.007271  0.029185 -0.068808 -0.210605 -0.285365 -0.319055 -0.310072
HIT 8  : -0.021798  0.008005  0.038784  0.070805  0.114960  0.082207 -0.059898 -0.210186 -0.249375 -0.197029
HIT 9  :  0.074446  0.101265  0.128981  0.158032  0.196019  0.171868  0.098376 -0.052178 -0.152953 -0.065681
HIT 10 :  0.182500  0.206088  0.230470  0.256259  0.287795  0.256909  0.197954  0.116530  0.025309  0.081450
HIT 11 :  0.238351  0.260325  0.283020  0.307350  0.333690  0.292147  0.229982  0.158257  0.119482  0.143001
HIT 12 : -0.253390 -0.233691 -0.213537 -0.193271 -0.170526 -0.212848 -0.271575 -0.340013 -0.381043 -0.350540
HIT 13 : -0.307791 -0.291210 -0.274224 -0.257333 -0.235626 -0.269073 -0.323605 -0.387155 -0.425254 -0.396930
HIT 14 : -0.362192 -0.348729 -0.334911 -0.321395 -0.300726 -0.321282 -0.371919 -0.430930 -0.466307 -0.440007
HIT 15 : -0.416594 -0.406249 -0.395599 -0.385457 -0.365826 -0.369762 -0.416782 -0.471578 -0.504428 -0.480006
HIT 16 : -0.470995 -0.463768 -0.456286 -0.449520 -0.430927 -0.414779 -0.458440 -0.509322 -0.539826 -0.517149
HIT 17 : -0.536151 -0.531674 -0.527011 -0.522986 -0.508753 -0.483486 -0.505983 -0.553695 -0.584463 -0.557300
HIT 18 : -0.622439 -0.620005 -0.617462 -0.615260 -0.607479 -0.591144 -0.591056 -0.616528 -0.647671 -0.626515
HIT 19 : -0.729077 -0.728033 -0.726937 -0.725991 -0.722554 -0.715450 -0.713660 -0.715574 -0.729449 -0.724795
HIT 20 : -0.855230 -0.854977 -0.854710 -0.854480 -0.853628 -0.851852 -0.851492 -0.850833 -0.849029 -0.852139

DOUBLE 4  : -0.585567 -0.504500 -0.422126 -0.334385 -0.307398 -0.950750 -1.021035 -1.086299 -1.080861 -1.333902
DOUBLE 5  : -0.585567 -0.504500 -0.422126 -0.334385 -0.307398 -0.950750 -1.021035 -1.086299 -1.080861 -1.333902
DOUBLE 6  : -0.564058 -0.483726 -0.402051 -0.315577 -0.281946 -0.894048 -1.001256 -1.067839 -1.062290 -1.304837
DOUBLE 7  : -0.435758 -0.359779 -0.282299 -0.202730 -0.138337 -0.589336 -0.847076 -0.957074 -0.950866 -1.130452
DOUBLE 8  : -0.204491 -0.136216 -0.066372  0.003456  0.087015 -0.187730 -0.451987 -0.718501 -0.746588 -0.810746
DOUBLE 9  :  0.061119  0.120816  0.181949  0.243057  0.317055  0.104250 -0.026442 -0.300996 -0.466707 -0.432911
DOUBLE 10 :  0.358939  0.409321  0.460940  0.512517  0.575590  0.392412  0.286636  0.144328 -0.008659 -0.014042
DOUBLE 11 :  0.470641  0.517795  0.566041  0.614699  0.667380  0.462889  0.350693  0.227783  0.179689  0.109061
DOUBLE 12 : -0.506780 -0.467382 -0.427073 -0.386542 -0.341052 -0.506712 -0.615661 -0.737506 -0.796841 -0.829344
DOUBLE 13 : -0.615582 -0.582420 -0.548448 -0.514667 -0.471253 -0.587423 -0.690966 -0.807790 -0.867544 -0.880582
DOUBLE 14 : -0.724385 -0.697459 -0.669823 -0.642791 -0.601453 -0.668135 -0.766271 -0.878075 -0.938247 -0.931821
DOUBLE 15 : -0.833187 -0.812497 -0.791198 -0.770915 -0.731653 -0.748846 -0.841576 -0.948360 -1.008950 -0.983059
DOUBLE 16 : -0.941990 -0.927536 -0.912573 -0.899039 -0.861853 -0.829558 -0.916881 -1.018644 -1.079653 -1.034297
DOUBLE 17 : -1.072302 -1.063348 -1.054023 -1.045971 -1.017505 -0.966972 -1.011965 -1.107390 -1.168926 -1.114600
DOUBLE 18 : -1.244877 -1.240010 -1.234924 -1.230519 -1.214958 -1.182288 -1.182112 -1.233057 -1.295342 -1.253031
DOUBLE 19 : -1.458155 -1.456066 -1.453874 -1.451983 -1.445108 -1.430899 -1.427320 -1.431149 -1.458898 -1.449590
DOUBLE 20 : -1.710461 -1.709954 -1.709420 -1.708961 -1.707256 -1.703704 -1.702984 -1.701665 -1.698058 -1.704278

SOFT rows 13..20 (source labels Soft 13..20 = A,2 … A,9):
SOFT HIT 13   :  0.046636  0.074119  0.102477  0.133363  0.161693  0.122386  0.054057 -0.037695 -0.104851 -0.057308
SOFT HIT 14   :  0.022392  0.050807  0.080081  0.111894  0.139165  0.079507  0.013277 -0.075163 -0.139467 -0.093874
SOFT HIT 15   : -0.000121  0.029160  0.059285  0.091960  0.118246  0.037028 -0.027055 -0.112189 -0.173704 -0.130027
SOFT HIT 16   : -0.021025  0.009059  0.039975  0.073449  0.098821 -0.004890 -0.066795 -0.148644 -0.207441 -0.165637
SOFT HIT 17   : -0.000491  0.028975  0.059326  0.091189  0.128052  0.053823 -0.072915 -0.149787 -0.196867 -0.179569
SOFT HIT 18   :  0.062905  0.090248  0.118502  0.147613  0.190753  0.170676  0.039677 -0.100744 -0.143808 -0.092935
SOFT HIT 19   :  0.123958  0.149340  0.175577  0.202986  0.239799  0.220620  0.152270  0.007893 -0.088096 -0.005743
SOFT HIT 20   :  0.182500  0.206088  0.230470  0.256259  0.287795  0.256909  0.197954  0.116530  0.025309  0.081450
SOFT STAND 13 : the STAND 0-16 row     SOFT STAND 14/15/16 : the STAND 0-16 row
SOFT STAND 17 : the STAND 17 row       SOFT STAND 18 : the STAND 18 row
SOFT STAND 19 : the STAND 19 row       SOFT STAND 20 : the STAND 20 row
SOFT DOUBLE 13 : -0.071570 -0.007228  0.058427  0.125954  0.179748 -0.183866 -0.314441 -0.456367 -0.514028 -0.624391
SOFT DOUBLE 14 : identical to SOFT DOUBLE 13   SOFT DOUBLE 15 : identical to SOFT DOUBLE 13
SOFT DOUBLE 16 : identical to SOFT DOUBLE 13
SOFT DOUBLE 17 : -0.007043  0.055095  0.118653  0.182378  0.256104 -0.013758 -0.255102 -0.400984 -0.458316 -0.537198
SOFT DOUBLE 18 :  0.119750  0.177641  0.237004  0.295225  0.381506  0.219948 -0.029917 -0.290219 -0.346892 -0.362813
SOFT DOUBLE 19 :  0.241855  0.295824  0.351154  0.405972  0.479599  0.319835  0.195269 -0.072946 -0.235468 -0.188428
SOFT DOUBLE 20 :  0.358939  0.409321  0.460940  0.512517  0.575590  0.392412  0.286636  0.144328 -0.008659 -0.014042

SPLIT (rows 2,2 3,3 4,4 5,5 6,6 7,7 8,8 9,9 10,10 A,A -> grid rows 0..9):
2,2  : -0.084336 -0.015650  0.059088  0.151665  0.226890  0.006743 -0.176693 -0.386883 -0.507175 -0.433570
3,3  : -0.137710 -0.056273  0.029932  0.126284  0.201318 -0.053043 -0.231843 -0.436607 -0.553507 -0.482405
4,4  : -0.192325 -0.108712 -0.020395  0.081913  0.151377 -0.166452 -0.326068 -0.511152 -0.625044 -0.560206
5,5  : -0.290154 -0.208718 -0.119335 -0.019231  0.045404 -0.293928 -0.454237 -0.634113 -0.729969 -0.668811
6,6  : -0.212560 -0.119715 -0.021320  0.080912  0.153668 -0.264427 -0.425122 -0.610576 -0.716103 -0.653362
7,7  : -0.131478 -0.043733  0.049255  0.146678  0.247385 -0.050148 -0.391981 -0.577584 -0.657268 -0.651641
8,8  :  0.073852  0.146187  0.220849  0.297475  0.409329  0.321042 -0.022736 -0.387228 -0.480686 -0.372535
9,9  :  0.195625  0.258548  0.323474  0.391987  0.471339  0.364837  0.234447 -0.078010 -0.317336 -0.136810
10,10:  0.134774  0.212836  0.293403  0.380367  0.468117  0.296633  0.064443 -0.206733 -0.371278 -0.249494
A,A  :  0.470641  0.517795  0.566041  0.614699  0.667380  0.462889  0.350693  0.227783  0.179689  0.109061
```
The exhaustive test declares these same numbers as its own `constexpr` reference arrays in the test file and loops **every cell** of all seven module arrays (18×10×3 + 8×10×3 + 10×10 = **880 cells**), asserting `actionEV(...) == Catch::Approx(ref).margin(1e-6f)`. Enumerate — do not sample, do not spot-check, do not skip a row.

### Test ids (use these names verbatim; ctest names are sentences, not file names)
1. `ActionEV: every cell of the EV table matches the published infinite-deck reference` — **FIRST_RED_TEST**; it fails before the module exists because `#include "ActionEV.hpp"` does not resolve.
2. `ActionEV: leakDollars prices a hand-built deviation to an exact dollar figure` — hard 11 vs A, `wasSoft=false`, `bet=10`, `actionTaken='S'`, `correctAction='D'` → `(0.109061 − (−0.666951)) × 10 = 7.76012`.
3. `ActionEV: a deviation that won the hand still prices as a positive leak (lucky is not correct)` — 16 vs 10, `actionTaken='S'`, `correctAction='R'`, `bet=10`, `won=true` → `0.40430` and `> 0`.
4. `ActionEV: surrender off produces no surrender delta` — `rules.surrenderType = SurrenderType::None`; `std::isnan(actionEV(16v10,'R',rules))`, `leakDollars(rec,rules) == 0.0f`, and `leakReportFor({rec},rules).empty()`.
5. `ActionEV: leakReportFor ranks by dollars with a stable tie-break` — two identical 16-vs-10 S/R records (both 0.40430) plus one 11-vs-A record (7.76012): the big one first, and the two equal ones keep **input order** (assert on `playerValue`/index marker, not on the float).
6. `ActionEV: a split hand's several plays sum to one hand-level leak` — three consecutive records, `wasPair=true`, `pairValue=8`, `dealerUpValue=10`, `actionTaken='P'`, `correctAction='S'`, `bet=10` → **one** entry, `plays == 3`, `dollars ≈ 3 × (−0.480686 − (−0.540430)) × 10 = 1.79232`.
7. `ActionEV: near-zero deltas are suppressed under kLeakEpsilonDollars` — with `surrenderType = None`, 16 vs 10, `actionTaken='H'`, `correctAction='S'` → delta `−0.000604/unit` → `−0.00604` → **no entry**; assert `kLeakEpsilonDollars == 0.01f` in the same case.

## Acceptance
- The table test went **red first** (compiler output naming the missing header, recorded in RESULT.md) and is green; **all 880 cells** of the seven `constexpr` arrays are covered by an enumerated loop, not sampled.
- The four named cases are green by name: exact price (7.76012), lucky-deviation positive leak (0.40430, unaffected by `won`), surrender-off no delta (NaN EV → 0.0f → no entry), near-zero suppressed (16v10 H-vs-S, `kLeakEpsilonDollars = 0.01f`).
- Split-hand grouping yields ONE hand-level leak with `plays == 3` and the summed dollars; the stable tie-break is asserted with two equal-dollar leaks keeping input order.
- `include/ActionEV.hpp` and `src/ActionEV.cpp` exist; `grep -q ActionEV CMakeLists.txt` and `grep -q tests/test_action_ev CMakeLists.txt` both match; `grep -rn "SFML\|Game&" include/ActionEV.hpp src/ActionEV.cpp` matches **nothing** (the module is pure).
- Suite is green and **at or above 508** (measured 508 at HEAD `ae176b0`), clean at `-j4`; a clean configure + build into `/tmp/bj_clean_b1a` exits 0.
- RESULT.md records: the (a)/(b)/(c) answers **before** the first `apply_patch`, the red output, the green counts, the suite count, and the clean-configure result. Run no harness command.

## Guardrails
- **Copy the published numbers; never derive them.** The last B1a round spent its window writing `/tmp/ev/*.py` EV-derivation scripts and produced no source. Scratch derivation scripts are forbidden; the data is above.
- The two module files must contain **no** SFML type, no `Game&`, and must not even contain the literal strings `SFML` or `Game&` in a comment (the postcheck greps the text) — write "no window and no game-object dependency".
- Nothing is persisted: no profile field, no `to_json`/`from_json` change, no schema edit. `DeviationRecord` stays 9 fields.
- No `AppMode`, no `Tab`, no `MenuOption`, no `ShoeMode` change; no renderer, HUD, dashboard, screen, string reaching `sf::Text`, and no on-screen check — that is all B1b. Do not widen `GameRules`; read it through the narrow `const GameRules&`.
- Do not build the **Drill these** seam (belongs to B5) and do not build the career-from-shoes reader (belongs to B1b).
- The module takes no `Game`, so no `Game(true)`, no `IsolatedHome`, no per-test HOME guard, no re-seeding — and the developer's real profile must be untouched.
- One item only: B1a. No Part A item, no other Part B item, no "while I'm here" change.
- Never write `TASK.md`; never run the harness; no mutating git (`git status`/`diff`/`log` only). Keep `.summaries/0.4` byte-identical.
- ASCII only in every string literal.

## Do NOT touch
- src/Game.cpp
- src/HandEvaluator.cpp
- include/Game.hpp
- src/StatsDashboard.cpp
- include/StatsDashboard.hpp
- src/HUD.cpp
- src/GameRenderer.cpp
- .summaries/0.4/IDEAS.md
- .summaries/0.5/NEXT_STEPS.md
- include/nlohmann/json.hpp

## Carry over
- B1b owns the surface, the honesty label `approximate, count ignored` (printed in the panel, not a tooltip), the mode naming (rule 4: career = Regular only), the on-screen check, and the docs (`NEXT_STEPS.md` B1 struck, `IDEAS.md` #3 Built).
- **The idea doc's example is wrong and must be corrected in B1b's docs pass:** "soft 18 vs 2 is the classic EV-equivalent pair" is false in the cited reference set — soft 18 vs 2 stand 0.121742 vs hit 0.062905 = 0.058837/unit = **$0.59** at the $10 minimum, a real leak. The genuine near-zero pair is **16 vs 10, stand vs hit: 0.000604/unit = $0.006**.
- The table is infinite-deck **S17** with DAS; the app defaults to **H17** (`dealerStandsOnSoft17 = false`) and 6 decks. Every dollar figure is therefore approximate — that is exactly what the honesty label is for. State it in B1b's panel text.
- `SURRENDER_EV = -0.5f` is a rule constant, not from Appendix 1; a future round wanting exact surrender EVs should read Appendix 6 of the same source.
- `Leak` is B1b's render payload — if B1b needs a field B1a did not put there, it must add it to the module and to the test, not recompute the number in the renderer (one source of truth for draw and test).
- The career reader must rebuild deviations from `ShoeRecord::rounds` → `HandOutcome::actions`/`cards`/`wager` and re-advise with `BasicStrategy::getRecommendedAction`; it must read history **once at entry** (B28: a per-frame `getProfile()` consumer is a defect on arrival) and must say which mode it prices.
