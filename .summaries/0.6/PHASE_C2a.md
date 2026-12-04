# PHASE C2a -- Simulation Lab results layout + Enter to re-run (critiques.MD:4,5)

PHASE: C2a. GOAL: the run statistics stop overwriting other text, and Enter re-runs the run. DEPENDS_ON: B4c landed. Exemplar: `.summaries/0.5/PHASE_B4.md`.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. Never count tests as the gate.
- Point-in-time claims are `git cat-file -e <sha>:<path>`, NEVER `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4. Coder window 131,072 tok (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: AppMode's Lab row is `AppMode::Simulation`; MenuOption's is `MenuOption::SimulationLab` -- append after the LAST value, never insert.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`; the re-run reuses the SAME seed and prints it. A session that must not touch the profile uses the ONE predicate `persistsProgress()`.
- WORLD UNITS, never window pixels: assert legibility at a size OTHER than 1600x900.
- ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No per-test $HOME guard.
- A POSTCHECK that greps a file for a token: that token must NOT be written in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 608` (measured by the harness at af48711). The floor is the harness's, NOT a number the coder writes -- a coder that picks its own floor has no floor. The floor COUNTS tests; the `-R "<tag>"` check is what RUNS them (trap 32).

```step0
ORDER: 5
ITEM: C2a
TITLE: Simulation Lab -- results layout that does not overwrite, and Enter to re-run
GOAL: The run statistics are written over existing text. Give the results screen a world-unit band layout (rows from PresentationLayout, one band per row, measured pitch) so every string is fully readable, and make Enter on the results screen start the run again with the same setup and seed.
SCOPE:
  - include/SimLabSurface.hpp
  - src/SimLabSurface.cpp
  - include/PresentationLayout.hpp
  - src/GameRenderer.cpp
  - src/InputHandler.cpp
  - tests/test_sim_lab_surface.cpp
  - CMakeLists.txt
  - .summaries/0.6/RESULT_C2a.md
DO_NOT_TOUCH:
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
TIMEOUT: 4200  # medium round
READ_BUDGET: include/SimLabSurface.hpp whole (2,082 tok) -- the row table is the layout input. src/SimLabSurface.cpp whole (4,617) -- kResultsBandTopFrac :168 / kResultsBandBottomFrac :169 are the band to fix. include/PresentationLayout.hpp whole (10,235). src/GameRenderer.cpp BY RANGE ONLY (file 27,599 tok): grep -n 'drawSimulationLab' then +/-40 (anchor :144) ~= 400 tok. src/InputHandler.cpp BY RANGE ONLY (file 17,697 tok): grep -n 'processSimulationEvents|activateSimulationLabOption' then +/-40 (anchors :240 :264) ~= 500 tok. tests/test_sim_lab_surface.cpp BY RANGE ONLY (file 9,269 tok): grep -n 'resultsRows|Phase::' then +/-30, twice ~= 800 tok. NEVER open src/GameRenderer.cpp whole, src/InputHandler.cpp whole, include/Game.hpp (16,703), include/nlohmann/json.hpp (230,000 tok -- LARGER THAN THE CODER'S WHOLE 131,072-tok WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md. Estimated read 17,301 tok.
FIRST_RED_TEST: tests/test_sim_lab_surface.cpp, red first, two tagged groups. `SimLab:layout:` -- the results row table yields bands with pitch >= the font line height, no band overlapping the setup rows, the plot frame, the seed row or the footer, asserted at 1280x720 AND 1024x640 (not 1600x900); every string passes isSfmlSafeAscii. `SimLab:rerun:` -- from the results phase, Enter starts a second run with the SAME setup and the SAME seed, the seed is printed with the result, and the profile is byte-identical after the re-run (persistsProgress() is the gate).
MILESTONES:
  - 1. Both groups are red and name the missing symbols.
  - 2. Band geometry is a fraction of worldW/worldH; no window pixels.
  - 3. Draw and test read the SAME row table -- one source of truth.
  - 4. Enter re-runs through the existing session starter; no second RNG engine, no new seed source.
  - 5. The re-run does not append a second shoe record to the profile.
  - 6. POSTCHECK 1 greps PresentationLayout.hpp for `simLabResultsLayout`: do not write that token in a comment there.
OPEN_DECISIONS: Record in .summaries/0.6/RESULT_C2a.md whether Enter on the results screen re-runs in place or returns to Setup first -- the operator asked only for "re-run by pressing enter again"; note the interface text currently promises something else, and say which text was changed.
POSTCHECK:
  # RED TODAY: PresentationLayout.hpp has no simLabResultsLayout symbol
  - bash -c 'grep -q simLabResultsLayout include/PresentationLayout.hpp && echo "results layout is a pure testable symbol"'
  # RED TODAY: the tagged groups do not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "SimLab:layout:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "results-layout cases GREEN, not merely registered"'
  # RED TODAY: Enter on the results screen does nothing, so the re-run cases cannot exist or pass
  - bash -c 'ctest --test-dir build -R "SimLab:rerun:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "Enter-to-re-run cases GREEN"'
  # RED TODAY: the shipped on-screen check has no legibility assertion at a non-1600x900 size
  - bash -c 'grep -qE "1280|1024" tools/visual_check/check_simulation_lab.py && echo "the Lab check measures a size other than 1600x900"'
  # FLOOR, NOT THE FEATURE GATE: this counts tests and is green at baseline by design; the feature gate is the `-R "<tag>"` check above, which RUNS the cases (trap 32). The floor is the harness's, measured at af48711, never written by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 608 at af48711)"; test "$n" -ge 608'
DONE_WHEN: Both tagged groups went red first and are green; the results bands never overlap at 1280x720 and 1024x640; Enter re-runs with the same seed and prints it; the profile is byte-identical; the on-screen check runs on :97 at a non-1600x900 size; suite >= baseline. Proof in .summaries/0.6/RESULT_C2a.md -- run no harness command. Write the report at `.summaries/0.6/RESULT_C2a.md` -- the harness folds that file into the repo-root RESULT.md after the leg and BEFORE the postchecks, so every POSTCHECK grepping root RESULT.md for this item's token sees it. Do NOT rewrite the repo-root RESULT.md: it is one shared file, and a round that rewrites it can erase its predecessors' reports (on this slate C4a's round destroyed C2a's and C3b's).
COMMIT: fix(C2a): Simulation Lab results bands in world units + Enter re-runs the same seeded run
DRIVER: verify
```