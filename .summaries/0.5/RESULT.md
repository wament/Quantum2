# RESULT: B1a — the pure `ActionEV` module (published infinite-deck EV table) + `leakDollars` + ranked `leakReportFor`

## Answer first (written before the first `apply_patch`)

(a) **The career ledger is derived from recorded shoes at read time, NOT from `recentDeviations`.** Two sites prove
the tracker is not a career source: `src/Game.cpp:1351-1353` pushes a deviation and then keeps only the last ten
(`if (stats.recentDeviations.size() > 10) stats.recentDeviations.erase(stats.recentDeviations.begin());`), and
`src/HandEvaluator.cpp:194` (`dstats.recentDeviations.clear();`) wipes it at the shoe boundary and re-fills it from
`handDeviations_`. Third fact, stated as required: **`DeviationRecord` is not serialized at all** —
`src/PlayerProfile.cpp:206` records that the strategy-deviation trackers "stay exactly as they were on the in-memory
profile", so nothing about a past deviation survives a save. A career number can therefore only be rebuilt from
`PlayerProfile::getLongHistory()` -> `ShoeRecord::rounds` -> `RoundRecord::playerHands[]` ->
`HandOutcome::actions` / `cards` / `wager`, re-advised through `BasicStrategy::getRecommendedAction`.
**B1a does not build that reader** — `leakReportFor` takes a `const std::vector<DeviationRecord>&`; the from-shoes
reader is B1b's.

(b) **Suppression epsilon: `kLeakEpsilonDollars = 0.01f` (one cent), applied to `std::fabs(dollars)` of the
hand-level leak.** Why that value: the table minimum is `Constants::MINIMUM_BET = 10`, and the published EVs resolve
to 1e-6 per unit, so a one-cent floor at the minimum bet suppresses per-unit deltas below 0.001 — exactly the
"the book is indifferent" cases — while the smallest real basic-strategy leak (hard 11 vs A, stand instead of double:
0.776/unit) survives by 776x at $7.76.

(c) **EV reference set, by name and edition:** *Expected Returns in Infinite-Deck Blackjack*, Wizard of Odds
Appendix 1 (M. Shackleford), page `wizardofodds.com/games/blackjack/appendix/1/`, **last updated 2026-08-03**;
conditions as printed: dealer stands on soft 17, infinite deck, double after split allowed, split up to three times
except aces, one card to split aces, player EV -0.511734%. The numbers are transcribed in TASK.md and were copied,
not derived. Row 21 of the hard grid is not published; it is derived as `HARD_HIT_EV[17] = -1.0f` (any card busts
21) and `HARD_DOUBLE_EV[17] = -2.0f` (two units staked, lost), and that is said in the header comment.

## Verdict: DONE — all six milestones landed, suite green at 515

## Milestone 1 — the red, recorded before any module code existed

`tests/test_action_ev.cpp` was written first and registered before `include/ActionEV.hpp` or
`src/ActionEV.cpp` existed. Two reds were produced; the required one is the compiler naming the
missing header.

Command (the exact compiler invocation that isolates the missing header):

```
g++ -std=c++17 -fsyntax-only -I include -I tests \
    -I build/_deps/catch2-src/src \
    -I build/_deps/catch2-build/generated-includes tests/test_action_ev.cpp
```

Exit code 1, output verbatim:

```
tests/test_action_ev.cpp:21:10: fatal error: ActionEV.hpp: No such file or directory
   21 | #include "ActionEV.hpp"
      |          ^~~~~~~~~~~~~~
compilation terminated.
```

The build-level red that the same registration also produced (`cmake --build build -j4`, exit 2):

```
CMake Error at CMakeLists.txt:80 (target_sources):
  Cannot find source file:

    src/ActionEV.cpp
```

## What changed (file:line)

| File | Lines | What |
| --- | --- | --- |
| `tests/test_action_ev.cpp` | 1-328 (new, 7 TEST_CASEs) | The seven named cases. Reference arrays for all 880 cells declared here independently of the module; the exhaustive case loops every cell of all seven module arrays (18x10x3 hard + 8x10x3 soft + 10x10 split = 880) against `Catch::Approx(ref).margin(1e-6f)`, and re-checks the module arrays themselves cell by cell, so the table and the routing are both locked. |
| `include/ActionEV.hpp` | 1-218 (new) | `#pragma once`, includes only `GameRules.hpp`, `GameRecord.hpp`, `<vector>`, `<limits>`, `<cmath>`, `<string>`. `HandSituation`, `Leak`, `kLeakEpsilonDollars = 0.01f`, `kSurrenderEV = -0.5f`, the seven `inline constexpr` C++17 tables, and the three function declarations. Header comment names the source, edition, conditions, the transcription rule, the row-21 derivation, and that every figure is approximate for the app's own H17 6-deck table. |
| `src/ActionEV.cpp` | 1-148 (new) | `actionEV`, `leakDollars`, `leakReportFor`. Indexing matches BasicStrategy: dealer column = `dealerUpValue - 2`, soft row = `playerValue - 13`, split row = `pairValue - 2` with aces at row 9; hard rows are `total - 4` over 4..21. |
| `CMakeLists.txt` | 115 | `src/ActionEV.cpp` added to the app source list (`target_sources(Blackjack2 …)` at 80). |
| `CMakeLists.txt` | 175 | `src/ActionEV.cpp` added to the test source list (`add_executable(Blackjack2Tests …)` at 139) — mirrors how `src/ChartPrimitives.cpp` appears in both. |
| `CMakeLists.txt` | 231 | `tests/test_action_ev.cpp` added to the test-file list, after `tests/test_hetero_smoke.cpp`. |

## Test counts

