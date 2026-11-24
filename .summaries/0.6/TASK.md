# TASK: C1c — restore the preserved Progress-tab spec work, prove it red-first, finish the PROGRESS-MEANING table, ship the on-screen check

## Files in scope
- `src/StatsDashboard.cpp` — the `progressChartSpec` builder + `drawProgressTab()` drawing from it
- `include/StatsDashboard.hpp` — the `ProgressChartSpec` struct, the builder, the `*ForTest()` accessor
- `include/PresentationLayout.hpp` — the `progressPanelLayout` band helper
- `tests/test_progress_tab.cpp` — the `Progress:meaning:` cases (TU already registered at `CMakeLists.txt:262`)
- `tools/visual_check/check_progress_legibility.py` — the on-screen check
- `RESULT.md` (repo root) — append the C1c section; the postcheck greps `RESULT.md` with cwd = repo root
- **Dropped from the manifest's SCOPE** (declared there, never written → `scope_complete` FAILS a declared literal file that is untouched): `CMakeLists.txt`, `include/ChartPrimitives.hpp`. The manifest's `.summaries/0.6/RESULT.md` is a handoff artifact (always allowed, never demanded) — do not declare it, do not write it. All three are moved to *Do NOT touch* below. **TIMEOUT raised 4200 → 5400** (investigation round; the prior leg died at the 2700 s wall). Record these amendments in `RESULT.md`.

## Read first
Ranged reads only. Estimated ≈ **22,000 tokens** (wc -c / 4) of the ~126,241 usable, plus the patch apply. The coder re-sends every byte each iteration; the 25,000-token cap is a project rule, not a fraction of the window (PHASE_A.md rule 1).
- `.summaries/0.6/PHASE_C1c.md` lines 15-61 — this item's manifest block: milestones, FIRST_RED_TEST, POSTCHECKs, DONE_WHEN
- `.summaries/0.6/critiques.MD` whole (3,079 B) — the operator's own words; line 7 is this item
- `.summaries/0.6/NEXT_STEPS_06.md` lines 20-60 — the verdict token `PROGRESS-MEANING:` (column 0) and the build-dir-sync note the `-R` gate depends on
- `src/StatsDashboard.cpp` lines 1-22 — the includes: `ChartPrimitives.hpp` and `PresentationLayout.hpp` are already in
- `src/StatsDashboard.cpp` lines 55-92 — `shoesForSource()`: source → recorded-shoe vector
- `src/StatsDashboard.cpp` lines 213-275 — the progress accessors (`progressCareerSeries`, `progressLiveSeries`, `progressLiveLabel`, `progressSourceLabel`): the builder's insertion point
- `src/StatsDashboard.cpp` lines 682-835 — the Progress hint line and `drawProgressTab()`: every string the tab draws, the drawdown shading, the max/min bucket strokes, the two empty-state lines
- `include/StatsDashboard.hpp` lines 55-175 — the `Tab` enum (append-only, last value `Leaks`), `ProgressData`, the two-axis SOURCE/SCOPE contract, the progress accessors
- `include/StatsDashboard.hpp` lines 200-263 — the `*ForTest()` block and the private members
- `include/ChartPrimitives.hpp` whole (5,665 B) — `frame`/`Range`/`Extreme`/`bucketExtremes`/`runningPeak`/`drawdownBands`/`careerSeries`: what the tab actually plots (read-only)
- `tests/test_progress_tab.cpp` whole (8,090 B) — the six existing `[ProgressTab]` cases and the `dataWith()` / `shoeEndingAt()` / `asciiOnly()` helpers the new cases reuse
- `include/PresentationLayout.hpp` lines 100-135 — `isSfmlSafeAscii`, the U13 guard to assert on every new string
- `include/PresentationLayout.hpp` lines 440-485 — the tail of the namespace: the insertion point for the band helper
- `tests/test_presentation_layout.cpp` lines 505-545 — the A5 `Layout overlap Progress` case: it asserts **literals** (0.28/0.55, 0.66/0.90), so it stays green when the draw site moves; record the staleness in `RESULT.md`, edit nothing
- `tools/visual_check/harness.py` lines 1-60 and 100-190 — `DISPLAY`, `seed_profile`, `key`, `shot`, `layout`, `row_y`, `world_to_screen`, `win_size`
- `tools/visual_check/check_leak_legibility.py` lines 1-40 — the peer's docstring: the check list and the non-vacuity recipe
- `tools/visual_check/check_progress_legibility.py` whole (17,228 B, **after** the restore) — the preserved on-screen check; read it before editing it
- `.summaries/0.5/ideas/06-bankroll-chart-tab-shelved-2026-11-13-the-.md` lines 1-30 — the shelved entry: the operator's 2026-11-13 report on this tab
- `.summaries/0.5/ideas/_rules.md` lines 1-45 — the rules every change inherits (mode labelling, world units, ASCII, one RNG)
- `RESULT.md` lines 1-30 — the C1b report's shape (`VERDICT:` / `EVIDENCE` at column 0); append, never rewrite
- `CMakeLists.txt` lines 255-270 — confirm `tests/test_progress_tab.cpp` is in the source list at `:262`; edit nothing

