# TASK: C1d — restore the halted C1d work, finish the Hands-tab feed, and turn the 7 red gates green (nothing else)
## Files in scope
- `src/StatsDashboard.cpp`
- `include/StatsDashboard.hpp`
- `include/ChartPrimitives.hpp`
- `include/PresentationLayout.hpp`
- `src/InputHandler.cpp`
- `tests/test_stats_batching.cpp`
- `tools/visual_check/check_dashboard_hands.py`
- `tools/visual_check/README.md`
- `.summaries/0.6/RESULT_C1d.md`

**DROPPED from the manifest's SCOPE**
- `include/GameRecord.hpp` — read-only this round: the row builders live on `StatsDashboard`, and the record's fields plus `computeCareerStatsHistory`'s streak semantics are fixed. Declaring it would make `scope_complete` demand a change to a file that must not change (the prior round was scored `do_not_touch_clean FAIL` on exactly this class of collision).
- `CMakeLists.txt` — no new test TU: all three tagged groups go into the already-registered `tests/test_stats_batching.cpp` (`CMakeLists.txt:228`). A declared file that is never edited is a FAIL, so it is not declared and must not be edited.

## Read first
- `.summaries/0.6/PHASE_C1d.md` lines 1-14 — the HARD_RULES every 0.6 round inherits (append-only enums, world units, ASCII, the floor-is-not-the-gate rule)
- `.summaries/0.6/PHASE_C1d.md` lines 44-53 — FIRST_RED_TEST, the 7 milestones and the open decisions you must answer in the report
- `.summaries/0.6/PHASE_C1d.md` lines 71-72 — DONE_WHEN, and the rule that the report goes in `.summaries/0.6/RESULT_C1d.md` and never in the repo-root `RESULT.md`
- `include/StatsDashboard.hpp` lines 1-145 — the `Tab` enum (:59-66, last value `Leaks`, append-only), `ComputedStats` (:92-118: it carries per-round nets and NO per-hand wagers), `feed()`, the Progress tab's accessors
- `include/StatsDashboard.hpp` lines 190-308 — the C1a/C1c one-builder contract to copy: `formatLeakRows`/`leakRows` (:196-230) and the `*ForTest()` accessor convention (:234-280)
- `include/ChartPrimitives.hpp` lines 1-108 (whole) — `chart::frame`/`Range`/`Extreme` exist; the smoothing helper does NOT exist and goes here, header-inline, because `src/ChartPrimitives.cpp` is off-limits
- `src/StatsDashboard.cpp` lines 1-92 — includes, `worldDrawSize()` (the world-units basis), `centeredTitle`, `shoesForSource`
- `src/StatsDashboard.cpp` lines 93-150 — `feed()`: exactly what `ComputedStats` does and does not carry (no wagers → the Hands builder needs its own stored shoe history)
- `src/StatsDashboard.cpp` lines 661-740 — `formatLeakRows()` (:668) / `leakRows()` (:688): the ONE pure builder shared by draw and test that milestone 2 names
- `src/StatsDashboard.cpp` lines 741-932 — `draw()`: the tab bar (:755-777, bounds name `Tab::Leaks`), the hand-typed Overview row list (:781-815), the last-10 Hands list (:817-848), the Profits curve + bars (:850-906), the hint line (:921-931)
- `src/StatsDashboard.cpp` lines 1123-1198 — `drawLeaksTab()`: how a panel draws from its builder + `leakLayout` bands + an empty-state line
- `include/GameRecord.hpp` lines 30-82 — `PlayerStats`: every field the Overview must enumerate, including the streak fields
- `include/GameRecord.hpp` lines 135-170 — `HandOutcome` (`wager`, `payout`, `won`, `surrendered`, side-bet fields) and `RoundRecord`: the recorded bets the streak sums are built from
- `include/GameRecord.hpp` lines 327-424 — `computeCareerStatsHistory`: the streak semantics the builder must match byte-for-byte (:368-374 — win = `won && net > 0`, loss = `!won`, a push breaks both, a run never crosses a shoe boundary)
- `include/PresentationLayout.hpp` lines 374-470 — `kLeakRowMinPitch` + `leakLayout()` (:397): the pitch / `visibleRows` / overflow model to clone for the Hands and Overview stacks
- `include/PresentationLayout.hpp` lines 719-760 — `progressPanelLayout()`: the tab-bar-height derivation a new panel band must reuse
- `tests/test_stats_batching.cpp` lines 1-60 — the file you extend: `humanHand(cards, wager, payout, won)`, `roundOf()`, `diverseShoe()` are the fixtures to reuse
- `tests/test_stats_batching.cpp` lines 240-258 — the end of the file, where the three tagged groups get appended
- `include/PlayerProfile.hpp` lines 128-142 — `getLongHistory()` returns a const reference: the read-once-at-entry feeder
- `src/InputHandler.cpp` lines 218-240 — `case MenuOption::Statistics`: the dashboard entry, where the Hands feeder goes
- `src/InputHandler.cpp` lines 889-935 — `processStatsDashboardEvents`: keyboard-only today, no mouse branch; the pane click goes here
- `src/InputHandler.cpp` lines 1450-1475 — the repo's click→world hit-test idiom (`game.window.mapPixelToCoords(sf::Mouse::getPosition(game.window))`), never window pixels
- `src/SessionLifecycle.cpp` lines 165-212 — READ ONLY: the entry point that calls `feed()` / `setProgressData()` / `setLeakShoes()` once at entry; the shape a new feeder copies
- `include/Serialization.hpp` lines 43-72 — READ ONLY, off-limits: the exact key list `to_json(PlayerStats)` writes; the Overview completeness golden list is hand-written from this
- `tools/visual_check/_TEMPLATE.py` lines 1-136 (whole) — the eight rules every on-screen check obeys; read this, not four peer scripts
- `tools/visual_check/check_progress_legibility.py` lines 1-60 and 244-330 — the closest peer: resolving the `Statistics` row by name, pressing Right to land on a tab, seeding a career profile, counting gold pixels
- `include/LayoutDump.hpp` lines 30-70 — `MenuOption::Statistics` → the `"Statistics"` row name the on-screen check resolves BY NAME
- `tools/visual_check/README.md` lines 59-63 — the "What each script proves" table header; add exactly one row for the new script

