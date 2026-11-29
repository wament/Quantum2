# TASK: D1a — finish the halted Profits-tab scroll/rescale/label round: add the visual check, register the TU, keep the 4 RED gates green
## Files in scope
- `tools/visual_check/check_dashboard_profits.py` (NEW — the only postcheck that went RED last round)
- `CMakeLists.txt` (register the test TU in the explicit source list)
- `include/LayoutDump.hpp` (append the `profits` section so the visual check resolves labels BY NAME)
- `include/StatsDashboard.hpp` (restore the window/label surface; append-only)
- `src/StatsDashboard.cpp` (restore `profitsVisibleWindow` + `drawProfitsTab`)
- `src/InputHandler.cpp` (restore the wheel + PageUp/PageDown scroll)
- `tests/test_dashboard_profits_scroll.cpp` (NEW, tagged `Profits:scroll:`)
- `.summaries/0.7/RESULT_D1a.md` (the round's report; the harness folds it into root `RESULT.md`)
- `tools/visual_check/README.md` (one Run line + one table row for the new script)

**DROPPED from the manifest's SCOPE**
- `include/InputHandler.hpp` — not needed: `scrollCooldown_` already exists at `include/InputHandler.hpp:125` and decays once per frame at `src/InputHandler.cpp:603`; the prior round proved no header edit was required, and declaring it makes `scope_complete` demand a change that must not happen.
- `RESULT.md` (repo root) — it is ONE shared file; the harness appends `.summaries/0.7/RESULT_D1a.md` into it after the leg and before the postchecks, so the `^VANISH-CAUSE:` grep passes without any hand-edit. Rewriting it is how C4a destroyed C2a's and C3b's reports.
- `src/Replay.cpp` — cited only as the reason the replay wheel's direction is not unified (R2-5 = (a)); it is also a DO_NOT_TOUCH entry.
## Read first
- `.summaries/0.7/RESULT_D1a.md` lines 1-40 — the VANISH-CAUSE line, the measured table and the red-first evidence are already written; append, do not re-derive
- `include/StatsDashboard.hpp` lines 1-30, 100-130, 228-320, 380-414 — includes, `ComputedStats`, the smoothing/`profitsPlotRect` surface, the private tail where new members append
- `src/StatsDashboard.cpp` lines 40-80, 94-130, 1086-1130, 1187-1305, 1309-1360, 1487-1535 — `worldDrawSize`, `feed()`, `smoothingLabel`/`profitsPlotRect`, the whole Profits draw site + hint, `drawProgressTab` head, `drawLeaksTab` (bold-title idiom)
- `src/InputHandler.cpp` lines 598-608, 915-950, 1405-1445 — cooldown decay, `processStatsDashboardEvents`, the `scrollCooldown_` wheel pattern to copy
- `include/ChartPrimitives.hpp` lines 1-20, 28-70, 160-281 — D0a's published surface: `Range`/`range`/`scaleX`/`scaleY`, `Tick`/`LabelSlot`/`LegendEntry`/`LegendRow`/`AxisLayout`/`axesLayout`
- `include/LayoutDump.hpp` lines 18-40, 185-199 — include order and the end of `dump()` where the `profits` section appends
- `CMakeLists.txt` lines 300-320 — the explicit test-TU list (the suite is not a glob)
- `tools/visual_check/_TEMPLATE.py` lines 1-135 — the eight rules every script obeys, in 1.6k tok
- `tools/visual_check/harness.py` lines 36-52, 93-210 — `KEY` table, `key/motion/click/resize/layout/row_y/world_to_screen/win_size`
- `tools/visual_check/check_dashboard_hands.py` lines 1-25, 199-430 — the ONE peer: dashboard navigation, seeded-profile fixture, band/count/diff probes, per-size loop
- `tools/visual_check/README.md` lines 1-32, 142-176 — the Run list, the row-name rule, the slot-not-band and alive-window rules
- `tests/test_dashboard_profits_scroll.cpp` — NEW (0 tok)
- Plus ONE artifact read, counted: `/home/william-ament/.cache/hetero_phase/halted/D1a-20261128-224550/work.patch` (43 KB) — the prior attempt, verified to apply cleanly with `git apply --check --exclude=RESULT.md --exclude=CMakeLists.txt`.
- NEVER open: `src/GameRenderer.cpp` (115k tok), `include/PresentationLayout.hpp` (56k), `include/nlohmann/json.hpp` (~230k, HTTP 400), `src/Game.cpp`, `src/Replay.cpp`, `.summaries/0.4/CONTEXT.md`, `.summaries/0.6/METRICS.jsonl`, `tools/visual_check/README.md` outside the two ranges. Ranged list ≈ 76,000 chars ≈ 19,000 tok; the last round read 153,297 tok and FAILED `read_budget` + `whole_file_reads` — that is why every read above is ranged.
## Do exactly
1. **Write the failing test FIRST and confirm it is red.** Restore the prior attempt's `tests/test_dashboard_profits_scroll.cpp` (5 cases, all tagged `[Profits:scroll:]`, named `Profits:scroll: the visible window is strictly smaller than the series so no bar is under one pixel` / `...one notch moves the window and the y range is the VISIBLE slice, not the whole series` / `...the live scroll path steps by the page the live view size implies and clamps` / `...the window clamps at the series' end and at its start` / `...the smoothing click's pane is the SAME rect the curve is drawn into`). Register it in `CMakeLists.txt` after `tests/test_value_control.cpp` (line 313). Build and record the red: `cmake --build build -j8 2>&1 | tail -25` must name the missing `StatsDashboard::ProfitsWindow` / `profitsVisibleWindow`, and `ctest --test-dir build -R "Profits:scroll:" 2>&1 | tail -4` must print `No tests were found!!!`. Paste both verbatim into `RESULT_D1a.md`, with the whole-series vs visible-window ranges side by side from the case's `INFO(...)` block.
2. **Restore, do not rewrite.** `git apply --exclude=RESULT.md --exclude=CMakeLists.txt /home/william-ament/.cache/hetero_phase/halted/D1a-20261128-224550/work.patch` and `cp -a /home/william-ament/.cache/hetero_phase/halted/D1a-20261128-224550/untracked/tests/test_dashboard_profits_scroll.cpp tests/`. That restores `profitsVisibleWindow`, `profitsLabels`, `profitsGraphLayout`, `drawProfitsTab`, `profitsHintText`, `scrollProfits`, `profitsScrollOffset_`, the wheel/PageUp/PageDown handler and the `profits` dump section. Do not restructure, rename or re-tidy any of it: 5 of 6 postchecks were green on exactly this code.
3. **Fix the one real defect in the restored code: the visual check does not exist.** Write `tools/visual_check/check_dashboard_profits.py` from `_TEMPLATE.py` + the one peer. Navigate by clicking `main/Statistics` resolved from `V.layout("1600x900")`, then **one** `V.key(w, "Right")` (Overview → Hands → **Profits**). Seed a career profile in the temp `$HOME` with ~300 rounds across 3 shoes (the `check_dashboard_hands.py` `card/hand/rnd/shoe` shape — every nested `j.at()` key, or the loader relocates the profile and photographs the name-entry screen). Loop `SIZES = [(1280, 800), (900, 560)]` (never 1600×900), crop in **world** units through `V.world_to_screen`, and assert, each with a named PASS/FAIL: the title strip carries gold ink at the dump's `profits/-1/title` y; the `profits` y-label and x-label rows resolve BY NAME and carry ink in their own slots; both legend rows carry their own swatch colour in their own slots; the y-tick value ink sits left of `plot.left`; **scroll moves the chart** — PageDown then re-capture, the plot band's AE is non-zero, with a no-input re-capture at AE 0 as the stability control; **the bars have no sub-pixel gap** — count the bar-row's gap pixels and assert the gap fraction is under the pre-fix 38.3%/22.9% measured in `RESULT_D1a.md`; the baseline carries ink before trusting any zero; the developer's real profile is byte-identical. `harness.py` has **no wheel function** — inject the wheel locally with `Xlib.protocol.event.ButtonPress(detail=4/5, state=0, ...)` (4 = up = newer, 5 = down = older) mirroring `harness.click`, and keep the PageUp/PageDown path as the primary control. Prove it non-vacuous by stubbing `drawProfitsTab`'s title/legend draw, rebuilding, watching the label checks go red, and restoring.
4. **Append the `profits` section to `include/LayoutDump.hpp::dump()`** (restored by the patch) and run `./build/Blackjack2 --print-layout=1280x720 | grep '^profits'` — the script must resolve title/labels/legend/ticks by name with **zero pixel literals** in the file.
5. **Run the script once, alone, on `:97`** (`Xvfb :97 -screen 0 1600x1024x24 &` then `DISPLAY=:97 python3 tools/visual_check/check_dashboard_profits.py`), record the PASS/FAIL lines and the non-vacuity proof in `RESULT_D1a.md`, and add the script's Run line + table row to `tools/visual_check/README.md`.
6. **Append the round's report** to `.summaries/0.7/RESULT_D1a.md`: the `VANISH-CAUSE:` line (keep the existing one verbatim — the harness greps root `RESULT.md` for `^VANISH-CAUSE:` after folding), the four answered decisions, the "What changed" section replacing the `(filled in at the end of the leg)` stub, and the measured suite count.
7. **Re-run the full suite**: `cmake --build build -j8 && ctest --test-dir build --output-on-failure -E "Bench"`, then `ctest --test-dir build -N | grep -c "Test *#"` (baseline 702, floor 686) and `ctest --test-dir build -R "Profits:scroll:" 2>&1 | tail -4` → `100% tests passed`.
## Acceptance
- The tagged cases went red first (compile failure naming the missing accessor + `No tests were found!!!`), printed both ranges, and are green under `ctest -R "Profits:scroll:"`.
- The visible window is strictly smaller than the series so no bar is sub-pixel; the y range equals the min/max of the VISIBLE slice, not the whole series; the window clamps at both ends; `profitsPlotRect` is the ONE rect the smoothing click hit-tests and the curve is drawn into, and the toggle still works inside the window.
- The graph draws a bold 24-world-unit title, a y label with its unit (chips), an x label with its unit (rounds), a legend naming both series, and ticks — all resolving BY NAME from `--print-layout` at 1280×720 and 1024×640, measured on screen at 1280×800 and 900×560.
- `tools/visual_check/check_dashboard_profits.py` exists, prints PASS/FAIL, is proven non-vacuous, and is listed in the README.
- `RESULT_D1a.md` carries `VANISH-CAUSE:` at line start, and the four open decisions: **D1a-1** wheel up = NEWER, one screen per notch, `scrollCooldown_` rate limit (keyboard = PageUp/PageDown, because Left/Right cycle tabs at `src/InputHandler.cpp:921-928`); **D1a-2** the bars scroll with the window and the y axis rescales to the visible window; **D1a-3** title 24 world units, bold via `setStyle(sf::Text::Bold)` on the variable face, no second font asset; **R2-5** both wheel directions kept — chart up = newer, replay shoe list up = earlier, not unified.
- Suite ≥ 686 and at or above the 702 it started at; all six postchecks green; the developer's profile md5 unchanged.
## Guardrails
- READ BUDGET: only the ranged reads above; every read is ranged, no whole-file reads outside scope (last round: 153,297 tok, 13/17 whole reads outside scope → FAIL).
- APPEND, never INSERT: `Tab`'s last value is `Leaks`; this item adds **no** tab. New `StatsDashboard` members go at the end of the private section.
- WORLD UNITS, never window pixels; legibility asserted at 1280×800 and 900×560. ASCII only into `sf::Text`.
- The token `profitsVisibleWindow` must appear in **code** in `src/StatsDashboard.cpp` — do not park it in a comment there (postcheck 1 greps that file).
- The floor check counts tests; the `-R "Profits:scroll:"` check RUNS them — both must pass, and the floor is the harness's, not yours.
- Visual scripts run ONE AT A TIME; navigate by clicking the row the renderer draws; never press Escape at the main menu; temp `$HOME` for manual runs; never touch `~/.local/share/blackjack/saves/`.
- One item only: no other Part A/B item, nothing written outside the declared scope. Do not mutate git (no add/commit/checkout/reset/stash) — the driver commits with `fix(D1a): Profits tab scrolls, rescales to the visible window, labels its graph`.
## Do NOT touch
- `src/GameRenderer.cpp`
- `src/Game.cpp`
- `src/SimLabSurface.cpp`
- `src/Replay.cpp`
- `include/nlohmann/json.hpp`
- `.summaries/0.4/CONTEXT.md`
- `.summaries/0.6/LEDGER.md`
- `.summaries/0.6/METRICS.jsonl`
- also off-limits: `RESULT.md` (root — the harness folds your fragment in), `include/InputHandler.hpp`, `include/PresentationLayout.hpp`, `src/ChartPrimitives.cpp`, `tools/visual_check/harness.py`, `src/SessionLifecycle.cpp`, `tests/test_layout_dump.cpp`, `tests/test_daily_summary.cpp`, `tests/test_tournament_mode.cpp` (the dump-section append must not change any existing line), `~/.local/share/blackjack/saves/`.
## Carry over
- The prior attempt is intact at `/home/william-ament/.cache/hetero_phase/halted/D1a-20261128-224550/`; its `git apply --check --exclude=RESULT.md --exclude=CMakeLists.txt` exits 0 today — restore it, and do NOT run the manifest's `rm -rf` line until this round commits.
- Last round's FAILs were `scope_complete` (it declared `include/InputHandler.hpp` and the visual check and wrote neither), `read_budget`, `whole_file_reads`, `coder_finished_clean` (died mid-round) — and the one RED postcheck was the missing `tools/visual_check/check_dashboard_profits.py`.
- Suite is 702 at HEAD `d707825`; the prior round took it 702→707, so the restored test TU must add ~5 cases and land back at ≥707.
- `harness.py`'s `KEY` table has no Page_Up/Page_Down and no wheel: add the keysyms locally in the new script (Page_Up 0xff55, Page_Down 0xff56) and a local ButtonPress 4/5 wheel; do not edit `harness.py`.
- The Profits tab is **two** `Right` presses from Overview's landing tab (Overview → Hands → Profits); `check_dashboard_hands.py` uses one Right for Hands.
- `include/LayoutDump.hpp` includes `StatsDashboard.hpp` for the dump section — keep the include-order comment (this header is not the first of its pair) and append the section at the END of `dump()` so no existing dump line moves.
- D1b, D2b and D8b inherit this item's `profits` dump keys, the 24-unit title height and the "chips" unit — keep those names generic; D1b appends its own section rather than editing this one.
