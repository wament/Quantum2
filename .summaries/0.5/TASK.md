# TASK: B1a — add the pure `ActionEV` module (constexpr EV table, `leakDollars`, ranked `leakReportFor`) with an exhaustive red-first table test

## Files in scope
- `include/ActionEV.hpp`
- `src/ActionEV.cpp`
- `tests/test_action_ev.cpp`
- `CMakeLists.txt`
- `.summaries/0.5/RESULT.md` (the handoff artifact you write your report into; it is not scope-enforced)

Nothing else. `NEXT_STEPS.md`, `IDEAS.md`, `context_concise.md` and every source file are B1b's job — this round writes code and tests only.

## Read first
- `include/BasicStrategy.hpp` lines 1-55 — the advisor's public shape (`getRecommendedAction(rules, …)`) and the namespace style to copy
- `src/BasicStrategy.cpp` lines 1-160 — the exact row/column mapping of `HARD[10][10]`, `SOFT[8][10]`, `PAIRS[10][10]`, `SURRENDER[2][10]` that the EV table must mirror (`dealerIdx = dealerUpValue - 2`; pair row `11 - pairValue`, aces→0, tens→1; soft row `playerValue - 13`)
- `include/GameRecord.hpp` lines 1-30 — `DeviationRecord`'s nine fields, verbatim: the module's only input record
- `include/GameRules.hpp` lines 1-45 — `SurrenderType` (None/Late/Early/HitOrStand), `GameRules`, `surrenderEnabled()`; the only rule reads allowed
- `include/Constants.hpp` lines 205-260 — `NUM_DECKS`, `MINIMUM_BET = 10`, `MAXIMUM_BET = 1000`; needed to justify the suppression epsilon in dollars
- `CMakeLists.txt` lines 80-118 — the `Blackjack2` `target_sources` list (append `src/ActionEV.cpp`)
- `CMakeLists.txt` lines 139-230 — the `Blackjack2Tests` explicit source list (append `src/ActionEV.cpp` and `tests/test_action_ev.cpp`; the suite is an explicit list, not a glob)
- `tests/test_chart_primitives.cpp` lines 1-45 — the pure-module test TU shape this project expects (Catch2, no `Game`, no window)
- `.summaries/0.5/ideas/03-leak-report-pricing-your-mistakes-in-dolla.md` lines 9-95 — the idea: pitch, design detail, headless test surface, gotchas
- `.summaries/0.5/ideas/_rules.md` lines 9-40 — rules 1-6 (rule 4 = name the mode; rule 7 = extract the pure helper; rule 6 = schema policy)

Do NOT open `src/Game.cpp`, `src/GameRenderer.cpp`, `include/nlohmann/json.hpp`, `.summaries/0.4/CONTEXT.md`, `.summaries/0.4/IDEAS.md`, `.summaries/0.5/NEXT_STEPS.md`, `.summaries/0.5/CONTEXT.md`. Everything you need about the two `recentDeviations` sites is quoted under "Open decisions" below — you do not need to open those files.

## The reference set (this is the published data; you need no web access)
**Michael Shackleford, "Expected Returns in Infinite-Deck Blackjack" (Wizard of Odds Appendix 1), last updated Aug 03, 2026.** Rules as stated on the page: dealer stands on soft 17, infinite deck, double after split allowed, resplit up to three times except aces, one card to split aces; house edge −0.511734%. Dealer columns are `2 3 4 5 6 7 8 9 10 A` in that order (index 0..9). Copy these numbers **verbatim, 6 decimals, into both the module's `constexpr` tables and the test's expected arrays** — the test's copy is the published reference, the module's copy is the implementation, and the test compares them cell by cell.