NEVER open: `src/GameRenderer.cpp` (27,599 tok), `src/Game.cpp` (26,860), `src/InputHandler.cpp` whole (17,697 — ranges only), `include/Game.hpp` (16,703), `include/nlohmann/json.hpp` (~230,000 tok, LARGER THAN THE WHOLE WINDOW — opening it dies HTTP 400), `include/Serialization.hpp` outside 43-72, `src/SessionLifecycle.cpp` outside 165-212, `.summaries/0.4/CONTEXT.md`, `.summaries/0.5/NEXT_STEPS.md`, `.summaries/0.5/LEDGER.md`, anything under `build/`. Estimated ranged read ≈ 23,600 tok.

## Do exactly
0. **Restore the halted attempt before writing anything.** Run exactly these two commands, then `git status --porcelain` and confirm the nine paths are modified/created:
   - `git apply /home/william-ament/.cache/hetero_phase/halted/C1d-20261124-191152/work.patch`
   - `cp -a /home/william-ament/.cache/hetero_phase/halted/C1d-20261124-191152/untracked/tools/visual_check/check_dashboard_hands.py tools/visual_check/check_dashboard_hands.py`
   The patch applies clean against HEAD `faba163` (verified). It carries `chart::movingAverage`, the Hands/Overview builders, the `smoothingMode` symbol, the three tagged test groups, the pane-click branch and the on-screen script. **Do not rewrite, reformat, rename or "tidy" any of it** — the round that died at 95 % of its read budget is the one that rewrote it.
