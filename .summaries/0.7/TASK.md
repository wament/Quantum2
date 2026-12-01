# TASK: D7c — finish the replay Analysis panel: restore the preserved pure layer, wire the draw site to the measured stack, ship the dump rows, write the report

## Files in scope
- `include/ReplayLayout.hpp`
- `src/ReplayView.cpp`
- `include/LayoutDump.hpp`
- `tests/test_replay_layout.cpp`
- `tests/test_layout_dump.cpp`
- `.summaries/0.7/RESULT_D7c.md`

**DROPPED from the manifest's SCOPE**
- `include/ReplayView.hpp` — `drawAnalysisOverlay(const ReplayInternals::ReplayState&)` keeps its signature; the panel's scroll offset stays 0 this round (the wheel event is consumed in `src/Replay.cpp`, a DO_NOT_TOUCH file), so no member is added and the header needs no edit.
- `tools/visual_check/check_replay_sizes.py` — its R2 band (world x 1330–1570) is a **constraint** on the panel width, not a deliverable; `panelW` stays 260 so R2 stays green. The panel-ink overlap probe is the named follow-up in `RESULT_D7c.md`; every acceptance postcheck runs `ctest`, not the visual script.
- `CMakeLists.txt` — `tests/test_replay_layout.cpp` (registered at line 243) and `tests/test_layout_dump.cpp` are already in the explicit source list; this round creates **no new test TU**, so the list does not change.

## Read first
Restore first (step 1 below) — the line numbers here are **post-restore**. If a range looks wrong, re-anchor with one cheap `grep -n '<symbol>' <file>` (allowed) rather than re-reading.
- `include/ReplayLayout.hpp` lines 1-375 — the whole header **after** the restore: the history helpers, `Geometry` (the new `panelW` is appended at the end), and the restored D7c pure layer (`analysisLinePitch`, `analysisPanelWidth`, `AnalysisLineSpec`, `AnalysisLineBox`, `AnalysisStack`, `analysisStack`, `analysisMaxScrollOffset`) plus `geometryFor`'s panel block. This is the API the draw site and the dump must call.
- `src/ReplayView.cpp` lines 1-40 — includes and the file-local `worldDrawSize` (the world-unit basis; the draw site must keep using it).
- `src/ReplayView.cpp` lines 286-482 — `drawAnalysisOverlay` end to end: the `float y = 45.f` start, `const float lineHeight = 22.f`, the `sf::Vector2f(260.f, g.panelH)` background, and every line with its size, colour and **condition** (the Basic Strategy block, the `Actual:` line and the Kelly `Actual: $` line are conditional).
- `tests/test_replay_layout.cpp` lines 1-42 — includes (the restore adds the SFML + `PresentationLayout` includes) and the file's opening comment.
- `tests/test_replay_layout.cpp` lines 104-129 — `sameGeometry`, the field-for-field comparison; a new `Geometry` field must NOT be inserted into the existing field order.
- `tests/test_replay_layout.cpp` lines 159-186 — the pins `panelX == 1320.f`, `panelTop == 10.f`, `panelH == 680.f` that the draw site must keep.
- `tests/test_replay_layout.cpp` lines 187-484 — the restored `Replay:analysis:` cases (the measured-box helper, the 12-line panel table, the collision/inside/widest/start/section/scroll cases). Do not rewrite them; extend the file.
- `include/PresentationLayout.hpp` lines 495-535 — `rectsOverlap` / `rectInside`, the shared predicates every overlap case must use.
- `tests/test_hud_layout.cpp` lines 1-30 — the precedent for loading the real font once (`assets/fonts/roboto/RobotoFlex-VariableFont.ttf`) in a layout test.
- `src/Replay.cpp` lines 899-912 — **read only, never edit**: `maxHistoryScrollOffset()`'s clamp shape (`entries - visible`, floored at 0) that `analysisMaxScrollOffset` mirrors.
- `include/LayoutDump.hpp` lines 1-30 — the namespace, the `dump(worldW, worldH)` signature and the tab-separated row contract (`section\tindex\tkey\ty`).
- `include/LayoutDump.hpp` lines 300-368 — the D6b/D6c/D6d precedent for appending a section at the **END** of `dump()` so no existing row moves a byte.
- `tests/test_layout_dump.cpp` lines 1-75 — the include order (`Constants.hpp` before `Game.hpp`), the `Row` struct, `parse()` and the `section()` helper your new case will use.
- `tools/visual_check/check_replay_sizes.py` lines 20-40 — the check list, including R2's "the analysis panel occupies world x 1320-1580".
- `tools/visual_check/check_replay_sizes.py` lines 245-258 — R2's band (world 1330-1570): the panel's right edge must stay at world x 1580, so `panelW` stays 260.
- Do NOT open: `src/Replay.cpp` whole (48,331 ch), `include/Replay.hpp` whole (25,520 ch), `src/GameRenderer.cpp`, `src/Game.cpp`, `src/InputHandler.cpp`, `src/StatsDashboard.cpp`, `include/nlohmann/json.hpp` (~230,000 tok, HTTP 400), `.summaries/0.4/CONTEXT.md`, `.summaries/0.6/LEDGER.md`, `.summaries/0.6/METRICS.jsonl`, anything under `build/`, `RESULT.md` (431,869 ch — the harness folds your fragment in; you never read it).

