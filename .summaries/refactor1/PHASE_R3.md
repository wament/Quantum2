# PHASE R3 — world-size guard consolidation (FINDINGS.md F3)

PHASE: R3. GOAL: collapse the two near-identical "read the view size, guard >0,
fall back" helpers into one shared guard. Behavior-preserving. DEPENDS_ON: none.

THE GROUND TRUTH (measured at `c0b1d9a`):
- `worldDrawSize(window)` — `src/StatsDashboard.cpp:57`: reads
  `window.getView().getSize()`, guards `>0`, falls back to `window.getSize()`.
- `GameRenderer::worldSizeOf(game)` — `src/GameRenderer.cpp:60`: reads
  `game.gameView.getSize()`, guards `>0`, falls back to
  `Constants::WINDOW_WIDTH/HEIGHT`.
Same guard shape, different source + fallback. `worldSizeOf` has 53 call sites and
stays the public entry (it is a GameRenderer member and Game's friend); only the
GUARD is shared.

HARD_RULES:
- Rule 0 (adapted): RED = the duplicated guard. DONE = one shared guard + both call
  sites delegate + suite green. No new test.
- The fallbacks DIFFER (window size vs Constants). The shared helper takes the
  fallback as a parameter; each caller passes its own. Do NOT unify the fallbacks —
  that changes behavior at the not-yet-created-view edge.
- `worldSizeOf` keeps its exact signature (member, takes `const Game&`). Only its
  body calls the shared guard.
- Do NOT touch public signatures, enums, data shapes, serialization.
- Suite floor ≥ 860.

```step0
ORDER: 3
ITEM: R3
TITLE: world-size guard consolidation
GOAL: Add one shared `worldSizeFrom(sf::Vector2f viewSize, sf::Vector2f fallback)`
  (returns viewSize when both components >0, else fallback) in a layout header
  (PresentationLayout.hpp is the natural home — it already owns the coordinate
  rules). Make `worldDrawSize` (StatsDashboard) and `GameRenderer::worldSizeOf`
  both delegate to it, each passing its own source + fallback.
SCOPE:
  - include/PresentationLayout.hpp   (add the guard)
  - src/StatsDashboard.cpp           (worldDrawSize delegates)
  - src/GameRenderer.cpp             (worldSizeOf delegates)
  - .summaries/refactor1/RESULT_R3.md
DO_NOT_TOUCH:
  - include/nlohmann/json.hpp
  - any tests/*.cpp assertions
  - the worldSizeOf signature (member, const Game&)
TIMEOUT: 3000
READ_BUDGET: src/StatsDashboard.cpp RANGE :47-64 (worldDrawSize).
  src/GameRenderer.cpp RANGE :49-67 (worldSizeOf). include/PresentationLayout.hpp
  RANGE: the top ~40 lines (namespace + existing inline helpers) to match style.
  Estimated read ~4,000 tok.
FIRST_RED_TEST: No new test. RED = two guard bodies. DONE = one shared guard, both
  bodies delegate, suite green. Prove non-vacuity: the guard's >0 branch and the
  fallback branch must both be reachable (the existing layout-dump tests exercise
  the not-yet-created-view path).
MILESTONES:
  - 1. `worldSizeFrom` exists in PresentationLayout.hpp.
  - 2. Both helpers delegate; neither re-implements the >0 guard.
  - 3. Full suite green (≥860); Layout group green.
  - 4. Net line delta recorded.
OPEN_DECISIONS: RESOLVED by the operator (DECISIONS.md Q4=a, 2026-12-03).
  OPERATOR DECISION: `worldSizeFrom` lands in PresentationLayout.hpp (it owns the
  coordinate rules). Do NOT create a new header for one 4-line function.
POSTCHECK:
  # RED TODAY: no shared guard exists
  - bash -c 'grep -q "worldSizeFrom" include/PresentationLayout.hpp && echo "the shared guard exists"'
  # both helpers now delegate (the guard body is gone from each)
  - bash -c 'grep -q "worldSizeFrom" src/StatsDashboard.cpp && grep -q "worldSizeFrom" src/GameRenderer.cpp && echo "both helpers delegate"'
  - bash -c 'ctest --test-dir build -E "Bench|Slow" --output-on-failure 2>&1 | tail -4 | grep -q "100% tests passed" && echo "full suite green"'
  - bash -c 'ctest --test-dir build -R "Layout:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "layout cases green"'
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); test "$n" -ge 860 && echo "floor ok"'
DONE_WHEN: worldSizeFrom exists; both helpers delegate to it with their own source +
  fallback; suite green (≥860) and Layout green; net delta recorded. Write
  `.summaries/refactor1/RESULT_R3.md`; do NOT rewrite root RESULT.md.
COMMIT: refactor(R3): one shared world-size guard; worldDrawSize + worldSizeOf delegate
DRIVER: verify
```
