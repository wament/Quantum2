# RESULT: B5a — rename the trainer's menu row to "Practice Tool" (one string) and add the Counting | Basic Strategy chooser as a state inside the tool's machine

## 0. The tree, measured before any code

Measured at the start of this round, not copied from the plan:

| measurement | value |
| --- | --- |
| `git rev-parse --short HEAD` | `37633b4` |
| `ctest --test-dir build -N \| tail -1` | `Total Tests: 546` (the block's floor is 508 — the real number is used as the starting count) |
| `grep -rn "Practice Basic Strategy" src include tools tests` | **1 hit**: `src/GameRenderer.cpp:1668: label = "Practice Basic Strategy";` |
| `grep -rn "Practice Tool" src include tools tests` | **0 hits** |
| `sed -n '/enum class AppMode/,/};/p' include/Game.hpp \| grep -cE '^ +[A-Z][A-Za-z]+,?$'` | **15** enumerators |
| `./build/Blackjack2 --print-layout=1600x900 \| sed -n '6p'` | `main\t5\tStrategyTrainer\t420.00` |
| `md5sum ~/.local/share/blackjack/saves/player_profile.json` | `ac722a6ae5db5ebbde28fac94239fb09` |

## 1. Scope changes (the planner's, recorded here as required)

- **Added `src/InputHandler.cpp`** — the menu row's activation (`case MenuOption::StrategyTrainer:` in
  `activateMainMenuOption()`) calls `game.startTrainerSession()` **immediately**, which is exactly the call the
  chooser must sit in front of. The idea's "the chooser must not start a session" is unimplementable without this
  file. `InputHandler` is a `friend of Game` and `src/InputHandler.cpp` already includes `StrategyTrainer.hpp`,
  so the null-guard + `openChooser()` were written there with **zero** changes to `include/Game.hpp` / `src/Game.cpp`
  (both in `## Do NOT touch`).
- **Added `include/PracticeChooser.hpp`** — the idea's sketch names a **pure** chooser module for the same reason
  `ModeStatsLabels.hpp` / `HistoryBrowser.hpp` / `LayoutDump.hpp` exist. Made **header-only inline** so
  `CMakeLists.txt` gains only the test TU, not a new source. No SFML type, no `Game&` in it.
- **Kept `tools/visual_check/` as a directory entry — proven no-op.** `grep -rn -i "practice\|trainer\|basic strategy"
  tools/visual_check --include=*.py --include=*.md` returns, in full:
  ```
  tools/visual_check/check_daily_summary.py:287:            {"dateKey": TODAY, "net": 140, "isContinuation": False, "practice": False},
  tools/visual_check/check_daily_summary.py:288:            {"dateKey": YESTERDAY, "net": -60, "isContinuation": False, "practice": True},
  ```
  Those two lines are a **profile fixture's `"practice"` boolean key** (the Daily's past-runs list), not a comment
  naming the renamed row — read at `check_daily_summary.py:283-292`, they sit inside `dailyHistory`. No comment in
  `tools/visual_check/` names the trainer row; the only row-label comments in the tree are in
  `retired/README.md` / `retired/check_menu.py` and name Achievements / Tournament / Play Game. **Milestone 5 is a
  no-op: nothing changed there, and no literal `tools/visual_check/README.md` was declared.** No coordinate was taken
  from a comment — the row's position comes from `--print-layout`.
- **Dropped nothing.** Every other declared file was written by this round.

## 2. What changed (file:line)
- `include/PracticeChooser.hpp` (new, 1–160) — the pure module: `enum class Branch { None, Counting, BasicStrategy }`
  in `namespace practice` (`:21`), `struct State` (`:29`), `entryState()` (`:37`), `chooserRows()`/`rowCount()`
  (`:44`/`:50`), `advance(State,int)` (`:58` — the transition: an off-list index never chooses, a state already past
  the chooser cannot re-pick), `branchOf`/`indexOf` (`:71`/`:78`), `nextRow(row,direction)` (`:91`, the list does not
  wrap), and the label strings as inline functions so the ASCII guard can reach them: `menuRowLabel()` = `"Practice Tool"`
  (`:108`), `inToolTitle()` = `"PRACTICE TOOL"` (`:115`), `branchLabel()` = `"Counting"` / `"Basic Strategy"` (`:120`),
  `rowSubtext(0..1)` (`:133`, one clause each: what you see and what you are graded on),
  `countingArrivesInB5bLine()` (`:145`), `chooserHintLine()` (`:151`), `notCareerPlayLine()` (`:157`).
  `"Counting"` / `"Basic Strategy"`, `rowSubtext(0..1)` (one clause each: what you see and what you are graded on),
  `countingArrivesInB5bLine()`, `chooserHintLine()`, `notCareerPlayLine()`.
