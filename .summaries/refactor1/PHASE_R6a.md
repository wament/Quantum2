# PHASE R6a — comment-audit sweep, render / HUD / layout / chart-primitives comment sweep

PHASE: R6a. GOAL: re-author the COMMENTS across the 20 files listed in SCOPE, so
every comment is FRESH and accurate to what the code does NOW, and each repeated explanation
is stated ONCE at its canonical home with the copies pointing there. This pass changes ONLY
comments — zero code behavior. It is one of six sized slices of the original PHASE_R6.md
sweep, cut to fit the coder's context window (the parent scope was ~357% of the window and
killed two legs).

DEPENDS_ON: the R6 salvage (commit dc420b1), which established the four canonical homes.
This slice POINTS AT them; it does not restate them.

THE CANONICAL HOMES ALREADY ESTABLISHED (do not duplicate these, reference them):
  - ONE engine / ONE RNG ............ include/Simulator.hpp:10
  - world-units / one geometry basis  include/PresentationLayout.hpp:9
  - ASCII into sf::Text (U13) ....... include/PresentationLayout.hpp:123
  - the [Bench] / [Slow] gate tiers . tests/test_simulator.cpp:216

THE GROUND TRUTH: three sprints of feature work plus six refactor passes leave comments that
(a) describe code as it was when written, not as it is now; (b) repeat the same rule in many
files; (c) carry stale file:line pointers that the refactor moved. Read `git log --oneline --
<file>` and `git blame` to know what each block does NOW and why.

HARD_RULES:
- Rule 0 (adapted): RED = stale/duplicated comments. DONE = comments re-authored + build green
  + suite green + the diff is COMMENT-ONLY + net comment lines reduced.
- COMMENT-ONLY. No code line, string literal, macro body, test, signature, enum, data shape,
  or serialization changes. `git diff` must show ONLY comment-line edits. A comment inside a
  raw string, a verbatim block, a macro continuation, or a raw-string test fixture is CODE.
- PRESERVE harness-significant comments: the `# RED TODAY:` lines in PHASE_*.md manifests, and
  any comment token a POSTCHECK greps. Check every POSTCHECK grep token before deleting the
  comment that carries it.
- ACCURACY over brevity: a re-authored comment must be TRUE of the current code.
- DEDUPLICATE, do not ERASE: load-bearing warnings and trap notes stay — state each ONCE at
  its canonical home and point the copies there.
- Stale file:line pointers: drop the line number and name the symbol or the test instead.
- Do NOT sweep files outside SCOPE. If a rule's copies live outside this slice, point at the
  canonical home; do not edit the other file.

```step0
ORDER: 7
ITEM: R6a
TITLE: render / HUD / layout / chart-primitives comment sweep — comment-only, 20 files
GOAL: Sweep every file in SCOPE. For each comment: confirm it is true of the CURRENT code
  (read the code + git history), rewrite it to say what the code does and WHY now, and
  collapse repeated explanations to the canonical home with the rest referencing it.
  Comment-only. Publish the sweep record in .summaries/refactor1/RESULT_R6a.md.
SCOPE:
  - include/ChartPrimitives.hpp
  - include/FontManager.hpp
  - include/ForkStrip.hpp
  - include/Graphics.hpp
  - include/HUD.hpp
  - include/HUDState.hpp
  - include/LayoutDump.hpp
  - include/ModeStatsLabels.hpp
  - include/SideBetLabels.hpp
  - include/SoundManager.hpp
  - include/StatBox.hpp
  - include/TextOverlapGuard.hpp
  - include/ToastQueue.hpp
  - src/ChartPrimitives.cpp
  - src/FontManager.cpp
  - src/Graphics.cpp
  - src/HUD.cpp
  - src/SoundManager.cpp
  - src/StatBox.cpp
  - src/ToastQueue.cpp
  - .summaries/refactor1/RESULT_R6a.md
DO_NOT_TOUCH:
  - any CODE line, string literal, macro body, raw-string fixture, test assertion
  - the `# RED TODAY:` manifest comments and any comment token a POSTCHECK greps
  - include/nlohmann/json.hpp; .summaries/0.4/CONTEXT.md; build/; METRICS.jsonl
  - any file NOT in SCOPE (the other five slices own those)
  - the four canonical-home blocks listed above (they are the target of the pointers, not a
    copy to be folded in)
