# PHASE R1 — shared text-drawing helper (FINDINGS.md F1)

PHASE: R1. GOAL: give the render layer ONE text-drawing helper and collapse the
117 `sf::Text` blocks + 5 re-invented local helpers to calls on it. Behavior-
preserving: a glyph must land on the SAME pixel it lands on today. DEPENDS_ON: none.
Exemplar: `.summaries/0.7/PHASE_D0a.md`. This is the biggest, lowest-risk win in the
sprint — do it first.

THE GROUND TRUTH (measured at `c0b1d9a`): `grep -rc 'sf::Text ' src/*.cpp` →
GameRenderer 62, StatsDashboard 29, ReplayView 20, HUD 5, StrategyTrainer 1 (117
total). `grep -rnE 'inline .*(drawText|makeText|centeredText|centeredTitle)'
include/` is EMPTY — no shared helper exists. The same helper is re-invented at
`src/StatsDashboard.cpp:67` (`centeredTitle`), `src/StrategyTrainer.cpp:22`
(`centeredText`), and as lambdas at `src/StatsDashboard.cpp:1873` (`drawLabel`),
`:1971` (`drawLine`), `:1995` (`drawSwatch`). The dominant block is
create→setFillColor→setPosition→draw (4 lines), 117 times.

HARD_RULES:
- Rule 0 (adapted): the RED state is the DUPLICATION existing. The DONE gate is the
  duplication GONE + the suite green + net lines removed. No new feature test.
- Behavior is the contract. The helper must reproduce the EXACT origin/position/
  color/size math of the block it replaces. A centered helper that changes the
  anchor by even the origin convention moves a glyph → the layout-dump and visual
  checks go red. Match the two existing anchor conventions (top-anchor
  `setOrigin(x/2,0)` for titles; center-anchor `setOrigin(x/2,y/2)` for centered
  text) as SEPARATE functions, do not merge them.
- Do NOT change any public signature, enum, data shape, or serialization. Do NOT
  edit any test's assertions.
- ASCII only into sf::Text (U13). Never touch `~/.local/share/blackjack/saves/`.
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). The
  big render files are quoted as RANGES, never whole (GameRenderer 31.6k tok,
  StatsDashboard 33k tok — opening whole blows the window).
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` ≥ 860
  (measured at `c0b1d9a`, 2026-12-03). The floor COUNTS tests; the `-R "<tag>"`

```step0
ORDER: 1
ITEM: R1
TITLE: shared text-drawing helper — collapse 117 sf::Text blocks + 5 local helpers
GOAL: Add `include/TextDraw.hpp` (namespace `textdraw`) with `drawText(window,
  text, px, pos, color, bold=false)`, `centeredText(window, text, px, cx, y, color,
  anchor)` (anchor = Top | Center, matching the two existing conventions), and
  `drawSwatch(window, x, y, w, h, color)`. Replace the 5 local helpers and collapse
  the create→fill→pos→draw blocks to single calls. Publish the contract in
  RESULT_R1.md so R4's extracted draw helpers call it.
SCOPE:
  - include/TextDraw.hpp        (new; header-only, no new TU)
  - src/StatsDashboard.cpp
  - src/GameRenderer.cpp
  - src/ReplayView.cpp
  - src/HUD.cpp
  - src/StrategyTrainer.cpp
  - .summaries/refactor1/RESULT_R1.md
