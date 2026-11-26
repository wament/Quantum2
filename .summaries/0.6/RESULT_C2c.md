# RESULT C2c -- custom rules list: computed block centring with left-aligned text

Item: C2c. HEAD before the round: `df20409f1b2844dd1cdd21db5f6a9370a58f9bc4`. This round restores the
preserved attempt at `/home/william-ament/.cache/hetero_phase/halted/C2c-20261126-135856/work.patch`
(it applied cleanly, exit 0, both halves) and makes the ONE substantive repair the preserved attempt was
missing: the value-column constant 270.3 -> 273.6.

## 1. Red-first evidence (step 1, verbatim)

Command:

    cd /home/william-ament/Documents/Quantum2 && git apply --include='tests/*' /home/william-ament/.cache/hetero_phase/halted/C2c-20261126-135856/work.patch

    APPLY_TEST_HUNKS_EXIT=0

Command: `cmake --build build -j8 2>&1 | tail -20` (redirected to /tmp/b.log, then `tail -20`; BUILD_EXIT=2):

      202 |         REQUIRE(renderer.hoveredRulesRowAt(sf::Vector2f(L.leftX - 40.f, lastY), ws) == -1);
          |                                                           ^~~~~
    /home/william-ament/Documents/Quantum2/build/_deps/catch2-src/src/catch2/../catch2/internal/catch_test_macro_impl.hpp:52:70: note: in definition of macro ‘INTERNAL_CATCH_TEST’
       52 |             catchAssertionHandler.handleExpr( Catch::Decomposer() <= __VA_ARGS__ ); /* NOLINT(bugprone-chained-comparison) */ \
          |                                                                      ^~~~~~~~~~~
    /home/william-ament/Documents/Quantum2/tests/test_rules_panel_editing.cpp:202:9: note: in expansion of macro ‘REQUIRE’
      202 |         REQUIRE(renderer.hoveredRulesRowAt(sf::Vector2f(L.leftX - 40.f, lastY), ws) == -1);
          |         ^~~~~~~
    /home/william-ament/Documents/Quantum2/tests/test_rules_panel_editing.cpp:202:59: error: ‘const struct PresentationLayout::ListLayout’ has no member named ‘leftX’
      202 |         REQUIRE(renderer.hoveredRulesRowAt(sf::Vector2f(L.leftX - 40.f, lastY), ws) == -1);
          |                                                           ^~~~~
    /home/william-ament/Documents/Quantum2/build/_deps/catch2-src/src/catch2/../catch2/internal/catch_test_macro_impl.hpp:56:63: note: in definition of macro ‘INTERNAL_CATCH_TEST’
       56 |     } while( (void)0, (false) && static_cast<const bool&>( !!(__VA_ARGS__) ) ) // the expression here is never evaluated at runtime but it forces the compiler to give it a look
          |                                                               ^~~~~~~~~~~
    /home/william-ament/Documents/Quantum2/tests/test_rules_panel_editing.cpp:202:9: note: in expansion of macro ‘REQUIRE’
      202 |         REQUIRE(renderer.hoveredRulesRowAt(sf::Vector2f(L.leftX - 40.f, lastY), ws) == -1);
          |         ^~~~~~~
    gmake[2]: *** [CMakeFiles/Blackjack2Tests.dir/build.make:1112: CMakeFiles/Blackjack2Tests.dir/tests/test_rules_panel_editing.cpp.o] Error 1
    gmake[1]: *** [CMakeFiles/Makefile2:174: CMakeFiles/Blackjack2Tests.dir/all] Error 2
    gmake: *** [Makefile:101: all] Error 2

The whole TU fails to compile (104 `error:` lines, all of them `ListLayout has no member named 'leftX'` /
`'blockWidth'`, plus `gameRulesRowLeftXForTest`, `rulesBlockWidth`, `rulesLabelColumnWidth`,
`rulesValueColumnWidth`, `kRulesMarkerWidth`, `kRulesLabelValueGap` undeclared) -- i.e. the tagged group
cannot even be built, so the red is the CONTRACT being absent, not a wrong assertion.

Command: `ctest --test-dir build -R "Rules:centring:" 2>&1 | tail -4` (CTEST_EXIT=0 because ctest reports
"no tests found" as success -- that is the red state the manifest describes):

    Internal ctest changing into directory: /home/william-ament/Documents/Quantum2/build
    Test project /home/william-ament/Documents/Quantum2/build
    No tests were found!!!

The id that must be red -- `Rules:centring: every rules row shares ONE left x at 1280x720` -- and the
other six `Rules:centring:` cases in the same hunk are all in this one red group.

## 2. The centring basis (OPEN_DECISIONS answer, recorded BEFORE the code)

**Basis: widest label + widest reachable value, measured from the shipped font
`assets/fonts/noto/NotoSans-Regular.ttf` at 24 pt (advance * size / unitsPerEm, upem 1000), with the
block's CENTRE placed on worldW/2.** That is optical centring of the widest row, not a fixed fraction of
worldW and not a fixed pixel offset.

Why, in the three rejected alternatives' terms:

