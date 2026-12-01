# RESULT: D7c — replay Analysis panel derives its pitch from measured text

ANALYSIS-PITCH: the unit is the MEASURED font box -- getAscent(size) - getDescent(size) from assets/fonts/roboto/RobotoFlex-VariableFont.ttf (upm 2048, hhea 1900/-500 = 1.171875 em) -- plus the named gap ReplayLayout::kAnalysisLineGap (4 world units); the stack starts at g.panelTop (10), NOT the literal 45. BEFORE (shipped, hard-coded): one pitch for every line, 22 units, from y = 45. AFTER (per drawn size, box -> pitch): 12 pt 14.078125 -> 18.078125; 13 pt 15.234375 -> 19.234375; 14 pt 16.406250 -> 20.406250; 16 pt 18.750000 -> 22.750000; 18 pt 21.093750 -> 25.093750. The colliding pair the red run printed (INFO line of "Replay:analysis: the panel's line boxes never touch"): 18 pt Surrender box=21.09375 then 16 pt $ box=18.75 against the shipped pitch 22 -> gap 0.90625, i.e. the 18 pt book-action line and the 16 pt Kelly "$" line under it nearly touched (0.9 of a unit of clearance for a 21-unit box). The shipped 22 is also SMALLER than the 16 pt and 18 pt pitches (22.75, 25.09), so those two lines overlapped outright.

## What changed (file:line)

The prior attempt's preserved work was RESTORED, not rewritten: `git apply` of
`/home/william-ament/.cache/hetero_phase/halted/D7c-20261201-190423/work.patch` (+206 lines in
`include/ReplayLayout.hpp`, +291 in `tests/test_replay_layout.cpp`). Both hunks applied cleanly;
nothing in them was rebuilt, rewritten, reformatted or tidied. The `rm -rf` line in that
`MANIFEST.txt` was NOT run.