TIMEOUT: 5400
READ_BUDGET: this slice is sized to fit the coder window — sweep it file by file, reading each
  in full once. Do NOT open include/nlohmann/json.hpp (~230k tok, HTTP 400) or
  .summaries/0.4/CONTEXT.md. Do NOT read the other five slices' files.
FIRST_RED_TEST: No new test — comment-only. RED = stale/duplicated comments. Prove non-vacuity:
  `git diff` shows ONLY comment-line changes (no code line changed), the build is green, and
  the suite is green. A comment edit that breaks the build means it touched a string/macro/
  verbatim region — revert that edit.
MILESTONES:
  - 1. `git diff -- <file>` for each SCOPE file shows ONLY comment-line changes.
  - 2. Every `# RED TODAY:` manifest comment and every postcheck-grepped token survives.
  - 3. Build green; full suite green (>=860).
  - 4. Net comment-line count reduced (recorded in .summaries/refactor1/RESULT_R6a.md).
  - 5. A `COMMENT-SWEEP-R6a:` line in .summaries/refactor1/RESULT_R6a.md naming the canonical home chosen for each rule this slice
       deduplicated, and the net comment-line delta.
OPEN_DECISIONS: Record in .summaries/refactor1/RESULT_R6a.md the canonical home chosen for each repeated rule this slice
  touches. If a rule's canonical home is not one of the four established, say so and name the
  new home. Do not decide silently.
POSTCHECK:
  # the diff is comment-only: no code line changed (strip comments, compare) — covers src,
  # include AND tests, which the parent manifest's check did not
  - bash -c 'git diff --unified=0 -- src include tests | grep -E "^[+-]" | grep -vE "^(\+\+\+|---)" | grep -vE "^[+-]\s*(//|/\*|\*|#include)" | grep -vE "^[+-]\s*$" | wc -l | grep -q "^0$" && echo "the diff touches ONLY comment lines (no code line changed)"'
  # the rule-0 gate comments survive
  - bash -c 'grep -c "RED TODAY" .summaries/0.7/PHASE_D0a.md | grep -qv "^0$" && echo "the RED TODAY manifest comments survive the sweep"'
  # the build is the comment-region verifier (a comment edit in a string/macro breaks it)
  - bash -c 'cmake --build build -j2 2>&1 | tail -3 | grep -qiE "Built target|ninja: no work|Consolidate" && echo "build green (no comment edit hit a code region)"'
  # the suite is the contract
  - bash -c 'ctest --test-dir build -E "Bench|Slow" --output-on-failure 2>&1 | tail -4 | grep -q "100% tests passed" && echo "full suite green"'
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 860)"; test "$n" -ge 860'
  # net comment reduction is the point — the token is PER-SLICE on purpose: the parent's
  # `COMMENT-SWEEP:` line is already in root RESULT.md from the dc420b1 salvage, so reusing it
  # here would pass this postcheck VACUOUSLY, off another round's work
  - bash -c 'grep -q "^COMMENT-SWEEP-R6a:" RESULT.md && echo "R6a sweep contract + line delta are on the record"'
DONE_WHEN: Every SCOPE file's diff is comment-only; the RED TODAY comments and postcheck-grepped
  tokens survive; build green and full suite green (>=860); net comment lines reduced and
  recorded; the canonical homes named. Write `.summaries/refactor1/RESULT_R6a.md`; do NOT rewrite root RESULT.md.
COMMIT: refactor(R6a): comment-audit sweep — render / HUD / layout / chart-primitives comment sweep
```
