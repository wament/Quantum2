# TASK: Add tests/test_hetero_smoke.cpp (one TEST_CASE, `REQUIRE(2+2==4)`) and register it in CMakeLists.txt so ctest runs it
## Files in scope
- `tests/test_hetero_smoke.cpp` — CREATE (new file)
- `CMakeLists.txt` — EDIT, exactly one added line inside the `add_executable(Blackjack2Tests ...)` source list (the list that ends `tests/test_shoe_share.cpp` at ~line 227)
- Everything else is off-limits (see "Do NOT touch").

## Do exactly
1. **Write the failing test FIRST and confirm it is red.** Test id: the ctest test named **`hetero smoke: 2+2==4`** (expected numeric id **#458** — the suite is at 457 today, and appending at the end of the source list makes it the 458th).
   Confirm red BEFORE creating the file:
   ```bash
   cd /home/william-ament/Documents/Quantum2
   ctest --test-dir build -N -R "hetero smoke"      # expect: Total Tests: 0   (already verified red)
   ```
   Then create `tests/test_hetero_smoke.cpp` with EXACTLY this content (nothing added, nothing removed — no tags, no SECTION, no helpers, no project headers):
   ```cpp
   // Heterogeneous-orchestrator smoke test: proves the planner -> coder -> ctest handoff works.
   // It asserts arithmetic only, so it must never be flaky, never need a display, and never
   // touch the player profile.

   #include <catch2/catch_all.hpp>

   TEST_CASE("hetero smoke: 2+2==4")
   {
       REQUIRE(2 + 2 == 4);
   }
   ```
   (`REQUIRE(2+2==4)` is the required assertion; writing it as `2 + 2 == 4` is the same expression, formatted to `.clang-format`.)
2. **Register it.** In `CMakeLists.txt`, add `    tests/test_hetero_smoke.cpp` as the last entry of the `Blackjack2Tests` source list, immediately after `    tests/test_shoe_share.cpp` and before the closing blank line + `)`. Do not reformat, reorder, re-sort, or re-indent any other line of that list.
3. **Re-run the full suite** (the gate; `--build` re-runs CMake automatically because `CMakeLists.txt` changed — do not create a new build dir, do not run `cmake --preset`, do not touch `out/`):
   ```bash
   cmake --build build -j4
   ctest --test-dir build -N -R "hetero smoke"                                  # expect Total Tests: 1, id #458
   ctest --test-dir build -R "hetero smoke" --output-on-failure                 # expect 100% passed, 1/1
   ctest --test-dir build -j8 --output-on-failure                                # expect 458/458 passed
   ```

## Acceptance
- `tests/test_hetero_smoke.cpp` exists, contains **exactly one** `TEST_CASE` whose name is the literal string `hetero smoke: 2+2==4`, containing `REQUIRE(2 + 2 == 4)`, and includes only `<catch2/catch_all.hpp>`.
- `ctest --test-dir build -N -R "hetero smoke"` reports **Total Tests: 1** (it reported 0 before the change — that is the red→green transition).
- Full suite: **458 tests, 0 failures** (baseline 457; the count must go up by exactly 1 and must never drop).
- Build stays clean: no new errors; the pre-existing warnings-only baseline is unchanged.
- Hermeticity: `md5sum ~/.local/share/blackjack/saves/player_profile.json` is byte-identical before and after the suite run (baseline `859525be0995ce94fab3fb52946b9017`).
- `git status` shows only the two in-scope files changed/added (plus pre-existing untracked orchestrator files, which are not yours).

## Guardrails
- **Test first, confirmed red, then the change.** If the test passes before the CMakeLists edit, you did not register it — the red state is "ctest cannot find it at all".
- **Never finish with a lower test count than you started** (457 → 458). Re-run the FULL suite after the change, not just the new test.
- **Headless only.** No `sf::`/SFML includes, no window, no `Game(true)`, no `Player`, no `PlayerProfile`, no filesystem access. This file must be pure arithmetic so it cannot be flaky and cannot write the profile.
- **No HOME/profile guard.** Do not include `test_support.hpp`, do not add `IsolatedHome`/`ProcessHomeIsolation`, do not set `HOME`. The process-scope guard in `tests/test_process_isolation.cpp` (B17) already covers every test; a per-test guard is a banned regression.
- **ASCII only** in the file (the SFML/UTF-8 rule; the name above is ASCII — keep it that way).
- **Style** per `.clang-format`: Allman braces, 4 spaces, no tabs, `#include <catch2/catch_all.hpp>` (repo convention — NOT `catch_test_macros.hpp`).
- **C++ standard is set by the target** (tests build as C++20, app as C++17). Do not add per-file compile flags, `target_compile_features`, `add_test`, `set_tests_properties`, `add_executable`, `add_library`, or any new CMake logic.
- **The standing brief's Step 4 ("update §11 / §5 / §13 in CONTEXT.md") is overridden for this round** by the operator task: do NOT edit any doc. The operator task's "Do not touch any other file" wins.
- Do not run `git commit`, `git add`, `git checkout`, `git stash`, or any destructive command. Do not delete files. Do not run `tools/visual_check/` scripts.
- If the suite is NOT green at baseline (457/457 before your change), stop and report the failure — do not "fix" unrelated code.

## Do NOT touch
- `CMakeLists.txt`: the `add_executable(Blackjack2)` / `target_sources(Blackjack2 ...)` production block (lines ~10, 80–118); the SFML blocks (lines ~15–75, 241–260); the `FetchContent`/Catch2 block (lines ~129–137); `target_include_directories(Blackjack2Tests ...)` (lines ~230–233); the `set_target_properties(Blackjack2Tests PROPERTIES CXX_STANDARD 20 ...)` line (~238); `include(CTest)` / `include(Catch)` / `catch_discover_tests(Blackjack2Tests)` (~262–264); the assets POST_BUILD copy (~121–125).
- `tests/test_support.hpp`, `tests/test_process_isolation.cpp`, and every other existing `tests/*.cpp`.
- `.summaries/**` (CONTEXT.md §5/§11/§13, NEXT_STEPS.md, IDEAS.md, handoff_prompt.md, LEDGER.md, first_handoff.md), `PLAN.md`.
- `src/**`, `include/**`, `main.cpp`, `assets/**`, `tools/**`, `CMakePresets.json`, `.clang-format`, `.clineignore`, `.hetero.env`, `hetero_*.py`, `build/**`, `out/**`.
