# FINDINGS — refactor1 redundancy scan (evidence, not opinion)

Every claim below is a measurement taken at HEAD `c0b1d9a` (2026-12-03) over the
3-sprint additions (`df2959d..HEAD -- src include`). Reproduction command in each
section so the operator and the coder can re-check it.

## HEADLINE: the 3-sprint code is CLEAN. The wins are narrow and real.
The scan expected to find rot. It mostly did not:
- **Dead code: 1 function.** `guardRectsOverlap` in `include/TextOverlapGuard.hpp`
  is defined and referenced nowhere (total refs = 1, its own definition).
  Repro: `grep -rn guardRectsOverlap src include tests main.cpp` → 1 hit (the def).
- **World coordinate basis: centralized.** `GameRenderer::worldSizeOf` has ONE
  definition, 53 call sites. `PresentationLayout::rectsOverlap`/`rectInside` are the
  single overlap predicates (3 uses, all delegating). `isSfmlSafeAscii` is the single
  ASCII guard. `chart::` primitives are shared by StatsDashboard (70 uses),
  GameRenderer (17), SimLabSurface (10), HUD (4).
- **No stale chart abstraction.** StrategyTrainer and ReplayView draw NO charts
  (`grep -nE 'sf::Vertex|polyline|scaleY|scaleX' src/StrategyTrainer.cpp
  src/ReplayView.cpp` → no chart drawing), so there is nothing for `chart::` to absorb.

So this is NOT a "rip out the rot" sprint. It is a "collapse the boilerplate and
split the mega-functions" sprint. Ranked by (value ÷ risk):

## F1 — Text-drawing boilerplate  [HIGH value, LOW risk]  → R1
The dominant repeated idiom in the render layer is a 4-line block:
```
sf::Text t(FontManager::get(), <text>, <px>);
t.setFillColor(<color>);
t.setPosition(sf::Vector2f(<x>, <y>));
window.draw(t);
```
Counts across `src/` (repro: `grep -rc 'sf::Text ' src/*.cpp` etc.):
| file | sf::Text | setFillColor | setPosition | .draw( |
|---|---|---|---|---|
| GameRenderer.cpp | 62 | 76 | 82 | 90 |
| StatsDashboard.cpp | 29 | 34 | 34 | 52 |
| ReplayView.cpp | 20 | 19 | 31 | 32 |
| HUD.cpp | 5 | 10 | 10 | 20 |
| StrategyTrainer.cpp | 1 | 6 | 7 | 10 |
| **TOTAL** | **117** | **145** | **165** | **216** |

There is **no shared text helper in any header** (`grep -rnE 'inline
.*(drawText|makeText|centeredText|centeredTitle)' include/` → empty). Instead the
same helper is re-invented per file:
- `centeredTitle` — `src/StatsDashboard.cpp:67` (create, fill, getLocalBounds,
  setOrigin(x/2,0), setPosition(center,y), return).
- `centeredText` — `src/StrategyTrainer.cpp:22` (create, fill, getLocalBounds,
  setOrigin(x/2,y/2), setPosition(cx,y), draw). Near-identical to the above.
- `drawLabel` lambda — `src/StatsDashboard.cpp:1873` (create, fill, setPosition, draw).
- `drawLine` lambda — `src/StatsDashboard.cpp:1971` (create, fill, setPosition, draw).
- `drawSwatch` lambda — `src/StatsDashboard.cpp:1995` (RectangleShape, fill, pos, draw).

**Fix:** one `include/TextDraw.hpp` with `drawText(window, text, px, pos, color,
bold=false)`, `centeredText(window, text, px, cx, y, color, anchor)`, and
`drawSwatch(window, x, y, w, h, color)`. Replace the 5 local helpers and collapse
the 4-line blocks to 1 line each. Est. 300–500 net lines removed. This is the
single biggest, lowest-risk win in the sprint.

## F2 — Mega-functions / mixed responsibilities  [MED value, MED risk]  → R4
22 namespace-level functions/blocks are ≥90 lines (repro: the brace-depth scan in
`/tmp/analyze.py`, committed into this dir as `tools_scan/analyze.py`). The worst,
each mixing data-shaping + drawing + (sometimes) hit-testing in one body:
- `src/Simulator.cpp:113` (191) — hand-pricing + action mapping + settle loop.
- `src/SimLabSurface.cpp:431` (179) — config + run + surface build.
- `src/StatsDashboard.cpp:729` (164) and `:2039` (162) — tab data + draw.
- `src/StrategyTrainer.cpp:527` (151) — branch render + panel layout.
- `src/DrillScorer.cpp:217` (140) `dealTableRound` — deal + book + NPC.
- `src/GameRenderer.cpp:745` (140) — per-player hand draw.
- `src/Challenge.cpp:33` (186) `buildTable`, `src/ValueControl.cpp:158` (94)
  `authoredControls` — these are DATA TABLES, not logic. Leave them.
**Fix:** split the data-shape half from the draw half into named file-local
helpers. No signature moves; the public entry keeps its body shape.

## F3 — World-size guard duplicated  [LOW-MED value, LOW risk]  → R3
Two near-identical "read the view size, guard >0, fall back" helpers:
- `worldDrawSize(window)` — `src/StatsDashboard.cpp:57` (reads `window.getView()`,
  falls back to `window.getSize()`).
- `GameRenderer::worldSizeOf(game)` — `src/GameRenderer.cpp:60` (reads
  `game.gameView`, falls back to `Constants::WINDOW_WIDTH/HEIGHT`).
Same guard, different source. **Fix:** one shared
`worldSizeFrom(sf::Vector2f viewSize, sf::Vector2f fallback)` in a layout header;
both call sites keep their own source + fallback. Low risk, modest win.

## F4 — Dead code  [LOW value, LOW risk]  → R2
`guardRectsOverlap` (`include/TextOverlapGuard.hpp`) — defined, referenced nowhere.
Remove it. Also sweep the 3-sprint files for now-unused `#include`s (a coder pass,
verified by the build: an unused include removal that breaks compilation is caught
immediately).

## F5 — Key-dispatch chain  [MED value, HIGH risk]  → R5 (LAST, gated)
`src/InputHandler.cpp:1928` is a 169-line key block with 18 `if/else`/`key->code`
branches. A table-driven dispatch would shrink it, but key handling is the most
behavior-sensitive surface in the app (every key is a contract). Only do this if
R1–R4 land clean AND the operator opts in. Highest regression risk in the sprint.

## WHAT NOT TO TOUCH (clean, leave it)
`worldSizeOf` (centralized), `rectsOverlap`/`rectInside` (centralized),
`isSfmlSafeAscii` (centralized), `chart::` primitives (shared), the data tables
(`buildTable`, `authoredControls`), and every public signature / enum / serialization
shape. The suite (860 tests) is the contract.