- `tests/test_practice_chooser.cpp` (new, 1–300) — the seven cases, names exactly as ordered:
  `83` entry lands on the chooser, no branch chosen, no shoe dealt · `112` choosing Basic Strategy starts exactly one
  session and leaves the chooser · `147` choosing Counting records the branch and deals no shoe (B5b owns the drill) ·
  `180` the chooser cannot be skipped — Enter on entry starts no session · `208` Escape from the chooser returns to the
  main menu · `222` one choosing event resolves one branch and nothing inside it · `272` every chooser label is ASCII.
  The entry state is produced by the **real production call** (`input.openPracticeToolForTest()` →
  `activateMainMenuOption`), not hand-built; the trainer is read only through `InputHandler`'s `*ForTest()` accessors.

**Registered**
- `CMakeLists.txt:250` — `tests/test_practice_chooser.cpp` added to the explicit `add_executable(Blackjack2Tests …)`
  source list (next to `tests/test_bet_policy.cpp`), with the "explicit list, not a glob" comment the suite carries.

**The one string**
- `src/GameRenderer.cpp:1673` — `label = "Practice Basic Strategy";` → `label = "Practice Tool";` (was 1668; the
  comment above it names why the row identity is an enum). Nothing else in that file, that switch,
  `mainMenuItems()`, `mainMenuRowYAt()`, `table[AppMode::StrategyTrainer]` or `menuOptionName()` moved.

**The chooser as a state inside the tool**
- `include/StrategyTrainer.hpp:15` — `#include "PracticeChooser.hpp"`; `:59` `using Branch = practice::Branch;`
  (ONE enum — the screen, the input path and the test cannot name two); `:64` `openChooser()`, `:69`
  `chooseBranch(Branch)`, `:74` `moveChooserRow(int)`; `:109-111` `chooserActiveForTest()` / `chooserRowForTest()` /
- `src/StrategyTrainer.cpp:76` `openChooser()` — sets the branch to `None`, `active = false`, `complete = false`,
  and **does not touch `deck`** (or `deckCount`/`timed`/`secondsPerSession`); `:89` `chooseBranch()` — the only
  transition out, no session started; `:100` `moveChooserRow()`; `:116` `startSessionWith()` gained one line,
  `chooserActive = false` (a session is a session — the shoe build is unchanged); `:240-300` `draw()` — the in-tool title
  is `practice::inToolTitle()` with the chosen branch named under it, the two rows are drawn while the chooser is up
  (`:259`, from `chooserRowRects`, world units from the size passed in) and the Counting branch draws the B5b stub line
  (`:279`); `:426` `chooserRowRects()` and `:445` `chooserIndexAt()` copy `buttonRects`/`buttonIndexAt`'s
  size-parameterised shape.
  `practice::inToolTitle()` with the chosen branch named under it, and the Counting branch draws the B5b stub line;
  `:426` `chooserRowRects()` and `:445` `chooserIndexAt()` copy `buttonRects`/`buttonIndexAt`'s size-parameterised shape.

- `src/InputHandler.cpp:424-477` — `processTrainerEvents()` handles the chooser **first**: while it is up, only Up/Down
  (`moveChooserRow`), Enter/Space/click (`chooseBranch`, then `game.startTrainerSession()` **for BasicStrategy only**;
  Counting records the branch and starts nothing), and Escape (`returnToMainMenu(game, "practice tool")`) — and every
  branch **returns** (`:477`), so the choosing event never reaches the branch's own input path. H/S/D/P/R stay reachable
  only after the chooser is gone.
  (`moveChooserRow`), Enter/Space/click (`chooseBranch`, then `game.startTrainerSession()` **for BasicStrategy only**;
  Counting records the branch and starts nothing), and Escape (`returnToMainMenu(game, "practice tool")`) — and every
  branch **returns**, so the choosing event never reaches the branch's own input path. H/S/D/P/R stay reachable only
  after the chooser is gone.
