# TASK: B4c — finish the Simulation Lab surface: restore the halted attempt, make the gate green, ship check_simulation_lab.py, mark IDEAS.md #2 Built

## Files in scope
- include/SimLabSurface.hpp
- src/SimLabSurface.cpp
- include/Game.hpp
- src/Game.cpp
- include/GameRenderer.hpp
- src/GameRenderer.cpp
- include/InputHandler.hpp
- src/InputHandler.cpp
- include/LayoutDump.hpp
- CMakeLists.txt
- tests/test_sim_lab_surface.cpp
- tests/test_layout_dump.cpp
- tests/test_menu_navigation.cpp
- tests/test_rendering.cpp
- tools/visual_check/check_simulation_lab.py
- tools/visual_check/README.md
- .summaries/0.4/IDEAS.md
- .summaries/0.5/NEXT_STEPS.md
- .summaries/0.5/RESULT.md
- Everything else is off-limits. Manifest amendment (SCOPE widened, nothing narrowed): the block's `include/ChartPrimitives.hpp`, `include/StatsDashboard.hpp`, `src/StatsDashboard.cpp` are DROPPED — this round consumes `ChartPrimitives` read-only and writes no StatsDashboard file; ten files the round must write are ADDED (the three surface files, the two renderer headers/sources, the two input-handler files, `LayoutDump.hpp`, the three existing test TUs, the visual-check README). No POSTCHECK and no DO_NOT_TOUCH entry was removed. TIMEOUT should be read as 5400 (the prior leg died at 4200).