NEVER open: `include/nlohmann/json.hpp` (~230,000 tok — larger than the whole window, HTTP 400), `src/GameRenderer.cpp` (110,374 B), `src/Game.cpp` (107,441 B), `include/Game.hpp`, `src/ChartPrimitives.cpp`, `include/Constants.hpp`, `include/HistoryBrowser.hpp`, `include/GameRecord.hpp`, `tests/test_analytics.cpp`, `tools/visual_check/retired/**` (pixel-driven, retired — a trap, not a model), `tools/visual_check/README.md`, `build/` logs, `.summaries/0.4/CONTEXT.md`, `.summaries/0.5/NEXT_STEPS.md`, `.summaries/0.5/LEDGER.md`. **Do NOT `cat` the preserved `work.patch` (58,960 B) — apply it.**

## Do exactly
0. **State first, before any code** (opening report, then into `RESULT.md`): `git rev-parse --short HEAD` (expect `b76b5e5`), `n=$(ctest --test-dir build -N | grep -c "Test *#")` (expect **623**), and the four RED checks run verbatim — all four are RED on the clean tree today, including `ctest --test-dir build -R "Progress:meaning:"` which prints `No tests were found!!!`. The preserved attempt at `/home/william-ament/.cache/hetero_phase/halted/C1c-20261124-123855` is **complete**: its `MANIFEST.txt` records all five postchecks green and tests 623→630; the round died on the 2700 s leg wall plus three bookkeeping gates (`scope_complete` on two declared-untouched files, `do_not_touch_clean` on an in-scope file listed under Do NOT touch, `read_budget`/`whole_file_reads` at 103% of the window). `git apply --check` on its `work.patch` passes today. **Restore, do not re-derive.**
1. **Write the failing test FIRST and confirm it is red.** Apply only the test hunk:
   `git apply --include=tests/test_progress_tab.cpp /home/william-ament/.cache/hetero_phase/halted/C1c-20261124-123855/work.patch`
   then `cmake --build build -j8 2>&1 | tail -30`. Confirm **RED**: the compile fails naming `ProgressChartSpec` as not a member of `StatsDashboard` (`grep -n progressChartSpec src/StatsDashboard.cpp` is empty today). The seven cases are named `Progress:meaning: every chart the tab draws is named by a spec with title, quantity, unit and range`, `Progress:meaning: no chart is drawn without a title`, `Progress:meaning: the drawdown shading is a named element with its own legend line`, `Progress:meaning: the max and min strokes collapse to one series when a bucket is one shoe wide`, `Progress:meaning: every spec string is ASCII-safe`, `Progress:meaning: the label bands do not overlap at 1280x800 and 900x560`, `Progress:meaning: an empty chart says what is missing and over what range`. Paste that red output into `RESULT.md` as `EVIDENCE[red-run]` **before** touching any production code.
