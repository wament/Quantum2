# TASK: R3 — add one shared `worldSizeFrom(viewSize, fallback)` guard to PresentationLayout.hpp and make `worldDrawSize` + `GameRenderer::worldSizeOf` both delegate to it
## Files in scope
- `include/PresentationLayout.hpp` — add the shared `worldSizeFrom` guard (the only place the `>0` rule may live after this round)
- `src/StatsDashboard.cpp` — `worldDrawSize` (lines 58-65) delegates, passing its own source + fallback
- `src/GameRenderer.cpp` — `GameRenderer::worldSizeOf` (lines 61-68) delegates, passing its own source + fallback
- `.summaries/refactor1/RESULT_R3.md` — this round's report; the harness folds it into root `RESULT.md` after the leg, before the postchecks

Everything else in the repo is off-limits: this round writes exactly those four files. All four manifest SCOPE bullets are kept (each one is written this round), so there is nothing to drop.
## Read first
- `src/StatsDashboard.cpp` lines 1-25 -- its include block; `PresentationLayout.hpp` is already included at line 21, so no new include is needed
- `src/StatsDashboard.cpp` lines 46-66 -- `worldDrawSize` (58-65) and the guard body at 60-64 that must be deleted
- `src/GameRenderer.cpp` lines 1-68 -- the include block (`Constants.hpp` at 6), `using namespace PresentationLayout;` at 48, and `worldSizeOf` (61-68) with its guard body at 63-67
- `include/PresentationLayout.hpp` lines 1-45 -- the file's coordinate-basis contract, its include block (`SFML/System/Vector2.hpp` at 25), the `namespace PresentationLayout` open at 34, `kDesignWorldHeight` at 40 = the insertion point
- `include/PresentationLayout.hpp` lines 495-525 -- the `rectsOverlap` / `rectInside` inline helpers: the style (inline, Allman braces, 4-space indent, section-rule comments) the new guard must match
- `include/GameRenderer.hpp` lines 260-275 -- the `worldSizeOf` declaration at 268 (`static sf::Vector2f worldSizeOf(const Game &game);`): the signature that must NOT move
- `/home/william-ament/.cache/hetero_phase/halted/R3-20261203-125603/MANIFEST.txt` -- the prior attempt's record; read it, then do NOT run its restore commands (step 1)
- `/home/william-ament/.cache/hetero_phase/halted/R3-20261203-125648/MANIFEST.txt` -- the second halt's record, which states `NO SOURCE WORK`
Read NOTHING outside this list. Total ranged reading ≈ 13,000 chars (~3,300 tokens), far under the 25,000-token project rule. Do not open `.summaries/0.4/CONTEXT.md` (exceeds your window, dies HTTP 400), `NEXT_STEPS.md`, `IDEAS.md`, `LEDGER.md`, `PHASE_LEDGER.md`, root `RESULT.md`, `critiques.md`, `FINDINGS.md`, `PHASE_R*.md`, or anything under `build/`.
## Do exactly
1. **FIRST RED TEST — id `R3-red-duplication`** (a probe, not a Catch2 test: the manifest's rule 0 says **no new test**, and a new TU would force a `CMakeLists.txt` edit that is out of scope). Run all three, confirm each is RED, and paste the verbatim output into the report:
   - `bash -c 'grep -q "worldSizeFrom" include/PresentationLayout.hpp && echo "the shared guard exists"'` → expected today: **exit 1, no output** (measured at HEAD `561dfed`: `grep -rn "worldSizeFrom" include src tests main.cpp` returns **0 hits repo-wide**).
   - `bash -c 'grep -q "worldSizeFrom" src/StatsDashboard.cpp && grep -q "worldSizeFrom" src/GameRenderer.cpp && echo "both helpers delegate"'` → expected today: **exit 1, no output**.
   - **Non-vacuity probe (compile-level, throwaway TU in `/tmp`, never registered in CMakeLists.txt).** Write `/tmp/r3_probe.cpp` containing the three branch assertions below, and run it twice — before the code and after:
     `g++ -std=c++17 -I include -fsyntax-only /tmp/r3_probe.cpp`
     Before the code it must fail with `error: 'worldSizeFrom' is not a member of 'PresentationLayout'` (planner-verified at `561dfed`); after the code it must exit 0. The TU:
     ```cpp
     #include "PresentationLayout.hpp"
     #include <cassert>
     int main()
     {
         const sf::Vector2f fb(1600.f, 900.f);
         assert(PresentationLayout::worldSizeFrom(sf::Vector2f(1600.f, 900.f), fb) == sf::Vector2f(1600.f, 900.f)); // >0 branch
         assert(PresentationLayout::worldSizeFrom(sf::Vector2f(0.f, 0.f), fb) == fb);                                // fallback branch
         assert(PresentationLayout::worldSizeFrom(sf::Vector2f(0.f, 900.f), fb) == fb);                               // one-zero component
         assert(PresentationLayout::worldSizeFrom(sf::Vector2f(-1.f, 5.f), fb) == fb);                                // negative component
         return 0;
     }
     ```
     Record in the report that the manifest's non-vacuity claim ("the existing layout-dump tests exercise the not-yet-created-view path") is **FALSE as measured**: `grep -rn "worldSizeOf\|worldDrawSize" tests/*.cpp` hits only two comments (`tests/test_replay_layout.cpp:103-104`), and no test constructs an `sf::RenderWindow` with a zero-size view — so this `/tmp` probe is the real branch proof, and it is deleted after use (it is not a test file and is not registered).
   Then read the two cache `MANIFEST.txt` files and record this measured fact: both preserved R3 attempts have an **empty tracked list (no `work.patch`)** and only harness bookkeeping (`NIGHT_REPORT_R2.md` / `NIGHT_REPORT_R3.md`), and the second says `NO SOURCE WORK`. Both halts were PREFLIGHT on a dirty tree, not code attempts. **There is nothing to restore; do NOT run the `git apply` / `cp -a` / `rm -rf` RESTORE lines** — they would re-dirty the tree and delete the harness's own record.
2. **Measure the baseline before touching code**, put the numbers in the report, and re-measure them after: `wc -l src/*.cpp include/*.hpp | tail -1` (expect `37005 total`), `n=$(ctest --test-dir build -N | grep -c "Test *#")` (expect `860`). If `ctest --test-dir build -N` prints `Failed to change working directory ... No such file or directory`, `build/` is not synced: run `cmake -B build -S .` once, then `cmake --build build -j2`, and re-measure. Never delete `build/`, never reconfigure twice.
3. **Milestone 1 — `worldSizeFrom` exists in `include/PresentationLayout.hpp`.** Insert this block immediately after line 40 (`inline constexpr float kDesignWorldHeight = 900.f;`) and its following blank line, before the `U11 -- one unified row hit-test` section rule at line 42. Use exactly this text (it keeps the two fallbacks DISTINCT, which is the hard rule):
   ```cpp
   // ---------------------------------------------------------------------------
   // R3 -- the ONE "read the view size, guard >0, fall back" rule (FINDINGS.md F3).
   // The view's size IS the world rect; a view that has not been created yet
   // reports 0x0, and each caller names its OWN fallback -- StatsDashboard uses
   // the window size, GameRenderer uses Constants::WINDOW_WIDTH/HEIGHT. The
   // fallbacks stay distinct on purpose: unifying them changes behavior at the
   // not-yet-created-view edge.
   // ---------------------------------------------------------------------------
   inline sf::Vector2f worldSizeFrom(const sf::Vector2f viewSize, const sf::Vector2f fallback)
   {
       return (viewSize.x > 0.f && viewSize.y > 0.f) ? viewSize : fallback;
   }
   ```
   Nothing else in the header changes: no reformat, no clang-format sweep, no include added (`SFML/System/Vector2.hpp` at line 25 already provides `sf::Vector2f`; the header compiles standalone — planner-verified).
4. **Milestone 2 — both helpers delegate; neither re-implements the `>0` guard.**
   In `src/StatsDashboard.cpp`, replace the body of lines 60-64 (the `view` local + the 4-line guarded return) so the function reads exactly:
   ```cpp
   sf::Vector2f worldDrawSize(const sf::RenderWindow& window)
   {
       return PresentationLayout::worldSizeFrom(window.getView().getSize(),
                                                sf::Vector2f(static_cast<float>(window.getSize().x),
                                                             static_cast<float>(window.getSize().y)));
   }
   ```
   (This file has **no** `using namespace PresentationLayout;` — it qualifies every call, so keep the qualification.)
   In `src/GameRenderer.cpp`, replace the body of lines 63-67 so the function reads exactly:
   ```cpp
   sf::Vector2f GameRenderer::worldSizeOf(const Game& game)
   {
       return worldSizeFrom(game.gameView.getSize(),
                            sf::Vector2f(static_cast<float>(Constants::WINDOW_WIDTH),
                                         static_cast<float>(Constants::WINDOW_HEIGHT)));
   }
   ```
   (This file has `using namespace PresentationLayout;` at line 48, so the unqualified call is correct.) The signature stays byte-identical (`static` member, `const Game&`, declared at `include/GameRenderer.hpp:268` — do not open that file to edit it). Do not touch the 53 call sites of `worldSizeOf`, and do not touch the explanatory comment blocks above each function (StatsDashboard 48-57, GameRenderer 50-60) — they are the U3/U11 provenance record and R6, the comment sweep, re-authors them.
   Confirm the delegation is real, not cosmetic, and paste the output:
   `bash -c '! grep -n "view.x > 0" src/StatsDashboard.cpp && ! grep -n "size.x > 0" src/GameRenderer.cpp && echo "no guard body left in either caller"'` → must print the echo, exit 0.
5. **Milestone 3 — the suite is the contract.** `cmake --build build -j2` exits 0 (only the pre-existing `-Wdeprecated` notes allowed). Then `ctest --test-dir build -E "Bench|Slow" --output-on-failure` → `100% tests passed`; `ctest --test-dir build -R "Layout:"` → `100% tests passed`; `n=$(ctest --test-dir build -N | grep -c "Test *#"); test "$n" -ge 860` → true. Do not run Bench/Slow, do not edit a test to make it pass, do not lower the floor. If the build goes red, the two delegations and the new guard are the only suspects — fix them, never a test.
6. **Milestone 4 — the record.** Write `.summaries/refactor1/RESULT_R3.md` (create it; it does not exist yet). Its first line must be exactly `# RESULT: R3 — one shared world-size guard; worldDrawSize + worldSizeOf delegate` (the harness counts `# RESULT:` sections when folding your fragment into root `RESULT.md`). Include: the step-1 red output verbatim + the green re-run of all three probes; the before/after `wc -l` and test counts; the two exact replacement bodies; the line `non-vacuity: /tmp/r3_probe.cpp, both branches, compiled before (red) and after (green); manifest's layout-dump claim measured FALSE`; and two lines that begin at column 0 with no bullet and no bold:
   `LINES-REMOVED: 4` (the 4 net lines deleted from the two `.cpp` bodies) and `NET-LINE-DELTA: +6` (header +10, sources −4; re-measure both and write the numbers you measured). Record honestly that the manifest's `−10..−25` estimate is **not reachable** without deleting the two historical comment blocks, which belong to R6.
7. **Stop.** Do not start any other Part A / Part B / R-item, do not tidy anything a green postcheck already covers, do not commit (the driver commits), leave the tree containing only your four in-scope files plus the pre-existing `LEDGER.md` / `PHASE_LEDGER.md` dirt.
## Acceptance
- `bash -c 'grep -q "worldSizeFrom" include/PresentationLayout.hpp && echo "the shared guard exists"'` → prints it (the shared guard exists).
- `bash -c 'grep -q "worldSizeFrom" src/StatsDashboard.cpp && grep -q "worldSizeFrom" src/GameRenderer.cpp && echo "both helpers delegate"'` → prints it, and the guard body is gone from each caller (`! grep -n "view.x > 0" src/StatsDashboard.cpp`, `! grep -n "size.x > 0" src/GameRenderer.cpp`).
- `bash -c 'ctest --test-dir build -E "Bench|Slow" --output-on-failure 2>&1 | tail -4 | grep -q "100% tests passed"'` → full suite green.
- `bash -c 'ctest --test-dir build -R "Layout:" 2>&1 | tail -4 | grep -q "100% tests passed"'` → layout cases green.
- `n=$(ctest --test-dir build -N | grep -c "Test *#"); test "$n" -ge 860` → floor ok (measured 860 at baseline, so the count must not move).
- `worldSizeOf` keeps its exact signature and all 53 call sites; each caller passes its OWN source + fallback (window size vs `Constants::WINDOW_WIDTH/HEIGHT`), unchanged behavior at the not-yet-created-view edge.
- Net line delta recorded in `.summaries/refactor1/RESULT_R3.md`, which exists and carries the red-first evidence for probe `R3-red-duplication`.
- `scope_respected`: 4 touched files, 0 outside scope. `scope_complete`: 4/4 declared files delivered. `do_not_touch_clean`: every declared path unchanged.
## Guardrails
- Rule 0 (adapted): RED = the duplicated guard (two guard bodies); DONE = one shared guard + both call sites delegate + suite green. **No new test, no new test TU, no `CMakeLists.txt` edit** — the suite is one Catch2 binary with an explicit source list.
- **Do NOT unify the fallbacks.** The shared helper takes the fallback as a parameter; each caller passes its own. Merging them changes behavior at the not-yet-created-view edge.
- `worldSizeOf` keeps its exact signature (member, `const Game&`); only its body calls the shared guard. Do NOT touch public signatures, enums, data shapes, serialization.
- Suite floor ≥ 860; never finish with a lower count than you started. The `[Bench]` / `[Slow]` tiers stay excluded from every gate.
- Behavior-preserving only: no formatting churn, no comment rewording, no include churn, no "while I'm here" tidy of files a green postcheck already covers (3 of 5 postchecks were green at dispatch).
- ASCII only in anything reaching `sf::Text` (U13) — this round adds no string.
- Write only the four in-scope files. Root `RESULT.md` is ONE shared file: never open it, never rewrite it — the harness appends your fragment.
- Do not run the halted cache's restore commands; do not delete the cache directories.
- Do not touch the developer's real profile (`~/.local/share/blackjack/saves/player_profile.json`); the suite runs under `test_support::IsolatedHome` — never add a per-test HOME guard.
- Do not commit; the driver owns the commit policy, and a mid-round commit blinds the porcelain-based scope check.
- Do not edit this item's manifest block: `PHASE_R3.md` is not in scope, so editing it scores as an out-of-scope write (see Carry over for the amendments I could not make).
## Do NOT touch
- include/nlohmann/json.hpp
- any tests/*.cpp assertions
- the worldSizeOf signature (member, const Game&)
- `include/GameRenderer.hpp` (the declaration at 268), `CMakeLists.txt`, `include/TextOverlapGuard.hpp`, `include/TextDraw.hpp`
- `RESULT.md` (repo root) — the harness appends your fragment; rewriting it destroys predecessor reports (on the 0.6 slate C4a's round destroyed C2a's and C3b's)
- `.summaries/refactor1/LEDGER.md`, `.summaries/refactor1/PHASE_LEDGER.md`, `.summaries/refactor1/PHASE_METRICS.jsonl`, `.summaries/refactor1/NIGHT_REPORT_R2.md`, `.summaries/refactor1/NIGHT_REPORT_R3.md` (pre-dirty / harness-owned)
- `src/ReplayView.cpp`, `src/HUD.cpp`, `src/StrategyTrainer.cpp`, `src/InputHandler.cpp`, `src/Game.cpp`, `src/SimLabSurface.cpp`, `src/Simulator.cpp`, `src/ChartPrimitives.cpp` (R1/R2/R4's files; untouched this round)
- `build/` (never deleted, never reconfigured twice), `~/.local/share/blackjack/saves/`
## Carry over
- Repaired this round: the 2 RED gates (the shared guard, and both delegations). Nothing else was rebuilt, rewritten or tidied — 3 of 5 postchecks (full suite, Layout group, 860 floor) were already green at dispatch.
- Manifest amendments the planner is read-only and could not write into `PHASE_R3.md`: (a) `READ_BUDGET` drifted — `worldDrawSize` is at `src/StatsDashboard.cpp:58-65` (not `:47-64`) and `worldSizeOf` at `src/GameRenderer.cpp:61-68` (not `:49-67`); gate 1's requote should apply the new ranges. (b) The `FIRST_RED_TEST` non-vacuity claim ("the existing layout-dump tests exercise the not-yet-created-view path") is measured FALSE — no test touches `worldSizeOf`/`worldDrawSize` except two comments; replace it with the `/tmp/r3_probe.cpp` compile probe used here. (c) The `−10..−25` net-lines estimate is unreachable (measured `+6`); the manifest should say "net delta recorded" and leave the comment-block shrink to R6. (d) POSTCHECK added by this round's TASK (an addition, not a narrowing): `bash -c '! grep -n "view.x > 0" src/StatsDashboard.cpp && ! grep -n "size.x > 0" src/GameRenderer.cpp && echo "no guard body left in either caller"'`. TIMEOUT 3000 kept (two TUs + relink + serial suite is well inside it).
- The two halted R3 caches (`R3-20261203-125603`, `R3-20261203-125648`) contain NO source work — both halts were PREFLIGHT on a dirty tree. Nothing to restore; the operator may `rm -rf` them after the round.
- Baselines for the next item: HEAD `561dfed`, `wc -l src/*.cpp include/*.hpp | tail -1` = 37005, suite 860, root `RESULT.md` carries `LINES-REMOVED: 225` (R1) and `LINES-REMOVED: 6` (R2); this round adds its own two lines.
- R4's extracted draw helpers must call `textdraw::drawText` (R1's contract in `RESULT_R1.md`) and read the world rect through `GameRenderer::worldSizeOf` / `PresentationLayout::worldSizeFrom` — never re-invent the `>0` guard.
- `ChartPrimitives` still has no live consumer (A7): do not touch, do not delete. R5 (key dispatch) stays gated on Q5=a and runs after R1–R4; R6 (comment sweep) runs LAST over the final code shape, including the two comment blocks this round deliberately left intact.
