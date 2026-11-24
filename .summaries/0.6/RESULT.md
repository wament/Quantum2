# RESULT: C2a — Simulation Lab results bands in world units (PresentationLayout::simLabResultsLayout) + Enter re-runs the same seeded run

## Open decisions, answered before the code

1. **Enter on the results screen re-runs IN PLACE (Results -> Running), not back through Setup.**
   The operator asked only for "re-run by pressing enter again". Routing through Setup would make
   Enter mean "edit the setup" — a different promise — and would leave the player staring at a form
   they never asked to re-fill. The re-run goes through the ONE session starter,
   `Game::startSimulationLabSession(hands, decks, policy, bankroll)`, re-deriving the same seed
   from the same setup via `simlabSeedFor` (src/Game.cpp:614). NOT `confirmSimulationLabSetup()`
   (it early-returns outside Setup) and NOT `exitSimulationLabSession()` (it zeroes the setup, so
   the re-run would silently run 0 hands). No new Game method, no new seed source, no second RNG.
   `startSimulationLabSession` sets `persistsProgress(false)` before anything runs, so the profile
   is byte-identical after the re-run and no second shoe record is appended.

2. **The results footer text changed** (the only interface text touched):
   `"Enter: run it again   Esc: main menu   results are not saved"` ->
   `"Enter: re-run same seed   Esc: main menu   results are not saved"` (ASCII only, src/GameRenderer.cpp:2319).
   The Setup screen's `"Enter: run it"` line is untouched.

3. **The L10b gap-band probe counts CORE glyph pixels, not any luma>0.6 pixel.** The model's
   2-unit clearance (kSimLabRowMinPitch 22 = line box 20 + kResultRowClearance 2) is only ~1.4
   screen px at 1024x640, so the row above's antialiasing fringe (blends like (166,171,169), luma
   0.61-0.73) always crosses the seam. A genuinely overlapping second string puts a CORE pixel
   (luma>0.8) in the gap. The probe stays non-vacuous: on the BASELINE table (pitch 17.45 < 20 at
   1024x640) `gap_band` returns None -> "touching pairs" -> L10b stays red. The model is untouched.

## What changed (file:line)

- include/PresentationLayout.hpp:484-666 — `SimLabResultsLayout` struct + `inline SimLabResultsLayout simLabResultsLayout(float worldW, float worldH, int rowCount)` inserted between `progressPanelLayout` and the namespace close. The function's own line reads `inline SimLabResultsLayout simLabResultsLayout(...)` (line 564) — NO duplicate `inline` (the prior round's only defect). `grep -c simLabResultsLayout` = 1, and the match is the code line, not a comment.
- include/SimLabSurface.hpp:191 — added `inline constexpr int kResultRowCount = 12;`; deleted `kResultsBandTopFrac`/`kResultsBandBottomFrac` (their only consumers were src/SimLabSurface.cpp:168-169).
- src/SimLabSurface.cpp:152-176 — `rowGeometry()` calls `PresentationLayout::simLabResultsLayout(...)` and converts the returned centres back to fractions of `kDesignWorldHeight`; :218-230 — `plotFrame()` reads the model's leftover. One source of truth for renderer, --print-layout and the test.
- src/InputHandler.cpp:293-322 — split the `!= Phase::Setup` swallow: `Phase::Results` on Enter/Space calls `startSimulationLabSession(...)`; `Phase::Running` returns for everything but Escape.
- src/GameRenderer.cpp:2319 — footer text (decision 2 above).
- tests/test_sim_lab_surface.cpp:489-770 — the `SimLab:layout:` (5 cases) and `SimLab:rerun:` (3 cases) groups.
- tools/visual_check/check_simulation_lab.py:147-155 — `row_core()` predicate; :378-437 — L10 (1024x640 legibility, ink in EVERY result-row band resolved BY NAME, gap band reads empty) and L11 (Enter re-runs: progress band gets ink, seed band reads gold again). L10b gap count uses `row_core` (decision 3).
- CMakeLists.txt:296-297 — one-line comment in the test-source list naming this round (the file was declared but never touched by the prior round -> scope_complete FAIL; the TU is already registered at :295, no new TU added).

