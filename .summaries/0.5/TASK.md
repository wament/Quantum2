# TASK: B2c — draw the Decision Fork markers + two-line strip, render the study label and drift caveat, ship check_fork.py, mark IDEAS.md #1 Built

## Files in scope
- `include/ForkStrip.hpp` (NEW — the pure marker/label/row layer; planner-added to SCOPE)
- `include/GameRenderer.hpp` (planner-added: the `drawReplayFork` + `forkStripRowsForTest` declarations)
- `include/ReplayView.hpp` (planner-added: the `drawForkStrip` declaration)
- `include/ReplayLayout.hpp`
- `src/GameRenderer.cpp`
- `src/ReplayView.cpp`
- `main.cpp` (planner-added: the `--fork-fixture` on-screen seam — the key binding lives in `src/InputHandler.cpp`, which is off-limits)
- `tests/test_fork_render.cpp`
- `tools/visual_check/check_fork.py`
- `tools/visual_check/README.md` (planner-added: the script must be listed in that README's table)
- `CMakeLists.txt`
- `.summaries/0.4/IDEAS.md`
- `.summaries/0.5/NEXT_STEPS.md`
- Everything else is off-limits. **Planner amendment to this item's manifest block:** SCOPE widened by the five planner-added files (each is written this round, so `scope_complete` is satisfied); `TIMEOUT: 4200 → 6000` (the prior leg burned 4,118 s of the 4,200 s cap and was cut off mid-suite); **no POSTCHECK and no DO_NOT_TOUCH entry removed, narrowed or weakened** — all six postchecks and all twelve DO_NOT_TOUCH entries are carried verbatim below.

## Read first
Restore-first, read-second: the tree already contains a prior attempt and 3 of 6 gates are already green. Absolute paths.
- `/home/william-ament/.cache/hetero_phase/halted/B2c-20261120-185824/untracked/tests/test_fork_render.cpp` lines 1-314 (whole) -- the FIRST_RED_TEST, already written; restore it, do not rewrite it
- `/home/william-ament/.cache/hetero_phase/halted/B2c-20261120-185824/untracked/include/ForkStrip.hpp` lines 1-131 (whole) -- the pure layer that owns both operator strings verbatim; restore it as-is
- `/home/william-ament/.cache/hetero_phase/halted/B2c-20261120-185824/untracked/tools/visual_check/check_fork.py` lines 1-320 (whole) -- the on-screen check: F1-F7, three window sizes, rows resolved BY NAME
- `src/GameRenderer.cpp` lines 1-45 -- the include block and `worldSizeOf` (the renderer's only coordinate basis)
- `src/GameRenderer.cpp` lines 110-155 -- `modeTable()`: `AppMode::ReplayFork` has NO row today, so the mode draws nothing
- `src/GameRenderer.cpp` lines 1800-1825 -- the file's tail, the append site for `drawReplayFork`
- `src/ReplayView.cpp` lines 1-40 -- includes and `worldDrawSize` (ReplayView's only coordinate basis)
- `src/ReplayView.cpp` lines 153-200 -- `drawReplayView()`, where the strip call goes
- `src/ReplayView.cpp` lines 479-560 -- `drawRoundSlider()`: the round-marker loop and `markerSpacing`, the marker insertion site
- `src/ReplayView.cpp` lines 590-657 -- `drawStepSummary()`: the step-index guard pattern to copy, and the file's tail
- `include/ReplayLayout.hpp` lines 1-132 (whole) -- the world-units layer A3 shipped; the strip band goes in `Geometry` + `geometryFor`
- `include/GameRenderer.hpp` lines 100-180 -- `ModeEntry`, `modeEntryForTest()` (the test reads the mode table through it)
- `include/ReplayView.hpp` lines 1-40 (whole) -- the private draw-method list
- `include/Game.hpp` lines 236-275 -- the fork's public contract: `enterReplayFork`, `setRecordedShoesForTest`, `replayForkStudyLabelForTest`
- `include/Game.hpp` lines 500-535 -- `ReplayForkEntry` (`shoeIndex/roundIndex/handIndex/action/decision`) and `replayForks_`; `GameRenderer` is a `friend` (line 491), which is how the strip reads the live store
- `include/Replay.hpp` lines 22-56 -- `ReplayStep` (`Type::PlayerDecision`, `roundIndex`, `handIndex`, `action`)
- `include/Replay.hpp` lines 205-305 -- `friend class ReplayView` (214), `getBasicStrategyAction` (238), `currentShoe`/`steps`/`sliderBounds` (283-300)
- `include/DecisionFork.hpp` lines 30-125 -- `fork::ForkMarker`, `fork::forkMarkers`, `DecisionFork::verdict()`
- `main.cpp` lines 1-15 and 120-162 -- the arg-scan pattern and the `Game game; game.run()` site for `--fork-fixture`
- `CMakeLists.txt` lines 225-255 -- the explicit test source list; register after `tests/test_replay_fork_mode.cpp` (line 240)
- `tests/test_support.hpp` lines 60-80 (`make_card`) and 145-175 (`IsolatedHome`)
- `tests/test_replay_fork_mode.cpp` lines 100-140 -- the fixture-shoe shape and the label assertion at :129 that locks the shipped string
- `tools/visual_check/harness.py` lines 100-185 -- `shot/layout/row_y/world_to_screen/win_size/resize/click`
- `tools/visual_check/check_daily_summary.py` lines 115-215 -- `win_origin/launch/stop/geom/row_center`, the helpers `check_fork.py` imports as `D`
- `tools/visual_check/README.md` lines 1-30 and 60-80 -- the run table, the one-at-a-time rule, the five traps
- `.summaries/0.4/IDEAS.md` lines 133-145 (the #1 heading + Status line), 190-226 (test surface → gotchas → Where it grows → the `---` at 225, the insert site for the Built block), and line 46 (the index-table row for #1)
- `.summaries/0.5/NEXT_STEPS.md` lines 522-535 and 575-584 -- the B2 section's head and tail (B3 starts at 585); strike B2c inside it
- Target ≤ 25,000 tokens of ranged reading. NEVER open `src/GameRenderer.cpp` whole (87k chars), `.summaries/0.4/IDEAS.md` whole (147k), `.summaries/0.5/NEXT_STEPS.md` whole (72k), `.summaries/0.4/CONTEXT.md`, `include/nlohmann/json.hpp`, `src/Game.cpp`, `src/InputHandler.cpp`. Do not run the game to discover card orders.

## Do exactly
1. **Write the failing test FIRST and confirm it is red.** Restore the test TU: `cp -a /home/william-ament/.cache/hetero_phase/halted/B2c-20261120-185824/untracked/tests/test_fork_render.cpp tests/test_fork_render.cpp`. Register it in `CMakeLists.txt` immediately after `tests/test_replay_fork_mode.cpp` (line 240). Build: `cmake --build build -j4 2>&1 | tail -20`. **Confirm RED** — the compiler cannot name the missing pure layer: `fatal error: ForkStrip.hpp: No such file or directory`, so the TU is not built and the suite cannot run. **The named FIRST_RED_TEST is the Catch2 case `"fork strip rows come from the fork module's data, not a second copy"` (tags `[ForkRender][Strip]`) in `tests/test_fork_render.cpp`**; its four siblings are `"the fork marker is the ASCII literal >> and every drawn fork string is SFML-safe"` `[ForkRender][Ascii]`, `"the study label and the drift caveat are in the drawn data, not a tooltip"` `[ForkRender][StudyLabel]`, `"AppMode::ReplayFork has a render entry in the mode table"` `[ForkRender][Mode]`, `"the strip geometry is world units and identical at 1600x900 / 1280x800 / 900x560"` `[ForkRender][WorldUnits]`, `"the divergence point is the fork's own (round, hand) key"` `[ForkRender][Divergence]`. Record the red output in `RESULT.md` before writing any code.
2. **Restore the prior attempt's tracked half — do not rewrite it.** `cd /home/william-ament/Documents/Quantum2 && git apply --exclude=CMakeLists.txt /home/william-ament/.cache/hetero_phase/halted/B2c-20261120-185824/work.patch` (planner-verified: this applies clean at HEAD `f648f8b` for every file EXCEPT `CMakeLists.txt`, whose hunk context has moved — that one line is added by hand in step 1). Then `cp -a` the two remaining untracked files: `.../untracked/include/ForkStrip.hpp include/ForkStrip.hpp` and `.../untracked/tools/visual_check/check_fork.py tools/visual_check/check_fork.py`. **Milestone 1 is done. Do not restructure, reformat, rename or "tidy" anything the patch restores** — three gates are already green and a rewrite is how a green gate turns red.
3. **Milestones 2-4 — the drawing, already in the restored patch; verify it, do not re-author it.** The marker is the ASCII literal `">>"` (`ForkStrip::kForkMarker`) — a multi-byte literal reaching `sf::Text` is decoded as ANSI and renders as tofu (U13). The two lines and the divergence point render from the module's data: `GameRenderer::forkStripRowsForTest()` and `ReplayView::drawForkStrip()` both read `ForkStrip`, and the marker set is `fork::forkMarkers()` by delegation, never a second walk. The study label is the FIRST line of the strip, 20 pt `sf::Color(255,60,60)`; the drift caveat is the line under it, 14 pt `sf::Color(200,200,210)`; the taken line and the what-if line follow at 14 pt and cyan. Render these two strings **verbatim, byte-for-byte, ASCII-only**:
   - `STUDY_LABEL` = `STUDY - reveals the dealer's hole card` — this is the string B2b already ships at `src/Game.cpp:155` and `:1177`, exposed by `Game::replayForkStudyLabelForTest()` and locked ASCII-safe by `tests/test_replay_fork_mode.cpp:129`. `src/Game.cpp` is on DO_NOT_TOUCH: **render it, never reword it, never restate it as a second literal at the draw site** (the fork pane draws `rows[0]`, which is the accessor's own string).
   - `DRIFT_CAVEAT` = `Exact for this hand. After it the shoe drifts, so the second line is a what-if, not a fate.` — this string does not exist in the tree; it is authored in the DRAWN data (`ForkStrip::kDriftCaveat`), read by both draw sites. A tooltip is not in scope and does not count.
   - Keep the lowercase self-documenting comment at each draw site: `// study label -- rule 8: this lens reveals the dealer's hole card`. The drawing gate greps **case-insensitively** (`grep -qi "study"`) and must hit BOTH `src/GameRenderer.cpp` and `src/ReplayView.cpp`.
   - Both must pass `PresentationLayout::isSfmlSafeAscii` (the test asserts it).
4. **Build and run the full suite.** `cmake --build build -j4 && ctest --test-dir build --output-on-failure`. The six `[ForkRender]` cases go green; the suite goes from **553** (measured at `f648f8b`) to **559** and must never be below the 508 floor.
5. **Milestone 5 — the on-screen check.** `export DISPLAY=:97` (start `Xvfb :97 -screen 0 1600x1024x24 &` if none), run **one script at a time**: `python3 tools/visual_check/check_fork.py`. It must print PASS for F1-F7, resolve every navigation row BY NAME from `Blackjack2 --print-layout=1600x900` (the `main` section has 11 rows today, `ReviewHistory` is index 4), crop in **world** units through the letterbox, and never press Escape at the main menu.
6. **Milestone 6 — verify at a size OTHER than 1600x900.** F5 requires the same world-unit bands to land on the same content at **1280x800 and 900x560**; a 1600x900-only pass is verifying nothing (the A3 rule).
7. **Prove the check non-vacuous, then restore.** Stub the marker loop in `ReplayView::drawRoundSlider` to empty → **F2 goes red at all three sizes** while F1/F3/F5 stay green. Stub `ForkStrip::kDriftCaveat` to `""` → **F3 goes red**. Record both measurements, then `git checkout` the two files and re-run to green.
8. **List the script in `tools/visual_check/README.md`**: add the `DISPLAY=:97 python3 tools/visual_check/check_fork.py` run line (after the `check_replay_sizes.py` line, 21) and a `| check_fork.py | ... |` row in the "What each script proves" table (after the `check_replay_sizes.py` row, 58) recording the checks, the measured counts and the non-vacuity proof.
9. **Milestone 7 — mark IDEAS.md #1 Built IN PLACE. This is the gate that failed last round.** The gate is `grep -n "Built" .summaries/0.4/IDEAS.md | grep -qi "fork"` — a **per-line** grep, so the word `Built` and the word `fork` must appear **on the same line**. Do both:
   - line 46, the index-table row for #1: change the status cell `**approved · 4th**` to `**Built — B2c (the strip + markers + study label) · 2026-11-21**` — that single line contains `Built` and `Decision Fork`, which is what the gate reads (the `| 8 | Practice Tool |` row at line 53 is the precedent);
   - insert a `**Built — B2c (2026-11-21).**` block after line 223 (inside the #1 section, before the blank + `---` at 224-225) with the three-part note: **what shipped** (`include/ForkStrip.hpp`, the `>>` markers, the two-line strip, the study label, the drift caveat, `ReplayLayout`'s world-unit strip band, `tests/test_fork_render.cpp` red-first, `tools/visual_check/check_fork.py`), **deliberately not built** (rest-of-shoe forks v2, pinning forks to the profile, betting what-ifs = postponed #5, `reshuffleWithRemainingWithSeed`, the human-facing key binding into `AppMode::ReplayFork`), **what this makes cheap** (A2/#4b reuses the divergence machinery and the strip band).
10. **Strike B2c in `.summaries/0.5/NEXT_STEPS.md`** inside the B2 section (522-584): shipped / deliberately not built / what the feature made cheap next.
11. **Re-run the FULL suite and the full gate.** `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure`, clean at `-j4` AND `-j8`; 10× `-j8` soak 10 clean / 0 failing; clean configure + build into a fresh directory exits 0 (`cmake -B /tmp/bj_clean -S . && cmake --build /tmp/bj_clean -j8`); the developer's real profile md5 unchanged against a baseline taken outside the suite. Record every number in `RESULT.md`. **Run no harness command** (`hetero_orch.py` / `hetero_phase.py` / `hetero_metrics.py`) — the driver scores this item.

## Acceptance
- The render test went **red first** (named case `[ForkRender][Strip]`, red because `include/ForkStrip.hpp` did not exist) and is green; all six `[ForkRender]` cases pass.
- The marker is the ASCII literal `">>"`; every drawn fork string passes `isSfmlSafeAscii`; **zero** non-ASCII characters inside string literals in `src/GameRenderer.cpp` (the already-green gate, must stay 0).
- The strip renders from the module's data — one source of truth for draw and test, asserted by size AND membership; the divergence point is the fork's own `(round, hand)` key.
- The study label and the card-drift caveat are **on screen**, in the drawn data, byte-identical to the two operator strings above; `grep -qi "study"` hits BOTH `src/GameRenderer.cpp` and `src/ReplayView.cpp`.
- `tools/visual_check/check_fork.py` exists, runs on `:97`, resolves rows BY NAME from `--print-layout`, is listed in that README's table, and **verifies at 1280x800 and 900x560, not 1600x900 alone**; proven non-vacuous by breaking the code (stubbed markers → F2 red; stubbed caveat → F3 red), then restored.
- The strip's band is world-unit geometry, identical at all three window sizes, and clears every live control: `stripTop = worldH - 280 = 620`, pitch 24, four rows at 620/644/668/692, text bottom ~716 < `summaryTop` 720 < `sliderTop` 750 < `controlsTop` 840; `stripLeft = 60`, `stripRight = panelX - 20 = 1300 < panelX` 1320. **`window.getSize()` count in `src/Replay.cpp` + `src/ReplayView.cpp` stays 0** (the already-green gate).
- `.summaries/0.4/IDEAS.md` marks #1 **Built** in place, with `Built` and `fork` on the same line.
- Suite green at **≥ 508** (baseline 553, expected 559), clean at `-j4` and `-j8`, 10× soak 10 clean / 0 failing, profile md5 unmoved, clean configure into a fresh directory exits 0.
- All six postchecks green: `check_fork.py` ships; 0 non-ASCII literals in `GameRenderer.cpp`; `grep -qi "study"` hits the drawing pair; 0 `window.getSize()` in the Replay pair; IDEAS.md marks #1 Built; suite ≥ 508.
- Record in `RESULT.md`: the strip's layout **in world units** (never window pixels — the coordinate-basis rule A3 enforced), the red-first output, the three-size on-screen measurements with the non-vacuity proof, the suite count, the profile md5, and the named follow-up (the key binding into `AppMode::ReplayFork`).

## Guardrails
- **One item only.** B2c and nothing else: no A2/#4b, no B3, no rest-of-shoe forks, no betting what-ifs, no "while I'm here" change belonging to another idea.
- **Three gates are ALREADY GREEN — do not rebuild, rewrite, reformat or tidy what satisfies them**: 0 non-ASCII string literals in `src/GameRenderer.cpp`; 0 `window.getSize()` in `src/Replay.cpp`/`src/ReplayView.cpp`; suite ≥ 508. Make exactly the 3 RED checks green and nothing else. (The restored patch carries one `window.getSize()` mention in a `GameRenderer.cpp` **comment** — the gate greps only the Replay pair, so it is green; leave it, and never add that token to the Replay pair.)
- **ASCII only** for any string reaching `sf::Text`, or build it as `sf::String(U"…")` (U13). Comments may hold em-dashes; literals may not.
- **Layout is in world units**, derived from the view size (`GameRenderer::worldSizeOf`, `ReplayView::worldDrawSize`, `ReplayLayout::geometryFor`) — never a window pixel, never an absolute. Verify at 1600x900, 1280x800 AND 900x560.
- **Headless-first, rule 7**: the strings and the marker walk live in `include/ForkStrip.hpp`, which stays free of any window type and of `Game&`; the drawn result is measured by the harness. Both halves, every time — never a headless test papering over a presentation problem.
- **Forks are never authoritative**: no `PlayerStats`, no `longHistory`, no achievements, no bankroll; the gate is the shared `Game::persistsProgress()` predicate via `setPersistsProgress(false)`, not a fork-specific conditional. Forks live **in memory only** — no schema change, no `forks` array on `ShoeRecord`, no touch to `include/Serialization.hpp`.
- **Rule 8**: this lens reveals the dealer's hole card, so it is labelled study, unmissably, and stays out of the Daily and out of any race.
- **Do not write `reshuffleWithRemainingWithSeed(played, seed)`** — forks refuse continuation shoes by name.
- **`AppMode` grows only by appending**; no enumerator is renumbered, no ad-hoc booleans in `update()`. `AppMode::ReplayFork` already exists (B2b) — B2c adds only its render row.
- **Register the test TU in `CMakeLists.txt`** — the suite is an explicit source list, not a glob; an unregistered TU looks like coverage and is nothing.
- **Never touch the developer's real profile**: temp `$HOME` (`test_support::IsolatedHome`) for tests, isolated home for the visual run; check the run log for `Corrupt profile … relocated` before trusting a blank screenshot.
- **Visual scripts: ONE at a time** on `:97`; resolve rows by name from `--print-layout`; crop a row's slot, not its hover band; crop in world units; assert baseline ink before trusting a 0-diff; prove non-vacuity by breaking the code.
- **Do not run the game to discover card orders** and do not derive tables in scratch — the first Part B night died that way inside a 131k window.
- **Reading budget ≤ 25,000 tokens** (PHASE_A.md rule 1); range-read, never whole, the files named NEVER-open above.
- **Docs in the same round, tree clean at the end.** `.summaries/0.4/CONTEXT.md`, `.summaries/0.4/first_handoff.md` and `.summaries/0.4/LEDGER.md` stay byte-identical; `LEDGER.md` is appended by the orchestrator, never by you.
- **Do not weaken a gate**: no POSTCHECK and no DO_NOT_TOUCH entry may be removed, narrowed or softened.

## Do NOT touch
- `include/DecisionFork.hpp`
- `src/DecisionFork.cpp`
- `include/Game.hpp`
- `src/Game.cpp`
- `src/InputHandler.cpp`
- `src/Deck.cpp`
- `include/LayoutDump.hpp`
- `tests/test_layout_dump.cpp`
- `include/nlohmann/json.hpp`
- `.summaries/0.4/CONTEXT.md`
- `.summaries/0.4/first_handoff.md`
- `.summaries/0.4/LEDGER.md`
- Also off-limits this round: `include/Serialization.hpp`, `src/PlayerProfile.cpp`, `src/Replay.cpp`, `include/Replay.hpp`, `include/Deck.hpp`, `tests/test_replay_fork_mode.cpp`, `tests/test_decision_fork.cpp`, `tools/visual_check/harness.py`, `tools/visual_check/check_daily_summary.py`, `tools/visual_check/check_replay_sizes.py` (read-only references), and `.summaries/0.5/LEDGER.md` / `.summaries/0.5/PHASE_LEDGER.md` (the orchestrator's).

## Carry over
- The prior attempt is preserved at `/home/william-ament/.cache/hetero_phase/halted/B2c-20261120-185824`; it FAILED on `scope_complete`, `read_budget`, `coder_finished_clean` and the IDEAS.md Built postcheck — not on the code. Its gate was green at 533→539 tests.
- `git apply --exclude=CMakeLists.txt` of that `work.patch` applies clean at HEAD `f648f8b`; only the `CMakeLists.txt` hunk is stale (context moved) — add `tests/test_fork_render.cpp` by hand after line 240.
- The IDEAS.md gate is a **per-line** grep: `Built` and `fork` must be on the SAME line — the index-table row at line 46 is the reliable edit, the in-place block goes after line 223.
- The human-facing key binding into `AppMode::ReplayFork` is NOT built (`src/InputHandler.cpp` is off-limits); the on-screen route is `main.cpp`'s `--fork-fixture` seam. Name it as the follow-up in `NEXT_STEPS.md` and `RESULT.md`.
- `DecisionFork::verdict()` returns the literal `"fork"` (`src/DecisionFork.cpp:290-296`), so the what-if line is built from `result()` + the markers, never from invented prose; a real verdict string is a follow-up, not B2c's.
- In the Replay PLAYING pane no fork is resolved, so `ReplayView::drawForkStrip` prints `"(fork this decision to see it)"` and uses `replay.getBasicStrategyAction()` for the alternative — it never invents a verdict (rule 2).
- `check_fork.py` imports `check_daily_summary` as `D` for `launch/stop/geom/row_center/win_origin/LOG` and repoints `BJ_BIN` at `build/Blackjack2` **before** importing `harness` — keep both, or every shot photographs a stale binary.
- Suite baseline is **553** at `f648f8b` (floor 508); expect **559** after the six `[ForkRender]` cases.
- `TIMEOUT` for this item is raised 4200 → 6000: the prior leg used 4,118 s and was cut off mid-suite.
- Delete the preserved directory only after this round's postchecks replay green (its MANIFEST says so).
