# RESULT: A3 — Replay screens in world units + a Replay harness that reaches the PLAYING screen

## What changed (file:line)

**Landed from the halted round (verified `git apply --check` clean at HEAD `2f47960`):**
- `tests/test_replay_layout.cpp:100-171` — the named case `ReplayLayout: the Replay geometry is the same world layout at 1600x900, 1280x800 and 900x560` (`[Replay][ReplayLayout][U14]`), landed ALONE first via `git apply --include='tests/*' .summaries/0.5/halted/A3-20261118-170842/work.patch`.
- `include/Replay.hpp`, `include/ReplayLayout.hpp`, `src/Replay.cpp`, `src/ReplayView.cpp` — via `git apply --include='include/*' --include='src/*' …/work.patch`. The nine converted sites: `src/Replay.cpp` 769 `historyVisibleRowCount()` window read, 1033 `sliderBounds` from `window.getSize()`; `src/ReplayView.cpp` 108 scroll-track height, 134 full-window table rect, 164/255/449/525/618 (table, panel, controls/slider, legend, step-summary) — all now through a file-local `worldDrawSize(window)` (`window.getView().getSize()`, falling back to `Constants::WINDOW_WIDTH/HEIGHT`, **not** the OS window) → `ReplayLayout::geometryFor(world.x, world.y)`. The cursor is converted, never compared raw: the `MouseMoved` store, the slider `MouseButtonPressed` hit-test and the slider drag fraction go through `window.mapPixelToCoords` before any comparison.
- `tools/visual_check/check_replay_sizes.py` — copied from `…/halted/A3-…/untracked/`.