2. **Restore the rest**: `git apply --exclude=tests/test_progress_tab.cpp <same patch>` and `cp -a /home/william-ament/.cache/hetero_phase/halted/C1c-20261124-123855/untracked/tools/visual_check/check_progress_legibility.py tools/visual_check/check_progress_legibility.py`. Do not rewrite, reformat or "tidy" the restored code, tests, bands or script — the two checks that are green by construction (the suite floor at 623 ≥ 608, and the `-R` gate once these cases exist and pass) must not be rebuilt.
3. **Add the one missing piece**: the manifest's FIRST_RED_TEST demands the tab's vocabulary be *printed*, and the preserved `RESULT.md` stops at "Filled in below once the builder compiles". Append one printing case to `tests/test_progress_tab.cpp`, named `Progress:meaning: print every string the tab draws at 1280x800 and 900x560`, that walks `progressChartSpecForTest()` and prints, per element, `id | title | y: <yQuantity> in <unit> | <xRange> | legend` at both non-1600×900 world bases. Run `./build/Blackjack2Tests "Progress:meaning: print*" -s 2>&1 | sed -n '1,120p'` and paste the dump into `RESULT.md` under `EVIDENCE[strings]`. The dump is generated by the test, never hand-written.
4. **The per-chart meaning table** (milestone 2): the preserved `RESULT.md` section already carries nine `PROGRESS-MEANING:` lines at column 0 plus the `PROGRESS-MEANING: CALL:` line. Verify each against the code you just restored (`src/StatsDashboard.cpp:711-835`, `include/ChartPrimitives.hpp`, `src/SessionLifecycle.cpp` as cited) and against the printed dump; correct any line the code contradicts. The call is **label-all**: every element plots a real quantity over a real range, so nothing is deleted this round; the two REMOVE recommendations (the max/min strokes, and the bottom live chart, which plots the window you had to leave to open the dashboard) go to the operator for confirmation. Do not delete a chart — the item's rule is that removal requires evidence it plots nothing.
5. **The on-screen check** (milestone 4): run it **once, in the foreground, with a hard timeout** — `DISPLAY=:97 timeout 300 python3 tools/visual_check/check_progress_legibility.py` — at 1280×800 and 900×560. Record the PASS/FAIL line in `RESULT.md`. Prove non-vacuity: stub the `top-career-curve` title draw in `drawProgressTab()`, rebuild, confirm P3's gold probe goes red while P4/P5/P7 stay green, record that red run, restore, rebuild. **Never loop the script in the background** — the prior round burned its budget on six `setsid` launches. If it cannot pass, record the failure and its reason; do not chase it.
6. **Re-run the full suite exactly once, at the end**: `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure -E "Bench"`, then `ctest --test-dir build -N | tail -1` and `ctest --test-dir build -R "Progress:meaning:" 2>&1 | tail -4`. If `-R` matches nothing, `cmake -B build` first — the build dir reports what it *discovered*. Record the counts. `RESULT.md` is written **incrementally** (steps 1, 4, 5), not at the end: a killed leg must still leave the call on the record.
7. Run the four postchecks verbatim and paste their output into `RESULT.md`. Commit nothing — the driver commits.