## Do exactly
1. **Restore the preserved attempt, then write the new failing test and confirm it is RED.**
   a. `cd /home/william-ament/Documents/Quantum2 && git apply --check /home/william-ament/.cache/hetero_phase/halted/D7c-20261201-190423/work.patch && git apply /home/william-ament/.cache/hetero_phase/halted/D7c-20261201-190423/work.patch` (verified to apply cleanly today, both hunks). This restores the pure layer in `include/ReplayLayout.hpp` (+206 lines) and the `Replay:analysis:` cases in `tests/test_replay_layout.cpp` (+291 lines) — the work that already makes two post-round checks green. **Do not rebuild, rewrite, reformat or "tidy" it.** Do NOT run the `rm -rf` line in that `MANIFEST.txt`.
   b. `cmake --build build -j4 > /tmp/b.log 2>&1; tail -20 /tmp/b.log` then `ctest --test-dir build -R "Replay:analysis:" 2>&1 | tail -4` — confirm the restored cases are green (they are the two already-green postchecks).
   c. **Write the new test FIRST, in `tests/test_layout_dump.cpp`, named exactly** `Replay:analysis: the layout dump reports the panel's line boxes and what is scrolled past` **with tags** `[layout][dump][Replay][analysis]`. It parses `layoutdump::dump(1600.f, 900.f)`, takes section `"replay"`, and requires: one row per panel line whose `key` and `y` equal `ReplayLayout::analysisStack(ReplayLayout::analysisReferenceSpecs(), g.panelTop, g.panelH, 0)`'s boxes (`Approx(...).margin(0.005)`); a `panel_left` row at `g.panelX` and a `panel_right` row at `g.panelX + g.panelW`; a `scrolled_past` row equal to the stack's `scrolledPastLines`; and an `overflow_units` row `<= 0`.
   d. **Confirm it is red and print the reason.** It is red today for two provable reasons: `grep -c 'out << "replay' include/LayoutDump.hpp` prints `0` (the dump has no `replay` section) and `ReplayLayout::analysisPanelLines` / `analysisReferenceSpecs` / `analysisMeasuredBox` do not exist (compile failure). Record the red output in `RESULT_D7c.md` — this round's red-first evidence.
