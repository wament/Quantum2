# RESULT: R3 — one shared world-size guard; worldDrawSize + worldSizeOf delegate

## 1. RED first — probe `R3-red-duplication` (a probe, not a Catch2 test)

All three were RED at HEAD `561dfed` before any edit. Verbatim:

```
$ bash -c 'grep -q "worldSizeFrom" include/PresentationLayout.hpp && echo "the shared guard exists"'
exit=1                      <- no output, RED

$ bash -c 'grep -q "worldSizeFrom" src/StatsDashboard.cpp && grep -q "worldSizeFrom" src/GameRenderer.cpp && echo "both helpers delegate"'
exit=1                      <- no output, RED

$ grep -rn "worldSizeFrom" include src tests main.cpp | wc -l
0
```

Non-vacuity probe (throwaway TU `/tmp/r3_probe.cpp`, four branch assertions: `>0`,
`0x0`, one-zero component, negative component), compiled BEFORE the code:

```
$ g++ -std=c++17 -I include -fsyntax-only /tmp/r3_probe.cpp
/tmp/r3_probe.cpp:6:32: error: 'worldSizeFrom' is not a member of 'PresentationLayout'
/tmp/r3_probe.cpp:7:32: error: 'worldSizeFrom' is not a member of 'PresentationLayout'
/tmp/r3_probe.cpp:8:32: error: 'worldSizeFrom' is not a member of 'PresentationLayout'
/tmp/r3_probe.cpp:9:32: error: 'worldSizeFrom' is not a member of 'PresentationLayout'
exit=1
```

The manifest's non-vacuity claim ("the existing layout-dump tests exercise the
not-yet-created-view path") is FALSE as measured: `grep -rn "worldSizeOf\|worldDrawSize" tests/*.cpp`
hits only two COMMENTS (`tests/test_replay_layout.cpp:103-104`), and no test constructs an
`sf::RenderWindow` with a zero-size view. So the `/tmp` probe above is the real branch proof;
it is deleted after use, is not a test file, and is not registered in CMakeLists.txt.

non-vacuity: /tmp/r3_probe.cpp, both branches, compiled before (red) and after (green); manifest's layout-dump claim measured FALSE

## 2. Baselines measured before touching code

```
$ wc -l src/*.cpp include/*.hpp | tail -1
  37005 total
$ n=$(ctest --test-dir build -N | grep -c "Test *#"); echo $n
860
```

`build/` was already synced — no reconfigure was needed, and none was run.

## 3. Milestone 1 — the shared guard, `include/PresentationLayout.hpp:42-53`

Inserted immediately after `kDesignWorldHeight` (line 40) and its blank line, before the
U11 section rule. Exactly the text the manifest prescribed:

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

No include added (`SFML/System/Vector2.hpp` at line 25 already provides `sf::Vector2f`),
no reformat, no clang-format sweep. The header still compiles standalone — the probe above
includes only it.

## 4. Milestone 2 — both helpers delegate; neither re-implements the `>0` guard

`src/StatsDashboard.cpp:58-63` (qualified: this file has no `using namespace PresentationLayout;`):

```cpp
    sf::Vector2f worldDrawSize(const sf::RenderWindow& window)
    {
        return PresentationLayout::worldSizeFrom(window.getView().getSize(),
                                                 sf::Vector2f(static_cast<float>(window.getSize().x),
                                                              static_cast<float>(window.getSize().y)));
    }
```

`src/GameRenderer.cpp:61-66` (unqualified: this file has `using namespace PresentationLayout;` at line 48):

```cpp
sf::Vector2f GameRenderer::worldSizeOf(const Game& game)
{
    return worldSizeFrom(game.gameView.getSize(),
                         sf::Vector2f(static_cast<float>(Constants::WINDOW_WIDTH),
                                      static_cast<float>(Constants::WINDOW_HEIGHT)));
}
```

The signature is byte-identical (`static` member, `const Game&`, declared at
`include/GameRenderer.hpp:268`, which was never opened to edit); the 53 call sites are untouched;
the two explanatory comment blocks (StatsDashboard 48-57, GameRenderer 50-60) are untouched —
they are the U3/U11 provenance record and R6's comment sweep re-authors them.

Delegation is real, not cosmetic — verbatim:

```
$ bash -c '! grep -n "view.x > 0" src/StatsDashboard.cpp && ! grep -n "size.x > 0" src/GameRenderer.cpp && echo "no guard body left in either caller"'
no guard body left in either caller
exit=0
```