`STAND[6][10]` — rows: `0-16`, `17`, `18`, `19`, `20`, `21`
```
0-16  -0.292784 -0.252250 -0.211063 -0.167193 -0.153699 -0.475375 -0.510518 -0.543150 -0.540430 -0.666951
17    -0.152975 -0.117216 -0.080573 -0.044941  0.011739 -0.106809 -0.381951 -0.423154 -0.419721 -0.478033
18     0.121742  0.148300  0.175854  0.199561  0.283444  0.399554  0.105951 -0.183163 -0.178301 -0.100199
19     0.386305  0.404363  0.423179  0.439512  0.495977  0.615976  0.593854  0.287597  0.063118  0.277636
20     0.639987  0.650272  0.661050  0.670360  0.703959  0.773227  0.791815  0.758357  0.554538  0.655470
21     0.882007  0.885300  0.888767  0.891754  0.902837  0.925926  0.930605  0.939176  0.962624  0.922194
```
`HIT[17][10]` (hard) and `DOUBLE[17][10]` (hard) — rows are totals `4..20`, so `row = playerValue - 4`
```
HIT    4  -0.114913 -0.082613 -0.049367 -0.012380  0.011130 -0.088279 -0.159334 -0.240666 -0.289198 -0.253077
HIT    5  -0.128216 -0.095310 -0.061479 -0.023979 -0.001186 -0.119447 -0.188093 -0.266615 -0.313412 -0.278575
HIT    6  -0.140759 -0.107291 -0.072917 -0.034916 -0.013006 -0.151933 -0.217242 -0.292641 -0.337749 -0.304147
HIT    7  -0.109183 -0.076583 -0.043022 -0.007271  0.029185 -0.068808 -0.210605 -0.285365 -0.319055 -0.310072
HIT    8  -0.021798  0.008005  0.038784  0.070805  0.114960  0.082207 -0.059898 -0.210186 -0.249375 -0.197029
HIT    9   0.074446  0.101265  0.128981  0.158032  0.196019  0.171868  0.098376 -0.052178 -0.152953 -0.065681
HIT   10   0.182500  0.206088  0.230470  0.256259  0.287795  0.256909  0.197954  0.116530  0.025309  0.081450
HIT   11   0.238351  0.260325  0.283020  0.307350  0.333690  0.292147  0.229982  0.158257  0.119482  0.143001
HIT   12  -0.253390 -0.233691 -0.213537 -0.193271 -0.170526 -0.212848 -0.271575 -0.340013 -0.381043 -0.350540
HIT   13  -0.307791 -0.291210 -0.274224 -0.257333 -0.235626 -0.269073 -0.323605 -0.387155 -0.425254 -0.396930
HIT   14  -0.362192 -0.348729 -0.334911 -0.321395 -0.300726 -0.321282 -0.371919 -0.430930 -0.466307 -0.440007
HIT   15  -0.416594 -0.406249 -0.395599 -0.385457 -0.365826 -0.369762 -0.416782 -0.471578 -0.504428 -0.480006
HIT   16  -0.470995 -0.463768 -0.456286 -0.449520 -0.430927 -0.414779 -0.458440 -0.509322 -0.539826 -0.517149
HIT   17  -0.536151 -0.531674 -0.527011 -0.522986 -0.508753 -0.483486 -0.505983 -0.553695 -0.584463 -0.557300
HIT   18  -0.622439 -0.620005 -0.617462 -0.615260 -0.607479 -0.591144 -0.591056 -0.616528 -0.647671 -0.626515
HIT   19  -0.729077 -0.728033 -0.726937 -0.725991 -0.722554 -0.715450 -0.713660 -0.715574 -0.729449 -0.724795
HIT   20  -0.855230 -0.854977 -0.854710 -0.854480 -0.853628 -0.851852 -0.851492 -0.850833 -0.849029 -0.852139
DBL    4  -0.585567 -0.504500 -0.422126 -0.334385 -0.307398 -0.950750 -1.021035 -1.086299 -1.080861 -1.333902
DBL    5  -0.585567 -0.504500 -0.422126 -0.334385 -0.307398 -0.950750 -1.021035 -1.086299 -1.080861 -1.333902
DBL    6  -0.564058 -0.483726 -0.402051 -0.315577 -0.281946 -0.894048 -1.001256 -1.067839 -1.062290 -1.304837
DBL    7  -0.435758 -0.359779 -0.282299 -0.202730 -0.138337 -0.589336 -0.847076 -0.957074 -0.950866 -1.130452
DBL    8  -0.204491 -0.136216 -0.066372  0.003456  0.087015 -0.187730 -0.451987 -0.718501 -0.746588 -0.810746
DBL    9   0.061119  0.120816  0.181949  0.243057  0.317055  0.104250 -0.026442 -0.300996 -0.466707 -0.432911
DBL   10   0.358939  0.409321  0.460940  0.512517  0.575590  0.392412  0.286636  0.144328 -0.008659 -0.014042
DBL   11   0.470641  0.517795  0.566041  0.614699  0.667380  0.462889  0.350693  0.227783  0.179689  0.109061
DBL   12  -0.506780 -0.467382 -0.427073 -0.386542 -0.341052 -0.506712 -0.615661 -0.737506 -0.796841 -0.829344
DBL   13  -0.615582 -0.582420 -0.548448 -0.514667 -0.471253 -0.587423 -0.690966 -0.807790 -0.867544 -0.880582
DBL   14  -0.724385 -0.697459 -0.669823 -0.642791 -0.601453 -0.668135 -0.766271 -0.878075 -0.938247 -0.931821
DBL   15  -0.833187 -0.812497 -0.791198 -0.770915 -0.731653 -0.748846 -0.841576 -0.948360 -1.008950 -0.983059
DBL   16  -0.941990 -0.927536 -0.912573 -0.899039 -0.861853 -0.829558 -0.916881 -1.018644 -1.079653 -1.034297
DBL   17  -1.072302 -1.063348 -1.054023 -1.045971 -1.017505 -0.966972 -1.011965 -1.107390 -1.168926 -1.114600
DBL   18  -1.244877 -1.240010 -1.234924 -1.230519 -1.214958 -1.182288 -1.182112 -1.233057 -1.295342 -1.253031
DBL   19  -1.458155 -1.456066 -1.453874 -1.451983 -1.445108 -1.430899 -1.427320 -1.431149 -1.458898 -1.449590
DBL   20  -1.710461 -1.709954 -1.709420 -1.708961 -1.707256 -1.703704 -1.702984 -1.701665 -1.698058 -1.704278
```
`HIT_SOFT[10][10]` and `DOUBLE_SOFT[10][10]` — rows are soft totals `12..21`, so `row = playerValue - 12` (A2 = 13 → row 1)
```
HS  12   0.081836  0.103507  0.126596  0.156482  0.185954  0.165473  0.095115  0.000066 -0.070002 -0.020478
HS  13   0.046636  0.074119  0.102477  0.133363  0.161693  0.122386  0.054057 -0.037695 -0.104851 -0.057308
HS  14   0.022392  0.050807  0.080081  0.111894  0.139165  0.079507  0.013277 -0.075163 -0.139467 -0.093874
HS  15  -0.000121  0.029160  0.059285  0.091960  0.118246  0.037028 -0.027055 -0.112189 -0.173704 -0.130027
HS  16  -0.021025  0.009059  0.039975  0.073449  0.098821 -0.004890 -0.066795 -0.148644 -0.207441 -0.165637
HS  17  -0.000491  0.028975  0.059326  0.091189  0.128052  0.053823 -0.072915 -0.149787 -0.196867 -0.179569
HS  18   0.062905  0.090248  0.118502  0.147613  0.190753  0.170676  0.039677 -0.100744 -0.143808 -0.092935
HS  19   0.123958  0.149340  0.175577  0.202986  0.239799  0.220620  0.152270  0.007893 -0.088096 -0.005743
HS  20   0.182500  0.206088  0.230470  0.256259  0.287795  0.256909  0.197954  0.116530  0.025309  0.081450
HS  21   0.238351  0.260325  0.283020  0.307350  0.333690  0.292147  0.229982  0.158257  0.119482  0.143001
DS  12  -0.071570 -0.007228  0.058427  0.125954  0.179748 -0.183866 -0.314441 -0.456367 -0.514028 -0.624391
DS  13  -0.071570 -0.007228  0.058427  0.125954  0.179748 -0.183866 -0.314441 -0.456367 -0.514028 -0.624391
DS  14  -0.071570 -0.007228  0.058427  0.125954  0.179748 -0.183866 -0.314441 -0.456367 -0.514028 -0.624391
DS  15  -0.071570 -0.007228  0.058427  0.125954  0.179748 -0.183866 -0.314441 -0.456367 -0.514028 -0.624391
DS  16  -0.071570 -0.007228  0.058427  0.125954  0.179748 -0.183866 -0.314441 -0.456367 -0.514028 -0.624391
DS  17  -0.007043  0.055095  0.118653  0.182378  0.256104 -0.013758 -0.255102 -0.400984 -0.458316 -0.537198
DS  18   0.119750  0.177641  0.237004  0.295225  0.381506  0.219948 -0.029917 -0.290219 -0.346892 -0.362813
DS  19   0.241855  0.295824  0.351154  0.405972  0.479599  0.319835  0.195269 -0.072946 -0.235468 -0.188428
DS  20   0.358939  0.409321  0.460940  0.512517  0.575590  0.392412  0.286636  0.144328 -0.008659 -0.014042
DS  21   0.470641  0.517795  0.566041  0.614699  0.667380  0.462889  0.350693  0.227783  0.179689  0.109061
```
`SPLIT[10][10]` — **same row order as `BasicStrategy::PAIRS`**: `A,A`, `10,10`, `9,9`, `8,8`, `7,7`, `6,6`, `5,5`, `4,4`, `3,3`, `2,2` (row = `pairValue==11 ? 0 : pairValue==10 ? 1 : 11 - pairValue`)
```
A,A    0.470641  0.517795  0.566041  0.614699  0.667380  0.462889  0.350693  0.227783  0.179689  0.109061
10,10  0.134774  0.212836  0.293403  0.380367  0.468117  0.296633  0.064443 -0.206733 -0.371278 -0.249494
9,9    0.195625  0.258548  0.323474  0.391987  0.471339  0.364837  0.234447 -0.078010 -0.317336 -0.136810
8,8    0.073852  0.146187  0.220849  0.297475  0.409329  0.321042 -0.022736 -0.387228 -0.480686 -0.372535
7,7   -0.131478 -0.043733  0.049255  0.146678  0.247385 -0.050148 -0.391981 -0.577584 -0.657268 -0.651641
6,6   -0.212560 -0.119715 -0.021320  0.080912  0.153668 -0.264427 -0.425122 -0.610576 -0.716103 -0.653362
5,5   -0.290154 -0.208718 -0.119335 -0.019231  0.045404 -0.293928 -0.454237 -0.634113 -0.729969 -0.668811
4,4   -0.192325 -0.108712 -0.020395  0.081913  0.151377 -0.166452 -0.326068 -0.511152 -0.625044 -0.560206
3,3   -0.137710 -0.056273  0.029932  0.126284  0.201318 -0.053043 -0.231843 -0.436607 -0.553507 -0.482405
2,2   -0.084336 -0.015650  0.059088  0.151665  0.226890  0.006743 -0.176693 -0.386883 -0.507175 -0.433570
```
Surrender has **no column** in this reference set: `SURRENDER_EV = -0.5f` is definitional (the player loses half the stake). Cross-check before coding: the page's own worked example (8,8 vs 10) is stand −0.5404, hit −0.5398, double −1.0797, split −0.4807 — those are the `0-16`/`16`/`16`/`8,8` cells above. If your transcription disagrees with that example, your transcription is wrong.

