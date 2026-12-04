# PHASE D8a -- Full audit: every place text overlaps text, and a guard that keeps it fixed (critiques.md:25)

PHASE: D8a. GOAL: walk EVERY screen, document every text-on-text collision with its file:line, fix the provable instances, and land a guard that fails the build when a future row collides. DEPENDS_ON: D2b, D7c (both fix a known collision; the audit sees the tree after them). Exemplar: `.summaries/0.6/PHASE_C1b.md`.
THE GROUND TRUTH: the audit machinery exists and is not used globally. `--print-layout` (`main.cpp:39-46`, `include/LayoutDump.hpp`) emits TSV `section index key y_in_world_units` for mainMenu / pauseMenu / gameRules / achievements / dailySummary / the Lab's rows, and `tools/visual_check/harness.py:150 layout()` reads it. Overlap is asserted LOCALLY and piecemeal: `tests/test_hud_layout.cpp` checks the HUD, `tests/test_layout_dump.cpp` the dumped rows, and each visual check re-derives its own geometry. There is NO project-wide assertion that two text boxes on a screen are disjoint -- which is why the operator keeps finding new collisions (the Lab's rows, the replay Analysis panel, the menu's longest label). The known seams are named in the tree: A5 (menu rows disjoint at 900x560), U3 (last row clears the hint line), the Lab's row pitch (D2b), the Analysis panel's 22-unit pitch (D7c).
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. never count tests as the gate.
- Point-in-time claims: `git cat-file -e <sha>:<path>`, never `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: every named layout table (`mainMenuItems`, `pauseMenuItems`, `gameRuleRows`, `simlab::rowGeometry`, `ReplayLayout::Geometry`) is append-only, and the guard's job is to KEEP that true.
- ONE ENGINE, ONE RNG: the guard reads the SAME tables the renderer draws from -- one source of truth, never a copied coordinate table.
- WORLD UNITS, never window pixels; collisions asserted at 1600x900, 1280x720 AND 1024x640. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (at c815905). The floor is the harness's, not the coder's; it COUNTS tests, the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 24
ITEM: D8a
TITLE: Full text-overlap audit -- document every collision, fix what is provable, land a guard
GOAL: Walk every screen the layout tables describe, DOCUMENT every text-on-text collision with its screen, size and file:line, fix the collisions that live in the layout tables, and land ONE guard that fails the build when any registered section's rows collide at any supported size. The audit is the deliverable; the guard keeps it from rotting.
SCOPE:
  - include/TextOverlapGuard.hpp
  - tests/test_text_overlap_guard.cpp
  - tests/test_layout_dump.cpp
  - include/LayoutDump.hpp
  - include/PresentationLayout.hpp
  - .summaries/0.7/TEXT_OVERLAP_AUDIT.md
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D8a.md
DO_NOT_TOUCH:
  - src/GameRenderer.cpp
  - src/StatsDashboard.cpp
  - src/ReplayView.cpp
  - src/SimLabSurface.cpp
  - src/StrategyTrainer.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 5400  # audit + guard
READ_BUDGET: include/LayoutDump.hpp RANGE (2,525 tok): grep -n 'inline const char|section|std::vector' +/-35 x2. tests/test_layout_dump.cpp RANGE (2,906 tok): grep -n 'TEST_CASE' +/-25 x2. include/PresentationLayout.hpp RANGE (13,936 tok): grep -n 'kDesignWorldHeight|struct .*Layout' +/-25 x2. tools/visual_check/harness.py RANGE (3,380 tok): grep -n 'def layout' +/-25 x1 ~= 300 (anchor :150). NEVER open src/GameRenderer.cpp (28,825), src/Game.cpp (27,522), src/InputHandler.cpp (24,657), src/StatsDashboard.cpp (28,055), include/nlohmann/json.hpp (~229,993 tok -- BIGGER THAN THE CODER'S WHOLE WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl Estimated read 2,376 tok.
FIRST_RED_TEST: tests/test_text_overlap_guard.cpp, red first, tagged `Layout:overlap:`. Headless, no window: (a) the guard holds a REGISTRY of the sections it covers, and the test asserts EVERY section `--print-layout` emits is registered -- red today because the registry does not exist; (b) for each registered section, build the row boxes at 1600x900, 1280x720 and 1024x640 from the SAME tables the renderer reads, and assert no two boxes intersect -- print every colliding pair (section, key, key, y, y, height, size); (c) assert each section's widest label fits its row's width budget -- print the string and its width; (d) assert the guard's OWN wall-clock cost is under 60 s (R2-4), measured inside the test, so a guard that drifts into a screenshot suite is RED by construction. Print the collision list into .summaries/0.7/TEXT_OVERLAP_AUDIT.md.
MILESTONES:
  - 1. The test is red and prints the collision list.
  - 2. TEXT_OVERLAP_AUDIT.md carries one `INSTANCE:` line per collision: screen, size, the two strings, each file:line, the measured overlap in world units, and the verdict FIX-NOW / FOLLOW-UP.
  - 3. RESULT_D8a.md carries a `GUARD-SEAMS:` line naming the sections registered, the sections deliberately NOT registered and why, and the box height's unit (the measured text box, not a constant).
  - 4. FIX-NOW instances are fixed in the LAYOUT TABLES only. Screen-drawing files are in DO_NOT_TOUCH: a collision fixable only there is a FOLLOW-UP item, never patched here.
  - 5. The guard reads the renderer's own tables -- no copied coordinates.
  - 6. POSTCHECK 1 greps TextOverlapGuard.hpp for `overlapGuardSections`: never write that token in a comment there.
OPEN_DECISIONS: Record in RESULT_D8a.md (a) the FOLLOW-UP items in priority order with the file each needs, (b) the guard's box-height rule for a proportional font, and (c) whether the guard runs on every build or as a named group. The operator asked to "document the instance and analyze how we could change the UI layout" and to "guard against this in the future" -- both are required. OPERATOR DECISION (2026-11-28): D8a-1 = (b) rank follow-ups by SCREEN, most-used first (Profits, Progress, Replay, Lab). D8a-2 = (a) the box is ascent + descent from the font metrics -- the renderer's own basis, and tests/test_hud_layout.cpp:92-93 already records why tight glyph bounds flap ('Long Win' has a descender, 'Count' does not). D8a-3 = (a) every build, under the operator's constraint: PROGRAMMATIC ONLY -- no window, no screenshot, no pixel scan, no model looking at a picture -- with an ASSERTED wall-clock budget (60 s pending R2-4) inside the test. The fast path is --print-layout (main.cpp:39-46, include/LayoutDump.hpp) + font metrics; the slow pixel path (tools/visual_check/check_leak_legibility.py:224, :260, :286, screenshots via ImageMagick import at harness.py:144) is NOT the guard. R2-4 = (a) the guard test carries an ASSERTED wall-clock budget of 60 s: a guard that grows into a screenshot suite is RED by construction, not merely slow.
POSTCHECK:
  # RED TODAY: include/TextOverlapGuard.hpp does not exist
  - bash -c 'grep -q overlapGuardSections include/TextOverlapGuard.hpp && echo "the overlap guard exists with a section registry"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Layout:overlap:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the overlap-guard cases are GREEN, not merely registered"'
  # RED TODAY: the audit document does not exist
  - bash -c 'test "$(grep -c "^INSTANCE:" .summaries/0.7/TEXT_OVERLAP_AUDIT.md 2>/dev/null)" -ge 3 && echo "the audit documents 3+ instances with file:line"'
  # RED TODAY: RESULT.md carries no GUARD-SEAMS: line
  - bash -c 'grep -q "^GUARD-SEAMS:" RESULT.md && echo "the guard coverage and its box rule are on the record"'
  # FLOOR, not the gate: it counts tests, green at baseline (trap 32). Floor measured at c815905, never by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the collision list, and are green; the audit doc lists every instance with file:line and a verdict; every `--print-layout` section is registered or excluded with a reason; FIX-NOW instances are fixed in the layout tables only; suite >= floor. Write the report at `.summaries/0.7/RESULT_D8a.md`; the harness folds it into root RESULT.md before the postchecks. Do NOT rewrite root RESULT.md.
COMMIT: audit(D8a): text-overlap inventory + a layout guard that fails on collision
DRIVER: verify
```


