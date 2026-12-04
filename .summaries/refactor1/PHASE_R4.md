# PHASE R4 — split the mega-functions: data-shape vs draw (FINDINGS.md F2)

PHASE: R4. GOAL: split the worst long functions so each does ONE job — the
data-shaping half separated from the drawing half into named file-local helpers.
This pass RELOCATES code; it must not grow the line count and must not move a
pixel. DEPENDS_ON: R1 (the extracted draw helpers call `textdraw::drawText`).

THE GROUND TRUTH (measured at `c0b1d9a`, brace-depth scan in `tools_scan/analyze.py`):
namespace-level functions/blocks ≥90 lines, the ones that MIX responsibilities:
- `src/Simulator.cpp:113` (191) — hand-pricing + action mapping + settle loop.
- `src/SimLabSurface.cpp:431` (179) — config + run + surface build.
- `src/StatsDashboard.cpp:729` (164) and `:2039` (162) — tab data + draw.
- `src/StrategyTrainer.cpp:527` (151) — branch render + panel layout.
- `src/DrillScorer.cpp:217` (140) `dealTableRound` — deal + book + NPC.
- `src/GameRenderer.cpp:745` (140) — per-player hand draw.
LEAVE ALONE (data tables, not logic): `src/Challenge.cpp:33` `buildTable` (186),
`src/ValueControl.cpp:158` `authoredControls` (94).

HARD_RULES:
- Rule 0 (adapted): RED = the mixed mega-function. DONE = named single-job helpers +
  suite green + line count NOT increased. No new test.
- Extract, do not rewrite. The helper bodies are the SAME statements moved out, in
  the SAME order. No logic edits, no reordering of side effects, no "improvements".
- The public entry keeps its exact signature and its observable sequence of calls.
- Do NOT touch public signatures, enums, data shapes, serialization.
- Do NOT split a data table.
- Suite floor ≥ 860.

```step0
ORDER: 4
ITEM: R4
TITLE: split the mega-functions — data-shape half from draw half
GOAL: For each listed mega-function, extract the cohesive sub-steps into named
  file-local (anonymous-namespace) helpers so the public body reads as a short
  sequence of single-job calls. Start with the 3 highest-value: Simulator.cpp:113,
  SimLabSurface.cpp:431, StatsDashboard.cpp:729. Add more only if the first 3 land
  clean.
SCOPE:
  - src/Simulator.cpp
  - src/SimLabSurface.cpp
  - src/StatsDashboard.cpp
  - (optional, only if 1-3 land clean) src/StrategyTrainer.cpp, src/DrillScorer.cpp,
    src/GameRenderer.cpp
  - .summaries/refactor1/RESULT_R4.md
DO_NOT_TOUCH:
  - include/nlohmann/json.hpp
  - any tests/*.cpp assertions
  - any public signature / enum / serialization shape
  - the data tables (Challenge::buildTable, ValueControl::authoredControls)
TIMEOUT: 5400
READ_BUDGET: src/Simulator.cpp RANGE :100-310 (the 191-line fn).
  src/SimLabSurface.cpp RANGE :425-615. src/StatsDashboard.cpp RANGE :720-895.
  (Optional) src/StrategyTrainer.cpp :520-680, src/DrillScorer.cpp :210-360,
  src/GameRenderer.cpp :740-885. Estimated read ~20,000 tok.
FIRST_RED_TEST: No new test. RED = the mega-function. DONE = single-job helpers +
  suite green + line count not increased. Prove non-vacuity: the touched module's
  tagged group (Simulator / SimLab / Stats) must stay green — a moved side-effect
  order breaks them.
MILESTONES:
  - 1. Each targeted function's body is a short call sequence to named helpers.
  - 2. No helper body reorders side effects (diff is pure extraction).
  - 3. Full suite green (≥860); Simulator/SimLab/Stats groups green.
  - 4. `wc -l` NOT increased (extraction adds ≤ the helper signatures).
  - 5. `SPLITS:` line in RESULT_R4.md listing each new helper + its job.
OPEN_DECISIONS: RESOLVED by the operator (DECISIONS.md Q3=b, 2026-12-03).
  OPERATOR DECISION: split ALL the non-data-table mega-functions listed in
  FINDINGS.md F2 (Simulator:113, SimLabSurface:431, StatsDashboard:729,
  StatsDashboard:2039, StrategyTrainer:527, DrillScorer:217, GameRenderer:745),
  not just the first 3. Data tables (Challenge::buildTable,
  ValueControl::authoredControls) are NOT split. If a function's tests are thin,
  flag it in RESULT_R4.md and split conservatively (pure extraction only) — do not
  skip it silently.
POSTCHECK:
  # the suite is the contract; a reordered side effect breaks the module group
  - bash -c 'ctest --test-dir build -E "Bench|Slow" --output-on-failure 2>&1 | tail -4 | grep -q "100% tests passed" && echo "full suite green"'
  - bash -c 'ctest --test-dir build -R "Simulator:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "Simulator cases green"'
  - bash -c 'ctest --test-dir build -R "SimLab:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "SimLab cases green"'
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); test "$n" -ge 860 && echo "floor ok"'
  # extraction must not grow the file
  - bash -c 'grep -q "^LINES-DELTA:" RESULT.md && echo "the line delta is on the record (must be <= 0 net growth)"'
DONE_WHEN: The 3 (up to 6) targeted functions are split into single-job helpers with
  pure extraction; suite green (≥860) and the Simulator/SimLab/Stats groups green;
  line count not increased; SPLITS recorded. Write `.summaries/refactor1/RESULT_R4.md`;
  do NOT rewrite root RESULT.md.
COMMIT: refactor(R4): split mega-functions into single-job helpers (data-shape vs draw)
```
