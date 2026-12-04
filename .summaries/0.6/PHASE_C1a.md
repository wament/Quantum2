# PHASE C1a -- Leaks tab legibility (critiques.MD:7)

PHASE: C1a. GOAL: make the Leaks panel's text legible. DEPENDS_ON: B5b landed green.
Exemplar: `.summaries/0.5/PHASE_B4.md`.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. Never count tests as the gate.
- Point-in-time claims are `git cat-file -e <sha>:<path>`, NEVER `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4. Coder window 131,072 tok (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: Tab's last value today is `Leaks` (include/StatsDashboard.hpp:53-60); same rule for AppMode and MenuOption.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`. A session that must not touch the profile uses the ONE predicate `persistsProgress()`.
- WORLD UNITS, never window pixels: assert legibility at a size OTHER than 1600x900.
- ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No per-test $HOME guard.
- A POSTCHECK that greps a file for a token: that token must NOT be written in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 608` (measured by the harness at af48711). The floor is the harness's, NOT a number the coder writes -- a coder that picks its own floor has no floor. The floor COUNTS tests; the `-R "<tag>"` check is what RUNS them (trap 32).

```step0
ORDER: 1
ITEM: C1a
TITLE: Leaks tab -- space the text so it is legible
GOAL: Give the Leaks panel a world-unit layout with measured row pitch so no two strings overlap: title, mode line, ranked rows and the honesty label each own a band. A row that cannot fit truncates with a visible marker instead of drawing over its neighbour. Geometry lives in PresentationLayout (headless-testable); the panel draws from it.
SCOPE:
  - include/PresentationLayout.hpp
  - src/StatsDashboard.cpp
  - include/StatsDashboard.hpp
  - tests/test_leak_report.cpp
  - tools/visual_check/check_leak_legibility.py
  - CMakeLists.txt
  - .summaries/0.6/RESULT_C1a.md
DO_NOT_TOUCH:
  - src/ActionEV.cpp
  - include/ActionEV.hpp
  - src/GameRenderer.cpp
  - include/Game.hpp
  - src/PlayerProfile.cpp
  - include/Serialization.hpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.5/NEXT_STEPS.md
  - .summaries/0.5/LEDGER.md
TIMEOUT: 3600  # medium round
READ_BUDGET: include/PresentationLayout.hpp whole (7,836 tok) -- gameRulesLayout :247 and the achievements list :214 are the models to copy. src/StatsDashboard.cpp BY RANGE ONLY (file 14,136 tok): grep -n 'drawLeaksTab|appendSituationLabel|formatLeakRows' then +/-40 (anchors :382 :414 :815) ~= 600 tok. include/StatsDashboard.hpp whole (4,557). tests/test_leak_report.cpp whole (8,132). tools/visual_check/_TEMPLATE.py whole (1,590). NEVER open src/GameRenderer.cpp (27,599), include/Game.hpp (16,703), include/nlohmann/json.hpp, .summaries/0.4/CONTEXT.md. Estimated read 15,281 tok.
FIRST_RED_TEST: tests/test_leak_report.cpp, red first, tagged `Leaks:legibility:`. A pure PresentationLayout leakLayout(worldW,worldH,rowCount) returns bands whose pitch is >= the font line height, with NO pair of bands overlapping, asserted at 1280x720 AND 1024x640 (not 1600x900). Every drawn string passes isSfmlSafeAscii. An un-fittable row is truncated with a visible marker, never drawn over its neighbour.
MILESTONES:
  - 1. The test is red and names the missing leakLayout symbol.
  - 2. Geometry is a fraction of worldW/worldH; no window pixels.
  - 3. The panel draws from leakLayout -- one source of truth for draw and test.
  - 4. POSTCHECK 1 greps PresentationLayout.hpp for `leakLayout`: do not write that token in a comment there.
  - 5. No leak semantics change here -- C1b owns the data.
OPEN_DECISIONS: Record in .summaries/0.6/RESULT_C1a.md the row pitch in world units and the truncation marker, so C1d reuses them instead of inventing a second spacing rule.
POSTCHECK:
  # RED TODAY: PresentationLayout.hpp has no leakLayout symbol (grep -n Leak in that file finds none)
  - bash -c 'grep -q leakLayout include/PresentationLayout.hpp && echo "leak layout is a pure testable symbol"'
  # RED TODAY: the check file does not exist
  - bash -c 'test -f tools/visual_check/check_leak_legibility.py && echo "on-screen check ships with the fix"'
  # RED TODAY: the tagged cases do not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Leaks:legibility:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "legibility cases GREEN, not merely registered"'
  # FLOOR, NOT THE FEATURE GATE: this counts tests and is green at baseline by design; the feature gate is the `-R "<tag>"` check above, which RUNS the cases (trap 32). The floor is the harness's, measured at af48711, never written by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 608 at af48711)"; test "$n" -ge 608'
DONE_WHEN: The tagged cases went red first and are green; leakLayout bands never overlap at 1280x720 and 1024x640; the panel draws from it; the on-screen check runs on :97 at a non-1600x900 size; suite >= baseline. Proof in .summaries/0.6/RESULT_C1a.md -- run no harness command. Write the report at `.summaries/0.6/RESULT_C1a.md` -- the harness folds that file into the repo-root RESULT.md after the leg and BEFORE the postchecks, so every POSTCHECK grepping root RESULT.md for this item's token sees it. Do NOT rewrite the repo-root RESULT.md: it is one shared file, and a round that rewrites it can erase its predecessors' reports (on this slate C4a's round destroyed C2a's and C3b's).
COMMIT: fix(C1a): Leaks tab world-unit layout -- measured row pitch, no overlapping text
DRIVER: verify
# VERIFIED LANDED 2026-11-23, not hand-marked: the round ran 4,883 s, tests 608->614, and its
# own POSTCHECK block replays 4/4 ALL GREEN against the current tree (hetero_replay.py --item
# C1a --expect landed), including the `-R "Leaks:legibility:"` check that RUNS the cases. It
# scored FAIL on acceptance reasons `scope_respected` + `coder_finished_clean`; the first is
# trap 39 (the parser read 0 scope patterns from bare bullets, so it called all five in-scope
# files out of scope) -- the checker was wrong, not the work, which is B1a/B1b's mode. The
# second is real and is the reason this row is `verify` and not `STATUS: landed`: the coder
# leg died mid-round (no_run_result), so the gate is green on a leg that did not finish.
# `DRIVER: verify` re-measures it every launch; `STATUS: landed` would print postchecks it
# never runs (trap 5) and short-circuit on precedence (trap 4).
```