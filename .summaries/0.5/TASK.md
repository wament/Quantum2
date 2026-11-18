# TASK: A3 — convert the Replay screens from window pixels to world units, and make check_replay_sizes.py actually reach the Replay Playing screen

## Files in scope
- `src/Replay.cpp`
- `src/ReplayView.cpp`
- `include/Replay.hpp`
- `include/ReplayLayout.hpp`
- `tests/test_replay_layout.cpp`
- `tools/visual_check/check_replay_sizes.py`
- `tools/visual_check/README.md`
- `.summaries/0.5/NEXT_STEPS.md`

## Read first
Restore first (step 2 of "Do exactly"), THEN read. Sizes are measured; the list is ~50k chars (~12.5k tokens).
- `.summaries/0.5/halted/A3-20261118-170842/MANIFEST.txt` lines 1-14 — the previous A3 round's verdict, the 9 files it touched, and its paste-ready restore recipe
- `include/ReplayLayout.hpp` lines 1-122 (whole, post-restore) — the `Geometry` struct + `geometryFor()` the nine sites read
- `tests/test_replay_layout.cpp` lines 89-172 (post-restore) — the three-size case that is this round's FIRST_RED_TEST
- run `git diff -- include/Replay.hpp src/Replay.cpp src/ReplayView.cpp` and read that diff (~6.5k chars) — the nine converted sites, in one read; do NOT open `src/Replay.cpp` (1092 lines) or `src/ReplayView.cpp` (621 lines) whole
- `src/StatsDashboard.cpp` lines 44-56 — `worldDrawSize()`, the renderer's world-size rule this file mirrors (its fallback reads the window; the Replay copy must NOT)
- `tools/visual_check/check_replay_sizes.py` lines 1-145 (post-restore) — docstring, the 24-shoe seed, the colour predicates with their measured thresholds
- `tools/visual_check/check_replay_sizes.py` lines 145-303 (post-restore) — `main()`: the navigation that is broken, and R0…R10
- `tools/visual_check/harness.py` lines 100-190 — `resize()` (Xlib `configure`, never randr), `shot()`, `layout()`, `row_y()`, `world_to_screen()`, `win_size()`
- `tools/visual_check/check_daily_summary.py` lines 60-130 — `INK`/`NOINK`, `check()`, `mean_luma()`, `mean_pixel()`
- `tools/visual_check/check_daily_summary.py` lines 119-235 — `win_origin()`, `win_ids()`, `launch()`, `stop()`, `geom()`, `row_center()`, and the "the 1600x900 table is the geometry at every window size" rule
- `tools/visual_check/check_daily_summary.py` lines 259-310 — `_shoe()`, `seed_daily_profile()`, `profile_daily_fields()`
- `tools/visual_check/README.md` lines 14-22 — the Run block the new script must be added to
- `tools/visual_check/README.md` lines 50-52 — the "What each script proves" table header + row shape
- `.summaries/0.5/NEXT_STEPS.md` lines 151-179 — the A3 section to strike
- OFF-LIMITS FOR READING (this is what starved the last round: 393,845 chars read, 78% of the window): `src/GameRenderer.cpp`, `src/Game.cpp`, `include/Game.hpp`, `include/Constants.hpp`, `include/PlayerProfile.hpp`, `include/Serialization.hpp`, `include/HistoryBrowser.hpp`, `main.cpp`, `context_concise.md`, `NEXT_STEPS.md` outside 151-179, anything under `.summaries/0.4/`. The world-size rule is quoted below — you do not need to go find it.