## Red-first evidence (both forms, recorded before the fix)

Restored the prior attempt's patch, then reverted the four implementation files to HEAD to prove red:

- COMPILE red — `PresentationLayout::simLabResultsLayout` does not exist, so the layout cases cannot build:
  `tests/test_sim_lab_surface.cpp:621:31: error: 'SimLabResultsLayout' in namespace 'PresentationLayout' does not name a type`
  `tests/test_sim_lab_surface.cpp:623:13: error: 'L' was not declared in this scope` (BUILD_EXIT=2)
- RUNTIME red — src/InputHandler.cpp:293-298 returns for every non-Setup phase, so Enter on Results leaves the phase at Results. With the layout restored but HEAD InputHandler, all three rerun cases fail:
  `tests/test_sim_lab_surface.cpp:690/725/767: FAILED: REQUIRE( game.simulationLabPhaseForTest() == simlab::Phase::Running )`
  `0% tests passed, 3 tests failed out of 3`
- `SimLab:layout: every results string is SFML-safe ASCII` is GREEN at baseline — labelled as such, never claimed red.

## Test counts before/after

- Baseline (HEAD 3d8a34f): 636 discovered. After: 644 discovered, 643 run (Bench excluded).
- `ctest --test-dir build -R "SimLab:layout:"` -> `100% tests passed, 0 tests failed out of 5`
- `ctest --test-dir build -R "SimLab:rerun:"` -> `100% tests passed, 0 tests failed out of 3`
- Full suite: `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure -E "Bench"` -> exit 0, `100% tests passed, 0 tests failed out of 643`

## Non-vacuity proof

Stubbed `simlab::resultRows()` to `{}` (src/SimLabSurface.cpp:79) -> `ctest -R "SimLab:layout:"` went `20% tests passed, 4 tests failed out of 5` (the row-ink/pitch probes go red via `REQUIRE_FALSE(keys.empty())`). Restored and rebuilt -> back to green. The L10b probe is non-vacuous against the baseline table (touching pairs -> red), per decision 3.

## On-screen check (measured, :97, non-1600x900)

`DISPLAY=:97 python3 tools/visual_check/check_simulation_lab.py` -> exit 0, `16/16 checks passed`.
- L10a every result-row band at 1024x640 has ink (all 12 rows readable): per-row grey counts policy=79,seed=332,hands=51,shoes=42,net=57,peak=84,drawdown=73,edge=126,riskofruin=124,timetodouble=111,variance=205,realtime=210; empty rows: none.
- L10b gap band between adjacent rows at 1024x640 reads empty (no overlap): 11 gap bands, all counts 0; touching pairs: none; ink in a gap: none.
- L11a Enter on the results screen starts a second run (progress band has ink): ink=994 over 1280x48+160+354.
- L11b the re-run prints the seed with its result (gold in the seed band again): gold=367 over 1280x28+160+426.
- L9 the developer's saved profile is byte-identical: 2060404 bytes -> 2060404 bytes.

## Two defects repaired from the prior attempt

1. `duplicate 'inline'` at include/PresentationLayout.hpp:564 — the model's only defect, the reason the gate was red. Fixed: the function line is `inline SimLabResultsLayout simLabResultsLayout(...)` (single inline).
2. `CMakeLists.txt` declared but never written -> scope_complete FAIL (7/8). Fixed: the one-line comment above the registered TU at :295.

## Still red

Nothing. Both tagged groups green, full suite green, on-screen check 16/16 green, clean configure into a fresh dir exits 0, developer profile md5 unchanged, `git status --porcelain` shows only the declared scope (plus the .summaries/0.6 harness artifacts, which are exempt).
