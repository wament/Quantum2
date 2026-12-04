# TASK: R2 — delete the dead `guardRectsOverlap` wrapper from include/TextOverlapGuard.hpp, prove the build and suite stay green, record the net line delta
## Files in scope
- `include/TextOverlapGuard.hpp` — the only source file this round edits (delete lines 759-764, nothing else)
- `.summaries/refactor1/RESULT_R2.md` — this round's report; the harness folds it into root `RESULT.md` after the leg
Everything else in the repo is off-limits: this round writes exactly those two files.

**DROPPED from the manifest's SCOPE**
- `src/StatsDashboard.cpp` — the unused-include sweep has NO gate in this item's POSTCHECK set; the only RED check is the dead-symbol grep, and the operator's directive is "make exactly these 1 RED checks green, and nothing else". Declaring it as a literal scope file would make `scope_complete` demand an edit that a compiler-proven-unused sweep may not find.
- `src/StrategyTrainer.cpp` — same reason: no gate, no proven-unused include, and R1 already collapsed its 51 text calls; a tidy there is churn the green build gates cannot justify.
- `src/InputHandler.cpp` — same reason; 20 includes, all build-proven live at HEAD `88439af`.
- `src/GameRenderer.cpp` — same reason; R1 touched it, its postcheck is green, do not re-tidy what satisfies a green gate.
- `src/Game.cpp` — same reason; declaring it demands a diff the sweep is not required to produce.
- `src/SimLabSurface.cpp` — same reason.
- `src/Simulator.cpp` — same reason.
- `src/Challenge.cpp` — same reason.
- `src/ChartPrimitives.hpp`-side note: `src/ChartPrimitives.cpp` — same reason, and A7 says `ChartPrimitives` has no live consumer: do not touch, do not delete.
- `src/DrillScorer.cpp` — same reason.
- `src/DecisionFork.cpp` — same reason.
- `src/ReplayView.cpp` — same reason; R1's report lists its remaining sites as deliberate, so a sweep here re-opens settled work.
- (the manifest's SCOPE bullet "the 3-sprint .cpp files that grew most (...)" is dropped as a unit: its bare tokens parse to the junk literal `.cpp`, which `delivered_check` scores as a missing file — see Carry over for the manifest reword.)
## Read first
- `include/TextOverlapGuard.hpp` lines 1-40 — the file's contract, its include block, and the registry comment at 38-40 that must NOT be edited
- `include/TextOverlapGuard.hpp` lines 740-765 — the dead wrapper (759-764) and the `} // namespace textoverlap` at 765 that must survive
- `include/PresentationLayout.hpp` lines 498-512 — the live predicate `rectsOverlap` at 505 that the wrapper merely forwarded; proof the deletion loses no behaviour
- `tests/test_text_overlap_guard.cpp` lines 240-275 — the guard's call site at 260 uses `PresentationLayout::rectsOverlap` directly: 0 test refs to the wrapper, so deletion is contract-safe
- `/home/william-ament/.cache/hetero_phase/halted/R2-20261203-125435/MANIFEST.txt` — the prior attempt's record; read it, then do NOT run its restore commands (see step 1)
Read NOTHING outside this list. Total ranged reading ≈ 8,000 chars (~2k tokens), far under the 25,000-token project rule. Do not open `.summaries/0.4/CONTEXT.md` (it exceeds your window and dies HTTP 400), `NEXT_STEPS.md`, `IDEAS.md`, `LEDGER.md`, `PHASE_LEDGER.md`, `RESULT.md`, or anything under `build/`.
## Do exactly
1. **FIRST RED TEST — id `R2-red-dead-symbol` (a probe, not a Catch2 test: the manifest's rule 0 says NO new test, and a new TU would force a `CMakeLists.txt` edit that is out of scope).** Run it and confirm it is RED, and paste the verbatim output into the report:
   `bash -c '! grep -rn "guardRectsOverlap" include/TextOverlapGuard.hpp && echo "the dead symbol is gone"'`
   Expected today: exit 1, printing `include/TextOverlapGuard.hpp:760:inline bool guardRectsOverlap(const sf::Rect<float>& a, const sf::Rect<float>& b)`. That single hit is the whole defect: `grep -rn guardRectsOverlap include src tests main.cpp` returns exactly that one line (verified at HEAD `88439af`), so there is no call site to update.
   Then read the cache MANIFEST.txt and record this measured fact: the preserved prior attempt has an EMPTY tracked list (no `work.patch`) and one untracked file, `.summaries/refactor1/NIGHT_REPORT_R1.md`, which already exists in the tree. The halt was PREFLIGHT on a dirty tree, not a code attempt. Therefore there is nothing to restore, and running its `git apply` / `cp -a` / `rm -rf` lines would re-dirty the tree and delete the harness's own record — do NOT run them.
2. **Measure the baseline before touching code** and put the numbers in the report: `wc -l src/*.cpp include/*.hpp | tail -1` (expect `37011 total`) and `ctest --test-dir build -N | tail -1` (expect `Total Tests: 860`).
3. **Milestone 1 — the minimal change.** In `include/TextOverlapGuard.hpp`, delete exactly lines 759-764: the comment `// The shared predicates the guard MUST use (include/PresentationLayout.hpp:500-517).`, the four-line `inline bool guardRectsOverlap(...) { return PresentationLayout::rectsOverlap(a, b); }`, and the trailing blank line. Leave line 758's blank line and line 765 `} // namespace textoverlap` in place. Nothing else in the file changes: no reformat, no clang-format sweep, no edit to the 38-40 registry comment (it names `overlapGuardSections`, not the deleted symbol), no include removals in this header (`LayoutDump.hpp` at line 33 is load-bearing for every table the guard reads).
4. **Confirm milestone 1's grep is empty:** `grep -rn "guardRectsOverlap" include src tests main.cpp` prints nothing, and re-run the step-1 probe — it must now print `the dead symbol is gone` (exit 0).
5. **Milestone 2 — the build is the include verifier.** `cmake --build build -j2` must exit 0. This round removes no `#include`, so there is nothing to restore; if the build goes red, the deletion is the only suspect — fix it by restoring the wrapper and reporting, never by touching a test.
6. **Milestone 3 — the suite is the contract.** `ctest --test-dir build -E "Bench|Slow" --output-on-failure` → `100% tests passed`, and `n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n"` → `n >= 860`. Do not run Bench/Slow, do not reconfigure, do not delete `build/`.
7. **Milestone 4 — the record.** Write `.summaries/refactor1/RESULT_R2.md` (create it; it does not exist yet) with: the red-probe output from step 1 and the green re-run; the before/after `wc -l` and test counts; the exact lines deleted; the statement `guardRectsOverlap: 0 test refs, deleted` and `PresentationLayout::rectsOverlap (include/PresentationLayout.hpp:505): live, kept`; the line `include sweep: NOT DONE this round — no gate, 12 .cpp files dropped from scope, see TASK.md`; and one line that begins at column 0 with the token `LINES-REMOVED:` followed by the measured number (deleting 759-764 = `LINES-REMOVED: 6`, verified against the step-2 `wc -l` delta). No leading spaces, no `- ` bullet, no markdown bold on that line — the postcheck greps root `RESULT.md` for `^LINES-REMOVED:` after the harness folds your fragment in.
8. **Stop.** Do not start any other Part A / Part B item, do not touch the include sweep, do not commit (the driver commits), leave the tree containing only your two in-scope files plus the pre-existing `LEDGER.md` / `PHASE_LEDGER.md` dirt.
## Acceptance
- `guardRectsOverlap` is gone: `! grep -rn "guardRectsOverlap" include/TextOverlapGuard.hpp` exits 0 (the one RED check this round exists to turn green).
- `cmake --build build -j2` green after the sweep (tail -3 matches `Built target|ninja: no work|Consolidate`).
- `ctest --test-dir build -E "Bench|Slow" --output-on-failure` → `100% tests passed`.
- `n=$(ctest --test-dir build -N | grep -c "Test *#")` → `n >= 860` (floor 860; measured 860 at baseline, so the count must not move).
- `grep -q "^LINES-REMOVED:" RESULT.md` → the net line delta is on the record (root `RESULT.md` already carries R1's `LINES-REMOVED: 225`; your fragment adds this round's line, it does not replace it).
- `.summaries/refactor1/RESULT_R2.md` exists and contains the red-first evidence for probe `R2-red-dead-symbol`.
- `scope_respected`: 2 touched files, 0 outside scope. `scope_complete`: 2/2 declared files delivered. `do_not_touch_clean`: every declared path unchanged.
## Guardrails
- Rule 0 (adapted): RED = the dead symbol present; DONE = it is gone + the suite green. **No new test, no new test TU, no `CMakeLists.txt` edit** — the suite is one Catch2 binary with an explicit source list, and a registered test you did not need is scope creep.
- The build IS the include verifier: an include that is needed breaks compilation the instant it is removed. This round removes none, so the rule reduces to "keep the build green".
- Do NOT remove a symbol referenced by a test, even if unreferenced in src — tests are the contract. Verified: the wrapper has 0 test refs; the tests call `PresentationLayout::rectsOverlap` directly, so the live predicate at `include/PresentationLayout.hpp:505` stays untouched.
- Do NOT touch public signatures, enums, data shapes, serialization. Do NOT touch `AppMode` / `ShoeMode` / `MenuOption` / `Tab`.
- Suite floor ≥ 860; never finish with a lower count than you started.
- Write only the two in-scope files. Root `RESULT.md` is ONE shared file: never open it, never rewrite it — the harness appends your fragment.
- Do not run the halted cache's restore commands; do not delete the cache directory.
- No formatting churn, no comment rewording, no "while I'm here" tidy of files a green postcheck already covers.
- Do not touch the developer's real profile (`~/.local/share/blackjack/saves/player_profile.json`); the suite runs under `test_support::IsolatedHome` — do not add a per-test HOME guard.
- Do not commit; the driver owns the commit policy, and a mid-round commit blinds the porcelain-based scope check.
- Do not edit this item's manifest block: `PHASE_R2.md` is not in scope, so editing it scores as an out-of-scope write.
## Do NOT touch
- include/nlohmann/json.hpp
- any tests/*.cpp assertions
- any public signature / enum / serialization shape
- `include/PresentationLayout.hpp` (the live `rectsOverlap` at 505), `tests/test_text_overlap_guard.cpp`, `CMakeLists.txt`
- `RESULT.md` (repo root) — the harness appends your fragment; rewriting it destroys predecessor reports
- `src/StatsDashboard.cpp`, `src/StrategyTrainer.cpp`, `src/InputHandler.cpp`, `src/GameRenderer.cpp`, `src/Game.cpp`, `src/SimLabSurface.cpp`, `src/Simulator.cpp`, `src/Challenge.cpp`, `src/ChartPrimitives.cpp`, `src/DrillScorer.cpp`, `src/DecisionFork.cpp`, `src/ReplayView.cpp` (dropped from scope this round)
- `.summaries/refactor1/LEDGER.md`, `.summaries/refactor1/PHASE_LEDGER.md` (pre-dirty at baseline; the orchestrator appends them, never an agent)
## Carry over
- The unused-include sweep is NOT done: it has no POSTCHECK, and the 12 3-sprint `.cpp` files were dropped from scope so `scope_complete` stays honest. If a later round wants it, declare the `.cpp` files one at a time with a build-green gate per file.
- Manifest reword for the next manifest edit (I could not make it — `PHASE_R2.md` is out of scope): the SCOPE bullet "the 3-sprint .cpp files that grew most (...)" parses to the junk literal `.cpp` under `hetero_metrics._norm_path`, which `delivered_check` scores as a missing file; spell the files out as `src/X.cpp` bullets.
- Repaired this round: the single RED gate (dead symbol) by deleting lines 759-764; nothing else was rebuilt, rewritten or tidied — 4 of 5 postchecks were already green at dispatch.
- The halted cache `/home/william-ament/.cache/hetero_phase/halted/R2-20261203-125435` contains NO `work.patch` (empty tracked list) and only `NIGHT_REPORT_R1.md`; the halt was PREFLIGHT on a dirty tree. Nothing to restore; the operator may `rm -rf` it after the round.
- `include/TextOverlapGuard.hpp:38-40`'s comment says "the definition below" — after this deletion it refers only to `overlapGuardSections`; left as-is deliberately, and it is the place to add a follow-up wrapper if a future round ever needs one.
- Baselines for the next item: HEAD `88439af`, `wc -l src/*.cpp include/*.hpp | tail -1` = 37011 → 37005 after this round, suite 860, root `RESULT.md` `LINES-REMOVED: 225` (R1) plus this round's line.
- `ChartPrimitives` still has no live consumer (A7): do not touch, do not delete.