- `include/InputHandler.hpp:39-43` + `src/InputHandler.cpp:49-90` — the `*ForTest()` read-out side for the tool's one
  member (`openPracticeToolForTest()`, `practiceChooserActiveForTest`, `practiceChooserRowForTest`,
  `practiceBranchForTest`, `practiceSessionActiveForTest`, `practiceRemainingCardsForTest`), all nullptr-safe, defined
  in the .cpp because this header only forward-declares `Game`. **`include/Game.hpp` is untouched** — the chooser has
  no AppMode and no Game accessor of its own.

**Docs**
- `.summaries/0.5/NEXT_STEPS.md:671` — B5a struck at the head of §B5: what shipped, and that the mask, `DrillScorer`,
  the practice bankroll, the count label, `drillBest` and the byte-identical-profile test are **deliberately not built** (B5b).
- `.summaries/0.4/IDEAS.md:53` — the table row now reads **Built — B5a (rename + chooser) · 2026-11-20**, naming B5b's
  list and that the Counting branch is a labelled stub; `:1129` the #8 status line marked **Built — B5a** in place;
  `:1211-1224` the implementation sketch annotated per bullet (the `HudMask`/`DrillScorer` bullets marked B5b, and the
  sketch's `startCountingSession()` marked **not taken** — a second session entry point for a branch that starts no
  session); `:1263-1276` the four open questions answered.

## 3. Red first, then green

**Red proof.** The TU was compiled against HEAD's headers (`git show HEAD:include/StrategyTrainer.hpp` and
`include/InputHandler.hpp` into `/tmp/b5a_head_include`), i.e. before any of my edits:

```
$ g++ -std=c++20 -fsyntax-only -I /tmp/b5a_head_include -I include -I build/_deps/catch2-src/src \
      -I build/_deps/catch2-build/generated-includes -x c++ tests/test_practice_chooser.cpp
exit=1
/tmp/b5a_head_include/InputHandler.hpp:9:7: error: redefinition of ‘class InputHandler’
tests/test_practice_chooser.cpp:93:13: error: ‘class StrategyTrainer’ has no member named ‘openChooser’
tests/test_practice_chooser.cpp:94:19: error: ‘class StrategyTrainer’ has no member named ‘chooserActiveForTest’
tests/test_practice_chooser.cpp:95:19: error: ‘class StrategyTrainer’ has no member named ‘branchForTest’
tests/test_practice_chooser.cpp:124:13: error: ‘class StrategyTrainer’ has no member named ‘chooseBranch’
… 41 errors in total
```

`PracticeChooser::Branch`, `openChooser()`, `branchForTest()` and `chooserActiveForTest()` do not exist at HEAD, so
the TU does not compile — the test is not vacuous.

**Green.** Exact commands and exit codes:

```
$ cmake --build build -j8 > /tmp/b.log 2>&1 ; exit 0
$ ctest --test-dir build -j4 --output-on-failure > /tmp/t.log 2>&1 ; exit 0   # 100% tests passed, 0 failed out of 553
$ ctest --test-dir build -j8 --output-on-failure > /tmp/t8.log 2>&1 ; exit 0  # 100% tests passed, 0 failed out of 553
$ ctest --test-dir build -N | tail -1                                         # Total Tests: 553
$ cmake -S . -B /tmp/b5a_fresh_configure > /tmp/cfg.log 2>&1 ; exit 0         # clean configure into a fresh dir
```

**Test count: 546 before → 553 after (+7).** All seven new cases are registered by name
(`grep -c 'Practice Tool chooser' /tmp/names.log` → 7).

One intermediate run had 552/553 green: the "one choosing event" case asserted a keyboard path on a chooser the
preceding click had already left. That was a wrong test, not wrong code — the case was split so the click and the
keyboard each get their own chooser. No existing test was weakened, deleted or skipped; nothing else went red at any
point.

## 4. Acceptance, measured after

