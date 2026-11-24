# TASK: C2a — Simulation Lab results bands in world units (PresentationLayout::simLabResultsLayout) + Enter re-runs the same seeded run

## Files in scope
- include/PresentationLayout.hpp
- include/SimLabSurface.hpp
- src/SimLabSurface.cpp
- src/GameRenderer.cpp
- src/InputHandler.cpp
- tests/test_sim_lab_surface.cpp
- tools/visual_check/check_simulation_lab.py
- CMakeLists.txt
- `.summaries/0.6/RESULT.md` (the handoff artifact — write your report there; it is exempt from `scope_respected`)

## Read first
Read ONLY these ranges, in this order. The prior attempt is a patch file, not applied code — the tree at `3d8a34f` is clean, so every line below is the ORIGINAL code.
- `/home/william-ament/.cache/hetero_phase/halted/C2a-20261124-211149/work.patch` — **restore it, do not read it.** `cd /home/william-ament/Documents/Quantum2 && git apply /home/william-ament/.cache/hetero_phase/halted/C2a-20261124-211149/work.patch` puts 4 of 5 postchecks green in one command. Reading it whole costs ~11k tokens for zero new information.
- include/SimLabSurface.hpp lines 105-187 — the surface API, the row/plot accessors, and the two band fractions you replace
- src/SimLabSurface.cpp lines 130-232 — `rowGeometry()` / `slotYAt()` / `setupRowYAt()` / `plotFrame()`: the table the renderer, `--print-layout` and the test all index
- include/PresentationLayout.hpp lines 1-60 — the world-units contract, `kDesignWorldHeight`, `RowBand`
- include/PresentationLayout.hpp lines 300-345 — `rectsOverlap`, `rectInside`, `rowRect` (the test's overlap primitives)
- include/PresentationLayout.hpp lines 345-460 — the C1a Leaks model (`kLeakRowMinPitch`, `LeakPanelLayout`, `leakLayout`): the shape your new model copies
- include/PresentationLayout.hpp lines 596-626 — the end of `progressPanelLayout` and the namespace close: your insertion point
- src/GameRenderer.cpp lines 2150-2318 — `drawSimulationLab` whole: every draw site and the footer text
- src/InputHandler.cpp lines 254-330 — `processSimulationEvents`: the `!= Phase::Setup` swallow that kills Enter
- tests/test_sim_lab_surface.cpp lines 1-100 — includes, `neutral_shoe`, `seat_persisting_human`, `drive_rounds`, `readWholeFile`, `rowFor`
- tests/test_sim_lab_surface.cpp lines 370-456 — the byte-identical-profile case, the A5 overlap case, and the append point
- tools/visual_check/check_simulation_lab.py lines 1-60 — the L1-L9 docstring and the non-vacuity recipe
- tools/visual_check/check_simulation_lab.py lines 160-352 — `band`/`row_band`/`plot_band`/`lab_run`/`main` and the L8 size loop
- include/Game.hpp lines 305-355 — the Lab's `*ForTest()` accessors (READ ONLY, do not edit)
- include/Game.hpp lines 605-635 — the Lab's plain members incl. `simulationLabSummary_` (READ ONLY)
- src/Game.cpp lines 605-745 — `simlabSeedFor`, `startSimulationLabSession`, `confirmSimulationLabSetup`, `advanceSimulationLab`, `finishSimulationLabSession`, `exitSimulationLabSession` (READ ONLY)
- include/LayoutDump.hpp lines 140-160 — how the `simlab` rows are emitted BY NAME from `rowGeometry()` (READ ONLY)
- tests/test_support.hpp lines 140-200 — `IsolatedHome` / `profilePath()` (READ ONLY)
- tools/visual_check/harness.py lines 1-60 — `DISPLAY`, `BJ_BIN`, `KEY`, `seed_profile()` (READ ONLY)
- `include/nlohmann/json.hpp`, `include/Game.hpp` whole, `src/GameRenderer.cpp` whole, `src/InputHandler.cpp` whole, `src/Game.cpp` whole, `.summaries/0.4/CONTEXT.md`, `.summaries/0.5/NEXT_STEPS.md`, `.summaries/0.4/IDEAS.md` — NEVER open. The last four are what killed the last round.
- Budget: the ranges above total ~18,000 tokens. The last round read 107,606 and FAILED `read_budget` (hard at 75,744) — every byte is re-sent on every iteration.

## Do exactly
0. **Restore, then measure — do not re-derive.** Run the two `git apply` commands from the manifest (`/home/william-ament/.cache/hetero_phase/halted/C2a-20261124-211149/MANIFEST.txt`), then `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure -E "Bench"`. The prior attempt is 44 KB and its verdict was `gate_passed,scope_complete,read_budget,coder_finished_clean` — the gate went red only because of **one misspelled token** and **one missing file**. Fix those two things; do not rewrite, reformat or "tidy" the restored model, tests, draw site, input handler or visual-check script.
1. **Write the failing tests FIRST and confirm they are red.** If you restored first, the restored cases are already green — so prove red on a clean tree first (`git stash` the restore, write the cases, build, record the compiler output, `git stash pop`), and name them in RESULT.md. Required ids, exact prefixes so `-R` matches them:
   - `SimLab:layout: simLabResultsLayout gives every result row a measured band at 1280x720`
   - `SimLab:layout: simLabResultsLayout gives every result row a measured band at 1024x640`
   - `SimLab:layout: no result band touches the plot frame, the seed line, the setup rows or the footer`
   - `SimLab:layout: the drawn row table is simLabResultsLayout (one source of truth)`
   - `SimLab:rerun: Enter on the results screen starts a second run with the same setup`
   - `SimLab:rerun: the re-run prints the same seed with its result`
   - `SimLab:rerun: the re-run leaves the saved profile byte-identical`
   Red today, two forms: **compile red** — `PresentationLayout::simLabResultsLayout` does not exist, so the layout cases cannot build; **runtime red** — `src/InputHandler.cpp:293-298` returns for every non-Setup phase, so Enter on Results leaves the phase at `Results` and the three rerun cases fail on `REQUIRE(game.simulationLabPhaseForTest() == simlab::Phase::Running)`. Record the exact expansion. `SimLab:layout: every results string is SFML-safe ASCII` is green at baseline — label it as such, never claim it as red.
2. **The pure symbol (milestone: POSTCHECK 1).** In `include/PresentationLayout.hpp`, insert `SimLabResultsLayout` + `inline SimLabResultsLayout simLabResultsLayout(float worldW, float worldH, int rowCount)` between `progressPanelLayout` and `} // namespace PresentationLayout` (the restored patch puts it at ~:484-670). Check the function's own line reads `inline SimLabResultsLayout simLabResultsLayout(...)` — the last round's gate died on `include/PresentationLayout.hpp:564:8: error: duplicate 'inline'`. `#include <vector>` is already at :29; do not add includes.
3. **Milestone 2 — band geometry is a fraction of worldW/worldH plus measured world-unit line boxes; no window pixels.** The defect: the shipped table spreads 12 rows over `kResultsBandTopFrac..kResultsBandBottomFrac` (0.60–0.90), so the pitch is `(0.90-0.60)/11 * worldH` = 24.5 at 900, 19.6 at 720, **14.0 at 640** — under the 14 pt line box (1.362 × pt = 20 units rounded up). The model's floor is `kSimLabRowMinPitch = 22.f` (line box 20 + `simlab::kResultRowClearance` 2), solved from the footer hint (0.92·worldH) upward, with the plot frame taking the leftover between the header stack and the row block.
4. **Milestone 3 — draw and test read the SAME row table.** `src/SimLabSurface.cpp`: `rowGeometry()` and `plotFrame()` call `PresentationLayout::simLabResultsLayout(...)` and convert the returned centres back to fractions of `kDesignWorldHeight` (that is what `Slot` stores and what `--print-layout` emits). Delete `kResultsBandTopFrac` / `kResultsBandBottomFrac` from `include/SimLabSurface.hpp` — their only consumers are `src/SimLabSurface.cpp:168-169` — and add `inline constexpr int kResultRowCount = 12;`. Keep the header's trailing newline.
5. **Milestones 4 + 5 — Enter re-runs through the ONE session starter.** `src/InputHandler.cpp`: split the `!= Phase::Setup` swallow — `Phase::Running` returns for everything but Escape; `Phase::Results` on Enter/Space calls `game.startSimulationLabSession(game.simulationLabHandsForTest(), game.simulationLabDecksForTest(), game.simulationLabPolicyForTest(), game.simulationLabBankrollForTest())`. Not `confirmSimulationLabSetup()` (it early-returns outside Setup), not `exitSimulationLabSession()` (it zeroes the setup, so the re-run would silently run 0 hands). No new `Game` method, no new seed source, no second RNG: `simlabSeedFor` (src/Game.cpp:614) re-derives the same seed from the same setup, and `startSimulationLabSession` sets `persistsProgress(false)` before anything runs.
6. **Milestone 6 — the footer text.** `src/GameRenderer.cpp` (last line of `drawSimulationLab`): the results footer currently reads `"Enter: run it again   Esc: main menu   results are not saved"`. Change it to `"Enter: re-run same seed   Esc: main menu   results are not saved"` — ASCII only. Record in RESULT.md that Enter re-runs **in place** (Results → Running), not via Setup, and that this footer string is the text that was changed.
7. **The missing file — `CMakeLists.txt`.** The last round declared it and never touched it, so `scope_complete` FAILED (7/8) and the round was halted. `tests/test_sim_lab_surface.cpp` is already registered at `CMakeLists.txt:295`, so the honest edit is a one-line comment in the test-source list naming this round (e.g. `# C2a: the SimLab:layout: / SimLab:rerun: groups live in this TU`). Do NOT add a new TU, and do NOT leave the file untouched.
8. **The on-screen check.** `tools/visual_check/check_simulation_lab.py` already contains `1280`/`1024` (postcheck 4 is green at baseline — do not "fix" it). Add the L10 legibility pass at **1024x640** (ink in EVERY result-row band resolved BY NAME; the band between two adjacent rows reads EMPTY) and L11 (Enter on the results screen → progress band has ink, seed band reads gold again), then run `DISPLAY=:97 python3 tools/visual_check/check_simulation_lab.py` — one script at a time, and record the measured counts.
9. **Re-run the full suite** and record the numbers: `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure -E "Bench"`, then `ctest --test-dir build -N | grep -c "Test *#"` (baseline 636), then `ctest --test-dir build -R "SimLab:layout:"` and `-R "SimLab:rerun:"` and record each `100% tests passed` line. Prove the new probes non-vacuous (stub `simlab::resultRows()` to `{}` → the row-ink checks go red; restore).
10. Write RESULT.md: the red-first evidence, the measured on-screen counts, the Enter-in-place decision, the footer text changed, and the two defects repaired from the prior attempt.

## Acceptance
- Both tagged groups went red first and are green: `ctest --test-dir build -R "SimLab:layout:"` and `-R "SimLab:rerun:"` each print `100% tests passed`.
- `grep -q simLabResultsLayout include/PresentationLayout.hpp` matches, and the match is the function's code line — that token must appear **exactly once** in that file, never in a comment (POSTCHECK 1 is a grep; a comment mention is a fake green).
- The results bands never overlap at 1280x720 and 1024x640: every consecutive pitch ≥ 22 world units, and no row band touches the plot frame, the seed line, the setup rows or the footer.
- Enter on the results screen starts a second run with the same hands/decks/policy/bankroll, the same derived seed, printed with the result; the profile is byte-identical after the re-run (`persistsProgress()` is the gate); no second shoe record is appended.
- The on-screen check runs on `:97` at a non-1600x900 size and prints PASS with measured counts.
- Suite ≥ 636 (floor 608 at af48711), clean configure into a fresh dir exits 0, developer profile md5 unchanged, `git status --porcelain` shows only the declared scope.
- Harness checks that must go green: `gate_passed`, `scope_complete` (**all 8 literal files delivered, CMakeLists.txt included**), `read_budget` (≤ 25,000 tok target, hard at 75,744), `whole_file_reads` (no whole read of an out-of-scope file), `reads_from_read_list`, `coder_finished_clean` (write code early; the last round died twice at the 2700 s leg wall with `no_run_result` and an empty RESULT.md).

## Guardrails
- Gates RUN their cases: `ctest -R "<tag>"` + `100% tests passed`. Never count tests as the feature gate; the 608 floor is the harness's, measured at af48711, and is not a number you write.
- WORLD UNITS, never window pixels: assert legibility at a size OTHER than 1600x900 (1280x720 and 1024x640).
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`, the re-run reuses the SAME derived seed and prints it. A session that must not touch the profile uses the ONE predicate `persistsProgress()`.
- APPEND, never insert: `AppMode::Simulation` / `MenuOption::SimulationLab` are already appended — do not reorder any enum.
- ASCII only into `sf::Text`. NEVER touch `~/.local/share/blackjack/saves/`. No per-test `$HOME` guard — `test_support::IsolatedHome` only.
- A test that crosses a shoe boundary re-seeds the deck afterwards (B18/B20).
- Do not paper over a presentation problem with a headless test: assert the pure helper AND measure the drawn result with the visual check, both halves.
- A screenshot is evidence only if the script resolves rows BY NAME from `--print-layout`, crops in world units through the letterbox, and is proven non-vacuous by breaking the code. Run visual scripts one at a time.
- Do not invent a number — measure it (`ctest -N`, `git rev-parse --short HEAD`). Run no harness command (`hetero_*.py`); the orchestrator runs those.
- One item only: no other Part A / Part B item, no "while I'm here" change, no schema change (results stay ephemeral — no `simulations` array).

## Do NOT touch
- include/Simulator.hpp
- src/Simulator.cpp
- include/BetPolicy.hpp
- src/BetPolicy.cpp
- src/StatsDashboard.cpp
- include/StatsDashboard.hpp
- include/Game.hpp
- src/PlayerProfile.cpp
- include/Serialization.hpp
- include/nlohmann/json.hpp
- .summaries/0.4/CONTEXT.md
- .summaries/0.5/NEXT_STEPS.md
- .summaries/0.5/LEDGER.md
- (added by this plan, same rule) src/Game.cpp, include/InputHandler.hpp, include/LayoutDump.hpp, tests/test_support.hpp, tools/visual_check/harness.py — read-only for this round: the re-run needs no new `Game` method, no new accessor and no harness change.

## Carry over
- Manifest amendments for this round (planner, recorded here because the planner writes no files): SCOPE widened with `tools/visual_check/check_simulation_lab.py` (postcheck 4 demands it; the prior round touched it and the manifest did not declare it) and `.summaries/0.6/RESULT.md`; TIMEOUT raised 4200 → 6300 (the prior round's two legs each hit the 2700 s wall, 7170 s total); no POSTCHECK and no DO_NOT_TOUCH entry removed or narrowed.
- Repaired from the prior attempt (preserved at `/home/william-ament/.cache/hetero_phase/halted/C2a-20261124-211149`): (1) `duplicate 'inline'` at `include/PresentationLayout.hpp:564` — the model's only defect, and the reason the gate was red; (2) `CMakeLists.txt` declared and never written → `scope_complete` FAIL; (3) `read_budget` 107,606 tok — the ranges in 'Read first' are the fix; (4) `coder_finished_clean` — write code in the first leg, RESULT.md before the last.
- `simlab::kResultsBandTopFrac` / `kResultsBandBottomFrac` (include/SimLabSurface.hpp:185-186) have exactly two consumers, `src/SimLabSurface.cpp:168-169`; deleting them without editing both breaks the build.
- The A5 case `SimLab surface: no overlapping result rows at any world size` (tests/test_sim_lab_surface.cpp:411-456) scales the font WITH the world, which is why it never saw the defect — keep it green, do not "fix" it; the new `SimLab:layout:` cases use the UNSCALED 20-unit line box.
- `include/InputHandler.hpp:66` already declares `processSimulationEvents` public and the test TU includes it at line 18 — no header edit is needed, and opening it is off-list.
- The results footer string is the only interface text changed; the setup screen's `"Enter: run it"` line is untouched. Enter re-runs in place (Results → Running), not via Setup.
- Next round: B4b's `simlab::fromResult(const SimResult&)` is the one seam left in `src/SimLabSurface.cpp`; nothing else in the surface moves.
