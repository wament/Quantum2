# PHASE R2 — dead code + unused-include sweep (FINDINGS.md F4)

PHASE: R2. GOAL: remove the one defined-never-used function and prune `#include`s
that the 3-sprint files no longer use. Tiny, safe, mechanical. DEPENDS_ON: none.

THE GROUND TRUTH (measured at `c0b1d9a`): `grep -rn guardRectsOverlap src include
tests main.cpp` → 1 hit, its own definition in `include/TextOverlapGuard.hpp`. That
is the ONLY defined-never-used symbol the scan found across the 16 new modules
(ValueControl, ToastQueue, SimLabHistory, PracticeChooser, DrillScorer, ActionEV,
ShoeShare, BetPolicy, ForkStrip, DecisionFork, ChartPrimitives, TextOverlapGuard,
LayoutDump, ReplayLayout, SimLabSurface, AchievementFeeder). The 3-sprint code is
clean; this pass is a light tidy, not a hunt.

HARD_RULES:
- Rule 0 (adapted): RED = the dead symbol / unused include present. DONE = it is
  gone + the suite green. No new test.
- Removing an include is only safe if the build still compiles. The build IS the
  verifier: an include that is actually needed breaks compilation the instant it is
  removed → restore it. Only remove includes the compiler proves unused.
- Do NOT remove a symbol that is referenced by a test, even if unreferenced in src
  (tests are the contract). `guardRectsOverlap` has 0 test refs, so it is safe.
- Do NOT touch public signatures, enums, data shapes, serialization.
- Suite floor ≥ 860 (measured at `c0b1d9a`).

```step0
ORDER: 2
ITEM: R2
TITLE: dead code + unused-include sweep
GOAL: Delete `guardRectsOverlap` from `include/TextOverlapGuard.hpp`. Sweep the
  3-sprint files for `#include` lines the compiler proves unused; remove them.
  Record the net line delta.
SCOPE:
  - include/TextOverlapGuard.hpp
  - the 3-sprint .cpp files that grew most (StatsDashboard, StrategyTrainer,
    InputHandler, GameRenderer, Game, SimLabSurface, Simulator, Challenge,
    ChartPrimitives, DrillScorer, DecisionFork, ReplayView)
  - .summaries/refactor1/RESULT_R2.md
DO_NOT_TOUCH:
  - include/nlohmann/json.hpp
  - any tests/*.cpp assertions
  - any public signature / enum / serialization shape
TIMEOUT: 3600   # small mechanical pass
READ_BUDGET: include/TextOverlapGuard.hpp RANGE: grep -n 'guardRectsOverlap' ±20.
  For each swept .cpp: the include block (top ~40 lines) only. Estimated read
  ~14,000 tok.
FIRST_RED_TEST: No new test. RED = `grep -rn guardRectsOverlap` finds the definition.
  DONE = grep empty + suite green. Prove non-vacuity: the build must stay green
  after each include removal (a needed include fails the build → restore it).
MILESTONES:
  - 1. `guardRectsOverlap` is gone; `grep -rn guardRectsOverlap src include tests` empty.
  - 2. Each removed include leaves `cmake --build build -j2` green.
  - 3. Full suite green (≥860).
  - 4. Net line delta recorded in RESULT_R2.md.
OPEN_DECISIONS: None. If the sweep finds a symbol that is dead in src but referenced
  by a test, DO NOT remove it — list it in RESULT_R2.md as "test-only, kept".
POSTCHECK:
  # RED TODAY: the dead symbol exists
  - bash -c '! grep -rn "guardRectsOverlap" include/TextOverlapGuard.hpp && echo "the dead symbol is gone"'
  # the build is the include verifier
  - bash -c 'cmake --build build -j2 2>&1 | tail -3 | grep -qiE "Built target|ninja: no work|Consolidate" && echo "build green after include sweep"'
  # the suite is the contract
  - bash -c 'ctest --test-dir build -E "Bench|Slow" --output-on-failure 2>&1 | tail -4 | grep -q "100% tests passed" && echo "full suite green"'
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 860)"; test "$n" -ge 860'
  - bash -c 'grep -q "^LINES-REMOVED:" RESULT.md && echo "the net line delta is on the record"'
DONE_WHEN: guardRectsOverlap is gone; every removed include leaves the build green;
  the full suite is green (≥860); net line delta recorded. Write
  `.summaries/refactor1/RESULT_R2.md`; do NOT rewrite root RESULT.md.
COMMIT: refactor(R2): remove dead guardRectsOverlap + prune unused includes
DRIVER: verify
```
