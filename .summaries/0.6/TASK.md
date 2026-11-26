# TASK: C2c — restore the preserved centring attempt, make the 3 red gates green, report the centring basis
## Files in scope
- include/PresentationLayout.hpp
- include/GameRenderer.hpp
- src/GameRenderer.cpp
- tests/test_rules_panel_editing.cpp
- .summaries/0.6/RESULT_C2c.md

**DROPPED from the manifest's SCOPE**
- src/GameRules.cpp — read-only input to the width table (the 7 labels + value strings); the preserved attempt changes no line in it, so declaring it would create a delivery obligation the round cannot satisfy.
- include/GameRules.hpp — same reason: `gameRuleRows()` / `gameRuleDescription()` are consumed unchanged; geometry lives in PresentationLayout.hpp.
- CMakeLists.txt — `tests/test_rules_panel_editing.cpp` is already registered at CMakeLists.txt:247 and this round adds no new test TU, so the file is never written.

## Read first
- /home/william-ament/.cache/hetero_phase/halted/C2c-20261126-135856/work.patch lines 1-357 (whole file) — the preserved prior attempt; it applies cleanly to HEAD `df20409` and is the work you are restoring, not rewriting
- /home/william-ament/.cache/hetero_phase/halted/C2c-20261126-135856/MANIFEST.txt lines 1-14 (whole file) — the prior verdict: all 4 postchecks True, killed by orchestrator timeout at 3229 s
- .summaries/0.6/PHASE_C2c.md lines 1-62 (whole file) — this item's manifest: milestones, postchecks, DONE_WHEN
- include/PresentationLayout.hpp lines 196-340 — `ListLayout` (no x fields today), `gameRulesLayout` at :247, and the `rectsOverlap` / `rectInside` / `rowRect` predicates the tests assert with
- src/GameRenderer.cpp lines 1420-1490 — `gameRulesRowYForTest`, `hoveredRulesRowAt` (the literal 420 band around the world centre), `gameRulesLayoutForTest`
- src/GameRenderer.cpp lines 1933-1980 — `drawGameRules`: the defect, `line.setPosition(sf::Vector2f(cx, ...))` puts the text's LEFT edge on the world centre
- include/GameRenderer.hpp lines 210-235 — the presentation seam where `gameRulesRowLeftXForTest` must be declared
- include/GameRules.hpp lines 95-111 — `GameRuleRow`, `gameRuleRows()`, `gameRuleDescription()` declarations (the row count and the value strings)
- src/GameRules.cpp lines 15-58 — the 7 shipped labels and every reachable value string: the width table's inputs
- tests/test_rules_panel_editing.cpp lines 1-41 (whole file) — the file you append the tagged cases to; the B6 editing test in it must stay green untouched
- tests/test_presentation_layout.cpp lines 155-180 — U3's rules/instruction no-overlap test: the contract you must not break
- tests/test_presentation_layout.cpp lines 245-300 — the hover-at-world-centre loop and the accessor==pure-helper test: these constrain the hover band's centre
- CMakeLists.txt lines 240-250 — confirms the test TU is already registered (read only, do not edit)
- NEVER open: src/GameRenderer.cpp whole (27,599 tok), include/Game.hpp (16,703), src/InputHandler.cpp (17,697), include/nlohmann/json.hpp (~230,000 tok, HTTP 400), tests/test_presentation_layout.cpp whole, .summaries/0.4/CONTEXT.md, .summaries/0.5/NEXT_STEPS.md, .summaries/0.5/LEDGER.md, anything under build/. Estimated read ≈ 11,800 tok.