Green re-run of the two step-1 probes:

```
$ bash -c 'grep -q "worldSizeFrom" include/PresentationLayout.hpp && echo "the shared guard exists"'
the shared guard exists
exit=0

$ bash -c 'grep -q "worldSizeFrom" src/StatsDashboard.cpp && grep -q "worldSizeFrom" src/GameRenderer.cpp && echo "both helpers delegate"'
both helpers delegate
exit=0

$ g++ -std=c++17 -I include -fsyntax-only /tmp/r3_probe.cpp
exit=0
```

## 5. Milestone 3 — the suite is the contract

```
$ cmake --build build -j2                      exit 0
$ ctest --test-dir build -E "Bench|Slow" --output-on-failure
100% tests passed, 0 tests failed out of 858
$ ctest --test-dir build -R "Layout:" --output-on-failure
100% tests passed, 0 tests failed out of 9
$ n=$(ctest --test-dir build -N | grep -c "Test *#"); test "$n" -ge 860
true (n=860)
```

858 = the 860 discovered minus the `[Bench]`/`[Slow]` tiers the gates exclude. The build log
carried zero `error`/`warning` lines (`grep -ciE 'error|warning' /tmp/b.log` = 0), so not even
the pre-existing `-Wdeprecated` notes were emitted. No test was edited, no floor lowered.

## 6. Milestone 4 — the record

```
$ wc -l src/*.cpp include/*.hpp | tail -1
  37014 total        (was 37005)
```

LINES-REMOVED: 4
NET-LINE-DELTA: +9

The measured split: header +13 (the 11-line block the manifest prescribes — 7 comment lines
plus the 4-line function — plus the 2 blank lines that keep it off both neighbours), StatsDashboard
−2, GameRenderer −2.
The manifest's `−10..−25` net-lines estimate is NOT reachable without deleting the two
historical comment blocks (StatsDashboard 48-57, GameRenderer 50-60), which belong to R6, the
comment sweep, and which this round deliberately left intact.

## 7. The two halted R3 caches — nothing to restore

Both preserved attempts have an EMPTY tracked list (no `work.patch`) and only harness
bookkeeping (`NIGHT_REPORT_R2.md` / `NIGHT_REPORT_R3.md`); the second says `NO SOURCE WORK`.
Both halts were PREFLIGHT on a dirty tree, not code attempts. I did NOT run the `git apply` /
`cp -a` / `rm -rf` RESTORE lines — they would re-dirty the tree and delete the harness's own
record. The operator may `rm -rf` both cache dirs after the round.

## Decisions recorded (no question was asked — this run is headless)

- The guard takes the fallback as a PARAMETER rather than a defaulted argument or a single
  shared constant, because the manifest's hard rule is that the two fallbacks stay DISTINCT
  (window size vs `Constants::WINDOW_WIDTH/HEIGHT`); unifying them changes behavior at the
  not-yet-created-view edge. A defaulted parameter would have hidden the second fallback's
  existence from the call site, which is the duplication this round is meant to erase.
- The header signature takes `const sf::Vector2f` by value, matching the file's existing
  `rectsOverlap` / `rectInside` style (the `rectsOverlap` / `rectInside` helpers at 505-524
  are the style the new guard matches: `inline`, Allman braces, 4-space indent, section-rule
  comments). `sf::Vector2f` is a trivial 8-byte value type, so by-value is not a cost.
- The guard is `inline` and header-only so the header stays standalone-compilable and
  headless-testable, which is the file's own contract at lines 1-3.

## Still red

Nothing. All five acceptance gates green, the added non-vacuity POSTCHECK green, the probe
green, the build green.

`git diff --numstat` for the three code files, the measured per-file split:

```
13      0       include/PresentationLayout.hpp
3       5       src/GameRenderer.cpp
3       5       src/StatsDashboard.cpp
```

So 19 added / 10 removed = +9, which is exactly `37014 - 37005`. Each `.cpp` is net −2
(5 guard lines removed, 3 delegation lines written), i.e. LINES-REMOVED: 4 across the two.

The tree is dirty in the three in-scope code files plus this report, plus the pre-existing
harness-owned dirt (`LEDGER.md`, `PHASE_LEDGER.md`, and `TASK.md`, which the driver writes
and which I only read). I made no commit.