## Open decisions — answer these in `RESULT.md` BEFORE writing any code
(a) **The career ledger is derived from recorded shoes at read time, NOT from `recentDeviations`.** `recentDeviations` is a last-ten display list: `Game::logStrategyDeviation` (`src/Game.cpp`, the block that pushes the record then does `if (stats.recentDeviations.size() > 10) stats.recentDeviations.erase(stats.recentDeviations.begin());`, ~`src/Game.cpp:1351-1353`) erases the front, and `HandEvaluator::evaluateHands` (`src/HandEvaluator.cpp:194`, `dstats.recentDeviations.clear();` in the block that rebuilds the display list after settlement) clears it at every shoe boundary. State both sites by **function name**, and state the consequence: a career number built from that list is a ten-play window that resets at the boundary. Record also the fact you will notice when you read `include/Serialization.hpp`: **`DeviationRecord` is not serialized at all** (only `winsAfterDeviation` is), so the recorded shoes carry no deviation records — B1b must rebuild them from `ShoeRecord`'s rounds (`RoundRecord` → `HandOutcome::actions`, `wager`, `won`, `surrendered`). B1a's API therefore takes a plain `std::vector<DeviationRecord>` and stays agnostic about where the list came from.
(b) **Suppression epsilon: `ActionEV::EPS = 0.005f` per unit staked.** At `Constants::MINIMUM_BET = 10` that is $0.05 — sub-dime, invisible in a dollar-ranked list. It sits above the largest genuinely-equivalent published pair (hard 12 v 4: stand −0.211063 vs hit −0.213537, delta 0.002474) and above the 16-v-10 stand/hit near-tie (delta 0.000604), and below the smallest leak worth teaching (hard 12 v 2, delta 0.039394). **Correct the ledger while you are here:** `IDEAS.md` #3 calls "soft 18 vs 2" the classic EV-equivalent pair. In this reference set it is **not** equivalent — stand 0.121742 vs hit 0.062905, delta 0.058838/unit. That claim belongs to composition-dependent tables. So the suppression test is built from hard 12 v 4, and the soft-18-vs-2 fact is recorded in `RESULT.md` as a doc correction for B1b.
(c) **Reference set, by name and edition:** Michael Shackleford, *Expected Returns in Infinite-Deck Blackjack* (Wizard of Odds Appendix 1), last updated **Aug 03, 2026**; rules S17, infinite deck, DAS, resplit up to three times except aces, one card to split aces; house edge −0.511734%. Cite it in the header comment of `include/ActionEV.hpp` (in words — see the grep trap below) so a future round can re-derive every cell.