## Do exactly
1. Write the failing test FIRST and confirm it is red. Apply ONLY the test hunks of the preserved patch — `cd /home/william-ament/Documents/Quantum2 && git apply --include='tests/*' /home/william-ament/.cache/hetero_phase/halted/C2c-20261126-135856/work.patch` — then `cmake --build build -j8 2>&1 | tail -20` and `ctest --test-dir build -R "Rules:centring:" 2>&1 | tail -4`. Record BOTH outputs verbatim in .summaries/0.6/RESULT_C2c.md as the red-first evidence. The test id that must be red: **`Rules:centring: every rules row shares ONE left x at 1280x720`** (red because `ListLayout::leftX` / `blockWidth` / `rulesBlockWidth` / `gameRulesRowLeftXForTest` do not exist yet, so the TU does not compile and `-R` finds no test). The other six `Rules:centring:` cases in the same hunk are part of the same red group.
2. Apply the source hunks unchanged — `git apply --include='include/*' --include='src/*' /home/william-ament/.cache/hetero_phase/halted/C2c-20261126-135856/work.patch`. This is the minimal change: `ListLayout` gains `leftX` + `blockWidth` (defaulted to 0 so `achievementListLayout` and every existing consumer keep their values); `gameRulesLayout` sets `L.blockWidth = rulesBlockWidth(n)` and `L.leftX = worldW * 0.5f - 0.5f * L.blockWidth`, i.e. the block's x is computed from worldW and the widest row, never a hard-coded pixel offset (milestone 2); `drawGameRules` draws every row at `L.leftX` with the text's default (0,0) origin, so all rows share ONE left x and the text stays left-aligned (milestone 3); `hoveredRulesRowAt`'s band centre moves to `L.leftX + 0.5f * L.blockWidth` with half-width `0.5f * L.blockWidth` so the click target follows the block.
3. Make the ONE substantive repair the preserved attempt is missing: its `rulesValueColumnWidth()` returns 270.3 (the width of "Dealer hits soft 17 (H17)"), but the widest value the panel can ever draw is the flipped **"Dealer stands on soft 17" = 273.6** world units at 24 pt in `assets/fonts/noto/NotoSans-Regular.ttf`. Change that one constant to 273.6 so the block width is the widest *reachable* row and the centring is honest. Do not touch the other constants: I re-measured them against the shipped font and they are right — widest label "Double After Split" = 198.5, marker "  " = 12.5, gap "   " = 18.7, instruction line at 14 pt = 312.5.
4. Milestone 4 — editing behaviour is unchanged: geometry only. Do not touch `applyGameRuleEdit`, `Game::update()`'s GameRules case, `InputHandler`'s wheel path, or the B6 test in tests/test_rules_panel_editing.cpp.
5. Milestone 5 — POSTCHECK 1 greps `include/PresentationLayout.hpp` for `leftX` in the 24 lines after `gameRulesLayout`. The token may appear there ONLY as the real assignment `L.leftX = ...`; do not add a comment containing `leftX` inside that window (the struct field at :211 is far outside it and is fine).
6. Re-run the full suite: `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure -E "Bench"`, then `ctest --test-dir build -N | tail -1`. The count must be ≥ 673 (the 7 tagged cases take it to ~680). Then run the four postchecks from the repo root and paste their output into the report.
7. Write .summaries/0.6/RESULT_C2c.md (that exact path — never the repo-root RESULT.md): the red-first outputs from step 1, the centring basis (the OPEN_DECISIONS answer), the measured font numbers from step 3, the postcheck outputs, and the before/after suite count.
8. Commit the five in-scope files with the manifest's message: `fix(C2c): custom rules list -- computed block centring with left-aligned text`. Stage nothing else (`.summaries/0.6/LEDGER.md`, `PHASE_LEDGER.md` and `TASK.md` are pre-dirty by the orchestrator — leave them).