| check | result |
| --- | --- |
| `grep -rn "Practice Basic Strategy" src include tools` | **0 lines** |
| `grep -rn "Practice Tool" src/GameRenderer.cpp` | `1673: label = "Practice Tool";` (non-empty) |
| `./build/Blackjack2 --print-layout=1600x900 \| sed -n '6p'` | `main\t5\tStrategyTrainer\t420.00` — the row did not move; the dump key is the enum |
| `MenuOption::StrategyTrainer` in src/include | 8 hits (unchanged) |
| `AppMode::StrategyTrainer` in src/include | 5 hits (unchanged) |
| AppMode enumerator count | **15** — B5 adds none |
| `grep -rn "Drill these" src include tools` | **0** — the seam stays unbuilt |
| profile md5 after the suite | `ac722a6ae5db5ebbde28fac94239fb09` — **unchanged** |
| `git status --porcelain` | dirty by design (rule 8: the DRIVER commits; a dirty tree is the evidence). My edits: `CMakeLists.txt`, `include/InputHandler.hpp`, `include/StrategyTrainer.hpp`, `src/GameRenderer.cpp`, `src/InputHandler.cpp`, `src/StrategyTrainer.cpp`, new `include/PracticeChooser.hpp` + `tests/test_practice_chooser.cpp`, docs `.summaries/0.4/IDEAS.md` + `.summaries/0.5/NEXT_STEPS.md` + this file. `.summaries/0.5/TASK.md`, `.summaries/0.5/LEDGER.md`, `.summaries/0.5/METRICS.jsonl` were already dirty from the driver — **I did not touch them.** |

## 5. Decisions taken (no question was asked — this run is headless)

