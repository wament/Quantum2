# CRITIQUES / OPERATOR BRIEF — refactor1

This is not a feature sprint. The last three sprints (0.5, 0.6, 0.7) added ~18,400
lines across 68 files (measured `git diff --stat df2959d..HEAD -- src include`).
We assume that code is *decent* — the scan below confirms it largely is — but it is
not set in stone. This sprint reviews those additions for redundancy and line count,
to save tokens and improve maintainability, while preserving 100% of external behavior.

## THE OPERATOR'S RULES (verbatim intent)
1. Do NOT change behavior, data shapes, or public signatures unless explicitly
   requested. Existing tests and callers are the contract.
2. Identify duplicated logic, dead code, overly long functions, mixed
   responsibilities, and stale abstractions.
3. Consolidate repeated logic into cohesive helpers / shared modules ONLY when it
   genuinely reduces duplication — no over-fragmenting, no premature abstraction.
4. Break the work into small, incremental passes (dead code → shared helpers →
   control flow → separation of concerns).
5. Before editing: list the redundancies, propose a step-by-step plan, state how
   each step is verified. **Wait for operator approval before applying.**
6. After each pass: summarize what changed, note edge cases/risks, list the
   tests/checks to run. If no meaningful cleanup is needed, say so — do not force edits.

## WHAT "SUCCESS" LOOKS LIKE
- Net line count goes DOWN. Every pass must show a measured reduction.
- The full suite stays green (floor 860 tests, measured `ctest --test-dir build -N`
  at HEAD `c0b1d9a`, 2026-12-03). No test is edited to pass; no public signature moves.
- Behavior is byte-for-byte identical at the surface the tests and callers see.
- A pass that finds nothing worth doing is CLOSED WITH A NOTE, not padded.

## SCOPE — the 3-sprint additions are the target
- 0.5 base commit: `df2959d` (2026-11-18).
- 0.6/0.7 base commit: `c815905` (2026-11-27, "0.6 complete").
- HEAD: `c0b1d9a` (2026-12-02).
- The scan (`FINDINGS.md`) is scoped to files that grew in `df2959d..HEAD`. Files
  untouched by the three sprints are OUT of scope unless a shared helper they call
  is being consolidated.

## OUT OF SCOPE (do not touch)
- `include/nlohmann/json.hpp` (~230k tok — larger than the coder window; HTTP 400).
- `.summaries/0.4/CONTEXT.md` (exceeds the coder window).
- Any `build/` path, any `METRICS.jsonl`.
- Public signatures, enum values (`Tab`, `AppMode`, `MenuOption`), data shapes,
  serialization formats, and every test's assertions. Those are the contract.