## Acceptance
- The tagged cases went red first (step 1 output recorded) and are green: `ctest --test-dir build -R "Rules:centring:"` prints `100% tests passed`.
- `grep -A24 "gameRulesLayout" include/PresentationLayout.hpp | grep -q "leftX"` is green, satisfied by the real assignment, not a comment.
- `grep -q "Rules:centring:" tests/test_rules_panel_editing.cpp` is green.
- The rules block is optically centred with ONE shared left x at 1280x720 AND 1024x640; no row overlaps the instruction line, the footer, its own value column, or the world edge; the hover band follows the block so every row is still clickable and a cursor 40 units left of the block resolves to -1.
- Editing behaviour unchanged (the B6 test and the U3 test stay green); suite ≥ 673; the floor check reports ≥ 608.
- .summaries/0.6/RESULT_C2c.md names the centring basis: **widest label + widest reachable value, measured from the shipped font at 24 pt, with the block's centre placed on worldW/2** — optical centring, not a fixed fraction of worldW (a fixed fraction ignores the widest row; a fixed pixel offset makes leftX identical at both sizes; both are asserted against).

## Guardrails
- One item only: C2c. No other Part A / Part B item, no "while I'm here" change, nothing written outside the five scope files.
- Gates RUN their cases. The `-R "Rules:centring:"` check is the feature gate; the `-ge 608` floor only COUNTS tests, is green at baseline by design, and is the harness's number measured at `af48711` — never write a floor into the report, never present the count as the feature proof (trap 32).
- Do not remove, narrow or weaken any POSTCHECK or DO_NOT_TOUCH entry; acceptance compares those sets before/after and a shrink is a hard FAIL.
- World units, never window pixels: assert at 1280x720 and 1024x640, NOT 1600x900 (that is the one size where window pixels and world units coincide, so a defect there is invisible).
- ASCII only into `sf::Text`. Append, never insert, in any enum — this item touches no enum. Do not widen `GameRules`.
- Never touch `~/.local/share/blackjack/saves/`; no per-test `$HOME` guard; these tests are pure geometry — no `Game`, no window, no filesystem.
- Do not paper over a presentation problem with a headless test: assert the pure helper AND the renderer accessor that draws with it (the patch's accessor==helper case is that half).
- Write `.summaries/0.6/RESULT_C2c.md` only. Do NOT rewrite the repo-root RESULT.md — it is one shared file and C4a's round destroyed C2a's and C3b's reports.
- Do not delete the cache copy at /home/william-ament/.cache/hetero_phase/halted/C2c-20261126-135856 (the MANIFEST's `rm -rf` restore line is the operator's, not yours) and do not run any harness command.
- Keep the suite green throughout; never finish below the starting count.

## Do NOT touch
- src/StatsDashboard.cpp
- include/StatsDashboard.hpp
- src/SimLabSurface.cpp
- src/InputHandler.cpp
- include/Game.hpp
- src/PlayerProfile.cpp
- include/Serialization.hpp
- include/nlohmann/json.hpp
- .summaries/0.4/CONTEXT.md
- .summaries/0.5/NEXT_STEPS.md
- .summaries/0.5/LEDGER.md

## Carry over
- The operator's "already green" list is stale: at `df20409` only the floor check is green. `ctest -R "Rules:centring:"` is RED in the tree ("No tests were found") because the preserved attempt is NOT applied — all three red gates must be made green this round.
- The prior leg was killed by SIGTERM at 3229 s against `TIMEOUT: 3000` with all 4 postchecks already True and no METRICS record; the harness should raise this item's TIMEOUT to ~4200 (the coder cannot change the manifest).
- The preserved patch is complete and applies cleanly (verified with `git apply --check` at `df20409`); the only repair this round is the value-column constant 270.3 → 273.6.
- `include/LayoutDump.hpp` emits only y for rules rows, so `--print-layout` cannot see the new x; an on-screen check via `tools/visual_check/check_u3_u11.py` (which resolves rules rows by name) is the cheap next step, not this round's gate.
- The width table is keyed to the 7 shipped labels/values: if a future round adds a longer label or value, re-measure it from `assets/fonts/noto/NotoSans-Regular.ttf` at 24 pt (advance × size / unitsPerEm, upem 1000) or the centring drifts.