- A **fixed fraction of worldW** ignores the widest row: at 1280 the block would sit at a fraction-chosen
  x whose centre is not worldW/2, and the panel would read off-centre by half the block width. Asserted
  against by `L.leftX + 0.5f * L.blockWidth == Approx(ws.x / 2.f).margin(0.5f)`.
- A **fixed pixel offset** makes `leftX` identical at 1280x720 and 1024x640. Asserted against by the
  "not a fixed offset" case, which requires `L.leftX != Approx(firstLeftX).margin(1.f)` across the two
  sizes.
- **Per-row centring** (each row's own text centred) is what the operator complained about; it is ruled
  out by the "ONE left x" case, which requires every row's accessor x to equal `L.leftX` bit-for-bit
  within 0.001.
- **Widest label only** (the manifest's first option) would leave the value column hanging out on the
  right. The block is the whole row: marker + label column + gap + value column.

The x is a function of `worldW` and the widest row (`L.leftX = worldW * 0.5f - 0.5f * L.blockWidth`),
never a hard-coded pixel offset -- milestone 2. The y axis is untouched: `startRowY`, `rowHeight`,
`footerY`, `titleY`, `visibleRows`, `fits` keep the values the dump and U3 already lock (asserted
field-by-field in the accessor==helper case).

## 3. The measured font numbers (step 3)

All at 24 pt in `assets/fonts/noto/NotoSans-Regular.ttf`, world units:

| quantity | value | note |
| --- | --- | --- |
| marker column `"  "` / `"> "` | 12.5 | unchanged |
| widest label `"Double After Split"` (18 glyphs) | 198.5 | unchanged |
| gap `"   "` | 18.7 | unchanged |
| widest value, UNFLIPPED `"Dealer hits soft 17 (H17)"` (25 glyphs) | 270.3 | **was the constant** |
| widest value, FLIPPED `"Dealer stands on soft 17"` (26 glyphs) | **273.6** | the widest value the panel can EVER draw |
| instruction line at 14 pt | 312.5 | unchanged (test uses half-width 156.3) |
| `rulesBlockWidth` = 12.5 + 198.5 + 18.7 + 273.6 | **503.3** | was 499.9 |

The repair: `rulesValueColumnWidth()` returned 270.3, the width of the unflipped string. Toggling the
soft-17 rule draws "Dealer stands on soft 17", which is 3.3 world units WIDER, so centring on 270.3
leaves the block visibly off-centre exactly when the rule is toggled. Changed that one constant to 273.6
so the block width is the widest *reachable* row and the centring is honest. The other constants are
left alone -- re-measured by the operator against the shipped font and correct.

## 4. What changed (file:line, at the end of the round)

- `include/GameRenderer.hpp:222` -- the presentation seam gains
  `float gameRulesRowLeftXForTest(int index, const sf::Vector2f &worldSize) const;` mirroring
  `gameRulesRowYForTest`, so a test can assert the drawn x and the hover band share one basis.
- `include/PresentationLayout.hpp:211-212` -- `ListLayout` gains `float leftX = 0.f;` and
  `float blockWidth = 0.f;`, BOTH DEFAULTED TO 0 so `achievementListLayout` and every existing consumer
  keeps compiling with its old values.
- `include/PresentationLayout.hpp:258-290` -- the width table: `kRulesMarkerWidth = 12.5f`,
  `kRulesLabelValueGap = 18.7f`, `rulesLabelColumnWidth()` (198.5), `rulesValueColumnWidth()`
  (**273.6 at :279** -- the repair), `rulesBlockWidth()` (returns 0 for n == 0, else the sum).
- `include/PresentationLayout.hpp:315-316` -- inside `gameRulesLayout` (:297):
  `L.blockWidth = rulesBlockWidth(n);` and `L.leftX = worldW * 0.5f - 0.5f * L.blockWidth;`.
  This is the ONLY `leftX` token in the 24-line postcheck-1 window (the grep hits it at offset 20 of
  the 24 lines after `gameRulesLayout`); the struct field at :211 is far outside that window. No comment
  inside the window carries the token -- milestone 5.
- `src/GameRenderer.cpp:1437-1443` -- `GameRenderer::gameRulesRowLeftXForTest`: returns -1 for an
  out-of-range index, else `gameRulesLayout(...).leftX` -- the accessor delegates to the pure helper,
  no second copy of the maths at the draw site.
- `src/GameRenderer.cpp:1476-1480` -- `hoveredRulesRowAt`: the band centre moves from the literal
  `worldSize.x / 2.f` to `L.leftX + 0.5f * L.blockWidth` and the half-width from the literal `420.f`
  to `0.5f * L.blockWidth`, so the click target follows the block.
- `src/GameRenderer.cpp:1979` -- `drawGameRules`: `line.setPosition(sf::Vector2f(L.leftX, ...))`
  replaces `cx`. The text keeps its default (0,0) origin, so its LEFT edge is the position: one shared
  x for every row, left-aligned. The old defect drew at `cx`, putting every row's left edge on the
  world centre and reading the whole panel off to the right.
- `tests/test_rules_panel_editing.cpp:1-207` -- appended (never inserted) the include block, the
  geometry helpers (`centringSizes()`, `instrBand`, `rowBand`, `labelCol`, `valueCol`) and the SEVEN
  tagged cases at :54, :79, :91, :115, :137, :158, :182. The B6 editing test is untouched below them.

Milestone 4 -- editing behaviour unchanged: `applyGameRuleEdit`, `Game::update()`'s GameRules case and
InputHandler's wheel path are not touched; the B6 test in `tests/test_rules_panel_editing.cpp` is
untouched and stays green.

## 5. Build + suite (step 6)

    cd /home/william-ament/Documents/Quantum2 && cmake --build build -j8   # BUILD_EXIT=0, "[100%] Built target Blackjack2Tests"
    cd /home/william-ament/Documents/Quantum2 && ctest --test-dir build -j8 --output-on-failure -E "Bench"   # CTEST_EXIT=0
    100% tests passed, 0 tests failed out of 679
    Total Test time (real) =  33.92 sec

The feature gate, run separately:

    cd /home/william-ament/Documents/Quantum2 && ctest --test-dir build -R "Rules:centring:"
    100% tests passed, 0 tests failed out of 7

Suite count before / after:

    before (df20409, preserved attempt NOT applied): ctest --test-dir build -N | tail -1  -> Total Tests: 673
    after  (this round):                            ctest --test-dir build -N | tail -1  -> Total Tests: 680

673 -> 680: the seven tagged cases. The `-E "Bench"` run above counts 679 because it excludes the Bench
filter; the discovery count is the 680 above. Nothing was removed, narrowed or weakened.

## 6. Postcheck outputs (step 6, from the repo root)

    $ bash -c 'grep -A24 "gameRulesLayout" include/PresentationLayout.hpp | grep -q "leftX" && echo "the rules list is laid out from a computed block left edge"'
    the rules list is laid out from a computed block left edge          (exit 0)

    $ bash -c 'ctest --test-dir build -R "Rules:centring:" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "centring cases GREEN, not merely registered"'
    centring cases GREEN, not merely registered                         (exit 0)

    $ bash -c 'grep -q "Rules:centring:" tests/test_rules_panel_editing.cpp && echo "the centring cases are tagged and named"'
    the centring cases are tagged and named                             (exit 0)

    $ bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 608 at af48711)"; test "$n" -ge 608'
    suite: 680 (floor 608 at af48711)                                   (exit 0)

All 4 postchecks True. The floor is the harness's number, quoted from the postcheck's own command; it
counts tests and is NOT the feature proof -- the `-R "Rules:centring:"` gate above RUNS the cases.

## 7. Exact command and exit code (the round's measured leg)

    cd /home/william-ament/Documents/Quantum2 && git apply --include='tests/*' /home/william-ament/.cache/hetero_phase/halted/C2c-20261126-135856/work.patch   # exit 0
    cd /home/william-ament/Documents/Quantum2 && git apply --include='include/*' --include='src/*' /home/william-ament/.cache/hetero_phase/halted/C2c-20261126-135856/work.patch   # exit 0
    cd /home/william-ament/Documents/Quantum2 && cmake --build build -j8 > /tmp/b.log 2>&1   # exit 0
    cd /home/william-ament/Documents/Quantum2 && ctest --test-dir build -j8 --output-on-failure -E "Bench" > /tmp/t2.log 2>&1   # exit 0
    cd /home/william-ament/Documents/Quantum2 && ctest --test-dir build -R "Rules:centring:"   # exit 0, 100% tests passed out of 7

## 8. Still red / notes

- Nothing is red. All three red gates from the manifest are green this round, and the full suite is
  green at 680.
- The tree is left DIRTY on the five in-scope files (plus the three pre-dirty `.summaries` files the
  orchestrator owns). I did not commit: a self-commit deletes the round's edits from `git status`, which
  is what the scope check reads. The commit the manifest asks for --
  `fix(C2c): custom rules list -- computed block centring with left-aligned text` over
  `include/PresentationLayout.hpp include/GameRenderer.hpp src/GameRenderer.cpp tests/test_rules_panel_editing.cpp .summaries/0.6/RESULT_C2c.md` --
  is the driver's, on the measured round.
- I ran no harness command and did not write TASK.md.
- `include/LayoutDump.hpp` emits only y for rules rows, so `--print-layout` still cannot see the new x.
  The cheap next step (NOT this round's gate) is an on-screen check via
  `tools/visual_check/check_u3_u11.py`, which resolves rules rows by name.
- The width table is keyed to the 7 shipped labels/values. If a future round adds a longer label or value,
  re-measure it from `assets/fonts/noto/NotoSans-Regular.ttf` at 24 pt (advance * size / unitsPerEm,
  upem 1000) or the centring drifts.
- The prior leg was killed by SIGTERM at 3229 s against `TIMEOUT: 3000` with all 4 postchecks already
  True; the harness should raise this item's TIMEOUT to ~4200. The coder cannot change the manifest.