## Read first
- .summaries/0.5/TASK.md whole — this file, first, always
- include/SimLabSurface.hpp 1-171 — the surface API you restore and draw from (rows, seed line, series, geometry, setup rows)
- src/SimLabSurface.cpp 79-126, 217-300 — the row table and the demo run body; grep the rest, never read it whole
- tests/test_sim_lab_surface.cpp 1-120, 260-403 — the nine cases you must turn green; read the middle ONLY if a case fails
- include/Game.hpp 9-70, 265-300 — AppMode/MenuOption (append points) and the *ForTest block you extend
- src/Game.cpp 550-575, 918-940 — the insertion point after `replayForkStudyLabelForTest` and `update()`'s mode switch
- include/GameRenderer.hpp 18-60, 100-120, 205-240, 270-300 — mainMenuItems, ModeEntry, the presentation seam, the private draw declarations
- src/GameRenderer.cpp 1-30, 118-140, 1690-1715, 1890-1913 — includes, modeTable tail, the menu-label switch, the file tail
- include/InputHandler.hpp 25-50 — where the Lab's handler is declared
- src/InputHandler.cpp 1-30, 185-210, 390-410 — includes, the menu-option cases, processEvents' mode switch
- include/LayoutDump.hpp 20-143 — menuOptionName + dump(), where the Lab's rows are emitted
- include/ChartPrimitives.hpp 30-100 — frame/range/isFlat/scaleX/scaleY/polyline/runningPeak/drawdownBands/bucketExtremes (read-only)
- include/BetPolicy.hpp 1-60, 85-140 — BetPolicyId, betPolicyName, the four policy ctors
- include/Deck.hpp 1-50 — create/shuffleWithSeed/draw/empty/reachedCutCard
- include/PresentationLayout.hpp 45-90, 105-125 — RowBand/hitTestRowBand, menuHoverMarker, isSfmlSafeAscii
- include/Constants.hpp — grep `MINIMUM_BET|MAXIMUM_BET|NUM_DECKS|BLACKJACK_PAYOUT|AUTO_SAVE_EVERY_HANDS` then ±6; grep `STARTING_BANKROLL` in `GameConfig` then ±6
- tests/test_rendering.cpp 20-45, 60-100 — expectedBackdrops() and driveInMode, both of which gain a row
- tests/test_menu_navigation.cpp 1-60 — the 11-row expected array that becomes 12
- tests/test_layout_dump.cpp 1-30, 90-120 — the MenuOption coverage case
- tests/test_support.hpp — grep `class IsolatedHome|profilePath|seed_deck|settleRound|make_card` then ±8 (do not read whole)
- tests/test_persists_progress.cpp 55-160 — the three-phase byte-identical shape your case 8 copies
- tools/visual_check/harness.py 119-160 — layout(), row_y(), world_to_screen(), win_size()
- tools/visual_check/check_leak_report.py 40-140 — the band_geom/ae_num/mean_luma/launch/stop template to copy
- tools/visual_check/README.md 129-160 — the row-name rule and the traps; add your script's table row at ~line 58
- .summaries/0.4/IDEAS.md 44-50, 246-256 — the #2 menu row to mark Built and the in-place block
- .summaries/0.5/NEXT_STEPS.md 614-660 — the B4 section to strike; also 311-316 (A7's stale row)
- .summaries/0.5/ideas/02-the-simulation-lab-monte-carlo.md whole — the idea, end to end
- .summaries/0.5/ideas/_rules.md whole — the eight rules every idea inherits
- Grep, never read whole: `src/Game.cpp` (89 KB), `src/GameRenderer.cpp` (92 KB), `src/InputHandler.cpp` (60 KB), `include/Game.hpp` (55 KB), `.summaries/0.4/IDEAS.md`, `.summaries/0.5/NEXT_STEPS.md`, `include/nlohmann/json.hpp`, `.summaries/0.4/CONTEXT.md` (forbidden). The list above is a ceiling, not a mandate — read the ranges, then grep.

## Do exactly
1. **Write the failing test FIRST and confirm it is red.** Copy the preserved test TU into place and register it, without any implementation:
   `cp -a /home/william-ament/.cache/hetero_phase/halted/B4c-20261120-225640/untracked/tests/test_sim_lab_surface.cpp tests/`
   add `tests/test_sim_lab_surface.cpp` to the `Blackjack2Tests` source list in `CMakeLists.txt` (after `tests/test_practice_chooser.cpp`, ~line 254), then `cmake --build build -j8 2>&1 | tail -20`.
   **It must fail to compile: `SimLabSurface.hpp: No such file or directory`.** The test id is `SimLab surface: the results rows come from the run's own data` `[SimLab][Surface]` (tests/test_sim_lab_surface.cpp). Paste the red line into RESULT.md before writing any code.
2. **Answer A9 #5 in RESULT.md first, in its own §0, with the operator's reason — do not re-open it:** the Lab is **a MODE, `AppMode::Simulation`, not a dashboard panel**, because the project's rule is that a thing with its own state machine owns a mode and the Lab has one (setup, run, progress, results). Menu placement: the main-menu row is **appended last**. Record that #12 stays unanswered (deferred with the postponed #10).
3. **Restore the prior attempt — do not rewrite it.** The tree at HEAD contains none of it. The whole-patch `git apply` FAILS on four files, so go per file:
   - clean: `cd /home/william-ament/Documents/Quantum2 && for f in include/Game.hpp include/InputHandler.hpp include/LayoutDump.hpp src/Game.cpp src/InputHandler.cpp .summaries/0.5/NEXT_STEPS.md tests/test_layout_dump.cpp tests/test_menu_navigation.cpp tests/test_rendering.cpp; do git apply --include="$f" /home/william-ament/.cache/hetero_phase/halted/B4c-20261120-225640/work.patch || echo "FAILED $f"; done`
   - untracked: `cp -a /home/william-ament/.cache/hetero_phase/halted/B4c-20261120-225640/untracked/include/SimLabSurface.hpp include/ && cp -a /home/william-ament/.cache/hetero_phase/halted/B4c-20261120-225640/untracked/src/SimLabSurface.cpp src/`
   - partial (produces `.rej`): `for f in CMakeLists.txt include/GameRenderer.hpp src/GameRenderer.cpp .summaries/0.4/IDEAS.md; do git apply --reject --include="$f" <patch>; done` — then hand-merge ONLY the rejected hunks: `src/SimLabSurface.cpp` twice in `CMakeLists.txt` (after `src/BetPolicy.cpp` at ~88 and ~149) and `tests/test_sim_lab_surface.cpp` at ~254; `void drawSimulationLab(Game &game);` in `include/GameRenderer.hpp` between `drawPauseMenu` (283) and `drawSummaryOverlay` (284); in `src/GameRenderer.cpp` the two includes after line 14, the `table[AppMode::Simulation]` row after the `ReplayFork` row (132, before `return table;`), and the `drawSimulationLab` definition appended at the file tail (1913); in `.summaries/0.4/IDEAS.md` the `#2` table row at **line 47** (its slate cell becomes `**Built — B4c · 2026-11-21**`). Delete every `.rej` afterwards.
4. **Register, then build, then make the suite green.** `cmake --build build -j8 && ctest --test-dir build --output-on-failure`. The prior attempt reached 555 registered tests with a **red gate** — find the failing case(s) with `ctest --test-dir build -R "SimLab" --output-on-failure` and fix the **production** code, not the assertion. Deleting or weakening a case to go green is a FAIL; if an assertion is factually wrong (e.g. the sampled-series length formula in case 5), say so in RESULT.md with the measurement.
5. **Fix the results-screen geometry before calling it shipped.** `rowGeometry()` packs 12 rows into world y 0.62–0.86 — an 18 px pitch under 18 pt text, i.e. overlapping rows. Spread the result rows over y 0.60–0.90 on a uniform pitch, draw them at 14 pt, keep the plot frame above them (y 0.40–0.58), and add a headless assertion in tests/test_sim_lab_surface.cpp that consecutive result-row slots are ≥ (font height + 2) world px apart at worldH 900/800/560 (the A5 overlap seam).
6. **Milestones, in order, each verifiable:** (a) the surface test is red → green; (b) A9 #5 recorded as a MODE; (c) `AppMode::Simulation` and `MenuOption::SimulationLab` **appended** (15→16, 11→12) — never inserted, every range bound names the last value; (d) the convergence plot goes through `ChartPrimitives` on the world-units basis (`worldSizeOf(game)`, never window pixels — A3); (e) the seed is printed next to the result on screen; (f) results are **ephemeral** — no `simulations` array, no schema change, `setPersistsProgress(false)` at entry is the whole gate (write + history + achievements), `beginExclusiveSession()` first, refusal recorded by name inside a Daily; (g) the on-screen check.
7. **Ship `tools/visual_check/check_simulation_lab.py`** by copying check_leak_report.py's shape: `import harness as V`, rows resolved BY NAME, crops through `V.world_to_screen`, `V.seed_profile()` temp HOME, one script per run, never Escape at the main menu. Flow: resolve the `main`/`SimulationLab` row from `V.layout("1600x900")` → click it → press `Right` once (hands 0 → 1000; the setup screen refuses an empty run by name) → press `Return` → sleep 2.5 s → results. Checks: **L1** the dump resolves `SimulationLab` by name; **L2** clicking it opens the Lab (header band AE > 0, setup band `simlab/setup_hands` y 0.29–0.37 has ink over the Lab's empty-band baseline at world y 0.88–0.90); **L3** GOLD pixels (r>0.85, g>0.70, b<0.35) in the seed band y 0.645–0.67 > 0; **L4** curve pixels (g>0.65, r<0.75) in the plot band y 0.40–0.58 > 0; **L5** grey ink (luma>0.6) in the headline band y 0.77–0.81 > 0; **L6** a no-input re-capture diffs 0; **L7** drift control — the same seed band on the main menu reads 0 gold; **L8** L3/L4/L5 hold at **1280x800 and 900x560**; **L9** the developer's real profile byte-identical. Print PASS/FAIL per check and a final count.
8. **Prove the check non-vacuous and record the numbers**: stub `simlab::resultRows()` to `{}` → L5 red; stub `simlab::seedLine()` to `""` → L3 red; restore both and re-run. Put the measured luma/gold/green counts and the two break-the-code results in RESULT.md. Add the script's row to the README table (~line 58).
9. **Docs in the same round:** `.summaries/0.4/IDEAS.md` — line 47 row says **Built**, and the in-place block under `## 2.` (restored at ~line 251) records what shipped, what was deliberately NOT built (parallel version, "save this run", the #5 spread designer) and what B4b still owes (`simlab::fromResult`). `.summaries/0.5/NEXT_STEPS.md` — strike B4 (restored hunk) and keep the A7 staleness note.
10. **Full gate:** `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure`, then `-j4`, then a 10× `-j8` soak, `ctest --test-dir build -N | tail -1` (start 559 — never end lower), `md5sum ~/.local/share/blackjack/saves/player_profile.json` before and after, and a clean `cmake -B /tmp/bj_clean_b4c -S . && cmake --build /tmp/bj_clean_b4c -j8` exiting 0. Write RESULT.md. Run no harness command.

## Acceptance
- The surface test went red first (named, with the compiler line in RESULT.md) and is green.
- The results screen renders from `simlab::RunSummary` through the pure helper — one source of truth for draw and test — and the **seed, hands count and real-time estimate are all displayed**, plus realised edge, risk of ruin, expected hands to double and the variance band, with no overlapping rows at 1600x900 / 1280x800 / 900x560.
- The convergence plot is drawn through `ChartPrimitives` on the world-units basis; the plot's series is the ONLY source the renderer feeds.
- `grep -q "Simulation" include/Game.hpp` passes (A9 #5 honoured as a MODE); `grep -rni "seed" src/GameRenderer.cpp | grep -qi "sim"` passes; `test -f tools/visual_check/check_simulation_lab.py` passes; `grep -n "Built" .summaries/0.4/IDEAS.md | grep -qi "simulation"` passes; `! grep -rn "simulations" include/Serialization.hpp` still passes.
- The on-screen check runs on `:97`, resolves every row BY NAME from `--print-layout`, measures at 1280x800 and 900x560, prints PASS/FAIL, and is proven non-vacuous by two recorded break-the-code runs.
- A Lab run leaves the saved profile **byte-identical**; the gate is `persistsProgress()` alone; a Daily refuses the Lab by name.
- Suite green at ≥ 559, clean at `-j4` and `-j8`, 10× soak 10 clean / 0 failing, developer profile md5 unmoved, clean configure into a fresh directory exits 0, `git status --porcelain` empty, IDEAS.md #2 marked Built in place, the A9 #5 answer recorded.

## Guardrails
- **Append, never insert**: `AppMode::Simulation` after `ReplayFork`, `MenuOption::SimulationLab` after `LoadShoeCode`, the menu row last, the label switch and `LayoutDump::menuOptionName` gain a case each. Numeric order drives dispatch and the label tables.
- No schema change of any kind: no `simulations` array, no JSON reader/writer, no new profile field. `setPersistsProgress(false)` is the whole gate — not a tighter autosave cadence, not a per-path conditional.
- No second RNG and no second engine: every shuffle goes through `Deck::create` + `Deck::shuffleWithSeed`; no `std::mt19937` / `std::random_device` / `std::shuffle` in the Lab's code.
- No parallel version, no "save this run", no #5 bet-spread designer, no `GameRules` widening, no new currency, no ghost seat, no `Drill these`/`#12` work, no touching `ChartPrimitives` (read-only consumer).
- Every string reaching `sf::Text` is ASCII (assert `PresentationLayout::isSfmlSafeAscii`); every position is a fraction of `worldSizeOf(game)` — never a window pixel, never a literal in the Python script.
- `update()`'s `AppMode::Simulation` case advances only the Lab and returns before RoundEngine; it must never dereference `replay` (null under `Game(true)`).
- Run visual scripts ONE AT A TIME; never press Escape at the main menu (it closes the window); the Lab's own Escape path exits to the menu and writes nothing.
- One item only. Do not "while I'm here" anything from B4b, B5, B6, A2, A4, A7.
- Read budget: the list above is ~28k tokens; grep the big files. The prior round died after reading 168k tokens — that is the failure to avoid, not the job.

## Do NOT touch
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
- (also off-limits, not in the block: `include/ChartPrimitives.hpp`, `src/ChartPrimitives.cpp`, `include/StatsDashboard.hpp`, `src/StatsDashboard.cpp`, `src/Replay.cpp`, `src/ReplayView.cpp`, `main.cpp`, `include/SessionLifecycle.hpp`, `src/SessionLifecycle.cpp` — read them, write none of them)

## Carry over
- **B4b is NOT in this tree** (`include/Simulator.hpp`, `src/Simulator.cpp`, `tests/test_simulator.cpp` do not exist), so the Lab runs on `simlab::demoSummary` and the results header says `SIMULATION LAB - DEMO (run engine B4b pending)` on screen; `simlab::fromResult(const SimResult&)` is the ONE seam B4b fills — say so in RESULT.md and in NEXT_STEPS.md, and keep the three vacuous DO_NOT_TOUCH paths (they exist nowhere) in the manifest.
- The prior attempt's gate was red at 555 tests with the coder dying mid-round; the four hand-merged files are `CMakeLists.txt`, `include/GameRenderer.hpp`, `src/GameRenderer.cpp`, `.summaries/0.4/IDEAS.md` — record what you repaired there.
- `ChartPrimitives` gains its first live consumer in `drawSimulationLab`, so NEXT_STEPS.md §A7's "no live consumer" row is stale — the file stays do-not-touch.
- The Lab's on-screen route is the appended main-menu row; there is no key binding, and that is the named follow-up, not a defect.
- IDEAS.md #12 stays unanswered (deferred with the postponed #10); A9 #5 is closed with the operator's answer, do not re-open it.
- The suite floor in the postchecks is 508; the measured start count this round is **559** — finish at or above it.