1. **Write the failing test FIRST and confirm it is red.** The restored file already carries the three tagged groups; after the restore, build and run the gates and record the red state verbatim in `.summaries/0.6/RESULT_C1d.md`. Name the first red case: **`Profits:smoothing: movingAverage is identity at window 1 and never leaves the input range`** in `tests/test_stats_batching.cpp` — it is red because `chart::movingAverage` does not exist in the pre-restore tree, so the TU does not compile and `ctest -R "Profits:smoothing:"` reports no tests. Then add the **one** case the prior attempt never wrote (step 2's defect): `Hands:extremes: the tab is fed the recorded shoes at entry, not an empty history` — a test that builds a `StatsDashboard`, calls `setHandsHistory(shoe)` with the fixture shoe from step 1's namespace, and asserts `handsRows()` is non-empty and contains the four group headings; it must be red before step 2's feeder exists and green after.
2. **The minimal change: wire the Hands feeder.** In `src/InputHandler.cpp`, inside `case MenuOption::Statistics` (around :223-229, immediately after `game.startStatsSession();`), read the profile **once** into a local by value (`const PlayerProfile entered = game.players[0].getProfile();` — `getProfile()` returns by value, never bind it to a `const auto&`) and call `game.statsDashboard->setHandsHistory(entered.getLongHistory());`. This is the defect that made the prior round die: the builder existed, the tests called it directly, and the live tab stayed empty.
3. **Re-run the full suite** and the gates: `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure -E "Bench"`, then each of the seven feature gates in Acceptance. `build/` must be re-synced by the build step before the `-R` gates run — `ctest -N` reports what the build dir discovered, and a stale dir reports a stale count.
4. Record in `.summaries/0.6/RESULT_C1d.md` (that file only — never the repo-root `RESULT.md`, which every round that rewrote it destroyed its predecessors' reports): the smoothing algorithm and window chosen; the list of stats deliberately NOT shown on Overview with the reason for each; the red-first output from step 1; the on-screen run at `:97` at 1280×800 and 900×560 with its non-vacuity proof (stub `handsRows()` to the old last-10 list, watch the streak probes go red, restore, re-run green); and the note that the Hands feeder sits in `InputHandler.cpp` because `src/SessionLifecycle.cpp` is off-limits this round.

## Acceptance
- All three tagged groups went red first and are green: `Profits:smoothing:`, `Hands:extremes:`, `Overview:complete:`.
- `bash -c 'grep -q smoothingMode src/StatsDashboard.cpp && echo "smoothing is a pure testable symbol"'` passes — and the token `smoothingMode` appears in `src/StatsDashboard.cpp` only as code, never inside a comment.
- `ctest --test-dir build -R "Profits:smoothing:" 2>&1 | tail -4 | grep -q "100% tests passed"` passes; likewise for `-R "Hands:extremes:"` and `-R "Overview:complete:"`.
- `grep -q "Hands:extremes:" tests/test_stats_batching.cpp` and `grep -q "Overview:complete:" tests/test_stats_batching.cpp` both pass.
- `test -f tools/visual_check/check_dashboard_hands.py` passes, the script is listed in `tools/visual_check/README.md`'s table, and it measures at 1280×800 and 900×560 (never the 1600×900 design size) with a recorded red run.
- Smoothing toggles on a left click inside the Profits plot rect, the mode is named on screen, and the helper is pure and window-free; the Hands tab shows the 5 biggest winners, the 5 biggest losers and both streaks with the SUM of the recorded wagers in each run; Overview lists every stat the record carries, with each deliberate omission printed as a "not shown" row with its reason.
- The new `Hands:extremes:` feeder case is green — the tab is fed at entry, so the feature is reachable on screen, not only from a test.
- Suite at or above the starting count, and `n=$(ctest --test-dir build -N | grep -c "Test *#")` is `-ge 608` (the harness's floor at `af48711`; it counts tests, it is not the feature gate, and no floor number goes in the report).
- The developer's real profile is byte-identical across the run; `git status --porcelain` shows only the nine scope paths plus the orchestrator's own `.summaries/0.6/LEDGER.md` / `PHASE_LEDGER.md` / `TASK.md`.

## Guardrails
- Gates RUN their cases: the `-R "<tag>"` checks are the feature gate; the `-ge 608` floor is a FLOOR that counts tests and is green by design — do not rebuild, rewrite or tidy anything that satisfies it, and do not write a floor number into the report.
- Append, never insert: `Tab`'s last value today is `Leaks` (`include/StatsDashboard.hpp:59-66`); every range bound must name the LAST value. Same rule for `AppMode`, `MenuOption`, `ShoeMode`. No new enum value is needed for this item — the smoothing mode is a property of the panel, not a new mode.
- Layout in WORLD units through `worldDrawSize()` / `mapPixelToCoords`, never window pixels; legibility measured at 1280×800 and 900×560. ASCII only into `sf::Text`.
- One engine, one RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`; `persistsProgress()` is the ONE profile predicate. No new RNG, no second engine.
- `Player::getProfile()` returns BY VALUE — read it once at entry, never per frame (the B28 defect), and never bind it to a reference.
- A POSTCHECK that greps a file for a token: that token must not appear in a comment in that file (`smoothingMode` in `src/StatsDashboard.cpp`).
- The report goes in `.summaries/0.6/RESULT_C1d.md`; the harness folds it into the repo-root `RESULT.md` after the leg. Do NOT rewrite the repo-root `RESULT.md`.
- Stay inside the read list: the prior round failed `read_budget` at 480,845 chars (~120,211 tok, 95 % of the window) across 26 files. Ranged reads only for the big files; no scratch files under `/tmp` as a substitute for reading; no whole-file read of `src/InputHandler.cpp`.
- One item only: no C1a/C1b/C1c/C2x/C3x/C4x work, no "while I'm here" changes, no Profits redesign beyond smoothing (the operator said Profits "is okay for now").
- Run the visual script ONE at a time on `:97`; prove every probe non-vacuous by breaking the code and watching it go red, then restore.

## Do NOT touch
- `src/ChartPrimitives.cpp`
- `src/ActionEV.cpp`
- `include/ActionEV.hpp`
- `src/GameRenderer.cpp`
- `include/Game.hpp`
- `src/PlayerProfile.cpp`
- `include/Serialization.hpp`
- `include/nlohmann/json.hpp`
- `.summaries/0.4/CONTEXT.md`
- `.summaries/0.5/NEXT_STEPS.md`
- `.summaries/0.5/LEDGER.md`
- `include/GameRecord.hpp` (read-only: the builders live on `StatsDashboard`; the record's fields and `computeCareerStatsHistory`'s streak semantics are fixed)
- `CMakeLists.txt` (no new test TU; `tests/test_stats_batching.cpp` is registered at :228)
- `src/SessionLifecycle.cpp`, `src/Game.cpp`, `include/PlayerProfile.hpp`, `include/LayoutDump.hpp`, `include/Constants.hpp`
- `tests/test_progress_tab.cpp`, `tests/test_chart_primitives.cpp`, `tests/test_leak_report.cpp`
- `tools/visual_check/harness.py`, `tools/visual_check/_TEMPLATE.py`, `tools/visual_check/check_progress_legibility.py`, `tools/visual_check/check_leak_legibility.py`
- `include/StatsDashboard.hpp`'s `Tab` enum ordering and the `ProgressChartSpec` / `leakRows` / `formatLeakRows` / `leakLayoutForTest` members (the C1c/C1a contracts — extend the file, do not rewrite those)
- the repo-root `RESULT.md` (one shared file; a round that rewrites it erases its predecessors)

## Carry over
- The prior C1d leg is preserved at `/home/william-ament/.cache/hetero_phase/halted/C1d-20261124-191152`; its `work.patch` applies clean at HEAD `faba163` (verified with `git apply --check`) and its untracked copy carries the 17,420-byte `check_dashboard_hands.py`. Restore first, do not re-author.
- That leg's acceptance FAILs were `gate_passed`, `do_not_touch_clean` (it edited `include/StatsDashboard.hpp` and `tests/test_stats_batching.cpp`, which the prior TASK.md listed under Do NOT touch — this TASK.md does not), `read_budget` (120,211 tok), `reads_from_read_list` (it opened `/tmp/f.cpp`, `/tmp/fmt.cpp`, `/tmp/probe_hands.py`, `CMakeLists.txt`, `include/Game.hpp`, `include/PlayerProfile.hpp`), and `coder_finished_clean` (it died mid-round).
- The functional gap that round died on: `setHandsHistory()` was never called from any live entry point, so the Hands tab drew an empty panel while every headless case passed. Step 2 closes it.
- `chart::movingAverage` is added header-inline in `include/ChartPrimitives.hpp` because `src/ChartPrimitives.cpp` is off-limits; `chart::frame`/`Range`/`Extreme` already exist there.
- The Hands tab needs per-hand **wagers**, which `ComputedStats` does not carry — that is why `setHandsHistory(const std::vector<ShoeRecord>&)` is a separate feeder, stored by value, read once at entry.
- Streak semantics must match `computeCareerStatsHistory` byte-for-byte: win = `won && net > 0`, loss = `!won`, a push breaks both runs, a run never crosses a shoe boundary; a streak row's value is the sum of the recorded `wager` fields, never a figure derived from the net. Ties break with `std::stable_sort` over the record's own (shoe, round, hand) order.
- Next round that touches the dashboard: the Hands feeder should move from `src/InputHandler.cpp` (`case MenuOption::Statistics`) to sit beside `setProgressData`/`setLeakShoes` at `src/SessionLifecycle.cpp:176-207`, so all three feeders share one entry point.
- The Overview completeness case is a deliberate tripwire: a new `PlayerStats` field with no row turns it red. That is the intended behaviour, not a regression.