DO_NOT_TOUCH:
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - any tests/*.cpp assertions
  - any public signature / enum (Tab, AppMode, MenuOption) / serialization shape
  - ~/.local/share/blackjack/saves/
TIMEOUT: 5400   # the biggest mechanical pass; 5 files, ~117 sites
READ_BUDGET: include/FontManager.hpp whole (~84 tok). src/StatsDashboard.cpp RANGE:
  :40-95 (worldDrawSize + centeredTitle), :1855-2010 (drawLabel/drawLine/drawSwatch +
  graph furniture), :1620-1650 + :2315-2410 (centeredTitle call sites).
  src/StrategyTrainer.cpp RANGE: :18-55 (centeredText + call sites), :480-540.
  src/GameRenderer.cpp RANGE: :45-100 (worldSizeOf + drawReplayShareKeys), then
  grep -n 'sf::Text ' ±12 at the 5-6 densest clusters. src/ReplayView.cpp RANGE:
  grep -n 'sf::Text ' ±12. src/HUD.cpp RANGE: grep -n 'sf::Text ' ±12.
  Estimated read ~22,000 tok.
FIRST_RED_TEST: No new feature test — behavior-preserving. The RED state is the
  duplication. Prove non-vacuity: after the helper lands, the 5 named local helpers
  (`centeredTitle`, `centeredText`, `drawLabel`, `drawLine`, `drawSwatch`) must be
  GONE from source (grep empty) and the suite stays green. If a substitution moves a
  glyph, `test_layout_dump.cpp`, `test_presentation_layout.cpp`, `test_hud_layout.cpp`
  and the visual checks go red.
MILESTONES:
  - 1. `include/TextDraw.hpp` compiles header-only; the two anchor conventions are
       two distinct functions (Top vs Center), documented.
  - 2. The 5 local helpers are deleted; every former call site now calls textdraw.
  - 3. Full suite green (≥860); the layout/hud/presentation groups green.
  - 4. `wc -l src/*.cpp include/*.hpp` net-decreased; the number is in RESULT_R1.md.
  - 5. `TEXTDRAW-CONTRACT:` line in RESULT_R1.md naming each function + the anchor rule.
OPEN_DECISIONS: RESOLVED by the operator (DECISIONS.md Q1=a, Q2=a, 2026-12-03).
  OPERATOR DECISION: (a) namespace `textdraw`, `drawText(...)`, and
  `centeredText(..., anchor)` with `anchor ∈ {Top, Center}` kept as TWO distinct
  behaviors (top-anchor setOrigin(x/2,0) for titles; center-anchor setOrigin(x/2,y/2)
  for centered text) — do NOT merge them, merging moves glyphs. (b) `drawSwatch`
  lives in TextDraw.hpp. R4 consumes both answers.
POSTCHECK:
  # RED TODAY: no shared text helper exists in any header
  - bash -c 'test -f include/TextDraw.hpp && grep -q "namespace textdraw" include/TextDraw.hpp && echo "the shared text helper exists"'
  # RED TODAY: the 5 local helpers are present; after R1 they must be gone
  - bash -c '! grep -q "centeredTitle" src/StatsDashboard.cpp && ! grep -q "void centeredText" src/StrategyTrainer.cpp && echo "the re-invented helpers are collapsed"'
  # the suite is the contract: it must stay green
  - bash -c 'ctest --test-dir build -E "Bench|Slow" --output-on-failure 2>&1 | tail -4 | grep -q "100% tests passed" && echo "full suite green"'
  # the layout groups are the pixel contract: a moved glyph goes red here
  - bash -c 'ctest --test-dir build -R "Layout:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "layout cases green (no glyph moved)"'
  # FLOOR, not the feature gate: counts tests, green at baseline by design
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 860 at c0b1d9a)"; test "$n" -ge 860'
  # net line reduction is the point of the sprint
  - bash -c 'grep -q "^LINES-REMOVED:" RESULT.md && echo "the net line delta is on the record"'
DONE_WHEN: TextDraw.hpp exists with the two anchor conventions as distinct functions;
  the 5 local helpers are deleted and every site calls textdraw; the full suite is
  green (≥860) and the Layout/HUD/Presentation groups are green (no glyph moved); net
  line count decreased and the number is recorded. Write `.summaries/refactor1/
  RESULT_R1.md` — the harness folds it into root RESULT.md before the postchecks. Do
  NOT rewrite root RESULT.md (shared file; a rewrite erases predecessors).
COMMIT: refactor(R1): shared textdraw helper — collapse 117 sf::Text blocks + 5 local helpers
DRIVER: verify
```

  check RUNS them. The floor is the harness's, never a number the coder writes.
- APPEND the new header; do not reformat existing files beyond the mechanical
  block→call substitutions.
