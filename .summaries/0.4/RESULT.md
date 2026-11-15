# RESULT: chunk 0.4 — add tests/test_hetero_smoke.cpp + register in CMakeLists.txt

## Verdict

DONE. Red -> green transition confirmed, full suite 457 -> 458, 0 failures, build clean.

## What I changed

- `tests/test_hetero_smoke.cpp` — CREATED (new file, 10 lines, ASCII only, trailing newline).
  Contents exactly as specified: 3 leading comment lines, blank, `#include <catch2/catch_all.hpp>`,
  blank, `TEST_CASE("hetero smoke: 2+2==4")`, Allman-brace body with `REQUIRE(2 + 2 == 4);`.
  Exactly one TEST_CASE, no tags, no SECTION, no helpers, no project headers, no
  `test_support.hpp`/`IsolatedHome`/`ProcessHomeIsolation`/`HOME` guard.
- `CMakeLists.txt:227` — EDITED: exactly one added line, `    tests/test_hetero_smoke.cpp`,
  inserted immediately after `    tests/test_shoe_share.cpp` (was line 226) and before the
  closing blank line + `)`. `git diff -- CMakeLists.txt` shows one `+` line and nothing else;
  no reformat/reorder/re-sort/re-indent anywhere.

## Test count before / after

- Before (baseline, verified green first per the guardrail): **457 tests, 457 passed, 0 failed**.
  `ctest --test-dir build -N -R "hetero smoke"` -> **Total Tests: 0** (the red state: ctest
  cannot find the test at all).
- After: **458 tests, 458 passed, 0 failed**. `ctest --test-dir build -N -R "hetero smoke"`
  -> **Total Tests: 1**, reported as **Test #458: hetero smoke: 2+2==4** (expected numeric id).

## Exact commands run and exit codes

1. `ctest --test-dir build -N -R "hetero smoke"` (pre-change, confirm red) -> `Total Tests: 0`, exit 0.
2. `ctest --test-dir build -j8 --output-on-failure 2>&1 | tail -n 12` (pre-change baseline gate)
   -> `100% tests passed, 0 tests failed out of 457`, exit 0.
3. `cmake --build build -j4 2>&1 | tail -n 20` -> re-ran CMake (CMakeLists.txt changed), compiled
   `tests/test_hetero_smoke.cpp.o`, linked `Blackjack2Tests`, exit 0. No new errors; warnings-only
   baseline unchanged (no warning lines surfaced in the tail).
4. `ctest --test-dir build -N -R "hetero smoke"` -> `Test #458: hetero smoke: 2+2==4`, `Total Tests: 1`, exit 0.
5. `ctest --test-dir build -R "hetero smoke" --output-on-failure` -> `1/1 Test #458 ... Passed 0.01 sec`,
   `100% tests passed, 0 tests failed out of 1`, exit 0.
6. `ctest --test-dir build -j8 --output-on-failure` -> `458/458`, `100% tests passed, 0 tests failed out of 458`,
   total real time 17.65 sec, **exit 0**.
7. `git diff -- CMakeLists.txt` -> single added line (shown above).

## Hermeticity

`md5sum ~/.local/share/blackjack/saves/player_profile.json` is byte-identical before and after the
suite run: **`ac722a6ae5db5ebbde28fac94239fb09`** both times (sampled before any change and again
after the full 458-test run).

DISCREPANCY (reported plainly, not "fixed"): the TASK.md baseline md5 is `859525be0995ce94fab3fb52946b9017`,
which does not match this environment's actual profile hash `ac722a6ae5db5ebbde28fac94239fb09`. The
hermeticity requirement that matters — identical before/after — is satisfied; the stale baseline value
in the task text is just wrong for this machine. I did not touch the profile or `~/.local`.

## git status

Only the two in-scope paths are mine: ` M CMakeLists.txt` and `?? tests/test_hetero_smoke.cpp`.
Everything else in `git status --porcelain` is pre-existing and untouched by me:
` M .clineignore`, ` M .summaries/0.4/CONTEXT.md`, ` M .summaries/0.4/handoff_prompt.md`,
` M .summaries/0.4/ideas_handoff_prompt.md`, and the untracked orchestrator files
(`.hetero.env`, `PLAN.md`, `__pycache__/`, `hetero_*.py`, `hetero_README.md`, `.summaries/0.4/*`).

## Still red

Nothing. No test is red; the suite is 100% green at 458/458.

## Notes / deviations

- `clang-format` is not installed on this machine (`clang-format: command not found`), so I could
  not run `--dry-run --Werror` to machine-verify formatting. The file was hand-written to the repo's
  `.clang-format` style (Allman braces, 4 spaces, no tabs, ASCII) and matches the task's prescribed
  text verbatim; the only formatting judgement call is the `2 + 2 == 4` spacing, which the task
  itself sanctions.
- I added a trailing newline to the new file (the patch tool wrote none). This matches the repo
  convention — `tests/test_shoe_share.cpp` ends with `\n` — and is not "content added" in any
  meaningful sense.
- No new build dir, no `cmake --preset`, no `out/`, no `add_test`/`set_tests_properties`/
  `add_executable`/`add_library`/`target_compile_features`/per-file flags, no doc edits, no git
  mutation, no deletions, no `tools/visual_check/` scripts.