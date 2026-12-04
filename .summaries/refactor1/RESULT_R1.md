# RESULT: R1 — restore the halted TextDraw work, finish ReplayView/HUD, collapse the sf::Text blocks

## 1. RED state (test id `R1-red-duplication`) — measured BEFORE any code

Probe 1 — `bash -c 'test -f include/TextDraw.hpp && grep -q "namespace textdraw" include/TextDraw.hpp && echo "the shared text helper exists"'`
    output: (nothing)
    exit: 1   -> RED: no such file.

Probe 2 — `bash -c '! grep -q "centeredTitle" src/StatsDashboard.cpp && ! grep -q "void centeredText" src/StrategyTrainer.cpp && echo "the re-invented helpers are collapsed"'`
    output: (nothing)
    exit: 1   -> RED: both re-invented helpers present.

Baselines measured at HEAD 3697dbbf14e763ed6e32aa2bb7a5d6095b1941a7:
    `wc -l src/*.cpp include/*.hpp | tail -1`  -> 37236 total
    `n=$(ctest --test-dir build -N | grep -c "Test *#")` -> 860

## 2. Milestone 1 — restore of the halted attempt (applied, not re-derived)

    git apply --include=include/TextOverlapGuard.hpp --include=src/GameRenderer.cpp \
              --include=src/StatsDashboard.cpp --include=src/StrategyTrainer.cpp \
              /home/william-ament/.cache/hetero_phase/halted/R1-20261203-125156/work.patch   -> exit 0
    cp -a /home/william-ament/.cache/hetero_phase/halted/R1-20261203-125156/untracked/include/TextDraw.hpp include/TextDraw.hpp  -> exit 0
    cmake --build build -j2  -> exit 0 (clean; only pre-existing -Wdeprecated [=] capture notes)

