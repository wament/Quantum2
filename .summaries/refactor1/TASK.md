# TASK: R1 — restore the halted TextDraw work, finish ReplayView/HUD, collapse the sf::Text blocks, and put LINES-REMOVED on the record
## Files in scope
- `include/TextDraw.hpp` — new header-only shared helper (namespace `textdraw`), restored from the halted cache
- `src/StatsDashboard.cpp` — restored from the halted `work.patch`
- `src/GameRenderer.cpp` — restored from the halted `work.patch`, then extended this round
- `src/StrategyTrainer.cpp` — restored from the halted `work.patch`
- `src/ReplayView.cpp` — collapsed to `textdraw` calls THIS round (the prior attempt never touched it)
- `src/HUD.cpp` — collapsed to `textdraw` calls THIS round (the prior attempt never touched it)
- `include/TextOverlapGuard.hpp` — discovered: the comment at `:514` cites the deleted `centeredTitle`; comment text only
- `.summaries/refactor1/RESULT_R1.md` — this round's report; write it HERE (the harness folds it into root `RESULT.md`)
**DROPPED from the manifest's SCOPE**
- (none — every manifest SCOPE bullet is a file this round writes)
## Read first
Read ONLY the items below, by the exact command/range given. `src/GameRenderer.cpp`, `src/StatsDashboard.cpp`, `src/StrategyTrainer.cpp`, `src/ReplayView.cpp`, `src/HUD.cpp` are **BY RANGE ONLY — NEVER open whole** (126 KB / 132 KB / 81 KB / 35 KB / 48 KB; a whole read of one of them is the exact shape that killed the last leg at 110,023 tok). Never open `include/nlohmann/json.hpp`, `RESULT.md`, `.summaries/0.4/CONTEXT.md`, `.summaries/0.4/IDEAS.md`, `LEDGER.md`, `METRICS.jsonl`, `PHASE_R1.md`, `build/`, `hetero/`.
- `.summaries/refactor1/TASK.md` whole (~12,000 ch) — this work order, first
- `/home/william-ament/.cache/hetero_phase/halted/R1-20261203-125156/MANIFEST.txt` whole (1,929 ch) — the prior verdict and the restore commands
- `/home/william-ament/.cache/hetero_phase/halted/R1-20261203-125156/work.patch` — **apply it, never read it** (63,451 ch; the `git apply` line bills it, so it is the round's biggest read; do not `cat`/`sed` it again)
- `include/TextDraw.hpp` whole (3,188 ch) — the three functions and the two anchors you are calling
- `src/ReplayView.cpp` — `grep -n -B2 -A6 'sf::Text ' src/ReplayView.cpp` (9,549 ch) — all 21 sites with bodies
- `src/HUD.cpp` — `grep -n -B2 -A6 'sf::Text ' src/HUD.cpp` (2,591 ch) — all 5 sites with bodies
- `src/GameRenderer.cpp` — `grep -n -B1 -A5 'sf::Text ' src/GameRenderer.cpp` (20,071 ch) — the sites the restored patch left
- `src/GameRenderer.cpp` — `grep -n 'setOrigin' src/GameRenderer.cpp` (2,586 ch) — the anchor inventory: which sites are Top, which Center, which are exotic
- `src/StatsDashboard.cpp` — `grep -n 'centeredTitle\|drawLabel\|drawLine\|drawSwatch' src/StatsDashboard.cpp` (~700 ch; must print NOTHING after the restore)
- `.summaries/refactor1/RESULT_R1.md` — you write it, then update it once at the end
Estimated read ≈ 118,000 ch ≈ **29,500 tok** (63,451 of it is the unavoidable `git apply`); every byte is re-sent on every iteration, so add no read beyond this list.
## Do exactly
1. **Prove the RED state and name it: test id `R1-red-duplication`.** Run both probes, record both outputs in `.summaries/refactor1/RESULT_R1.md` BEFORE any code. Both are RED today (the tree was reverted; the prior attempt lives only in the cache):
   - `bash -c 'test -f include/TextDraw.hpp && grep -q "namespace textdraw" include/TextDraw.hpp && echo "the shared text helper exists"'` → exit 1, no such file.
   - `bash -c '! grep -q "centeredTitle" src/StatsDashboard.cpp && ! grep -q "void centeredText" src/StrategyTrainer.cpp && echo "the re-invented helpers are collapsed"'` → exit 1, both helpers present (5 hits / 1 hit).
   Record the baselines you measure: `wc -l src/*.cpp include/*.hpp | tail -1` → **37,236** at HEAD `3697dbb`; `n=$(ctest --test-dir build -N | grep -c "Test *#")` → **860** (the floor is the harness's number, never one you write). No new feature test: Rule 0 as adapted for refactors — the red state IS the duplication.
2. **Milestone 1 — restore the halted attempt (do not re-derive it).** From the repo root:
   - `git apply --include=include/TextOverlapGuard.hpp --include=src/GameRenderer.cpp --include=src/StatsDashboard.cpp --include=src/StrategyTrainer.cpp /home/william-ament/.cache/hetero_phase/halted/R1-20261203-125156/work.patch` (verified to apply clean at `3697dbb`; the `--include` filters are mandatory — the patch also carries a `hetero/.hetero.env` hunk that is OUTSIDE this round's scope and must not land).
   - `cp -a /home/william-ament/.cache/hetero_phase/halted/R1-20261203-125156/untracked/include/TextDraw.hpp include/TextDraw.hpp`
   - Restore NOTHING else from that cache (its `LEDGER.md`, `METRICS.jsonl`, `TASK.md` are the prior round's; overwriting them is forbidden).
   - `cmake --build build -j2` (if `build/` is absent: `cmake -B build -S .` first). `include/TextDraw.hpp` is header-only: no new TU, no `CMakeLists.txt` edit.
3. **Write `.summaries/refactor1/RESULT_R1.md` NOW** with the step-1 probe outputs, the 37,236 baseline, and a provisional `LINES-REMOVED:` line at column 0, so the file exists even if this leg is cut short. Update the number in step 6.
4. **Milestone 2 — collapse the sites the restore left, ONE `textdraw` call per site, each call kept on a SINGLE line** (the files already carry 120+ char lines; wrapping arguments is what made the prior attempt's `src/StrategyTrainer.cpp` grow +18). Rules, in this order:
   - `src/ReplayView.cpp` (15 sites): plain create→[`setString`]→[`setFillColor`]→`setPosition`→`draw` → `textdraw::drawText(window, <str>, <px>, <pos>, <color>);`. Where the string is built after construction (`:266`, `:567`), build it first, then one call. The two `setOrigin({x/2, 0.f})` sites (`:532`, `:554`) → `textdraw::centeredText(..., textdraw::Anchor::Top)`. `textdraw` draws with `FontManager::get()`; `src/Game.cpp:134` constructs `Replay(window, cardTexture, FontManager::get())`, so the view's `font` member IS that font — verified equivalent.
   - `src/HUD.cpp` (1 site, `:442`): plain block → `textdraw::drawText(...)`.
   - `src/GameRenderer.cpp` (the ~31 plain sites the patch left, e.g. `:248`, `:273`, `:278`, `:283`, `:321`, `:326`, `:331`, `:339`, `:351`, `:363`, `:368`, `:427`, `:768`, `:851`, `:1002`, `:1142`, `:1149`, `:1159`, `:1323`, `:1354`, `:1571`, `:1943`, `:1978`, `:2050`, `:2055`, `:2113`, `:2122`, `:2129`, `:2137`, `:2472`, `:2479`, `:2516`): → `textdraw::drawText(...)`, passing `true` for `bold` where the site calls `setStyle(sf::Text::Bold)`. Then the `setOrigin(x/2, 0)` sites (`:248`, `:394`, `:1563`, `:1578`, `:1622`, `:1630`, `:1638`, `:1664`, `:1678`, `:1837`, `:1964`, `:1987`, `:2018`, `:2035`) → `centeredText(..., Anchor::Top)`, and `setOrigin(x/2, y/2)` sites → `Anchor::Center`.
   - **Leave alone** (a partial substitution that changes an anchor by one axis moves a glyph and goes red): top-right `setOrigin(x, 0)` (`GameRenderer.cpp:81`, `:88`; `HUD.cpp:435`), right-center `setOrigin(x, y/2)` (`GameRenderer.cpp:1387`, `:2486`; `HUD.cpp:527`), bottom-center `setOrigin(x/2, y)` (`GameRenderer.cpp:2449`; `HUD.cpp:566`, `:695`), every site that measures the text to size a backing plate / pill / chevron (`GameRenderer.cpp:707`, `:753`, `:1370`, `:377`, `:733`, `:956`; `StatsDashboard.cpp:2125`, `:2246`; `ReplayView.cpp:106`, `:610`), and every site that mutates the string after construction (`ReplayView.cpp:674`).
   - Add `#include "TextDraw.hpp"` to `src/ReplayView.cpp` and `src/HUD.cpp`; remove no other include (R2 owns the include sweep).
5. **Milestone 3 — build + suite.** `cmake --build build -j2`, then `ctest --test-dir build -E "Bench|Slow" --output-on-failure` (never a bare `ctest` — `[Bench]` is ~27 min), then the pixel contract: `ctest --test-dir build -R "Layout:"`, `-R "HUD"`, `-R "Progress"`, `-R "Leak"`, `-R "StatsDashboard"`, `-R "Counting"`, `-R "Replay"`. All 100% green, no test edited. If a Layout/HUD case goes red, a glyph moved: revert THAT substitution and leave the site as it was.
6. **Milestone 4 — measure the win.** `wc -l src/*.cpp include/*.hpp | tail -1` after, subtract from 37,236, and rewrite the line in `.summaries/refactor1/RESULT_R1.md` so it starts at column 0: `LINES-REMOVED: <n>` (the harness folds that file into root `RESULT.md` before the postchecks, so the root grep sees it — never edit root `RESULT.md` yourself).
7. **Milestone 5 — publish the contract** in the same file, one line at column 0: `TEXTDRAW-CONTRACT:` naming `drawText`, `centeredText`, `Anchor::Top`, `Anchor::Center`, `drawSwatch` and the anchor rule, so R4's extracted draw helpers call it.
8. Finish `RESULT_R1.md`: the two red-probe outputs, before/after `wc -l`, the suite count, per-file remaining `sf::Text` counts, and the list of sites deliberately left uncollapsed with the reason.
## Acceptance
- `include/TextDraw.hpp` exists, contains `namespace textdraw`, compiles header-only, and publishes `drawText`, `centeredText` with `Anchor ∈ {Top, Center}` as **two distinct functions**, and `drawSwatch` (operator DECISIONS.md Q1=a, Q2=a).
- The 5 local helpers are gone: `grep -q "centeredTitle" src/StatsDashboard.cpp` finds nothing and `grep -q "void centeredText" src/StrategyTrainer.cpp` finds nothing; `drawLabel` / `drawLine` / `drawSwatch` no longer exist as local lambdas; every former call site calls `textdraw::`.
- `cmake --build build -j2` clean; `ctest --test-dir build -E "Bench|Slow" --output-on-failure` → 100% tests passed; `ctest --test-dir build -R "Layout:"` → 100% passed (no glyph moved); HUD / Progress / Leak / StatsDashboard / Counting / Replay groups green.
- `n=$(ctest --test-dir build -N | grep -c "Test *#")` ≥ **860**.
- Net line count is BELOW the 37,236 baseline, and `.summaries/refactor1/RESULT_R1.md` carries a line beginning `LINES-REMOVED:` (column 0).
- `.summaries/refactor1/RESULT_R1.md` carries a line beginning `TEXTDRAW-CONTRACT:`.
- No test file, no public signature, no enum, no serialization shape changed; `hetero/` untouched; tree clean apart from the declared scope.
## Guardrails
- **Behavior is the contract.** Reproduce the EXACT origin / position / color / size math of the block you replace. Changing the anchor convention, the argument order, the draw order, or a captured `cx` moves a glyph and is a defect. When in doubt about a site, LEAVE IT — a partial collapse that moves a pixel costs more than the lines it saves.
- **Draw order is observable.** Where a site draws a backing plate between text construction and `window.draw(text)`, the plate must stay before the text; such sites cannot be collapsed (they need the local `sf::Text`).
- **Do NOT change any public signature, enum, data shape, or serialization. Do NOT edit any test's assertions.** `Tab`, `AppMode`, `MenuOption` untouched.
- **ASCII only** into `sf::Text` (U13). This round adds no new string, so it must introduce no non-ASCII byte.
- **Never touch `~/.local/share/blackjack/saves/`.** No per-test `$HOME` guard.
- **APPEND, do not reformat.** No reflow, no whitespace churn, no comment rewrite beyond the one `TextOverlapGuard.hpp` citation — R6 is the comment sweep.
- **One line per new call.** Multi-line argument wrapping undoes the line reduction (the prior attempt grew `src/StrategyTrainer.cpp` +18 that way).
- **No new test file, no `CMakeLists.txt` edit.** The suite is an explicit source list; a header-only helper needs neither, and `CMakeLists.txt` is on the do-not-touch list.
- **Read budget is a project rule, not a fraction of the window.** Stay inside the list above; the last leg died after reading 110,023 tok of whole files.
- **`worldDrawSize` (`src/StatsDashboard.cpp:57`, `src/ReplayView.cpp:24`) and `GameRenderer::worldSizeOf` (`src/GameRenderer.cpp:60`) are R3's target — do not touch, do not re-base any coordinate system.**
- Do not run the `[Bench]` / `[Slow]` tiers in any gate; every suite command carries `-E "Bench|Slow"`.
- One item only: no R2/R3/R4 work, no "while I'm here" changes.
## Do NOT touch
- `include/nlohmann/json.hpp`
- `.summaries/0.4/CONTEXT.md`
- any `tests/*.cpp` assertions
- any public signature / enum (`Tab`, `AppMode`, `MenuOption`) / serialization shape
- `~/.local/share/blackjack/saves/`
- `tests/test_layout_dump.cpp`
- `tests/test_hud_layout.cpp`
- `tests/test_presentation_layout.cpp`
- `tests/test_progress_tab.cpp`
- `tests/test_leak_report.cpp`
- `CMakeLists.txt`
- `RESULT.md` (repo root — ONE shared file; the harness folds your `RESULT_R1.md` into it. A round that rewrites it erases its predecessors: on the 0.6 slate C4a destroyed C2a's and C3b's reports, and C3b's red-first evidence is gone for good.)
- `.summaries/refactor1/PHASE_R1.md`
- `.summaries/refactor1/LEDGER.md`
- `.summaries/refactor1/METRICS.jsonl`
- `.summaries/0.4/IDEAS.md`
- `main.cpp`
- `src/Game.cpp`
- `src/Replay.cpp`
- `src/InputHandler.cpp`
- `src/SimLabSurface.cpp`
- `src/Simulator.cpp`
- `src/ValueControl.cpp`
- `include/ChartPrimitives.hpp`
- `include/PresentationLayout.hpp`
- `include/ReplayLayout.hpp`
- `include/HUD.hpp`
- `include/ReplayView.hpp`
- `include/GameRenderer.hpp`
- `include/StatsDashboard.hpp`
- `include/StrategyTrainer.hpp`
- `include/FontManager.hpp`
- `tools/visual_check/harness.py`
- `build/`
- `hetero/`
## Carry over
- The prior attempt is NOT in the tree — it is only in `/home/william-ament/.cache/hetero_phase/halted/R1-20261203-125156` (gate green, 860→860, 5/6 postchecks green; it FAILED on `scope_respected` because its TASK.md's `include/TextDraw.hpp` bullet contained the words "no new TU", which the scope parser's NEGATIVE filter drops, on `scope_complete` because `src/HUD.cpp` / `src/ReplayView.cpp` / `RESULT_R1.md` were never written, on `read_budget` (110,023 tok of whole files), and the leg DIED mid-round).
- Its `work.patch` also carries a `hetero/.hetero.env` hunk (+49) — excluded by the `--include` filters above; that env change is the harness's, not this round's.
- R4's split draw helpers must call `textdraw::drawText` / `centeredText` — the contract is the `TEXTDRAW-CONTRACT:` line in `.summaries/refactor1/RESULT_R1.md`.
- The uncollapsed families (top-right, right-center, bottom-center, measured-plate sites) are the R1 follow-up list: each needs its own `Anchor` value and its own round, never a merge.
- `include/TextOverlapGuard.hpp:514` now cites `textdraw::centeredText(..., Anchor::Top)`; R6 keeps citations naming a function, not a line.
- `src/StatsDashboard.cpp` and `src/GameRenderer.cpp` moved most; R2's unused-include sweep re-measures them after R1.