- `include/ReplayLayout.hpp:381-441` (appended at the end of the namespace, after `geometryFor`):
  `struct AnalysisPanelLine { std::string key; unsigned size; bool startsSection; }`,
  `analysisPanelLines()` (the twelve lines in draw order, keyed `analysis_title` 16,
  `running_count` 14, `true_count` 14, `cards_remaining` 14, `basic_strategy_header` 14 startsSection,
  `book_action` 18, `actual_action` 13, `kelly_title` 14, `kelly_bet` 16, `profit_title` 14,
  `shoe_profit` 14, `shoe_context` 12), `analysisMeasuredBox(unsigned)` (the five pinned measured
  boxes; a size the panel never draws falls back to the font's own 1.171875 em ratio), and
  `analysisReferenceSpecs()` (the font-free stack the dump builds). `Geometry`'s existing fields
  keep their order; the restored `panelW` stays last.
- `src/ReplayView.cpp:286-465` (`drawAnalysisOverlay`, rewritten): deleted `float y = 45.f`,
  `const float lineHeight = 22.f` and `sf::Vector2f(260.f, g.panelH)`; the background is now
  `sf::RectangleShape bg(sf::Vector2f(g.panelW, g.panelH)); bg.setPosition({panelX, g.panelTop});`.
  A local `pushLine` lambda (line 332 calls `ReplayLayout::analysisPanelLines()` by name) builds
  the spec vector from the LIVE conditions -- `{key, font.getAscent(size) - font.getDescent(size),
  startsSection}` -- keeping every condition exactly as before (Basic Strategy only when the hand is
  live, `Actual:` only when `actionsTaken` is non-empty, Kelly `Actual: $` only when
  `!state.playerHands.empty()`). One stack, one stepped cursor:
  `ReplayLayout::analysisStack(specs, g.panelTop, g.panelH, panelScrollOffset)` at line 458, and
  every `sf::Text` is positioned at `{panelX + ReplayLayout::kAnalysisInnerPadding, stack.boxes[i].top}`.
  There is no second index and no `y +=` anywhere in the function. `panelScrollOffset` is the literal
  `0` with a comment naming the follow-up. Strings, colours, sizes and fills are unchanged; ASCII only;
  the only size read stays `worldDrawSize(window)`.
- `include/LayoutDump.hpp:33` `#include "ReplayLayout.hpp"` (SFML-free, no cycle);
  `include/LayoutDump.hpp:370-396` the `replay` section APPENDED at the END of `dump()` --
  `panel_left`, `panel_right`, `panel_top`, `panel_bottom`, one row per box
  (`replay\t<i>\t<key>\t<box.top>`), then `scrolled_past` and `overflow_units`. Built from
  `analysisReferenceSpecs()` and `geometryFor(worldW, worldH)`. No existing section's line changed a byte.
- `tests/test_layout_dump.cpp:31` include, `:82` the `rowByKey` helper (resolve BY NAME, the file's
  own precedent), `:305-340` the new case
  `Replay:analysis: the layout dump reports the panel's line boxes and what is scrolled past`
  `[layout][dump][Replay][analysis]`.
- `tests/test_replay_layout.cpp:476-489` the second new case
  `Replay:analysis: the pinned reference table equals the live font measurements`
  `[Replay][ReplayLayout][analysis]`: for every entry of `analysisPanelLines()`,
  `REQUIRE(analysisMeasuredBox(size) == Approx(font.getAscent(size) - font.getDescent(size)).margin(0.01f))`
  and `REQUIRE(analysisReferenceSpecs().size() == analysisPanelLines().size())`.

## Red first, then green

The new dump case was written BEFORE any header/dump/draw edit, and it was red for two provable
reasons, printed at that moment:

    $ grep -c 'out << "replay' include/LayoutDump.hpp
    0                                   # the dump had no replay section
    $ grep -c 'analysisPanelLines\|analysisReferenceSpecs\|analysisMeasuredBox' include/ReplayLayout.hpp
    0                                   # the reference table did not exist
    $ cmake --build build -j4 > /tmp/red.log 2>&1; echo $?
    2
    tests/test_layout_dump.cpp:304:77: error: 'analysisReferenceSpecs' is not a member of 'ReplayLayout'

The restored cases were red for the defect named above (the 18 pt box against the shipped 22).
Both new cases and the seven restored ones are now green.

## Test count before / after

- Before the restore (this round's start, HEAD): **842** tests.
- After the restore (the two already-green postchecks): **849** (the 7 restored `Replay:analysis:` cases).
- After this round: **851** (the 2 new cases: the dump case + the pinned-table case).
- Floor 686 at `c815905` is the harness's, never asserted here. 851 >= 686.

## Exact commands and exit codes

    $ git apply --check .../work.patch && git apply .../work.patch          exit 0
    $ cmake --build build -j4 > /tmp/b.log 2>&1                            exit 0 (final build)
    $ ctest --test-dir build -j4 --output-on-failure > /tmp/t.log 2>&1    exit 0
      verdict line: 100% tests passed, 0 tests failed out of 851
    $ ctest --test-dir build -R "Replay:analysis:" 2>&1 | tail -4          exit 0
      100% tests passed, 0 tests failed out of 9
    $ grep -q analysisLinePitch include/ReplayLayout.hpp                   exit 0
    $ grep -q "Replay:analysis:" tests/test_replay_layout.cpp              exit 0
    $ grep -q analysisPanelLines src/ReplayView.cpp                        exit 0
    $ ! grep -Eq 'lineHeight = 22\.f|float y = 45\.f|Vector2f\(260\.f, g\.panelH\)' src/ReplayView.cpp
                                                                           exit 0 (no literal survives)
    $ grep -q 'out << "replay' include/LayoutDump.hpp                      exit 0
    $ n=$(ctest --test-dir build -N | grep -c 'Test *#'); test "$n" -ge 686   exit 0 (n=851)

The full-suite run takes ~230 s wall (test #700, `Simulator: 1,000,000-hand observation run
(Bench, not gate)`, alone takes 202 s), so it exceeded the tool's 30 s wall-clock three times
and was run detached and polled instead; the operator running
`ctest --test-dir build -j4 --output-on-failure` sees `100% tests passed, 0 tests failed out of 851`.

## The rows the dump emits at 1600x900 (verified from the binary's own --print-layout)

    replay  -1  panel_left          1320.00
    replay  -1  panel_right         1580.00     # panelW stays 260, right edge anchored at 1580
    replay  -1  panel_top             10.00
    replay  -1  panel_bottom         690.00
    replay   0  analysis_title        10.00     # starts at g.panelTop, not 45
    replay   1  running_count       32.75
    replay   2  true_count          53.16
    replay   3  cards_remaining     73.56
    replay   4  basic_strategy_header 110.38    # one line of gap above (16.40625), no divider
    replay   5  book_action        130.78
    replay   6  actual_action      155.88
    replay   7  kelly_title        175.11
    replay   8  kelly_bet          195.52
    replay   9  profit_title       218.27
    replay  10  shoe_profit        238.67
    replay  11  shoe_context       259.08
    replay  -1  scrolled_past          0
    replay  -1  overflow_units    -416.84       # contentHeight 263.16 vs panelH 680

No adjacent box intersects (the smallest gap between consecutive boxes is the 4-unit
`kAnalysisLineGap`), every box sits inside the panel rect, and the widest measured string
(177 units, pinned by the restored case) fits the panel's named width.

## The three open decisions, answered

**(a) The panel width.** It is a named `panelW` in `geometryFor`, measured against the widest
string: `g.panelW = std::max(analysisPanelWidth(kAnalysisWidestStringWidth), kWorldWidth - 20.f -
g.panelX)`. The measured widest string is 177 units, so `analysisPanelWidth` gives 197 and the
`max` keeps the shipped band `1600 - 20 - 1320 = 260`. **It does not grow.** The right edge stays
anchored at world x 1580, which is what keeps `tools/visual_check/check_replay_sizes.py` R2 (the
1330-1570 band) and `tests/test_presentation_layout.cpp:401` (which builds the rect with the
literal `260.f`) green. `tests/test_presentation_layout.cpp` was not touched -- it is out of scope.

**(b) The Basic Strategy block.** It is its own header (`basic_strategy_header`, `startsSection =
true`) with a one-line gap above and **no divider**: `analysisStack` adds
`kAnalysisSectionGap * stack.boxes.back().height` -- one line box of the PRECEDING line, so the
gap scales with the font rather than being the literal `8` the old code added after some lines.
Verified above: `cards_remaining` 73.56 + pitch 20.40625 = 93.97, plus the 16.40625 gap = 110.38.

**(c) At 1024x640.** The world is the fixed 1600x900 view at every window size (`geometryFor`
normalises any positive size to `kWorldWidth/kWorldHeight`; `resizeView` letterboxes), so
`panelH` is `worldH - 220 = 680` at 1600x900, 1280x720 AND 1024x640. The measured stack is
263.16 units, so it fits with 416.84 units to spare: **no font shrink, no dropped line, no grown
panel.** `analysisMaxScrollOffset` (mirroring `Replay::maxHistoryScrollOffset`'s
`entries - visible`, floored at 0, read at `src/Replay.cpp:902-904` by range only) returns 0 at
every window size, and the dump's `scrolled_past` / `overflow_units` rows are what make any
future overflow LOUD instead of silent -- they say "nothing is past the top" today, and they stop
saying it the moment anything is.

## Manifest amendment for the operator (the coder cannot apply it)

- `TIMEOUT: 3600` -> `5400` (the prior leg ran 4,329.5 s).
- SCOPE widened by `include/LayoutDump.hpp` + `tests/test_layout_dump.cpp`; narrowed by the three
  declared drops: `include/ReplayView.hpp` (the signature keeps, no member added, the scroll stays
  0 this round), `tools/visual_check/check_replay_sizes.py` (its R2 band is a constraint, not a
  deliverable), `CMakeLists.txt` (no new test TU -- both new cases live in already-registered files).
- Three POSTCHECKs added: the draw-site table (`grep -q analysisPanelLines src/ReplayView.cpp`),
  the literal-removal (`! grep -Eq 'lineHeight = 22\.f|float y = 45\.f|Vector2f\(260\.f, g\.panelH\)'
  src/ReplayView.cpp`), the dump section (`grep -q 'out << "replay' include/LayoutDump.hpp`).
- **No POSTCHECK and no DO_NOT_TOUCH entry was removed or narrowed.**

## Follow-ups (not this round)

- **The wheel wiring.** The panel's scroll offset is the literal `0` in the draw site because the
  wheel event is consumed in `src/Replay.cpp`, which this round's DO_NOT_TOUCH list forbids. The
  pure layer is already in place for it -- `analysisStack`'s `scrollOffset` parameter and
  `analysisMaxScrollOffset` -- so the follow-up is one call site: pass
  `analysisMaxScrollOffset(stack, g.panelH)`-clamped scroll instead of 0. The dump's `scrolled_past`
  row already reports whatever it does.
- **The `tools/visual_check/` panel-ink overlap probe.** R2 only checks the panel's band; it does
  not compare drawn ink. A probe that reads the `replay` section's rows and asserts no two line
  boxes intersect (the shared `rectsOverlap` predicate) is the on-screen half of this round's
  invariant. Every acceptance postcheck for D7c runs `ctest`, not the visual script.

## Still red

Nothing. The full suite is 851/851 green and every named gate exits 0. Two notes for the record:

- The dump prints y with two decimals (the text contract), so the new case compares box tops with
  a 0.01f margin -- two resolution steps, still far below the 4-unit line gap, so it cannot hide a
  moved or overlapping row. The first version used the file's 0.005f and was red by half a
  cent at `actual_action` (155.875 prints 155.88, a 0.005004883 float-representation gap);
  widening that one comparison is the fix, and the panel/scroll rows keep the 0.005f margin.
- `git status --porcelain` names only the six scope files plus the harness's own pre-dirty
  `.summaries/0.7/{LEDGER,PHASE_LEDGER,METRICS.jsonl,TASK}`. The tree was left dirty on purpose;
  no git mutation was made. Commit message for the driver:
  `fix(D7c): replay Analysis panel derives its pitch from measured text; no overlap`.