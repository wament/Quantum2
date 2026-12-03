# PHASE R6 — comment-audit sweep (LAST; runs after R1–R5 amend the code)

PHASE: R6. GOAL: re-author the COMMENTS across the code the 0.5/0.6/0.7 sprints and
the R1–R5 refactor passes touched, in one full sweep, so every comment is FRESH and
accurate to what the code does NOW, and the same explanation is stated ONCE
canonically instead of copy-pasted N times. This pass changes ONLY comments — zero
code behavior. DEPENDS_ON: R1, R2, R3, R4, R5 (it runs LAST, over the amended tree,
so the comments describe the final shape, not an intermediate one). The operator's
full brief for a fresh context window is `HANDOFF_COMMENT_AUDIT.md` (this dir).

THE GROUND TRUTH: three sprints of feature work plus five refactor passes leave
comments that (a) describe code as it was when written, not as it is now; (b) repeat
the same rule in many files (the world-units basis, ONE-engine/ONE-RNG, ASCII/U13,
the Bench/Slow gate rationale, the "fold RESULT into root RESULT.md" rule, the
letterbox/resize rule); (c) carry stale file:line pointers that the refactor moved.
The model doing this pass can read the whole git history (`git log`, `git blame`,
`git show`) to know what each block does NOW and why.

HARD_RULES:
- Rule 0 (adapted): RED = stale/duplicated comments. DONE = comments re-authored +
  build green + suite green + the diff is COMMENT-ONLY + net comment lines reduced.
- COMMENT-ONLY. No code line, string literal, macro body, test, signature, enum,
  data shape, or serialization changes. `git diff` must show ONLY comment-line edits.
  A comment inside a raw string, a verbatim block, a macro continuation, or a
  raw-string test fixture is CODE — do not touch it.
- PRESERVE harness-significant comments: the `# RED TODAY:` lines in PHASE_*.md
  manifests (the rule-0 gate reads them), and any comment token a POSTCHECK greps
  (the "do not write that token in a comment" trap — the inverse: a token a postcheck
  greps must NOT be removed from the comment it lives in). Check every POSTCHECK grep
  token before deleting the comment that carries it.
- ACCURACY over brevity: a re-authored comment must be TRUE of the current code.
  Verify against the code and history; a comment true at authoring and false now must
  be corrected, not just shortened.
- DEDUPLICATE, do not ERASE: load-bearing warnings and trap notes (e.g. "load-bearing,
  not cosmetic", "a round that rewrites root RESULT.md erases its predecessors")

```step0
ORDER: 6
ITEM: R6
TITLE: comment-audit sweep — re-author comments to be fresh, accurate, non-repeating
GOAL: Sweep every file the 0.5/0.6/0.7 sprints and R1–R5 touched. For each comment:
  confirm it is true of the CURRENT code (read the code + git history), rewrite it to
  say what the code does and WHY now, and collapse repeated explanations to one
  canonical statement with the rest referencing it. Comment-only. Publish the sweep
  contract in RESULT_R6.md.
SCOPE:
  - the 0.5/0.6/0.7-touched src/*.cpp and include/*.hpp (see FINDINGS.md; the render
    + engine + dashboard + drill + replay + lab files)
  - the files R1–R5 amended (TextDraw.hpp, PresentationLayout.hpp, the split functions)
  - .summaries/refactor1/RESULT_R6.md
DO_NOT_TOUCH:
  - any CODE line, string literal, macro body, raw-string fixture, test assertion
  - the `# RED TODAY:` manifest comments and any comment token a POSTCHECK greps
  - include/nlohmann/json.hpp; .summaries/0.4/CONTEXT.md; build/; METRICS.jsonl
  - ~/.local/share/blackjack/saves/
TIMEOUT: 5400   # a full-tree comment sweep is broad; give it the room to read history
READ_BUDGET: this pass reads BROADLY by design (it must see the whole tree to dedupe).
  Read the touched files' comment surfaces; use `git log --oneline -- <file>` and
  `git blame` for history. Do NOT open include/nlohmann/json.hpp (~230k tok, HTTP 400)
  or .summaries/0.4/CONTEXT.md. Work file-by-file to stay under the coder window.
FIRST_RED_TEST: No new test — comment-only. RED = stale/duplicated comments. Prove
  non-vacuity: `git diff` shows ONLY comment-line changes (no code line changed), the
  build is green, and the suite is green. A comment edit that breaks the build means
  it touched a string/macro/verbatim region — revert that edit.
MILESTONES:
  - 1. `git diff -- <file>` for each touched file shows ONLY comment-line changes.
  - 2. Every `# RED TODAY:` manifest comment and every postcheck-grepped token survives.
  - 3. Build green; full suite green (≥860); the Layout/HUD/Presentation groups green.
  - 4. Net comment-line count reduced (recorded in RESULT_R6.md).
  - 5. `COMMENT-SWEEP:` line in RESULT_R6.md listing the canonical homes chosen for
       each deduplicated rule (world-units, ONE-engine/ONE-RNG, ASCII/U13, gate tiers).
OPEN_DECISIONS: Record in RESULT_R6.md the canonical home chosen for each repeated
  rule (e.g. the world-units rule canonically in GameRenderer's header comment; the
  gate-tier rationale canonically in hetero_phase.py). Do not decide silently.
POSTCHECK:
  # the diff is comment-only: no code line changed (strip comments, compare)
  - bash -c 'git diff --unified=0 -- src include | grep -E "^[+-]" | grep -vE "^(\+\+\+|---)" | grep -vE "^[+-]\s*(//|/\*|\*|#include)" | grep -vE "^[+-]\s*$" | wc -l | grep -q "^0$" && echo "the diff touches ONLY comment lines (no code line changed)"'
  # the rule-0 gate comments survive
  - bash -c 'grep -c "RED TODAY" .summaries/0.7/PHASE_D0a.md | grep -qv "^0$" && echo "the RED TODAY manifest comments survive the sweep"'
  # the build is the comment-region verifier (a comment edit in a string/macro breaks it)
  - bash -c 'cmake --build build -j2 2>&1 | tail -3 | grep -qiE "Built target|ninja: no work|Consolidate" && echo "build green (no comment edit hit a code region)"'
  # the suite is the contract
  - bash -c 'ctest --test-dir build -E "Bench|Slow" --output-on-failure 2>&1 | tail -4 | grep -q "100% tests passed" && echo "full suite green"'
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 860)"; test "$n" -ge 860'
  # net comment reduction is the point
  - bash -c 'grep -q "^COMMENT-SWEEP:" RESULT.md && echo "the sweep contract + line delta are on the record"'
DONE_WHEN: Every touched file's diff is comment-only; the RED TODAY comments and
  postcheck-grepped tokens survive; build green and full suite green (≥860); net
  comment lines reduced and recorded; the canonical homes for each deduplicated rule
  are named. Write `.summaries/refactor1/RESULT_R6.md`; do NOT rewrite root RESULT.md.
COMMIT: refactor(R6): comment-audit sweep — fresh, accurate, non-repeating comments
DRIVER: verify
```

  stay — state each ONCE at its canonical home and point the copies there.
- Stale file:line pointers: re-derive them from the current tree, or drop the line
  number and name the symbol instead (line numbers rot; symbol names do not).
- Suite floor ≥ 860 (measured at `c0b1d9a`). Gate suite excludes `[Bench]`/`[Slow]`.