## Do exactly
1. **Write the failing test FIRST and confirm it is red.** Create `tests/test_action_ev.cpp` with the twelve named cases below and **do not** register it in `CMakeLists.txt` yet. Run `cmake --build build -j4` and confirm the failure is `fatal error: ActionEV.hpp: No such file or directory` — that is milestone 1, and it is the red you record. Test ids: name tests by **name**, not number; get current numbers from `ctest --test-dir build -N` (the suite is **508** at `d476678`; the floor is 508).
2. **Milestone 2 — the table.** Write `include/ActionEV.hpp`: `namespace ActionEV`, `inline constexpr` arrays `STAND[6][10]`, `HIT[17][10]`, `DOUBLE[17][10]`, `HIT_SOFT[10][10]`, `DOUBLE_SOFT[10][10]`, `SPLIT[10][10]`, `constexpr float SURRENDER_EV = -0.5f;`, `constexpr float EPS = 0.005f;`, `constexpr float H17_SHIFT = -0.00191f;`, plus `struct HandSituation { int playerValue; int dealerUpValue; bool isSoft; bool isPair; int pairValue; }` (all defaulted to 0/false), `struct Leak { int playerValue, dealerUpValue, pairValue, stake, plays, firstIndex; bool isSoft, isPair; char actionTaken, bestAction; double evDelta, dollars; };`, and the three functions. Add `static_assert(ActionEV::HIT[8][8] == -0.249375f);` in the header so the table is proven to compile as a constant expression. Write `src/ActionEV.cpp` with the lookups: `dealerIdx = dealerUpValue - 2` (valid 0..9, 11 means Ace); `'S'` → `STAND` (total ≤16 → row 0, 17..21 → row `playerValue - 16`); `'H'`/`'D'` → soft ? `HIT_SOFT`/`DOUBLE_SOFT` at `playerValue - 12` : `HIT`/`DOUBLE` at `playerValue - 4`; `'P'` → `SPLIT` at the pair row, only when `isPair`; `'R'` → `SURRENDER_EV` only when `rules.surrenderEnabled()`. Any other char (`0`, `'N'`, `'Y'`, `'M'`, unknown) and any out-of-range index → return `0.0f` and report unavailable via `bool actionAvailable(char, const HandSituation&, const GameRules&)`. Apply `H17_SHIFT` to every returned EV when `!rules.dealerStandsOnSoft17` (the shipped default is H17; the reference set is S17, and the published rule effect "stand on soft 17 = +0.00191" is the shift). Register `src/ActionEV.cpp` in **both** source lists in `CMakeLists.txt`. Register `tests/test_action_ev.cpp` in the `Blackjack2Tests` list. Run the four exhaustive table tests and make them green.
3. **Milestone 3 — `leakDollars`.** `bestActionEV(sit, rules)` = max over the available set: `'S'` and `'H'` always; `'D'` when `!isPair` and a DOUBLE cell exists; `'P'` when `isPair`; `'R'` when `rules.surrenderEnabled() && !isPair`. `leakDollars(rec, rules)` = `(bestActionEV - actionEV(rec.actionTaken)) * rec.bet`, returning `0.0f` when `rec.actionTaken` is unavailable. **`rec.won` is not an input. `rec.bet` is used as-is — do NOT multiply by 2 for a double**: `Game::logStrategyDeviation` records `hand.getBet()` *before* `doubleDown()` calls `hand.setBet(initialBet * 2)`, and the published DOUBLE EVs are already quoted per original dollar (hard 10 v 6 double 0.575590 = 2 × hit 0.287795). Multiplying again double-counts the stake. Make the exact-price and lucky-deviation tests green.
4. **Milestone 4 — `leakReportFor`.** `std::vector<Leak> leakReportFor(const std::vector<DeviationRecord>&, const GameRules&)`: drop plays whose per-unit delta is `< EPS`; group the survivors into **maximal runs of consecutive records sharing `(dealerUpValue, isPair, pairValue, bet)`**; per group `dollars = Σ (delta_i × bet_i)`, `plays` = count, `firstIndex` = index of the group's first record, and the representative fields (`playerValue`, `isSoft`, `actionTaken`, `bestAction`, `evDelta`) come from the group's largest-delta play. Sort **descending by `dollars` with `std::stable_sort`** so equal-dollar leaks keep input order. Assert the tie-break with `firstIndex`.
5. **Milestone 5 — grouping.** Make the split-hand test green (two consecutive records from one split hand → one entry, `plays == 2`, dollars summed).
6. **Milestone 6 — suppression.** Make the epsilon test green, and add the H17 test: the shift moves every `actionEV` level by exactly `-0.00191` and leaves `leakDollars` **identical** under H17 vs S17, because a leak is a delta and a uniform shift cancels.
7. **Prove the table test non-vacuous.** After it is green, change exactly one module cell (`HIT[8][8]` → `-0.240000f`), rebuild, confirm the exhaustive HIT test goes red, restore the cell, rebuild, confirm green. Record the red output in `RESULT.md`.
8. **Re-run the full suite:** `cmake --build build -j4 && ctest --test-dir build --output-on-failure`, then `ctest --test-dir build -N | tail -1`. The count must be ≥ 508 + the number of TEST_CASEs you added, and everything green.
9. Write the proof into `.summaries/0.5/RESULT.md`: the three open-decision answers, the red-first output, the mutation proof, the final test count, and the doc correction from (b). **Run no harness command** (`hetero_*`); `cmake`/`ctest` only.