2. **Add the named, font-free panel table to `include/ReplayLayout.hpp`** (append at the end of the namespace; never reorder `Geometry`'s existing fields — the appended `panelW` stays last):
   - `struct AnalysisPanelLine { std::string key; unsigned size; bool startsSection; };`
   - `inline const std::vector<AnalysisPanelLine>& analysisPanelLines();` — the panel's twelve lines in draw order, keyed by the names the dump and the harness resolve: `analysis_title` 16, `running_count` 14, `true_count` 14, `cards_remaining` 14, `basic_strategy_header` 14 **startsSection**, `book_action` 18, `actual_action` 13, `kelly_title` 14, `kelly_bet` 16, `profit_title` 14, `shoe_profit` 14, `shoe_context` 12.
   - `inline float analysisMeasuredBox(unsigned size);` — the **measured** box (ascent − descent) for each drawn size the table uses. Measure them with the real font in the test (step 3), then pin those numbers here; the test asserts equality with the live font, so the pinned table cannot drift from `assets/fonts/roboto/RobotoFlex-VariableFont.ttf`.
   - `inline std::vector<AnalysisLineSpec> analysisReferenceSpecs();` — `analysisMeasuredBox(size)` mapped over `analysisPanelLines()`. This is the font-free stack the **dump** builds, so `--print-layout` and the draw read ONE table.
3. **Add the second new case to `tests/test_replay_layout.cpp`, tagged `[Replay][ReplayLayout][analysis]`, named** `Replay:analysis: the pinned reference table equals the live font measurements` — for every entry of `analysisPanelLines()`, `REQUIRE(analysisMeasuredBox(size) == Approx(font.getAscent(size) - font.getDescent(size)).margin(0.01f))`, and `REQUIRE(analysisReferenceSpecs().size() == analysisPanelLines().size())`. Confirm it is red before the header exists, green after.
4. **Wire the draw site** (`src/ReplayView.cpp`, `drawAnalysisOverlay`, lines 286-482) to the header — this is the half the prior attempt never did, and the reason the panel still overlaps on screen:
   - Delete `float y = 45.f`, `const float lineHeight = 22.f` and the `sf::Vector2f(260.f, g.panelH)` literal. The background becomes `sf::RectangleShape bg(sf::Vector2f(g.panelW, g.panelH)); bg.setPosition({panelX, g.panelTop});`.
   - Build the spec vector **from the live conditions** with a local lambda that pushes `{key, font.getAscent(size) - font.getDescent(size), startsSection}`, taking the key/size/section from `ReplayLayout::analysisPanelLines()` (the draw site must call `analysisPanelLines` by name). Keep every existing condition exactly as it is: the Basic Strategy block only when the hand is live, the `Actual:` line only when `actionsTaken` is non-empty, the Kelly `Actual: $` line only when `!state.playerHands.empty()`.
   - Call `const ReplayLayout::AnalysisStack stack = ReplayLayout::analysisStack(specs, g.panelTop, g.panelH, 0);` and position every `sf::Text` at `{panelX + ReplayLayout::kAnalysisInnerPadding, <that key's box.top>}` via one lookup over `stack.boxes`. **One stepped cursor: the stack's boxes. No second index, no `y +=` anywhere.**
   - Keep every string, colour, size and fill exactly as today; ASCII only into `sf::Text`; no window pixel enters (the only size read stays `worldDrawSize(window)`).
   - The scroll offset is the literal `0` with a comment naming the follow-up: the wheel is consumed in `src/Replay.cpp`, which this round's DO_NOT_TOUCH list forbids. `analysisMaxScrollOffset` is already tested and returns 0 at every window size (the world is the fixed 1600×900 view, so `panelH` is 680 everywhere and the measured stack fits), so nothing is scrolled past today and the dump says so.
5. **Append the `replay` section at the END of `dump()` in `include/LayoutDump.hpp`** (add `#include "ReplayLayout.hpp"`; it is SFML-free, so no cycle). Emit `panel_left`, `panel_right`, `panel_top`, `panel_bottom`, one row per box (`replay\t<i>\t<key>\t<box.top>`), then `scrolled_past` (the stack's `scrolledPastLines`) and `overflow_units` (`stack.contentHeight - g.panelH`). Build it from `analysisReferenceSpecs()` and `geometryFor(worldW, worldH)`. No existing section's line changes a byte.
6. **Make the panel width a named rule that does not move:** `g.panelW` must stay **260** (the restored clamp `std::max(analysisPanelWidth(kAnalysisWidestStringWidth), kWorldWidth - 20.f - g.panelX)` gives 260 because the measured widest string is ~197 with padding). That keeps `tests/test_presentation_layout.cpp:401` (which builds the rect with the literal `260.f`) and the visual check's R2 band green. **Do not edit `tests/test_presentation_layout.cpp`** — it is out of scope.
7. **Re-run the full suite:** `cmake --build build -j4 > /tmp/b.log 2>&1; tail -20 /tmp/b.log` then `ctest --test-dir build -j4 --output-on-failure > /tmp/t.log 2>&1; grep -E 'Failed|tests passed' /tmp/t.log`. Then the round's own gates, all of which are RED today:
   - `ctest --test-dir build -R "Replay:analysis:" 2>&1 | tail -4` → `100% tests passed`
   - `grep -q analysisLinePitch include/ReplayLayout.hpp`
   - `grep -q "Replay:analysis:" tests/test_replay_layout.cpp`
   - `grep -q analysisPanelLines src/ReplayView.cpp`
   - `! grep -Eq 'lineHeight = 22\.f|float y = 45\.f|Vector2f\(260\.f, g\.panelH\)' src/ReplayView.cpp`
   - `grep -q 'out << "replay' include/LayoutDump.hpp`
   - `n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686` (today 842; the restored cases take it to ~849)
8. **Write the report at `.summaries/0.7/RESULT_D7c.md`** — that file only, never the repo-root `RESULT.md` (one shared file; the harness folds your fragment in after the leg and before the postchecks, so the `^ANALYSIS-PITCH:` grep still works). It must contain, each on its own line:
   - a line starting at column 0 with `ANALYSIS-PITCH:` naming the pitch's unit (the **measured** font box, ascent − descent, plus `kAnalysisLineGap`) and the stack's start (`g.panelTop`, 10, not the literal 45), with the measured pitch **before** (22, hard-coded) and **after** (per drawn size: 12/13/14/16/18 pt boxes and the pitch each yields), plus the colliding pair the red run printed (the 18 pt `Surrender` box against the 16 pt `$` box under the shipped 22).
   - the three open decisions answered: **(a)** the panel width — a named `panelW` in `geometryFor`, measured against the widest string, **does not grow** (stays 260, right edge anchored at world x 1580, so R2 and `test_presentation_layout.cpp:401` stay green); **(b)** the Basic Strategy block is its own header with a one-line gap and **no divider** (`startsSection` + `kAnalysisSectionGap`); **(c)** at 1024×640 the world is the fixed 1600×900 view, so `panelH` is 680 at every window size and the measured stack (~280 units) fits — no font shrink, no dropped line, no grown panel; the clamp (`analysisMaxScrollOffset`, mirroring `maxHistoryScrollOffset`) plus the dump's `scrolled_past` / `overflow_units` rows are what make any future overflow loud instead of silent.
   - the manifest amendment for the operator (the coder cannot apply it): `TIMEOUT: 3600` → `5400` (the prior leg ran 4,329.5 s); SCOPE widened by `include/LayoutDump.hpp` + `tests/test_layout_dump.cpp`, narrowed by the three drops above; three POSTCHECKs added (the draw-site table, the literal-removal, the dump section). **No POSTCHECK and no DO_NOT_TOUCH entry was removed or narrowed.**
   - the follow-ups: the wheel wiring (blocked this round by `src/Replay.cpp` in DO_NOT_TOUCH), and the `tools/visual_check/` panel-ink overlap probe.
9. Leave the tree **dirty** — no `git add`, `commit`, `checkout`, `reset`, `restore`, `stash`, `amend` or `push`. The driver commits what it measures.

## Acceptance
- The tagged `Replay:analysis:` cases went **red first** (the new dump case: no `replay` section, undefined `analysisPanelLines`/`analysisReferenceSpecs`; the restored cases: the 18 pt box against the shipped 22-unit pitch), printed the colliding boxes, and are **green**: `ctest --test-dir build -R "Replay:analysis:" 2>&1 | tail -4` reports `100% tests passed`.
- No adjacent line box intersects at 1600×900, 1280×720 **or** 1024×640; every box sits inside the panel rect; the widest measured string fits the panel's named width; the stack starts at `g.panelTop`, not at 45.
- `grep -q analysisLinePitch include/ReplayLayout.hpp` passes; `grep -q "Replay:analysis:" tests/test_replay_layout.cpp` passes; `grep -q "^ANALYSIS-PITCH:" RESULT.md` passes **via the folded fragment** (you write `.summaries/0.7/RESULT_D7c.md`).
- The draw site contains **no** `lineHeight = 22.f`, **no** `float y = 45.f`, **no** `Vector2f(260.f, g.panelH)`, and calls `analysisPanelLines` — the panel is fixed on screen, not only in the header.
- `include/LayoutDump.hpp` emits a `replay` section whose rows equal the stack the draw builds, including `scrolled_past` and `overflow_units`; no existing dump row moved.
- `Geometry`'s existing fields keep their order (`panelW` is appended, last); suite ≥ 686 (floor is the harness's, never yours to assert); the developer's profile md5 is unchanged; `git status --porcelain` names only the six scope files plus the harness's own pre-dirty `.summaries/0.7/{LEDGER,PHASE_LEDGER,METRICS.jsonl,TASK}`.

## Guardrails
- **One item.** D7c only. No other Part A/B item, no "while I'm here" change, nothing outside the six scope files.
- **Gates RUN their cases** (`ctest -R "Replay:analysis:" … 100% tests passed`); the test-count floor counts tests and is **not** the gate (trap 32). Floor 686 is measured at `c815905` by the harness, never by you.
- **APPEND, never INSERT:** `ReplayLayout::Geometry`'s fields are append-only; the `replay` dump section goes at the END of `dump()`.
- **WORLD UNITS, never window pixels.** The pitch comes from the measured text box; the panel's X/top/height come from `geometryFor`; no `window.getSize()` enters. Assert at 1280×720 and 1024×640. ASCII only into `sf::Text` (U13).
- **ONE ENGINE, ONE RNG:** the panel reads the SAME stepped cursor the table draws from — one stack, one index. A replay makes no profile write; the predicate is `persistsProgress()`. Never touch `~/.local/share/blackjack/saves/`.
- **A POSTCHECK greps a file for a token: do NOT write that token in a comment in that file.** `analysisLinePitch` in `include/ReplayLayout.hpp`, `analysisPanelLines` in `src/ReplayView.cpp` and `out << "replay` in `include/LayoutDump.hpp` must appear as **real code** (the definition / the call / the emit), never as a comment.
- Reading is the budget: read only the ranges above, read each file once, redirect build/test logs and read only the verdict lines. ~16.3k tokens of ranged reading is the whole allowance — do not exceed 18,694.
- No git mutation, no harness run, no writing `TASK.md`, no writing the repo-root `RESULT.md`. Point-in-time claims use `git cat-file -e <sha>:<path>`, never `test -f`.

## Do NOT touch
- `src/Replay.cpp`
- `include/Replay.hpp`
- `src/GameRenderer.cpp`
- `src/StatsDashboard.cpp`
- `include/nlohmann/json.hpp`
- `.summaries/0.4/CONTEXT.md`
- `.summaries/0.6/LEDGER.md`
- `.summaries/0.6/METRICS.jsonl`
- also off-limits (out of scope, do not edit): `tests/test_presentation_layout.cpp`, `CMakeLists.txt`, `tools/visual_check/check_replay_sizes.py`, `include/ReplayView.hpp`, the repo-root `RESULT.md`, and the restored D7c cases inside `include/ReplayLayout.hpp` / `tests/test_replay_layout.cpp` (extend them, do not rewrite them).

## Carry over
- The prior attempt is restored, not rewritten: `git apply` of `/home/william-ament/.cache/hetero_phase/halted/D7c-20261201-190423/work.patch` is step 1; its `MANIFEST.txt` `rm -rf` line must NOT be run until the round is scored.
- The prior round's three acceptance failures are the reason for this plan: `scope_complete` (7 declared files, 2 changed → three labelled drops + two adds), `read_budget`/`whole_file_reads` (this list is ~16.3k tok, all ranged, nothing outside scope), and the missing `^ANALYSIS-PITCH:` line (the report goes in `.summaries/0.7/RESULT_D7c.md`, which the harness folds into root `RESULT.md` before the postchecks).
- The panel's scroll offset is the literal `0` in the draw site; wiring the wheel needs `src/Replay.cpp` (DO_NOT_TOUCH this round) — the pure layer (`analysisStack`'s `scrollOffset`, `analysisMaxScrollOffset`) and the dump's `scrolled_past` row are already in place for it.
- `panelW` is pinned at 260 by the clamp; if a future string pushes the measured width past 260, the panel grows rightward from `panelX` 1320 and the visual check's R2 band (1330–1570) plus `tests/test_presentation_layout.cpp:401` are the two things that must move together.
- `analysisMeasuredBox`'s numbers are pinned constants; the test that pins them to the live font is the drift guard — a font swap turns it red, which is the point.
- Commit message for the driver: `fix(D7c): replay Analysis panel derives its pitch from measured text; no overlap`.
