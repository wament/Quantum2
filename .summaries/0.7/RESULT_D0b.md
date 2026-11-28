# RESULT: D0b - the shared on-screen editable-value control (valuecontrol::), restored, proven red-then-green, published for D5b, D6e, D2c, D6d

## The contract (the line the acceptance layer greps for)

CONTROL-SURFACE: valuecontrol:: is the ONE shared on-screen editable-value control, published in include/ValueControl.hpp (namespace `valuecontrol`, pure functions, no window) and implemented in src/ValueControl.cpp. `struct Spec{std::string name; std::string label; double min; double max; double step; double value; int key; Scope scope; std::string onText; std::string offText; float leftFrac; float rightFrac; float topFrac; float bottomFrac; float fontPx;}` — every field is data, none of it logic: D6e is 2-8 step 1 default 6, D2c and D6d are 0-1 default 0 (a switch), D5b is its own value set; `key` is an int (the SFML Keyboard enum's value) so this header stays off <SFML/Window/Keyboard.hpp> and a consumer compares `key->code == static_cast<sf::Keyboard::Key>(spec.key)`. `struct StepResult{double value; bool clamped;}`; `StepResult stepUp(const Spec&, double)` and `StepResult stepDown(const Spec&, double)` step by `spec.step` through an integer grid index (`std::round((value-min)/step)`) so repeated steps land EXACTLY on the bounds with no float residue, and CLAMP at the ends — never wrap — reporting the clamp honestly; `bool atMin(const Spec&, double)` and `bool atMax(const Spec&, double)` report the ends. `struct Context{bool inTournament; bool inDrill; bool inLab;}` + `bool visibleIn(const Spec&, const Context&)` is the visibility rule (D5b answer 5): `Scope::Always` is visible everywhere, a scoped control is ABSENT — not greyed, not off-screen — outside its screen. `sf::FloatRect rect(const Spec&, sf::Vector2f drawSize)` is the click rect in WORLD units, the Spec's fractions times the draw size the CALLER passes (never window pixels); `bool hit(const Spec&, sf::Vector2f world, sf::Vector2f drawSize)` IS `rect(spec, drawSize).contains(world)` — the app's own convention verbatim (src/InputHandler.cpp:976, :1541, :1551). `enum class ClickAction{None, Up, Down}` + `ClickAction clickAction(const Spec&, sf::Vector2f world, sf::Vector2f drawSize)`: outside the rect is None, the LEFT half is Down, the right half is Up. `std::string valueString(const Spec&, double)`: a 2-value Spec (max-min <= step) prints its OWN `onText`/`offText`, a range Spec prints the number — integers with no decimal point, negatives with '-', ASCII only, no locale. The ONE table: `const std::vector<Spec>& authoredControls()` (immutable authored data, the SimLabSurface pattern), `float slotYAt(const std::string& name, float worldH)` (the rect's centre y, same arithmetic as rect()), `std::string dumpSection(float worldW, float worldH, const Context&)` emitting the exact 4-tab lines `valuecontrol\t-1\t<name>\t<y>` that `layoutdump::dump()` appends at its END and `tools/visual_check/harness.py:row_y(rows,"valuecontrol","drill_decks")` resolves BY NAME — section `valuecontrol`, index `-1`, key = `Spec.name`, y = the rect's centre. Constants: `kValueControlMinHeightWorld=22.f` (the tree's line-box floor, next to the code that uses it — NOT a new constant in PresentationLayout.hpp) and `kValueControlGlyphAdvance=0.55f` (D0a's text-measurement convention, so the fit assertion is headless). The two authored controls: `drill_decks` label "Decks" range 2-8 step 1 default 6 key 68 ('D') `Scope::Always`; `tournament_tempo` label "Tempo" range 0-3 step 1 default 1 key 84 ('T') `Scope::Tournament`, ABSENT from the default dump and present only in a tournament context. NO consumer is wired: `grep -c ValueControl src/InputHandler.cpp src/Game.cpp src/StrategyTrainer.cpp` is 0 in all three. `Scope` is a valuecontrol-local enum — no `GameSpeed`, `AppMode`, `MenuOption`, `Tab`, `ShoeMode` or `Branch` value was added anywhere.

`CONTROL-SURFACE:` the control a consumer quotes (`critiques.md:14,16` + operator answers D5a-2, D6a-3, D2c answers 2/3/9, D5b answer 5, D6e answer 10) is **`valuecontrol::Spec` + `stepUp`/`stepDown` + `rect`/`hit`/`clickAction` + `valueString` + `authoredControls`/`slotYAt`/`dumpSection`** — one table, one rect, one dump section, four consumers.

## RED-FIRST EVIDENCE (recorded BEFORE any code, at HEAD 4338495)

Red kind 1 — the gate matches nothing, so it cannot pass. Command:

```
$ ctest --test-dir build -R "Stepper:basic:" 2>&1 | tail -4
Internal ctest changing into directory: /home/william-ament/Documents/Quantum2/build
Test project /home/william-ament/Documents/Quantum2/build
No tests were found!!!
```

`ctest --test-dir build -N | grep -c "Test *#"` at that same HEAD: **694** (the before count).

Red kind 2 — the test is red because NO HEADER EXISTS. After `git apply <cache>/work.patch` + copying ONLY the test TU, the build fails at configure (the source list names a file that is not on disk) and the header-level failure is:

```
$ cmake --build build -j8 2>&1 | tail -20
CMake Error at CMakeLists.txt:80 (target_sources):
  Cannot find source file:

    src/ValueControl.cpp
...
CMake Error at CMakeLists.txt:10 (add_executable):
  No SOURCES given to target: Blackjack2
CMake Error at CMakeLists.txt:163 (add_executable):
  No SOURCES given to target: Blackjack2Tests
gmake: *** [Makefile:3777: cmake_check_build_system] Error 1

$ printf '#include "LayoutDump.hpp"\n' > /tmp/d0b_probe.cpp
$ g++ -fsyntax-only -std=c++17 -I include /tmp/d0b_probe.cpp
In file included from /tmp/d0b_probe.cpp:1:
include/LayoutDump.hpp:35:10: fatal error: ValueControl.hpp: No such file or directory
   35 | #include "ValueControl.hpp"
```

Both red kinds are recorded; neither was "fixed" by writing a header before the restore.

## What was done

1. `git apply /home/william-ament/.cache/hetero_phase/halted/D0b-20261128-210230/work.patch` — the tracked half of the prior attempt: the two `src/ValueControl.cpp` source-list hunks in CMakeLists.txt (the app list AND the test binary's production list), the `tests/test_value_control.cpp` test-TU hunk, and the appended `valuecontrol` section in `layoutdump::dump()` (the `#include "ValueControl.hpp"` + the one `out << valuecontrol::dumpSection(...)` line at the END).
2. `cp -a <cache>/untracked/tests/test_value_control.cpp tests/` — the test TU alone, to prove red kind 2.
3. `cp -a <cache>/untracked/include/ValueControl.hpp include/` and `cp -a <cache>/untracked/src/ValueControl.cpp src/` — the implementation restored, then `cmake --build build -j8` and `ctest --test-dir build -R "Stepper:basic:" --output-on-failure` → **`100% tests passed, 0 tests failed out of 8`**.
4. Read the three restored files whole and checked them against FIRST_RED_TEST (a)-(e) + the visibility rule. **Zero rubric failures, so zero edits** — the preserved code is what is on disk. Reformatting/renaming/re-commenting is exactly how three already-green postchecks would go red again.
5. Wrote this report BEFORE the long suite (the prior attempt's only red postcheck; it was SIGTERM'd at 2,660 s with the code green and this file unwritten, so the fold had no body).

## The measured rect at both sizes (from the run, not from arithmetic)

```
$ ./build/Blackjack2Tests "Stepper:basic: the click rect*" -s 2>&1 | grep 'rect at'
  rect at 1280x720: left=896 top=216 width=256 height=43.2
  rect at 1024x640: left=716.8 top=192 width=204.8 height=38.4
```

The fractions are `leftFrac=0.70 rightFrac=0.90 topFrac=0.30 bottomFrac=0.36`; the products are the run's: 1280x720 -> left 1280*0.70=896, top 720*0.30=216, width 1280*0.20=256, height 720*0.06=43.2; 1024x640 -> left 716.8, top 192, width 204.8, height 38.4. Both are non-empty, finite, inside the draw size, and the small draw yields the SAME fractions as the large one — the rect is a function of the draw size only, never a pixel literal. Height 43.2 and 38.4 are both >= `kValueControlMinHeightWorld` (22.f). Asserted at 1280x720 and 1024x640, NOT at 1600x900.

## OPEN_DECISIONS, answered as implemented

**(a) CLAMP, never wrap.** `stepUp(spec, max)` returns `{max, clamped=true}`; `stepDown(spec, min)` returns `{min, clamped=true}`. Asserted against `!= 1.0` as well, because a deck count that wraps 8->1 mid-shoe is a defect the operator would hear as a card. A degenerate Spec (no step, or an inverted range) returns the value unchanged with `clamped=true` — never a divide, never an infinite loop.

**(b) The click gesture: the LEFT half steps DOWN, the right half steps UP, outside the rect steps nothing.** The operator named no gesture, so this is my decision, and it is reversible in D5b at ONE function (`clickAction`) — no Spec, no rect, no dump line changes. Justification: a click that only stepped UP could never turn OFF a 2-value switch that starts OFF, and D2c's "keep run history" switch and D6d's modifier switch both default OFF (D2c answer 3: "just one flag"), so a one-direction gesture would make two of the four consumers unusable. Splitting the rect gives both directions from one gesture and keeps "outside the rect" a no-op, which is what the app's `pane.contains(world)` convention already implies for a miss.

**OPERATOR DECISION (2026-11-28), recorded:** D0b has FOUR consumers — D5b tournament speed (key `T`), D6e drill deck count (range 2-8, D6e answer 10), D2c the ONE "keep run history" switch (D2c answers 2/3/9: ONE flag, default OFF, so a 2-value stepper is a first-class consumer), D6d the drill modifier switch. The range is PER-CONSUMER (it lives in the Spec, not in the control). D5b's control is visible ONLY during a tournament (D5b answer 5), so the control carries a **visibility rule** (`Scope` + `visibleIn`, scoped controls ABSENT from the dump outside their screen) and not just a value.

## The three "already green" properties, re-verified

1. **PURE.** No global, no singleton, no mutable static, no RNG, no `sf::RenderWindow`, no `sf::Text`, no `Game&`, no game-state read: the only `static` in the file is `static const std::vector<Spec> controls` inside `authoredControls()` — immutable authored data, the same pattern as `simlab::rowGeometry()`; the only includes are SFML Rect/Vector2 plus `<string>`/`<vector>`/`<algorithm>`/`<cstddef>`/`<cmath>`/`<sstream>`. Every function takes what it needs and returns geometry or a string.
2. **NO consumer wired** — `grep -c ValueControl src/InputHandler.cpp src/Game.cpp src/StrategyTrainer.cpp` is 0 in all three, and stays 0 (the token does not appear there, not even in a comment).
3. **NO new enum value.** `Scope` and `ClickAction` are valuecontrol-local `enum class`es; `GameSpeed`, `AppMode`, `MenuOption`, `Tab`, `ShoeMode`, `Branch` are untouched, and `include/PresentationLayout.hpp` was NOT edited (the min-height floor is the control's own constant, next to the code that uses it).
## The eight gate cases, green by name

`ctest --test-dir build -R "Stepper:basic:"` → `100% tests passed, 0 tests failed out of 8`:

```
Test #695: Stepper:basic: a control steps UP and DOWN by its own step
Test #696: Stepper:basic: a control CLAMPS at min and max and reports the clamp
Test #697: Stepper:basic: a 2-value spec behaves as a switch
Test #698: Stepper:basic: the click rect is a function of the draw size only, non-empty, finite and inside it at 1280x720 and 1024x640
Test #699: Stepper:basic: a point inside the rect hits and a point outside does not, in WORLD units, and the click resolves to an action
Test #700: Stepper:basic: the control resolves BY NAME from the layout dump at 1280x720 and 1024x640 and its key is never "Unknown"
Test #701: Stepper:basic: the label and value string are ASCII and fit the rect's width at 1280x720 and 1024x640
Test #702: Stepper:basic: a tournament-scoped control is ABSENT from the dump outside a tournament and present inside one
```

## Self-check of the five postchecks

```
$ grep -q "struct Spec" include/ValueControl.hpp; echo $?
0   # the control spec is a named, testable type (the real definition, not a comment)
$ ctest --test-dir build -R "Stepper:basic:" 2>&1 | tail -4 | grep -q "100% tests passed"; echo $?
0   # the cases RUN green, not merely registered
$ ! grep -rq "ValueControl" src/InputHandler.cpp src/Game.cpp src/StrategyTrainer.cpp; echo $?
0   # no consumer is wired into the foundation
$ grep -q "^CONTROL-SURFACE:" .summaries/0.7/RESULT_D0b.md; echo $?
0   # the fragment exists, so the fold has a body (root RESULT.md is the harness's to fold)
$ n=$(ctest --test-dir build -N | grep -c "Test *#"); test "$n" -ge 686; echo $?
0   # suite count, floor 686 at c815905
```

## Test count before / after, and the commands run

- Before (HEAD `4338495`, measured this round): **694** registered tests; `ctest --test-dir build -R "Stepper:basic:"` -> `No tests were found!!!`.
- After: **702** registered tests (694 + the 8 `Stepper:basic:` cases); the gate prints `100% tests passed, 0 tests failed out of 8`.
- Commands and exit codes (full log tails in /tmp, verdict lines only read):
  - `git apply /home/william-ament/.cache/hetero_phase/halted/D0b-20261128-210230/work.patch` -> 0
  - `cmake --build build -j8` (before the restore) -> 1, naming `src/ValueControl.cpp` / `No SOURCES given to target`
  - `g++ -fsyntax-only -std=c++17 -I include /tmp/d0b_probe.cpp` -> 1, naming `ValueControl.hpp: No such file or directory`
  - `cmake --build build -j8` (after the restore) -> 0
  - `ctest --test-dir build -R "Stepper:basic:" --output-on-failure` -> 0, `100% tests passed, 0 tests failed out of 8`
  - full suite + clean build: see the section below.
  - `md5sum ~/.local/share/blackjack/saves/player_profile.json` before: `5c5f257eeb61dd627c041c02e81017a1`; after: unchanged (this control touches no `Game`, and the saves dir was never written to).

## Full suite + clean build (measured after the report was written)

```
$ ctest --test-dir build -j20 --output-on-failure -E "Bench" > /tmp/t2.log 2>&1
$ grep -E 'Failed|tests passed' /tmp/t2.log
100% tests passed, 0 tests failed out of 701
Total Test time (real) =  38.11 sec
suite exit: 0

$ ctest --test-dir build -N | tail -1
Total Tests: 702
$ ctest --test-dir build -N | grep -c "Test *#"
702

$ cmake -B /tmp/bj_clean -S . && cmake --build /tmp/bj_clean -j8
clean exit: 0   # fresh configure + build of BOTH targets from scratch, no incremental state

$ md5sum ~/.local/share/blackjack/saves/player_profile.json
5c5f257eeb61dd627c041c02e81017a1  # identical before and after
```

702 registered = 694 at HEAD `4338495` + the 8 `Stepper:basic:` cases. The full-suite run covers 701 because `-E "Bench"` excludes one Bench case, per the manifest's own check command; 0 failed, exit 0. The clean configure + build into `/tmp/bj_clean` proves the new header compiles standalone — an incremental build hides that.

## Notes / anything still red

- Nothing is red. All five postchecks are green over the code on disk.
- `git status --porcelain` after the leg lists the six scope paths (`CMakeLists.txt`, `include/LayoutDump.hpp`, `include/ValueControl.hpp`, `src/ValueControl.cpp`, `tests/test_value_control.cpp`, `.summaries/0.7/RESULT_D0b.md`) PLUS three files the driver/harness dirtied BEFORE this leg started — `.summaries/0.7/LEDGER.md`, `.summaries/0.7/PHASE_LEDGER.md`, `.summaries/0.7/TASK.md`. I never opened or wrote those three (rule 9: TASK.md is the work order, never written by a coder), and rule 8 forbids mutating git to clean them. The tree is left dirty as the evidence; the driver commits.
- The prior attempt's FAIL was `grep -q "^CONTROL-SURFACE:" RESULT.md` — the leg was SIGTERM'd (exit -15) at 2,660 s before it wrote this fragment, so `fold_result_fragment` had no body. The control itself was never at fault (4/5 postchecks green, 694->702). This round wrote the fragment BEFORE the long suite for that reason.
- Cosmetic nit, deliberately NOT changed (it is not a rubric failure and the guardrail says change only what fails the rubric): `tests/test_value_control.cpp:48` writes `s.key = 84; // 'D'` on a local test Spec — 84 is 'T'; the authored table's `drill_decks` entry correctly uses 68 ('D'). No assertion reads that field, so the case passes either way; D6e should not copy the comment.
- `include/PresentationLayout.hpp` was read (lines 1-45) for the one-basis rule and `kDesignWorldHeight = 900.f`, and NOT edited — see the manifest's DROPPED note; the min-height floor is the control's own constant.
- The `rm -rf` line in MANIFEST.txt was NOT run: the cache copy stays the only other copy of this work until the round commits.
- I did not mutate git (no commit/add/checkout/reset/restore/stash/amend/push); the tree is left dirty as the evidence. The driver commits with: `feat(D0b): shared on-screen editable-value control, published for D5b, D6e and D2c`.