## Do exactly
1. **FIRST_RED_TEST — write it, confirm it is red, name it.** Test id: **`ReplayLayout: the Replay geometry is the same world layout at 1600x900, 1280x800 and 900x560`** (tags `[Replay][ReplayLayout][U14]`) in `tests/test_replay_layout.cpp`. It is already written in the halted patch; land the test hunk ALONE first — `git apply --include='tests/*' .summaries/0.5/halted/A3-20261118-170842/work.patch` — then `cmake --build build -j8 && ctest --test-dir build -R 'Replay' --output-on-failure` and record the RED (the TU will not compile: `ReplayLayout::Geometry` / `geometryFor` do not exist yet). Paste that red output into `RESULT.md`. `tests/test_replay_layout.cpp` is already registered at `CMakeLists.txt:193` — do not touch `CMakeLists.txt`.
2. **Land the code half from the halted round** (it is written, compiles, and was gate-green: 461→462, postchecks 1 and 2 passed, do-not-touch 11/11 clean):
   - `git apply --include='include/*' --include='src/*' .summaries/0.5/halted/A3-20261118-170842/work.patch` (verified `git apply --check` exit 0 at HEAD `2f47960`)
   - `cp -a .summaries/0.5/halted/A3-20261118-170842/untracked/tools/visual_check/check_replay_sizes.py tools/visual_check/check_replay_sizes.py`
   - `cmake --build build -j8 && ctest --test-dir build -R 'Replay' --output-on-failure` → the named case goes GREEN. Review the diff (read list item 4) and keep it: it converts all nine sites (`src/Replay.cpp` 769 `windowHeight`, 1033 `size` pair; `src/ReplayView.cpp` 108 track height, 134 full-window table rect, 164, 255, 449, 525, 618) through `worldDrawSize(window)` → `ReplayLayout::geometryFor(world.x, world.y)`, and converts the cursor with `window.mapPixelToCoords` in `Replay::processEvents` (the `MouseMoved` cursor store, the slider `MouseButtonPressed` hit-test, the slider drag fraction) before any comparison.
