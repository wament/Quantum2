# HANDOFF — Comment-Audit Sweep (R6) — for a FRESH context window

You are starting with NO memory of prior sessions. Read this whole file first, then
act. Your job is ONE phase of a larger refactor: a full-tree **comment audit sweep**.
Do not do the other phases. Do not add features. Do not change behavior.

## WHAT THIS PROJECT IS
A C++ / SFML blackjack training app (`Blackjack2`), built with CMake, tested with
Catch2 (suite ~860 tests, `ctest --test-dir build`). Repo root:
`/home/william-ament/Documents/Quantum2`. Three feature sprints (0.5, 0.6, 0.7) added
~18,400 lines; a refactor sprint (`refactor1`) is collapsing boilerplate and splitting
mega-functions. The full plan is in `.summaries/refactor1/` — read `FINDINGS.md` and
`NEXT_STEPS.md` for context.

## WHERE YOUR PHASE SITS — RUN IT LAST
This is **R6, the final phase**. It runs ONLY after R1–R5 are landed and green,
because R1–R5 MOVE code (extract helpers, split functions, add TextDraw.hpp, table
the key dispatch). Comments must describe the FINAL shape, so the sweep comes after
the moves. Before you start, confirm R1–R5 are landed:
`python3 hetero/lib/hetero_replay.py --manifest .summaries/refactor1/PHASE_R1.md
--manifest .summaries/refactor1/PHASE_R2.md --manifest .summaries/refactor1/PHASE_R3.md
--manifest .summaries/refactor1/PHASE_R4.md --manifest .summaries/refactor1/PHASE_R5.md
--verify-rows --expect landed` — all must read LANDED/green. If they are not, STOP:
R6 is not ready.

## THE TASK
Sweep every source file the 0.5/0.6/0.7 sprints and R1–R5 touched. For each comment:
1. **Read the code it describes AND its history** — `git log --oneline -- <file>`,
   `git blame -L <region> <file>`, `git show <sha>`. You have full history access;
   use it to learn what the block does NOW and why it exists.
2. **Confirm accuracy.** A comment written months ago may describe code that has since
   changed. If the comment is false of the current code, FIX it (correct it), do not
   just shorten it. Accuracy is the first requirement; brevity is second.
3. **Reduce repetition.** The same rule is copy-pasted across many files — the
   world-units/letterbox basis, ONE-engine/ONE-RNG, ASCII-only-into-sf::Text (U13),
   the `[Bench]`/`[Slow]` gate-tier rationale, "fold RESULT into root RESULT.md", the
   resize rule. Choose ONE canonical home for each rule (the file that owns it), state
   it fully ONCE there, and replace the other copies with a one-line pointer.
4. **Refresh stale pointers.** `file.cpp:123` line numbers rot. Re-derive them from
   the current tree, or drop the number and name the symbol (symbol names do not rot).

The goal: comments as FRESH as the code — every one true of the current tree, the
same idea stated once, no drift, no duplicated essays.

## HARD RULES (non-negotiable)
- **COMMENT-ONLY.** Zero code changes. No edits to any statement, string literal,
  macro body, raw-string fixture, test assertion, signature, enum, data shape, or
  serialization. `git diff` must show ONLY comment-line changes. A "comment" inside a
  raw string, a verbatim block, a macro continuation, or a test fixture is CODE —
  leave it.
- **PRESERVE harness-significant comments.** The `# RED TODAY:` lines in
  `.summaries/*/PHASE_*.md` are read by the rule-0 gate — never remove them. Any
  comment token that a POSTCHECK greps for must NOT be deleted from the comment that
  carries it (check the POSTCHECK blocks in the PHASE files before touching a token).
- **DEDUPLICATE, do not ERASE.** Load-bearing warnings and trap notes (e.g.
  "load-bearing, not cosmetic", "a round that rewrites root RESULT.md erases its
  predecessors") are the record of real failures. Keep each; state it once canonically
  and point the copies there. Never delete a warning to hit a line count.
- **Do not touch:** `include/nlohmann/json.hpp` (~230k tokens, larger than your
  window — opening it dies), `.summaries/0.4/CONTEXT.md`, anything under `build/`,
  any `METRICS.jsonl`, `~/.local/share/blackjack/saves/`.
- Work file-by-file so you stay inside your context window; do not open whole huge
  files at once.

## VERIFY (all must pass before you are done)
1. `cmake --build build -j2` — green. (A comment edit that breaks the build means you
   hit a string/macro/verbatim region — revert that edit.)
2. `ctest --test-dir build -E "Bench|Slow" --output-on-failure` — 100% pass, ≥860.
   (The `[Bench]`/`[Slow]` tiers are excluded from the gate; run them on demand with
   `ctest --test-dir build -R "Bench|Slow"`.)
3. The diff is comment-only:
   `git diff --unified=0 -- src include | grep -E "^[+-]" | grep -vE "^(\+\+\+|---)"
   | grep -vE "^[+-]\s*(//|/\*|\*|#include)" | grep -vE "^[+-]\s*$" | wc -l` → must be 0.
4. Net comment-line count reduced — record the before/after.

## OUTPUT
Write `.summaries/refactor1/RESULT_R6.md` with:
- a `COMMENT-SWEEP:` line naming the canonical home chosen for each deduplicated rule;
- the net comment-line delta (before → after);
- the list of files swept and, per file, one line on what was corrected/deduplicated;
- any comment you found that was FALSE of the current code and how you corrected it.
Do NOT rewrite the repo-root `RESULT.md` (it is one shared file; a rewrite erases
prior phases' reports).

## MANIFEST
The authoritative spec for this phase is `.summaries/refactor1/PHASE_R6.md` (the
step0 block: SCOPE, DO_NOT_TOUCH, POSTCHECK, DONE_WHEN). This handoff is the
plain-language brief; PHASE_R6.md is the contract. When they differ, the manifest wins.
