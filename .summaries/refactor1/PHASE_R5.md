# PHASE R5 — key-dispatch table (FINDINGS.md F5) — APPROVED (Q5=a), LAST, HIGHEST RISK

PHASE: R5. GOAL: shrink the 169-line key block at `src/InputHandler.cpp:1928`
(18 `if/else`/`key->code` branches) into a table-driven dispatch. APPROVED by the
operator (DECISIONS.md Q5=a, 2026-12-03): run LAST, after R1–R4 are landed and
green. Key handling is the most behavior-sensitive surface in the app: every key is
a contract. This pass is the highest regression risk in the sprint — verify it hardest.

THE GROUND TRUTH (measured at `c0b1d9a`): `sed -n '1928,2097p'
src/InputHandler.cpp | grep -cE 'if |else |key->code'` → 18. The branches are NOT
uniform: many have nested state guards (`game.gameState == GameState::GameOver`,
`game.dailyComplete()`, drill/replay mode checks). A table only fits the branches
that are a pure (key → action) map; the state-guarded ones must stay as code. So
R5 is a PARTIAL table for the simple keys + a retained code path for the guarded
ones — NOT a wholesale rewrite.

HARD_RULES:
- Rule 0 (adapted): RED = the 18-branch chain. DONE = a table for the simple keys +
  suite green + the input tests green. No new test.
- Every key's observable behavior must be identical, including the ORDER of
  evaluation when two keys share a guard. A table that reorders key handling breaks
  the input tests.
- The state-guarded branches (nested `if`) are NOT tabled — keep them as code.
- Do NOT touch public signatures, enums, data shapes, serialization.
- Suite floor ≥ 860.

```step0
ORDER: 5
ITEM: R5
TITLE: key-dispatch table for the simple keys in InputHandler:1928 (OPT-IN)
GOAL: Identify the subset of the 18 branches that are a pure (key → single action)
  map with NO nested state guard. Move those into a small dispatch table (key →
  handler). Leave every state-guarded branch as code. The public key handler reads
  as: table lookup first, then the retained guarded code.
SCOPE:
  - src/InputHandler.cpp
  - .summaries/refactor1/RESULT_R5.md
DO_NOT_TOUCH:
  - include/nlohmann/json.hpp
  - any tests/*.cpp assertions
  - any public signature / enum / serialization shape
TIMEOUT: 5400
READ_BUDGET: src/InputHandler.cpp RANGE :1920-2110 (the whole key block + context).
  The input test group: grep -n the tags in tests/test_input_*.cpp and
  tests/test_menu_navigation.cpp ±10. Estimated read ~16,000 tok.
FIRST_RED_TEST: No new test. RED = the 18-branch chain. DONE = table for the simple
  keys + suite green + input/menu groups green. Prove non-vacuity: the input tests
  must stay green — a reordered key breaks them.
MILESTONES:
  - 1. The simple-key subset is enumerated in RESULT_R5.md (which keys, which stay).
  - 2. The table handles the simple keys; guarded branches unchanged.
  - 3. Full suite green (≥860); input + menu-navigation groups green.
  - 4. Net line delta recorded.
OPEN_DECISIONS: RESOLVED by the operator (DECISIONS.md Q5=a, 2026-12-03).
  OPERATOR DECISION: APPROVED — run R5, LAST, after R1–R4 are landed and green.
  Record in RESULT_R5.md the exact key subset tabled. The guarded (nested-if)
  branches stay as code; only the pure (key -> single action) subset is tabled.
POSTCHECK:
  - bash -c 'ctest --test-dir build -E "Bench|Slow" --output-on-failure 2>&1 | tail -4 | grep -q "100% tests passed" && echo "full suite green"'
  - bash -c 'ctest --test-dir build -R "Input:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "input cases green"'
  - bash -c 'ctest --test-dir build -R "Menu:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "menu-nav cases green"'
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); test "$n" -ge 860 && echo "floor ok"'
  - bash -c 'grep -q "^KEY-SUBSET:" RESULT.md && echo "the tabled key subset is on the record"'
DONE_WHEN: The simple-key subset is tabled; guarded branches unchanged; suite green
  (≥860) and input + menu groups green; net delta recorded. Write
  `.summaries/refactor1/RESULT_R5.md`; do NOT rewrite root RESULT.md.
COMMIT: refactor(R5): table-driven dispatch for the simple keys in InputHandler
DRIVER: verify
```
