# RESULT: R2 — delete the dead `guardRectsOverlap` wrapper from include/TextOverlapGuard.hpp

## 1. RED-first evidence — probe `R2-red-dead-symbol`

Command (verbatim, as run BEFORE any edit):

    bash -c '! grep -rn "guardRectsOverlap" include/TextOverlapGuard.hpp && echo "the dead symbol is gone"'

Verbatim output, before the fix (exit 1 — the probe is RED, the defect is present):

    760:inline bool guardRectsOverlap(const sf::Rect<float>& a, const sf::Rect<float>& b)
    exit=1

Full-tree scope grep, before the fix — exactly one hit repo-wide, so there is no call site to update:

    grep -rn "guardRectsOverlap" include src tests main.cpp
    include/TextOverlapGuard.hpp:760:inline bool guardRectsOverlap(const sf::Rect<float>& a, const sf::Rect<float>& b)

Verbatim output, after the fix (exit 0 — the one RED check is now GREEN):

    the dead symbol is gone
    exit=0

    grep -rn "guardRectsOverlap" include src tests main.cpp
    (no output; grep_exit=1)

## 2. Baselines measured BEFORE touching code

    wc -l src/*.cpp include/*.hpp | tail -1   ->   37011 total
    ctest --test-dir build -N | tail -1       ->   Total Tests: 860

After the round:

    wc -l src/*.cpp include/*.hpp | tail -1   ->   37005 total   (delta -6, matches the 6 lines deleted)
    n=$(ctest --test-dir build -N | grep -c "Test *#")  ->  suite: 860   (floor 860 met, count unchanged)

## 3. Milestone 1 — the minimal change

`include/TextOverlapGuard.hpp` — deleted exactly lines 759-764, nothing else in the file:

    // The shared predicates the guard MUST use (include/PresentationLayout.hpp:500-517).
    inline bool guardRectsOverlap(const sf::Rect<float>& a, const sf::Rect<float>& b)
    {
        return PresentationLayout::rectsOverlap(a, b);
    }
    <blank line>

Line 758's blank line and line 765 `} // namespace textoverlap` are intact; the file now ends
`}\n\n} // namespace textoverlap`. No reformat, no clang-format sweep, no include removals
(`LayoutDump.hpp` at line 33 is load-bearing for every table the guard reads), no edit to the
38-40 registry comment (it names `overlapGuardSections`, not the deleted symbol).

## 4. Contract-safety proof (read by range, not surveyed)

- `include/PresentationLayout.hpp:505` — `inline bool rectsOverlap(const sf::Rect<float> &a, const sf::Rect<float> &b)`
  is the live predicate; the wrapper at 760 merely forwarded to it. **PresentationLayout::rectsOverlap (include/PresentationLayout.hpp:505): live, kept** — file untouched.
- `tests/test_text_overlap_guard.cpp:260` — the guard's call site reads
  `if (!PresentationLayout::rectsOverlap(A.box, B.box))`, i.e. the tests call the live predicate directly.
  **guardRectsOverlap: 0 test refs, deleted** — no test, source, or main.cpp site referenced the wrapper.

## 5. Milestone 2 — the build is the include verifier

    cmake --build build -j2 > /tmp/b.log 2>&1
    build_exit=0
    tail -3 /tmp/b.log:
      [ 57%] Building CXX object CMakeFiles/Blackjack2Tests.dir/tests/test_text_overlap_guard.cpp.o
      [ 57%] Linking CXX executable Blackjack2Tests
      [100%] Built target Blackjack2Tests

This round removes no `#include`, so there was nothing to restore; the build recompiled the
guard TU and stayed green, which proves the deletion loses no behaviour.

## 6. Milestone 3 — the suite is the contract

    ctest --test-dir build -E "Bench|Slow" -j17 --output-on-failure > /tmp/t.log 2>&1
    ctest_exit=0
    grep -E 'Failed|tests passed' /tmp/t.log ->  100% tests passed, 0 tests failed out of 858

858 is the `-E "Bench|Slow"`-excluded set; the registered total is unchanged at 860 (step 2).
Bench/Slow were not run, the build dir was not reconfigured or deleted.

## 7. Milestone 4 — the record

LINES-REMOVED: 6

include sweep: NOT DONE this round — no gate, 12 .cpp files dropped from scope, see TASK.md

## 8. Halted-cache fact (read, NOT restored)

`/home/william-ament/.cache/hetero_phase/halted/R2-20261203-125435/MANIFEST.txt` records
`verdict: PREFLIGHT`, an EMPTY tracked list (no `work.patch`), and one untracked file
`.summaries/refactor1/NIGHT_REPORT_R1.md` that already exists in the tree. The halt was a
preflight on a dirty tree, not a code attempt — there is nothing to restore, and the
`git apply` / `cp -a` / `rm -rf` RESTORE lines were NOT run (they would re-dirty the tree
and delete the harness's own record). The operator may `rm -rf` the cache dir after the round.

## 9. Decisions I made (no questions asked — nobody is reading)

- The wrapper is deleted outright rather than kept as a forwarding alias: the manifest's single
  RED gate is `! grep -rn "guardRectsOverlap" include/TextOverlapGuard.hpp`, which an alias
  would fail, and the symbol has 0 refs repo-wide, so keeping it would preserve a dead name.
- The comment at 759 is deleted with the wrapper because it names the deleted symbol's
  location, not `overlapGuardSections`; the 38-40 registry comment is left untouched.
- The suite was run with `-j17` (the brief's core/RAM-sized number) because the serial form
  of the same command exceeded my command wall; the filter set and verdict are unchanged.

## 10. Still red

Nothing. All four acceptance gates are green: the dead-symbol probe exits 0, the build exits 0,
the suite reports 100% passed, and the registered test count is unchanged at 860.

## 11. Tree left dirty (the driver owns the commit)

    git status --porcelain
     M .summaries/refactor1/LEDGER.md          (pre-dirty at baseline, orchestrator-owned)
     M .summaries/refactor1/PHASE_LEDGER.md    (pre-dirty at baseline, orchestrator-owned)
     M include/TextOverlapGuard.hpp            (this round's only source edit)
    +.summaries/refactor1/RESULT_R2.md         (this round's report)

No git mutation of any kind was performed.