1. **The chooser is a state inside `StrategyTrainer`, not an `AppMode`** (A9 #10 answered STATE). Reason: the standing
   rule is that `AppMode` grows only with a value that owns its own state machine, and a two-row list is not one; the
   row's identity must stay stable for the rename to be one string. `AppMode` stays at 15 enumerators for all of B5.
2. **`include/Game.hpp` untouched; the read-outs live on `InputHandler`.** The acceptance demands Game.hpp's AppMode
   stay at 15 and Game.hpp is in `## Do NOT touch`, so the tool's member cannot grow a Game accessor. `InputHandler`
   is already a `friend of Game` and already owns the per-mode handlers, so the `practice*ForTest()` read-outs and the
   `openPracticeToolForTest()` entry door are the smallest honest place for them.
3. **`StrategyTrainer::Branch` is a `using` of `practice::Branch`, not a second enum.** Two enums would let the screen,
   the input path and the test disagree silently; one type cannot.
4. **The chooser's rows do not wrap** (`nextRow` clamps). A wrapping list lets a player walk past the end and reach a
   row they never chose; clamping keeps "the chooser cannot be skipped" true for the arrows as well as for Enter.
   From the entry state (no row) either arrow lands on the nearer end, so the first press always leaves the chooser
   with a selection.
5. **`startSessionWith()` gained `chooserActive = false`** rather than a guard in `update()`. The guardrail forbids
   ad-hoc booleans in `update()`; a session is a session, so leaving the chooser is the session entry point's job.
   `startSession()` / `startSessionWithSeedForTest()` semantics are otherwise unchanged — `tests/test_strategy_trainer.cpp`,
   `tests/test_session_lifecycle.cpp:39-50` and `tests/test_rendering.cpp:94-111` stayed green untouched.
6. **The Counting branch starts nothing at all** — no `startCountingSession()`, no shoe, no session. The idea's sketch
   named one; it would be a second session entry point for a branch that starts no session in B5a. Recorded in the
   sketch above so B5b does not read it as an oversight.
7. **Still-open sub-drill question, answered:** ship **one** counting drill at v1 — **bet-to-edge** — with the mask
   built **general** (coherent field groups, not per-field). Reason: a second menu level is real UI; the mask is B5b's
   subject so generality costs nothing extra; running-count / true-count are the same mask with different reveals, so
   they are a data change, not a new mechanism. Deck-count and timer choices **stay defaulted** — the chooser offers
   two rows, not a settings panel, and `startTrainerSession()`'s defaults are unchanged.

## 6. Still red / still open

- **Nothing is red.** Suite green at `-j4` and `-j8`, 553/553, at or above the 546 this round started from.
- **B5b owns, deliberately not built here:** the `HUDState` `visibleFields` mask, `DrillScorer`, the fresh practice
  bankroll, the count label, `drillBest` outside the career aggregates, and the byte-identical-profile test for both
  branches. The Counting branch is a **labelled stub** and must not be read as a working drill.
- **No harness command was run** (rule 9). The operator's proof commands are the ones in §3 above; the DONE_WHEN for
  this round is the seven named cases in `tests/test_practice_chooser.cpp`, which `ctest -N` lists and the suite runs
  green.
- `tools/visual_check/` gained no new script; the chooser screen's on-screen check belongs with B5b's surface round.
| `git rev-parse --short HEAD` | `8abdc9c` |
| `ctest --test-dir build -N \| tail -1` | `Total Tests: 546` |
| `ls -la include/Simulator.hpp src/Simulator.cpp tests/test_simulator.cpp` | **no such files** (command exited 2) |
| `md5sum ~/.local/share/blackjack/saves/player_profile.json` (before) | `ac722a6ae5db5ebbde28fac94239fb09` |

**The B4b gap is real: `include/Simulator.hpp`, `src/Simulator.cpp` and `tests/test_simulator.cpp`
do not exist in this tree.** B4b produced no source, and creating those three paths is forbidden by
`## Do NOT touch`. So the surface is built against the aggregate it owns — `simlab::RunSummary` in
`include/SimLabSurface.hpp` — filled by `simlab::demoSummary(seed, hands, policyId)`, which is pure,
deterministic and seeded through `Deck::create` + `Deck::shuffleWithSeed` (rule 3: no second RNG,
every shuffle goes through that seam). **When the demo path fills the summary, the results header
reads `SIMULATION LAB - DEMO (run engine B4b pending)` on screen**, so the screen never claims a
number the app did not compute. No Simulator, no worker-thread run engine, no second RNG was written.

## 1. Scope changes (the two the plan names)

- **Dropped** `include/ChartPrimitives.hpp`, `include/StatsDashboard.hpp`, `src/StatsDashboard.cpp`
  from the changed set: A9 #5 is answered **mode**, so the Lab is not a dashboard panel, and
  `ChartPrimitives` is consumed **read-only** (`frame/range/isFlat/scaleY/scaleX/polyline/runningPeak`
  — note `runningPeak`, not `runningPeaks` — `drawdowns/drawdownBands/bucketExtremes`); `NEXT_STEPS.md`
  §A7 says do not touch it. A declared literal file that is never changed fails `scope_complete`.
- **Added** `include/GameRenderer.hpp` (the `mainMenuItems()` table and `ModeEntry` live in the
  header, not the `.cpp`), `include/InputHandler.hpp` + `src/InputHandler.cpp` (the mode's event
  handler and the menu row's activation), `include/LayoutDump.hpp` (`menuOptionName()` must gain the
  key or `--print-layout` prints `Unknown`), `include/SimLabSurface.hpp` + `src/SimLabSurface.cpp`
  (rule 7: rows, series and geometry are a pure helper, not inline draw code), and
  `tests/test_menu_navigation.cpp` + `tests/test_layout_dump.cpp` + `tests/test_rendering.cpp`
  (all three assert the menu table's exact contents/length and the mode-dispatch table, so
  appending a row and a mode makes them red **by design**; updating them is part of this round).

## 2. A9 #5 — answered, and closed

**The Simulation Lab is a MODE, not a dashboard panel.** The operator's reason, verbatim:

> a thing with its own state machine owns a mode, and the Lab has one (setup, run, progress, results)

So `AppMode` goes **15 → 16** (`Simulation` appended after `ReplayFork`) and `MenuOption`
**11 → 12** (`SimulationLab` appended after `LoadShoeCode`).

**Menu placement: append the row**, as the last main-menu row (`{MenuOption::SimulationLab, 660.f}`
after `LoadShoeCode` at 620). `AppMode` and `MenuOption` numeric order drive dispatch and the label
tables, so insertion is forbidden; `mainMenuRowYAt()` scales the table, so the last row keeps
clearing the hint line (U3) and the rows stay pairwise disjoint at 900×560 (A5).

**Not answered: #12** — deferred with the postponed #10. #5 is not re-opened.

**Renumber the operator owes B5:** B5's postcheck locks the `AppMode` count at **15**; B4c makes it
**16**, and B5 runs after B4c, so that postcheck needs the renumber to 16.