The twelve test names, exactly (so the acceptance grep finds them):
1. `ActionEV: every STAND cell matches the published infinite-deck reference` (60 cells, enumerated)
2. `ActionEV: every HIT cell matches the published infinite-deck reference` (170 cells)
3. `ActionEV: every DOUBLE cell matches the published infinite-deck reference` (170 cells)
4. `ActionEV: every SPLIT cell matches the published infinite-deck reference` (100 cells)
5. `ActionEV: the table is a constant expression` (uses the header's `static_assert` plus a `constexpr` read)
6. `leakDollars prices a hand-built DeviationRecord to an exact dollar figure` — hard 12 v 2, taken `'S'`, bet 25, `rules.dealerStandsOnSoft17 = true` → `Approx(0.98485).margin(1e-4)`
7. `A deviation that won money still prices as a leak: won is not an input` — hard 16 v 7, taken `'S'`, bet 50, `won = true` → `Approx(3.0298).margin(1e-4)`, and the same record with `won = false` gives the identical figure
8. `surrenderType None produces no surrender delta` — hard 16 v 10, taken `'R'`, bet 100: with `SurrenderType::None`, `leakDollars == 0.0f` and `leakReportFor` is empty; with `SurrenderType::Late` and taken `'S'`, `leakDollars == Approx(4.0430).margin(1e-4)`
9. `leakReportFor ranks by dollars descending with a stable tie-break` — records [16 v 7 `'S'` bet 50 → 3.0298, 15 v 4 `'S'` bet 100 → 21.8264, 16 v 7 `'S'` bet 50 → 3.0298] → order `[21.8264, 3.0298, 3.0298]` with `firstIndex` `[1, 0, 2]`
10. `a split hand's several plays sum to ONE hand-level leak` — 18 v 10 `'H'` bet 100 (46.9370) + 17 v 10 `'H'` bet 100 (16.4742), consecutive → one entry, `plays == 2`, `Approx(63.4112).margin(1e-3)`; plus 19 v 6 `'H'` bet 100 → a second entry, size 2
11. `near-zero deltas are suppressed under ActionEV::EPS` — hard 12 v 4, taken `'S'`, bet 100: `leakDollars == Approx(0.2474).margin(1e-4)` (raw, positive) and `leakReportFor` returns empty
12. `the H17 rule shift moves every EV by -0.00191 and leaves the leak unchanged` — soft 18 v 2 stand: S17 `0.121742`, H17 `Approx(0.119832).margin(1e-6)`; `leakDollars` equal under both rule sets

Compare floats with `Catch::Approx(...).margin(1e-6)` for table cells and `1e-4`/`1e-3` for dollar figures. Include `<catch2/catch_all.hpp>` and `"ActionEV.hpp"`; you need no `Game`, no `test_support.hpp`, and **no HOME guard** (process-scope isolation already covers every test process).

## Acceptance
- The table test went red first (missing-header compile failure recorded) and is green; **every cell** of STAND, HIT, DOUBLE, SPLIT is covered exhaustively — enumerated, not sampled (700 cells).
- The four named cases are green by name: exact price (0.98485), lucky-deviation negative EV (3.0298, `won` ignored), surrender-off no delta, equivalent-actions suppressed.
- The split-hand grouping (`plays == 2`, one entry) and the stable tie-break (`firstIndex` order) are asserted.
- The table compiles as `constexpr` (`static_assert` in the header) and the mutation proof shows the exhaustive test goes red when one cell is changed.
- The suite is at or above 508 and green; `include/ActionEV.hpp` and `src/ActionEV.cpp` exist and are registered; `test_action_ev.cpp` is registered and appears in `ctest -N`.
- The module includes no window/graphics header and takes no game-object reference.
- All four post-round checks pass: the module+test registration grep; `ctest --test-dir build -N | grep -q test_action_ev`; `! grep -rn "SFML\|Game&" include/ActionEV.hpp src/ActionEV.cpp`; `n=$(ctest --test-dir build -N | grep -c "Test *#"); test "$n" -ge 508`.
- `RESULT.md` answers (a), (b), (c) with the two site names, the epsilon rationale, and the reference-set name + edition.

## Guardrails
- **The literal strings `SFML` and `Game&` must not appear anywhere in `include/ActionEV.hpp` or `src/ActionEV.cpp` — not even in a comment.** Postcheck 3 greps for them. Write "no window types, no graphics headers, no game-object reference" in prose; never the acronym.
- Pure module: include only `GameRules.hpp`, `GameRecord.hpp`, `<vector>`, `<algorithm>`, `<cstddef>`, `<limits>`. No `Game.hpp`, no SFML header, no `nlohmann/json.hpp` include of your own, no global mutable state.
- `include/ActionEV.hpp` must compile under **C++17** (the `Blackjack2` target is C++17; only the test target is C++20). Use `inline constexpr` for the arrays; no C++20-only syntax in the header.
- Do **not** widen `GameRules` and do not add fields to `DeviationRecord` — read the existing fields only.
- Do not add, remove, rename or reorder any `AppMode`, `Tab`, `ShoeMode`, `MenuOption` or `Source` value — that is B1b, and it appends, never inserts.
- No new profile fields, no schema change, no serialization edits, no new persisted data.
- ASCII only in any string literal.
- One item only: B1a. No surface, no dashboard, no visual script, no docs edit, no "Drill these" seam (it belongs to B5), no `BetPolicy` extraction, no second currency.
- Keep the suite green at every commit; never finish with a lower test count than 508.
- Commit message: `feat(B1a): ActionEV pure module -- exhaustive EV table, leakDollars, ranked leakReportFor with stable tie-break`. Leave `git status --porcelain` clean apart from the handoff artifacts.

## Do NOT touch
- `src/Game.cpp`
- `src/HandEvaluator.cpp`
- `include/Game.hpp`
- `src/StatsDashboard.cpp`
- `include/StatsDashboard.hpp`
- `src/HUD.cpp`
- `src/GameRenderer.cpp`
- `.summaries/0.4/IDEAS.md`
- `.summaries/0.5/NEXT_STEPS.md`
- `include/nlohmann/json.hpp`

## Carry over
- B1b owns the surface: the A9 answer (where the report lives — `Tab::Leaks` appended to `StatsDashboard::Tab`, and note `StatsDashboard::Tab` is NOT the history-browser source switch, which is `enum class Source` in `include/HistoryBrowser.hpp`), the honesty label `"approximate, count ignored"` **in the panel**, and naming the mode being priced (rule 4: career `longHistory` is Regular-only).
- B1b must build the `DeviationRecord` list from recorded shoes at read time, because `DeviationRecord` is not serialized — the per-play action letters live in `HandOutcome::actions`, with `wager`/`won`/`surrendered` beside them.
- The grouping key `(dealerUpValue, isPair, pairValue, bet)` over consecutive runs is a stated limitation: two adjacent hands at the same table with the same dealer up-card, pair shape and bet merge into one row. When B1b builds records from shoes it can supply a real hand id; the API should take it then.
- `leakDollars` ignores `rec.won` by design, and `rec.bet` is the pre-action stake — the published DOUBLE EVs already carry the doubled stake. Do not "fix" the missing ×2.
- The H17 shift is a level, not a delta: it moves every EV by −0.00191 and cancels out of every leak. Any future per-rule pricing must be a per-action modifier, not a uniform shift.
- `IDEAS.md` #3's "soft 18 vs 2 is EV-equivalent" is false in the infinite-deck set (delta 0.058838/unit); B1b must record the correction in place.
- The reference set is S17 + infinite deck; the shipped default table is H17. The honesty label covers removal effects and count.