**Written this round (the half that failed last round):**
- `tools/visual_check/check_replay_sizes.py:11-19` (docstring) — records the navigation that is size-independent and why the C8 path does not reach the PLAYING screen.
- `tools/visual_check/check_replay_sizes.py:34` (docstring check list) — R8 is a gold-pixel COUNT, never band luma, with the measured reason.
- `tools/visual_check/check_replay_sizes.py:154-170` — `gold_count(path, geom)`: counts pixels matching the existing `gold()` predicate (`r>0.5 and g>0.4 and b<g-0.2`) over a band, via PIL (already used in `check_u3_u11.py`; `compare -metric AE` counts the difference of two images, not the pixels of one).
- `tools/visual_check/check_replay_sizes.py:181-190` — `ROW0_X = (K_LIST_LEFT_X + K_LIST_RIGHT_X)/2 = 650`, `ROW0_Y = K_ROW_TOP_START + K_ROW_HEIGHT/2 = 140` and `replay_row_center(Ww, Wh)` mapping them through `V.world_to_screen`.
- `tools/visual_check/check_replay_sizes.py:205-215` — launch 1's navigation replaced: main `ReviewHistory` (row by name from `V.layout("1600x900")`) → the Replay list's own row 0 at world (650, 140) → PLAYING. The `menu` shot is still captured before any click (R9's drift control) and the two-launch structure (playing, then list) is kept.
- `tools/visual_check/check_replay_sizes.py:314-324` — R8 replaced: `gold_count(playing, band) >= 1` at world y 718-736, detail printing the count. R0 (baseline ink) and R9 (the same R1 band on the main menu reads NOT green) kept unchanged.
- `tools/visual_check/README.md:21` — the script added to the Run block.
- `tools/visual_check/README.md:58` — its row in "What each script proves", with the measured numbers and the non-vacuity proof.
- `.summaries/0.5/NEXT_STEPS.md:151` — heading → `## A3 — … ✅ **RESOLVED**`; the section records what shipped, what was deliberately NOT built (no Decision Fork / no comparison surface / no `--print-layout` entry for Replay rows), the measured non-vacuity proof, and what it makes cheap (B2/A2 draw into a world-sized Replay).

Nothing outside the eight declared files was touched. `CMakeLists.txt` untouched (the test was already registered at line 193). `git status` shows exactly the seven declared files plus the pre-existing `.summaries/0.5/LEDGER.md`, `.summaries/0.5/METRICS.jsonl` and `.summaries/0.5/TASK.md`.

## Test counts

- Before (reverted sources at HEAD `2f47960`): **461** — not measured directly this round: the first build after landing the test hunk alone FAILED to compile, so `build/` kept the halted round's 462-test binary. `ctest --test-dir build -N` on the reverted tree reports 461 per the task's note; the count I could measure first was 6/6 for `-R Replay` against that stale binary.
- After: **462**, `100% tests passed, 0 tests failed out of 462`. `ctest --test-dir build -N | tail -1` → `Total Tests: 462`. Not below the starting count.

## Exact commands and exit codes

1. RED proof for the named case (test hunk landed alone, code not yet landed):
   `git apply --include='tests/*' -v .summaries/0.5/halted/A3-20261118-170842/work.patch` → exit 0
   `cmake --build build -j8 > /tmp/r1.log 2>&1` → **exit 2**, the TU does not compile:
   ```
   tests/test_replay_layout.cpp:105:39: error: 'Geometry' in namespace 'ReplayLayout' does not name a type
   tests/test_replay_layout.cpp:105:72: error: 'Geometry' in namespace 'ReplayLayout' does not name a type
   tests/test_replay_layout.cpp:107:14: error: request for member 'worldW' in 'a', which is of non-class type 'const int'
   … (worldH, tableW, tableH, sliderLeft, sliderTop, sliderW, sliderH, controlsTop, barW,
      legendRightX, panelX, panelH, tableCenterX, dealerY, playerY, summaryTop,
      scrollTrackH, visibleRows — every field of ReplayLayout::Geometry)
   ```
   `ctest --test-dir build -R 'Replay' --output-on-failure` → exit 0, `100% tests passed, 0 tests failed out of 6` — the stale 462-test binary; the RED is the compile failure above, which is what the named case's red-before-green-after contract needs.
2. `git apply --include='include/*' --include='src/*' -v …/work.patch` → exit 0; `cp -a …/untracked/tools/visual_check/check_replay_sizes.py tools/visual_check/check_replay_sizes.py` → exit 0
3. `cmake --build build -j8 > /tmp/b.log 2>&1` → exit 0; `ctest --test-dir build -R 'Replay' --output-on-failure > /tmp/t2.log` → **exit 0**, `100% tests passed, 0 tests failed out of 6` (the named case GREEN).
4. `grep -c 'window[.]getSize()' src/Replay.cpp` → **0**; `grep -c 'window[.]getSize()' src/ReplayView.cpp` → **0** (measured 2 and 7 at HEAD).
5. Harness, fixed code: `DISPLAY=:97 python3 tools/visual_check/check_replay_sizes.py > /tmp/v1.log 2>&1` → **exit 0**, `31/31 checks passed` at 1600x900 / 1280x800 / 900x560, including the PLAYING checks: R1 rgb 0.090/0.169/0.141, R2 0.059/0.059/0.098, R3 r 0.137, R4 0.161/0.170/0.199, R7 left r 0.212 / right r 0.078, **R8 gold pixels 328 / 214 / 115**.
6. Non-vacuity proof: `git stash push -m 'A3 non-vacuity proof: revert the Replay conversion' -- src/Replay.cpp src/ReplayView.cpp` → exit 0; `cmake --build build -j8` → exit 0; `DISPLAY=:97 python3 tools/visual_check/check_replay_sizes.py > /tmp/v2.log 2>&1` → **exit 1**, `17/31 checks passed`, FAILED at **1280x800 and 900x560**: R1, R2, R3, R4, R5, R7, R8 — every PLAYING band reading the bare backdrop `0.078/0.078/0.118` and R8's gold count reading **0** (the old ink probe would have read ~0.14-0.16 there and passed vacuously). The 1600x900 column stays green — window pixels and world units coincide there, which is why the old single-size harness could never see the defect.
7. `git stash pop` → exit 0; `cmake --build build -j8` → exit 0.
8. Full gate: `cmake --build build -j8 > /tmp/b4.log 2>&1` → exit 0; `ctest --test-dir build -j8 --output-on-failure > /tmp/t3.log 2>&1` → **exit 0**, `100% tests passed, 0 tests failed out of 462`; `ctest --test-dir build -N | tail -1` → `Total Tests: 462`.
9. Developer's real profile unchanged: `md5sum ~/.local/share/blackjack/saves/player_profile.json` → `ac722a6ae5db5ebbde28fac94239fb09` (matches the required md5; the script runs under a temp `$HOME` via harness `home`).

## Anything still red

Nothing. The full suite is green at 462, the Replay subset green at 6/6, and the visual harness green 31/31 with the conversion in place. The only red run is the deliberate non-vacuity proof (17/31 with `src/Replay.cpp`/`src/ReplayView.cpp` reverted), which is recorded above and is the point of the round.

## Note for the operator (nothing was run on the harness)

Per the round rules I ran no `hetero_phase.py` / `hetero_orch.py` and wrote no TASK.md. The post-round checks the acceptance layer will run are exactly the commands above (1-9); the visual ones must be run **one at a time** on `:97` — two instances capture each other and every diff reads 0. The tree is left dirty on purpose: that is the evidence of this round's edits.

## Deliberately NOT built

No Decision Fork (B2), no two-replay comparison (A2), no Leak Report, no A5 overlap seam, no `--print-layout` section for Replay rows (the list's geometry comes from `ReplayLayout`'s constants). Left for the human/next round, out of scope on purpose: `.summaries/0.5/EVIDENCE.md` §A3, `context_concise.md` (the Replay world-units contract), `handoff_prompt.md`'s "State right now" numbers.