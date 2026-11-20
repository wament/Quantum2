# PHASE B — the 0.5 slate, as Step 0 rounds

**Manifest layout — read this first.** This file is the index and the shared rules. The
Step 0 blocks live in **one manifest per item**, because a single Part B document would run
past the size that made the first A1 round die reading its own scope:

| Manifest | Item | Sub-rounds |
|---|---|---|
| `PHASE_B1.md` | **#3 Leak Report** (M) | B1a pure module · B1b surface + docs |
| `PHASE_B2.md` | **#1 Decision Fork** (L) | B2a pure module · B2b mode + state machine · B2c drawing + on-screen |
| `PHASE_B3.md` | **determinism harness** (S) | B3 (one round) |
| `PHASE_B4.md` | **#2 Simulation Lab** (L) | B4a `BetPolicy` extraction · B4b `Simulator` module · B4c surface |
| `PHASE_B5.md` | **#8 Practice Tool** (S) | B5a rename + chooser · B5b `HUDState` mask + scorer |
| `PHASE_B6.md` | **#7 Achievements & Challenges** (M) | B6a `Challenge` + manager · B6b screen + toast |

Run one manifest at a time — the order is a sequence, not a menu:

```bash
python3 hetero_overnight.py --manifest .summaries/0.5/PHASE_B1.md --cascade --retry-passes 1 --yes
```

**Why sub-rounds at all.** `NEXT_STEPS.md`'s rule is *one feature per round*, and that rule
is right. It is not in conflict with the round-size arithmetic: a feature is one **commit
series**, and each commit in that series is one **round** with its own red test, its own
gate, and its own measurement. `NEXT_STEPS.md` says so itself for B4: *"First commit is the
extraction, not the simulation… It lands in this round, as its own commit, before any
simulation code exists."* Splitting is how that instruction gets executed instead of
aspirated.

## The arithmetic, measured at `df2959d` (suite 508/508)

The coder's window is `n_ctx 131,072` — about **126.2k usable** after Cline's own prompt.
The read budget stays **≤ 25k tokens** at any window size, for the reason PHASE_A.md rule 1
records: a bigger window does not fix a reading round, it enlarges it.

**The files that will eat a window if opened whole** (chars, ≈ tokens at 4/char):

| File | Chars | ≈ tokens |
|---|---|---|
| `include/nlohmann/json.hpp` | 919,975 | **225k — NEVER open** |
| `src/GameRenderer.cpp` | 86,822 | 21.2k |
| `src/Game.cpp` | 81,532 | 19.9k |
| `src/InputHandler.cpp` | 52,240 | 12.8k |
| `include/Game.hpp` | 50,605 | 12.4k |
| `src/Replay.cpp` | 42,113 | 10.3k |
| `src/HUD.cpp` | 41,621 | 10.2k |
| `src/StatsDashboard.cpp` | 28,316 | 6.9k |
| `src/SessionLifecycle.cpp` | 28,856 | 7.0k |
| `.summaries/0.4/IDEAS.md` | 137,870 | **33.7k — range-read only** |
| `.summaries/0.5/NEXT_STEPS.md` | 67,635 | 16.5k — range-read |
| `.summaries/0.5/context_concise.md` | 51,073 | 12.5k — range-read |
| `tools/visual_check/README.md` | 19,976 | 4.9k — range-read |

`include/Game.hpp` is where `enum class AppMode` lives (`Game.hpp:8`), so **every** surface
round touches a 12.4k-token file: read the enum by range, never whole.

**Small enough to read whole, and they are the ones that matter:**
`include/BettingHandler.hpp` 1,656 · `src/BettingHandler.cpp` 1,541 ·
`include/BasicStrategy.hpp` 2,682 · `include/Deck.hpp` 3,449 · `src/Deck.cpp` 6,310 ·
`include/HUDState.hpp` 4,777 · `include/ReplayLayout.hpp` 7,025 · `CMakeLists.txt` 8,986.

## Thresholds measured in this session, not remembered

Every `POSTCHECK` in the B manifests asserts one of these. Rule 13: a threshold you
remember is a claim; a threshold you ran is a measurement.