## Acceptance
- The `Progress:meaning:` cases went **red first** (compile failure naming `progressChartSpec`) and are green, and `ctest --test-dir build -R "Progress:meaning:" 2>&1 | tail -4` prints `100% tests passed` — that is the feature gate; counting tests is never the gate (trap 32).
- `grep -q progressChartSpec src/StatsDashboard.cpp` passes — every chart is named by a testable spec, and the token appears in **code** (a function definition and call sites), never only in a comment in that file.
- `grep -q "^PROGRESS-MEANING:" RESULT.md` passes: one line per drawn element (`top-career-curve`, `top-drawdown-shading`, `top-maxmin-strokes`, `bottom-live-curve`, `top-empty-line`, `bottom-empty-line`, `top-axis-caption`, `bottom-axis-caption`, `hint-line`) with plots / x range / y quantity + unit / LABEL-RELABEL-REMOVE verdict, plus the `PROGRESS-MEANING: CALL:` line phrased for the operator to confirm.
- Every drawn chart carries a **title, y quantity, unit and x range** on screen; the drawdown shading is named on a legend line; the two axes (SOURCE = which recorded history, SCOPE = this shoe vs this session) are stated in plain words matching the controls; labels are world-unit positioned and ASCII-safe; bands are disjoint at 1280×800 and 900×560.
- `tools/visual_check/check_progress_legibility.py` exists, runs on `:97` at a non-1600×900 size, prints PASS/FAIL, exits non-zero on failure, and its non-vacuity red run is recorded.
- Suite ≥ 623 (the 608 floor at `af48711` is the harness's — never write a floor number into `RESULT.md`); the developer's profile md5 unchanged; proof in `RESULT.md`; run no harness command.

## Guardrails
- Gates RUN their cases; a `-R` that matches nothing is RED, not green. Point-in-time claims are `git cat-file -e <sha>:<path>`, never `! test -f <path>` (trap 31).
- **Append, never insert**: `Tab`'s last value is `Leaks` (`include/StatsDashboard.hpp:59-66`); same for `AppMode`, `MenuOption`, `ShoeMode`. Every range bound names the LAST value.
- **WORLD UNITS, never window pixels** — draw into `worldDrawSize(window)`; ASCII only into `sf::Text` (U13). **NEVER touch `~/.local/share/blackjack/saves/`**; no per-test `$HOME` guard.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`; a session that must not touch the profile uses the one predicate `persistsProgress()`. This round runs on pure data — no `Game&`, no window in the tests.
- Do not paper over a presentation problem with a headless test: the spec builder is asserted headlessly **and** the drawn result is measured on screen — both halves.
- A screenshot is evidence only if rows are resolved by name from `--print-layout`, crops are world-unit, probes are drawn-colour with a paired control, and one script runs at a time on `:97`.
- Do NOT remove, reword, narrow or re-scope a POSTCHECK or DO_NOT_TOUCH entry — acceptance compares those sets before and after and a shrink is a hard FAIL. SCOPE may grow for a file you discover you must write; record it.
- One item only: no "while I'm here" work in the Profits tab (C1d), the Hands tab, the Overview tab, the Leaks tab, the A5 mirror case, or any other C-series item.
- Do not commit, do not amend, do not move HEAD; do not delete the halted cache directory — the queue owns it.

## Do NOT touch
- `src/ChartPrimitives.cpp`
- `src/GameRenderer.cpp`
- `include/Game.hpp`
- `src/PlayerProfile.cpp`
- `include/Serialization.hpp`
- `include/nlohmann/json.hpp`
- `.summaries/0.4/CONTEXT.md`
- `.summaries/0.5/NEXT_STEPS.md`
- `.summaries/0.5/LEDGER.md`
- `CMakeLists.txt` (added: `tests/test_progress_tab.cpp` is registered at `:262`; a declared file that is never edited is a `scope_complete` FAIL)
- `include/ChartPrimitives.hpp` (added: dropped from scope — the spec struct lives in `StatsDashboard.hpp`; the module keeps `drawProgressTab()` as its only consumer)
- `src/Game.cpp`, `src/InputHandler.cpp`, `src/SessionLifecycle.cpp` (read-only evidence: the controls and the `ProgressData` feed, not this round's work)
- `tests/test_presentation_layout.cpp` (the A5 `Layout overlap Progress` mirror — stays green on its literals; record its staleness, edit nothing)
- `tests/test_analytics.cpp` (47,621 B, zero value here)
- `tools/visual_check/retired/check_progress_tab.py`, `tools/visual_check/retired/README.md` (pixel-driven, retired — not a model, not evidence)
- `tools/visual_check/harness.py`, `tools/visual_check/README.md` (the harness is shared; the README table row is recorded in Carry over, not written)
- `.summaries/0.6/RESULT.md` (the handoff artifact; the postcheck greps the repo-root `RESULT.md`)
- `.summaries/0.6/LEDGER.md`, `.summaries/0.6/PHASE_LEDGER.md`, `.summaries/0.6/TASK.md` (pre-dirty by the orchestrator, not this round's)

## Carry over
- The operator confirms the label-vs-remove call; if the bottom (live) chart is removed later, its removal is its own item — the series source (`game.shoe_`/`game.session_` at `src/SessionLifecycle.cpp:193-194`) and the S control (`src/InputHandler.cpp:839`) go with it.
- `tests/test_presentation_layout.cpp:509` `Layout overlap Progress` mirrors the OLD fractions (0.28/0.55, 0.66/0.90) as literals; the draw site now derives from `PresentationLayout::progressPanelLayout`, so the mirror is stale (it stays green — it asserts its own arithmetic). Its own comment names the fix: extract the bands and read them from the layout.
- `tools/visual_check/README.md`'s "What each scripts proves" table owes a row for `check_progress_legibility.py` (C1a owes one for `check_leak_legibility.py` too) — not in scope this round, so record it, don't write it.
- `progressPanelLayout` is the band model C1d (Profits smoothing / Hands / Overview) should reuse — the Profits tab's two charts at `src/StatsDashboard.cpp:624-680` carry the same unlabelled-chart defect and are C1d's, not this round's.
- The halted dir `/home/william-ament/.cache/hetero_phase/halted/C1c-20261124-123855` is the source of this round's work; leave it in place for the queue to retire.
- The prior round's three bookkeeping failures are the reason it halted, not the feature: keep the scope list to files you actually write, keep every Do NOT touch path a real repo-relative path that exists and is NOT in scope, and keep the read list ranged.
