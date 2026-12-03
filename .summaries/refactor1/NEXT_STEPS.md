# NEXT_STEPS — refactor1 — INDEX ONLY. Read the named manifest per pass.

The passes are ordered by value ÷ risk, smallest and safest first. Each is one
hetero PHASE manifest. A pass is behavior-preserving: the gate is "the suite stays
green + the touched module's tagged groups stay green + the line count drops", NOT a
new red feature test. Rule 0 (name what is RED TODAY) is adapted for refactors: the
red state is the *duplication existing*, and the DONE gate is *the duplication gone +
suite green + net lines removed*.

## THE PASSES
| pass | what | manifest | order | risk | net lines (est.) |
|---|---|---|---|---|---|
| R1 | Shared text-drawing helper; collapse 117 sf::Text blocks + 5 local helpers | `PHASE_R1.md` | 1 | LOW | −300..−500 |
| R2 | Dead code + unused-include sweep | `PHASE_R2.md` | 2 | LOW | −20..−60 |
| R3 | World-size guard consolidation | `PHASE_R3.md` | 3 | LOW | −10..−25 |
| R4 | Split the mega-functions: data-shape vs draw | `PHASE_R4.md` | 4 | MED | ~0 (moves, not removes) |
| R5 | Key-dispatch table (InputHandler:1928) — APPROVED (Q5=a) | `PHASE_R5.md` | 5 | HIGH | −80..−120 |
| R6 | Comment-audit sweep — fresh, accurate, non-repeating comments (LAST) | `PHASE_R6.md` + `HANDOFF_COMMENT_AUDIT.md` | 6 | LOW | −100..−400 (comments) |

## ORDERING / DEPENDENCIES
- R1 → R3 → R2 are independent and safe; run them first, in any order (R1 first:
  biggest win, and R4's split helpers will want R1's `drawText`).
- R4 depends on R1 (the extracted draw helpers call `TextDraw::drawText`).
- R5 is APPROVED (Q5=a) and runs after R1–R4 are landed and green.
- R6 is the comment sweep and runs LAST, after R1–R5 are landed and green — it
  re-authors comments over the FINAL code shape. Its fresh-context brief is
  `HANDOFF_COMMENT_AUDIT.md`.

## VISION-QA POLICY (operator Q6, 2026-12-03)
The vision segment (the 8080 model looking at the running app) is a sprint-end SOFT
gate that costs ~300–600s. It is **OFF by default** and only for cosmetic / gameplay-
action / visual-state verification. The launcher omits it; activate deliberately with
the 3rd arg: `hetero/bin/hetero_launch_refactor1.sh --go A vision`. No tests are cut
to reduce gate time — the launcher gates 0–5 run in ~37s (the 96s Simulator
convergence and the 27-min bench are excluded from every gate; run them in special
testing with `ctest -R "Slow"` / `-R "Bench"`).

## THE CONTRACT (every pass)
- Floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` ≥ 860 (measured at
  HEAD `c0b1d9a`, 2026-12-03). The floor COUNTS tests; the feature gate is the
  touched module's `ctest -R "<tag>"` group RUNS green.
- No test file's assertions are edited. No public signature, enum value, data shape,
  or serialization format moves.
- Net line count MUST drop (R4 excepted: it relocates, and must not grow).
- Measure before/after: `wc -l src/*.cpp include/*.hpp | tail -1` recorded in each
  pass's RESULT.

## VERIFICATION PER PASS (the short form; full POSTCHECK in each manifest)
1. `cmake --build build -j2` — compiles clean.
2. `ctest --test-dir build -E "Bench|Slow" --output-on-failure` — suite green (≥860).
   The `[Bench]` (1M-hand, ~27 min) and `[Slow]` (100k-hand convergence, ~90 s) tiers
   are EXCLUDED from every gate. Run them only on demand (opt-in):
   `ctest --test-dir build -R "Bench|Slow"`.
3. The touched module's tagged group: `ctest --test-dir build -R "<tag>"` → 100% pass.
4. `wc -l` before/after — net reduction recorded.
5. R1/R4: the visual checks under `tools/visual_check/` for the touched screen
   (layout geometry must be pixel-identical — a text helper must not move a glyph).

## SOURCE OF TRUTH
- Operator's words: `critiques.md` (this dir) — read whole.
- The evidence: `FINDINGS.md` (this dir) — every claim has a repro command.
- Format exemplar: `.summaries/0.7/PHASE_D0a.md`; investigation shape
  `.summaries/0.6/PHASE_C1b.md`. Manifest keys: `hetero/bin/hetero_README.md`.
- Brief for the coder legs: `handoff_prompt.md` (symlink → `../0.5/handoff_prompt.md`,
  the same brief 0.6 and 0.7 use).
- Launcher: `hetero/bin/hetero_launch_refactor1.sh` (mirrors `hetero_launch07.sh`).
- No LEDGER.md by design — the harness writes it. Evidence lands in each
  `RESULT_R<x>.md`; the harness folds it into root RESULT.md before the postchecks.
- `PHASE_LEDGER.md` (this dir) is the append-only prose ledger for operator decisions.

## OPEN BEFORE ANY LEG RUNS
1. `build/` configured and synced so `-R "<tag>"` gates run. A gate whose tag matches
   nothing is RED, not green.
2. The suite floor is 860 (re-measure at launch; it grows as features land).
3. R5 is NOT scheduled by default — it is behind DECISIONS.md Q5.