| Threshold | Measured value | Where it came from |
|---|---|---|
| suite count floor | **508** | `ctest --test-dir build -N` after a build of the current tree. Measured at `df2959d`; re-measured at `7928e27` = 508. **A count read from `build/` without building is a snapshot of the LAST BUILD, not of the tree** — `build/` was reporting **522** here because B1a's round built 14 tests and its work was then preserved. `hetero_phase.sync_build()` now rebuilds incrementally before every baseline and prints the correction. |
| `Achievement::Id` count | **12**, `FirstDeal` … `DeviationFree` | `include/Achievement.hpp` |
| menu rows | **11**, tab-separated: `main<TAB>5<TAB>StrategyTrainer<TAB>420.00` | `./build/Blackjack2 --print-layout=1600x900` — **tabs, not spaces, and no `y=` prefix** |
| ctest test names | descriptive **sentences**, not file names — e.g. `AchievementManager defines all 12 achievements, none unlocked initially` | `ctest --test-dir build -N` — `ctest -R test_achievements` matches **nothing** |
| `"Practice Basic Strategy"` sites | **1** | `grep -rn` over `src include tools` — the rename is one string, as B5 claims |
| test files | **53** | `tests/*.cpp` |
| `random_device` in tests | **3 files**: `test_strategy_trainer` · `test_analytics` · `test_shoe_import` | B3's targets |
| `startNewShoeForTest` | **3 test files** + `include/Game.hpp` | B20's flake path |
| `DeviationRecord` fields | **9** | `include/GameRecord.hpp` — matches B1's list |
## The rules every B round inherits

These are the Part A lessons, stated once here so no item manifest repeats them.

0. **Never pipe a `grep` to `head` in a POSTCHECK.** `grep X f | head -2 && echo ok` returns
   **head's** exit status, so it is green when the file does not exist and the grep matched
   nothing. Four of the Part B postchecks were vacuous this way on the first draft. Use
   `grep -q`/`grep -qE` with no pipe, or count with `grep -c` and `test` the number.
   Every Part B postcheck is run **today** by the manifest validator: a feature-asserting
   check that is green before the feature exists is a defect in the manifest, not a pass.
1. **Read plan is binding.** `READ_BUDGET` names the files and the ranges. A file listed as
   "never open" is not opened. `read_budget` measures the union of lines admitted per file
   and fails hard past 60% of the live window.
2. **The write count is the progress signal.** A round that reads for 20 iterations and
   makes 0 `apply_patch` calls is drifting. Watch `python3 hetero_trace.py coder --tools`.
3. **Never write `TASK.md`, never run the harness.** `task_md_intact` is HARD. A `DONE_WHEN`
   proof is a thing the coder *records*, never a thing it *executes* (rule 12 of PHASE_A).
4. **No mutating git.** `head_unchanged` is HARD. `git status`/`diff`/`log` are fine.
5. **`--print-layout` is the only geometry oracle.** Rows are resolved **by name**, never by
   index or hard-coded pixel (U15's retired scripts are the cautionary tale).
6. **A new on-screen check ships with the feature it checks**, driven by
   `tools/visual_check/harness.py` on `:97`, one script at a time.
7. **The eight rules of `ideas/_rules.md` are law.** Headless-testable core; the guest rule
   (`persistsProgress()` false, ephemeral, byte-identical-profile test); the seed is frozen;
   one feature per commit series; naming functions over line numbers.
8. **A9's decisions are answered in the idea's own opening report**, in `RESULT.md`, before
   the code. #12 stays unanswered (deferred with the postponed #10).

## Halt policy for Part B

Part A proved the pattern: **a round can ship complete work and score FAIL.** The cascade
flag (`--cascade`) lets the queue continue past a halt; `NEEDS-REVIEW` commits are the
rescue. For Part B, run with `--cascade --retry-passes 1` and read
`.summaries/0.5/NIGHT_REPORT.md` in the morning — it is written after every pass now.

Before resuming anything, read the item's `POSTCHECK` lines in the log. All green means the
work landed; commit it and move on.