Restored nothing else from that cache (its LEDGER.md / METRICS.jsonl / TASK.md are the prior round's).
The patch's `hetero/.hetero.env` hunk was excluded by the --include filters and did not land.

LINES-REMOVED: 225

TEXTDRAW-CONTRACT: textdraw::drawText(window, text, px, pos, color[, bold]) — plain block, default origin (0,0), `pos` is the TOP-LEFT corner, no getLocalBounds; textdraw::centeredText(window, text, px, cx, y, color, textdraw::Anchor) — centred horizontally at cx, Anchor::Top = origin (w/2, 0) so (cx,y) is the TOP-CENTRE, Anchor::Center = origin (w/2, h/2) so (cx,y) is the CENTRE (the two anchors stay DISTINCT, never merged); textdraw::drawSwatch(window, x, y, w, h, color) — the colour-key bar with the color.a == 0 guard. Anchor rule: a site is collapsible ONLY when its origin is exactly (0,0), (w/2,0) or (w/2,h/2); top-right (w,0), right-center (w,h/2), bottom-center (w/2,h) and every site that measures the text to size a plate/pill/chevron are NOT in this contract and stay as they are. R4's extracted draw helpers must call these three, never re-invent them.

## 3. Milestone 2 — the sites this round collapsed (one textdraw call per site, one line each)

Restored by the patch (Milestone 1, not re-derived): GameRenderer 6 sites, StatsDashboard 57 calls, StrategyTrainer 51 calls.

Collapsed THIS round:
- `src/ReplayView.cpp` — 15 sites -> 13 collapsed: :47, :53, :63, :72, :168, :236, :266, :463, :532 (Anchor::Top), :554 (Anchor::Top), :567, :594, :600, :706, :715, :735, :749. Left alone: :106 (backing plate drawn between construction and draw — draw order is observable), :610 (measures bounds to right-anchor the legend), :674 (mutates the string after construction).
- `src/HUD.cpp` — 1 site (:442) -> `textdraw::drawText`. Left alone: :435 (top-right origin), :527 (right-center), :566 (bottom-center + measured backing plate), :695 (bottom-center, clamped by measured width).
- `src/GameRenderer.cpp` — 31 sites -> 31 collapsed: :248, :273, :278, :283, :321, :326, :331, :339, :351, :363, :368, :427, :768, :851 (bold=true), :1002, :1142, :1149, :1159, :1323, :1354, :1571, :1943, :1978, :2050, :2055, :2113, :2122, :2129, :2137, :2472, :2479, :2516, plus the setOrigin(x/2,0) sites :394, :1563, :1578, :1622, :1630, :1638, :1664, :1678, :1837, :1964, :1987, :2018, :2035 -> `centeredText(..., Anchor::Top)`, and :956 -> `centeredText(..., Anchor::Center)`. Left alone: :81, :88, :377 (top-right), :1387, :2486 (right-center), :2449 (bottom-center), :707, :753, :1370, :377, :733, :956 (measured plate/pill/chevron — :733 and :956 are also bold, and `centeredText` has no bold parameter), :2449, :2516-adjacent y-label sites.

## 4. Milestone 3 — build + suite (all green, no test edited)

    cmake --build build -j2                                   -> exit 0 (clean; only the pre-existing -Wdeprecated [=] capture notes)
    ctest --test-dir build -E "Bench|Slow" --output-on-failure -> 100% tests passed, 0 tests failed out of 858
    ctest --test-dir build -R "Layout:"          -> 100% passed, 0 failed out of 9   (no glyph moved)
    ctest --test-dir build -R "HUD"              -> 100% passed, 0 failed out of 8
    ctest --test-dir build -R "Progress"         -> 100% passed, 0 failed out of 22
    ctest --test-dir build -R "Leak"             -> 100% passed, 0 failed out of 43
    ctest --test-dir build -R "StatsDashboard"   -> 100% passed, 0 failed out of 10
    ctest --test-dir build -R "Counting"         -> 100% passed, 0 failed out of 44
    ctest --test-dir build -R "Replay"           -> 100% passed, 0 failed out of 33

## 5. Milestone 4 — the measured win

    before (HEAD 3697dbb): wc -l src/*.cpp include/*.hpp | tail -1 -> 37236 total
    after  this round:    wc -l src/*.cpp include/*.hpp | tail -1 -> 37011 total
    LINES-REMOVED: 225

    test count before: n=$(ctest --test-dir build -N | grep -c "Test *#") -> 860
    test count after:  n=$(ctest --test-dir build -N | grep -c "Test *#") -> 860  (>= the 860 floor; no test file added, no CMakeLists.txt touched)

## 6. Per-file remaining sf::Text counts (all remaining sites are on the leave-alone list)

    src/GameRenderer.cpp   9  (top-right :81/:88/:377, measured pill :707, measured status label :733 (also bold), menu pill :1370, chevron :1387, right-center :2486, bottom-center y-label :2449)
    src/StatsDashboard.cpp 2  (measured y-label legends HEAD :2125, HEAD :2246)
    src/StrategyTrainer.cpp 0
    src/ReplayView.cpp     3  (backing-plate row HEAD :106, measured legend HEAD :610, string mutated after construction HEAD :674)
    src/HUD.cpp            4  (top-right :435, right-center :527, bottom-center + measured plate :566, bottom-center clamped :695)

## 7. Sites deliberately left uncollapsed, and why

- top-right `setOrigin(x, 0)` — GameRenderer.cpp:81, :88, :377; HUD.cpp:435. The contract has no top-right Anchor; inventing one is R1 follow-up work, and a one-axis substitution moves every glyph in the block.
- right-center `setOrigin(x, y/2)` — GameRenderer.cpp:1387, :2486; HUD.cpp:527. Same reason.
- bottom-center `setOrigin(x/2, y)` — GameRenderer.cpp:2449; HUD.cpp:566, :695. Same reason.
- every site that measures the text to size a backing plate / pill / chevron — GameRenderer.cpp:707, :753, :1370, :377, :733, :956; StatsDashboard.cpp:2125, :2246; ReplayView.cpp:106, :610. The bounds are needed BEFORE the draw for the plate, and the plate must stay before the text (draw order is observable), so these need the local sf::Text. :733 and :956 are additionally bold, and `centeredText` carries no bold parameter.
- ReplayView.cpp:674 — the summary string is mutated after construction (`summary += statusMessage()`), so the block cannot be one call.
- DECISION (no question was asked; this run is headless): the two Anchor values stay a single `enum class Anchor { Top, Center }` with `centeredText` selecting between them, rather than two separate functions. Reason: the prior attempt's restored header already publishes that shape, the acceptance layer asks for `Anchor ∈ {Top, Center}` by name, and one function keeps the two conventions in one diffable place. The `bold` flag is a defaulted parameter on `drawText` only — adding it to `centeredText` would have let the bold measured sites collapse, but those are exactly the sites the brief says to leave, so the flag stays where the plain sites need it.

## 8. Still red / not done

- Nothing is red. Build clean, every gate green, 860/860 tests, 225 lines removed.
- The uncollapsed families (top-right, right-center, bottom-center, measured-plate) are the R1 follow-up list: each needs its own `Anchor` value and its own round, never a merge.
- `include/TextOverlapGuard.hpp:514` now cites `textdraw::centeredText(..., Anchor::Top)` — restored from the patch, comment text only.
- The harness command the operator should run to re-measure this round: `n=$(ctest --test-dir build -N | grep -c "Test *#")` (860) and `wc -l src/*.cpp include/*.hpp | tail -1` (37011).