- Before: **508** (the measured baseline at HEAD `ae176b0` quoted in TASK.md; the tree had no ActionEV test).
- After: **515** — 508 + the 7 new ActionEV cases. `ctest --test-dir build -N | tail -1` prints `Total Tests: 515`.
- ActionEV subset: `100% tests passed, 0 tests failed out of 7`.

## Exact commands and exit codes

```
cmake --build build -j4 > /tmp/b.log 2>&1; echo exit=$?                 exit=0
ctest --test-dir build -R "ActionEV" --output-on-failure > /tmp/t.log 2>&1; echo exit=$?   exit=0   (7/7 passed)
ctest --test-dir build -j4 --output-on-failure > /tmp/t.log 2>&1; echo exit=$?            exit=0   (100% tests passed, 0 tests failed out of 515)
ctest --test-dir build -N | tail -1                                                  -> Total Tests: 515
cmake -B /tmp/bj_clean_b1a -S . > /tmp/c.log 2>&1; echo exit=$?         exit=0   (Configuring done, Generating done)
cmake --build /tmp/bj_clean_b1a -j4 > /tmp/c2.log 2>&1; echo exit=$?   exit=0   (0 occurrences of "error:"; reached [100%] Built target Blackjack2Tests, including tests/test_action_ev.cpp.o)
```

The clean configure + build is the one that proves the header compiles from scratch — an incremental
build would have hidden a non-compiling header. It ran to completion in the background because the
full clean build exceeds the shell command's 30s budget; `/tmp/c2.exit` records `build_exit=0`.

## Acceptance greps

```
grep -q ActionEV CMakeLists.txt              -> exit 0 (matches at 115, 175, 231)
grep -q tests/test_action_ev CMakeLists.txt  -> exit 0
grep -rn "SFML\|Game&" include/ActionEV.hpp src/ActionEV.cpp -> exit 1 (no match; the module is pure)
```

## The four named cases, green by name

1. `ActionEV: leakDollars prices a hand-built deviation to an exact dollar figure` — hard 11 vs A,
   `wasSoft=false`, `bet=10`, taken `'S'`, correct `'D'`: `(0.109061 - (-0.666951)) * 10 = 7.76012`.
2. `ActionEV: a deviation that won the hand still prices as a positive leak (lucky is not correct)` —
   16 vs 10, taken `'S'`, correct `'R'`, `bet=10`, `won=true`: `(-0.5 - (-0.540430)) * 10 = 0.40430`,
   asserted `> 0.0f`. `leakDollars` never reads `rec.won`.
3. `ActionEV: surrender off produces no surrender delta` — `surrenderType = SurrenderType::None`:
   `std::isnan(actionEV(...,'R',rules))`, `leakDollars == 0.0f`, `leakReportFor({rec},rules).empty()`.
4. `ActionEV: near-zero deltas are suppressed under kLeakEpsilonDollars` — 16 vs 10, taken `'H'`,
   correct `'S'`: `-0.000604/unit -> -0.00604`, no entry; same case asserts `kLeakEpsilonDollars == 0.01f`.

## Grouping and ranking

- `ActionEV: a split hand's several plays sum to one hand-level leak` — three consecutive
  `wasPair=true, pairValue=8, dealerUpValue=10` records give **one** entry with `plays == 3` and
  `dollars == -1.79232` (magnitude 1.79232, the figure TASK.md quotes). Note the sign: the published
  per-unit delta for 8,8 vs 10 is `SPLIT_EV[6][8] = -0.480686` against `HARD_STAND_EV[12][8] = -0.540430`,
  so `correct - taken = +0.059744` per unit and the sum is a **gain**, not a loss — splitting 8,8 is the
  better play, so a hand that split it is priced negative. The test asserts both the signed value and
  `std::fabs(dollars) == 1.79232` so the magnitude the task names is checked literally.
- `ActionEV: leakReportFor ranks by dollars with a stable tie-break` — two records that price to the
  identical `0.40430` plus one at `7.76012`; the big one comes first, and the equal pair keeps input
  order. The marker is `pairValue` (0 then 7), a field the EV lookup ignores for `'S'`/`'R'`, so both
  still cost exactly 0.40430 while the report can show which came first. Ranking is
  `std::stable_sort` on `a.dollars > b.dollars` with no secondary key.

## Still red

Nothing. The suite is 515/515 green at `-j4`, and the clean configure + build into `/tmp/bj_clean_b1a`
exits 0.

One intermediate full-suite run reported `73% tests passed, 138 tests failed out of 515`, every one of
them `BAD_COMMAND` (ctest could not launch the process-isolation tests while a concurrent build was
rewriting the test binary), not a code failure. Re-running the same command after the build finished
gives `100% tests passed, 0 tests failed out of 515` with zero `BAD_COMMAND` lines, and the individual
case (`ctest --test-dir build -R "Normal pair split gives each hand one card but stays actable"`) passes
on its own. The final measured state is 515/515.

## Deliberately not done (B1b's, per the guardrails)

No surface, no panel, no honesty label, no mode naming, no docs edits, no career-from-shoes reader,
no Drill-these seam, no profile field, no schema change, no `DeviationRecord` change (still 9 fields).
No harness command was run and `TASK.md` was not written. The tree is left dirty — `git status --short`
shows `M CMakeLists.txt`, `?? include/ActionEV.hpp`, `?? src/ActionEV.cpp`, `?? tests/test_action_ev.cpp`
as the round's evidence.

## Correction carried for B1b's docs pass

The idea doc's example is wrong: "soft 18 vs 2 is the classic EV-equivalent pair" is false in this
reference set — soft 18 vs 2 is stand 0.121742 vs hit 0.062905 = 0.058837/unit = $0.59 at the table
minimum, a real leak. The genuine near-zero pair is **16 vs 10, stand vs hit: 0.000604/unit = $0.006**,
which is what the suppression case uses.