3. **Fix the harness — this is the half that failed, and it is the whole point of the round.** Measured from the halted round's own shots (`tools/visual_check/shots/rs_*_{menu,playing,list}.png`, taken with the fix applied): the list checks pass at all three sizes (R0 instructions luma 0.170, R5 top gold 1.000/0.843, R5 bottom grey 0.235, R6 row-0 luma 0.1106 > `INK` 0.095), **but every `rs_*_playing.png` band at 1600x900 and 1280x800 reads the bare backdrop (0.078, 0.078, 0.118) and the 900x560 one shows the replay HISTORY LIST (title band luma 0.2174)** — the C8 navigation (`main DailyChallenge` → `dailysummary History` → `dailyhistory slot1`) never reaches the Replay PLAYING screen, so R1-R4, R7-R9 measure empty space and the postcheck fails. Replace that navigation with the path that is size-independent and derived from layout constants, not invented pixels:
   - resolve the main-menu row **by name** from `V.layout("1600x900")` → `main` / `ReviewHistory`, click it with `D.row_center(ox, oy, Ww, Wh, ROWS, "main", "ReviewHistory")` (the seeded 24-daily-shoe profile makes `historybrowser::preferredOpen()` open the Daily source, 24 rows > 19 visible, so the scroll track exists);
   - then click the Replay list's **row 0** at world `x = (kListLeftX + kListRightX)/2 = 650`, `y = kRowTopStart + kRowHeight/2 = 140`, mapped through `V.world_to_screen(Ww, Wh)` — those four constants are `ReplayLayout`'s, and `historyRowTop()` is size-independent in BOTH the broken and fixed basis, so the click opens the PLAYING screen pre-fix and post-fix, which is exactly what lets R1-R4/R7-R9 show the difference;
   - keep the `menu` shot (captured before any click, for R9's drift control) and keep the two-launch structure (playing screen, then list).
4. **Make every probe non-vacuous, and fix the two that are provably weak.** With the fix applied, the 900x560 bands measured: R1 table bottom-right (0.088, 0.170, 0.139) green ✓, R2 panel navy (0.059, 0.059, 0.098) ✓, R3 control-bar status line r 0.139 ✓, R4 slider track (0.161, 0.171, 0.199) ✓, R7 legend-left r 0.230 / right r 0.078 ✓. Reverted, those bands read backdrop (0.078, 0.078, 0.118) → red. **R8 (the step-summary ink probe) is vacuous**: the band reads luma 0.1804 with the fix, and the bare table green it replaces reads ~0.14-0.16, already above `INK` 0.095 — replace it with a **gold-pixel count** over the band (the summary text is `sf::Color(255,215,0)`; count pixels with `r>0.5 and g>0.4 and b<g-0.2`, require ≥1 at world y 720 and 0 at the broken y). Keep R0 (baseline ink) as the liveness guard and R9 (the same R1 band on the main menu reads NOT green — measured 0.078, 0.078, 0.118 ✓).
5. **Prove the harness non-vacuous, and record it.** `git stash push -- src/Replay.cpp src/ReplayView.cpp` (keep the header, the test and the script so the build still compiles), `cmake --build build -j8`, run `DISPLAY=:97 python3 tools/visual_check/check_replay_sizes.py` → it MUST go RED at 900x560 (R1, R2, R3, R4, R7, R8); paste that red output into `RESULT.md`; then `git stash pop` and rebuild. Run visual scripts **one at a time** — two instances on `:97` capture each other and every diff reads 0.
6. **Docs, in this commit:** add the script to `tools/visual_check/README.md`'s Run block (after line 20) and to the "What each script proves" table with its measured numbers and its non-vacuity proof; strike A3 in `.summaries/0.5/NEXT_STEPS.md` (heading → `## A3 — … ✅ **RESOLVED**`) recording what shipped, what was deliberately NOT built (no Decision Fork / no comparison surface), and what it made cheap (B2/A2 draw into a world-sized Replay).
7. **Re-run the FULL gate:** `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure`, then `ctest --test-dir build -N | tail -1`. The `build/` tree currently carries the halted round's 462-test binary while the sources are reverted, so re-measure the baseline after your first rebuild (expect 461 at the reverted tree, 462 after the test lands) and never finish below the count you started.

## Acceptance
- All nine window-pixel reads are gone from the two files: `grep -c "window[.]getSize()" src/Replay.cpp` → **0** and `grep -c "window[.]getSize()" src/ReplayView.cpp` → **0** (measured 2 and 7 at HEAD `2f47960`).
- The Replay screens survive 1600x900 / 1280x800 / 900x560 under a harness that resolves rows by name: `ctest --test-dir build -R 'Replay' --output-on-failure` green, and `test -f tools/visual_check/check_replay_sizes.py && DISPLAY=:97 python3 tools/visual_check/check_replay_sizes.py` prints **PASS on every check at all three sizes** — including the PLAYING-screen checks (R1-R4, R7, R8), which the last round never measured.
- That harness has been **shown to go RED at 900x560** when the conversion is reverted, with the red output recorded in `RESULT.md`, and R8 is no longer an ink probe that passes on bare table green.
- The named case `ReplayLayout: the Replay geometry is the same world layout at 1600x900, 1280x800 and 900x560` went red before the code and green after; the full suite is green at or above the starting count; the developer's real profile md5 (`ac722a6ae5db5ebbde28fac94239fb09`) is unchanged; the tree is clean apart from the declared scope.

## Guardrails
- **Layout is in world units.** Derive every Replay position from the view size (`window.getView().getSize()`, guarded to the `Constants::WINDOW_WIDTH/HEIGHT` 1600x900 default), never from `window.getSize()` and never from an absolute literal. `Game::gameView` is a fixed 1600x900 world rect letterboxed by `resizeView`, so window pixels and world units coincide at exactly one size.
- **The cursor is converted, never compared raw.** Any hit-test against world geometry goes through `window.mapPixelToCoords` first; never mix the two bases in one comparison.
- **One item.** A3 only. No Decision Fork (B2), no two-replay comparison (A2), no Leak Report, no A5 seams, no "while I'm here" edits.
- **Read budget.** Stay inside the read list. The last round died at 393,845 chars read (biggest: `src/GameRenderer.cpp` 86,820, `src/Game.cpp` 81,515, `src/Replay.cpp` 42,113) and `coder_finished_clean` FAILED. Grep for a site; never read a large file whole.
- **Scope is enforced both ways.** Every declared file must be written; nothing outside the eight may be touched. The last round FAILED `scope_respected` by editing `hetero_overnight.py` and `hetero_selftest.py`.
- **Visual-harness traps:** run one script at a time; resize the APP WINDOW with Xlib `configure` (harness `resize()`), never randr mode-setting (`Xlib.ext.randr.BadRRModeError` on `:97`, three occurrences last round); resolve rows by name from `--print-layout=1600x900` and map through the letterbox (a `=900x560` dump prints a SCALED table and crops onto the wrong band); crop in world units; assert baseline ink before trusting any 0 diff; never press Escape at the main menu (it closes the window); set `os.environ["BJ_BIN"]` to `build/Blackjack2` BEFORE importing `harness` (its default is the stale preset tree at 458 tests).
- **Headless-first + ASCII:** the geometry helper stays SFML-free and `Game&`-free so a test TU can reach it; every string reaching `sf::Text` is ASCII.
- **Never touch the developer's real profile** — the script runs under a temp `$HOME` (harness `home`); add no per-test HOME guard.
- **Prove, don't assert:** a check that has only ever reported 0 is indistinguishable from one pointed at empty space.

## Do NOT touch
- `.summaries/0.4/CONTEXT.md`
- `.summaries/0.4/first_handoff.md`
- `.summaries/0.4/LEDGER.md`
- `.summaries/0.4/IDEAS.md`
- `.summaries/0.4/hist_proof.cpp`
- `main.cpp`
- `CMakeLists.txt`
- `src/StatsDashboard.cpp`
- `src/GameRenderer.cpp`
- `include/ChartPrimitives.hpp`
- `tests/test_logger.cpp`
- `hetero_overnight.py`
- `hetero_selftest.py`
- `hetero_phase.py`
- `hetero_orch.py`
- `tools/visual_check/harness.py`
- `tools/visual_check/check_daily_summary.py`

## Carry over
- The code half is DONE and gate-green in `.summaries/0.5/halted/A3-20261118-170842/` (`work.patch` applies clean at `2f47960`; `untracked/…/check_replay_sizes.py` is the harness to fix) — restore it, do not re-derive it.
- The last round's ONLY real failure was the harness: `rs_*_playing.png` at 1600x900 / 1280x800 is bare backdrop and at 900x560 is the history list, so the PLAYING-screen checks measured nothing; the list checks (R0/R5/R6) are sound.
- `Replay::loadShoe()` sets `mode = Mode::Playing` and `Replay::draw()` clears to `sf::Color(20,20,30)` — identical to the control-bar fill, which is why the bar's FILL is invisible and its white status line is the only probe for it.
- The Replay list has no `--print-layout` section; its geometry comes from `ReplayLayout`'s constants (`kRowTopStart` 120, `kRowHeight` 40, `kListLeftX` 50, `kListRightX` 1250) — that is layout-constant derivation, not an invented pixel, and it is size-independent in both bases.
- `build/` is stale: sources reverted at 11:08, binaries from 10:12; `ctest -N` reports 462 from the halted round's binary. Re-measure after rebuilding.
- Deliberately NOT built this round: any Decision Fork (B2) or two-replay comparison (A2) surface, the A5 overlap seam, and any `--print-layout` entry for Replay rows.
- Left for the human/next round (out of scope on purpose, so `scope_complete` cannot fail them): `.summaries/0.5/EVIDENCE.md` §A3, `context_concise.md` (the Replay world-units contract), `handoff_prompt.md`'s "State right now" numbers.
- After A3, the Part A order is **A5 → A4 → A9 → the Part B slate → A2**; B2 (#1 Decision Fork) is now unblocked and draws into a world-sized Replay.
