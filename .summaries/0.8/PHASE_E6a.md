# PHASE E6a -- Escape is ONE rule: pause inside an activity, back a step in a submenu, "Quit Game?" on the main menu (critiques.md:37-38, added 2026-12-07)

PHASE: E6a. GOAL: Escape in any activity opens the pause menu (like the felt), Escape on a submenu
closes it and goes back a step, and Escape on the main menu opens a "Quit Game?" yes/no dialog
where Enter quits the app and Escape closes the dialog. DEPENDS_ON: E1c (the same two-row modal
shape -- the first leg to land names the shared band helper). Exemplar:
`.summaries/0.7/PHASE_D5c.md` (a mode-exit that restores state), `.summaries/0.6/PHASE_C3b.md`.

THE GROUND TRUTH (measured at `3441873`): the operator wrote two lines (critiques.md:37-38): "If a
player presses escape while in the middle of a game, it should open a pause menu like in the
regular mode. Pressing escape should always prompt a pause menu when the user is in an activity.
If they're on the main menu, or in a sub menu, escape should close the menu and go back a step."
and "If the user presses escape on the main menu, it should open a menu asking 'Quit Game?' with
options for 'yes' or 'no'. IF the user hits enter on the pop up, it closes the game. If they hit
escape again, it closes the quit game menu." Measured: (a) the FELT already does exactly what he
wants -- `src/InputHandler.cpp:91-97` is the key-table row: Escape -> `g.appMode = AppMode::Paused`
plus `g.pauseSelection = PauseOption::Resume`, with the comment noting the pause screen's own
Escape leaves via `processPauseEvents` (`:88-90`) by setting `appMode = Playing`; (b) the FIVE
activities do NOT -- the trainer, tournament, stats dashboard, achievements and rules screens all
route Escape to `InputHandler::returnToMainMenu(game, fromMode)` (`src/InputHandler.cpp:176-201`:
`persistOnExit()` -> `restoreSpeedAfterTournament()` -> `setPersistsProgress(true)` ->
`appMode = MainMenu` + `menuSelection = PlayGame`), documented at `:175-176` as the collapse of
five duplicated blocks, and restated in the trainer's header (`:945`, "Escape returns the main
menu") and the tournament's (`:1284`); (c) the pause screen's rows are an authored table with
measured bands -- `pauseMenuItems()`, `pausePanelLayout`, `pauseMenuRowYForTest`
(`src/GameRenderer.cpp:1316-1322`), its `RowBand` list (`:1358-1361`), `drawPauseMenu` reached
from the `AppMode::Paused` row of the draw table (`:136-143`); (d) `AppMode` is
append-only (`include/Game.hpp:9-24`); (e) the app's save-on-exit choke point is
`Game::persistOnExit()` (`Game.cpp:269-271`), so a quit path must call it before closing. Probe
the exit door before writing: `grep -rn "sf::Event::Closed" src/*.cpp` and name the function that
ends the loop. Prove (b): `grep -c returnToMainMenu src/InputHandler.cpp` (the calls, not the
definition).

HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Read discipline (measured 2026-12-07 from 70 recorded rounds): the strongest single
  driver of a long round is how many files the round keeps opening -- files_opened
  correlates +0.80 with the round-time residual (median 146 opens per round, p90 260;
  coder input median 7.0M tokens, p90 13.4M). Cap yourself near 120 opens, then WRITE:
  reading is not progress, and the round that reads 260 files is the round that times out.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" -E "Bench|Slow" 2>&1 | tail -4 |
  grep -q "100% tests passed"`. Never count tests as the gate.
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable).
- APPEND, never INSERT: `AppMode`, `MenuOption`, `PauseOption`, `RoundState`, `Tab` keep their
  existing values -- append only, and prefer a `Game` flag for the quit dialog over a new
  `AppMode`. `include/Game.hpp` is edited ONLY to append such a flag (no signature changes).
- THE SAVE PATH IS SACRED: every route that leaves an activity or quits MUST keep
  `persistOnExit()` running first (B7), the tournament's speed restore (`:186-196`) and the
  practice-gate restore (`:197-200`). Pausing must NOT run them -- pausing is not leaving.
  Assert both: pause-then-resume leaves the profile untouched; quit-to-menu writes it once.
- The pause must be a REAL pause: no clock, no NPC action, no drill question timer, no tween
  advances while paused (the felt's `Game::update()` must be gated the way `AppMode::Paused`
  already gates it, `src/GameRenderer.cpp:136-143`, `src/Game.cpp:1501-1507`).
- ONE ENGINE, ONE RNG: headless `Game(true)` + `IsolatedHome`; every case is key events into
  `InputHandler`, no display.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `-ge 867` (measured at `3441873`). FLOOR, not the feature gate.

```step0
ORDER: 20
ITEM: E6a
TITLE: Escape -- pause in every activity, back a step on a submenu, "Quit Game?" yes/no on the main menu
GOAL: one Escape policy with three branches, all asserted headless: (1) IN AN ACTIVITY -> enter
  the pause screen (mode-preserving: Resume returns to the SAME activity with its state intact)
  for the trainer, tournament, stats dashboard, achievements, rules, sim setup and history
  screens; (2) ON A SUBMENU -> close it and go back a step; (3) ON THE MAIN MENU -> open a
  "Quit Game?" dialog with Yes/No rows, where Enter on Yes saves-then-quits and Escape closes the
  dialog. Keep the felt's existing behaviour (it is already right, `src/InputHandler.cpp:91-97`).
SCOPE:
  - src/InputHandler.cpp
  - include/InputHandler.hpp
  - src/Game.cpp
  - include/Game.hpp
  - src/GameRenderer.cpp
  - tests/test_escape_stack.cpp
  - CMakeLists.txt
  - .summaries/0.8/RESULT_E6a.md
DO_NOT_TOUCH:
  - include/nlohmann/json.hpp
  - include/PresentationLayout.hpp
  - src/StrategyTrainer.cpp
  - src/Simulator.cpp
  - src/SimLabSurface.cpp
  - .summaries/0.4/CONTEXT.md
  - RESULT.md
  - any METRICS.jsonl
  - build/
TIMEOUT: 6300  # model leg-p90 x1.25 (70 recorded rounds; was 4200) -- medium: seven activity branches, one modal, one quit path, one shared band helper
READ_BUDGET: src/InputHandler.cpp BY RANGE ONLY (27,820 tok -- NEVER open whole): lines 78-130
  (the felt's Escape row), lines 172-210 (returnToMainMenu, the save/restore ordering), lines
  860-900 (the AppMode dispatch), lines 940-1000 (the trainer's keys), lines 1270-1300 (the
  tournament's), lines 1940-1990 (the menu rows). Locate the five activity handlers with
  `grep -n "processTrainerEvents\|processTournamentEvents\|processStatsEvents\|processAchievement\|processRules\|processPauseEvents" src/InputHandler.cpp`
  and read ONLY each handler's Escape branch (~40 lines each). src/GameRenderer.cpp BY RANGE ONLY
  (29,725): lines 130-150 (the Paused draw row), lines 1300-1400 (pauseMenuItems /
  pausePanelLayout / the RowBand table -- the shape to reuse). src/Game.cpp BY RANGE ONLY
  (30,866): lines 260-300 (persistOnExit), lines 1490-1520 (the update gate for Paused).
  include/Game.hpp BY RANGE (18,845 tok): lines 1-60 (the AppMode/MenuOption enums).
  tests/test_input_return_to_main_menu.cpp WHOLE (1,242) -- the tests that pin today's Escape,
  read them FIRST and keep them honest (update a pin only when the operator's rule supersedes it,
  and say so in the report). tests/test_menu_navigation.cpp WHOLE (1,118). tests/test_support.hpp
  WHOLE (3,050). CMakeLists.txt BY RANGE: lines 220-285. Estimated read 13,800 tok. NEVER open
  include/nlohmann/json.hpp (~230,000), src/StrategyTrainer.cpp (20,040),
  .summaries/0.4/CONTEXT.md, any METRICS.jsonl.
FIRST_RED_TEST: tests/test_escape_stack.cpp, red first, tagged `Escape:stack:`. Assert with
  headless key events: (a) Escape in EACH activity sets the pause state and names the activity it
  came from, and Resume returns to THAT activity (not the main menu) with its mode value
  unchanged; (b) while paused, `Game::update()` advances no round state -- an NPC does not act, a
  drill timer does not tick, a tween does not move (assert with the same seeded shoe: the state
  before the pause and after a resume-tick are identical); (c) pause-then-resume writes NO profile
  (the B7 predicate stays untouched) while Escape-to-menu writes it exactly once; (d) on the main
  menu, Escape opens the "Quit Game?" dialog with rows Yes and No, and a second Escape CLOSES it
  with no other state change; (e) activating Yes calls the save choke point before the quit
  request, and the dialog's No leaves the menu exactly as it was; (f) the tournament's speed
  restore and the practice-gate restore still run on the quit-to-menu route (the pins in
  `tests/test_input_return_to_main_menu.cpp` stay green). Print, per activity, the measured
  Escape result BEFORE (today: main menu) and AFTER (pause).
MILESTONES:
  - 1. The `Escape:stack:` cases went RED first and are GREEN after, red transcript quoted.
  - 2. The report lists every Escape site found by `grep -n "Key::Escape" src/InputHandler.cpp`
    with the branch it now takes -- the operator's "always" is the rubric, so the table must be
    complete (the daily summary, sim setup, name entry, shoe-code entry included).
  - 3. The quit dialog reuses the shared modal band helper (E1c's, or names the one it created).
  - 4. The felt's Escape row is byte-identical (it already matches the operator's rule).
  - 5. POSTCHECK 1/2/3 grep src/InputHandler.cpp and src/GameRenderer.cpp for tokens: do not
    write those tokens in comments there.
OPEN_DECISIONS: Record, do not invent. (D1) the pause screen's rows INSIDE an activity -- the felt
  offers Resume / (restart) / quit-to-menu; a drill, a tournament and the sim setup need their own
  row sets: name the rows you shipped per mode; (D2) does pausing a TOURNAMENT freeze its clock
  (fairness), and does a timed drill freeze its question timer (Rec: yes, both freeze); (D3) the
  "submenu, back a step" list -- which screens count as submenus (rules, stats, achievements, sim
  setup, history, the main menu's own panels) and where "back" lands (the menu they opened from,
  or always the main menu); (D4) the quit dialog's rows: two rows "Yes"/"No" with the default on
  No (Rec: No, so a stray Escape cannot quit), Enter activates, Escape closes (his words); (D5)
  does the window's Close button / X show the same dialog, or quit with a save (Rec: save-then-
  quit, the current B7 behaviour, since the dialog is his words for the KEY); (D6) does quitting
  via Yes write the profile exactly once (the same single choke point); (D7) the name of the
  dialog state (an appended `AppMode::QuitConfirm`, or a `Game` flag -- prefer the flag;
  `AppMode` is append-only and every draw table knows it).

POSTCHECK:
  # RED TODAY: the five activities' Escape goes straight to the main menu
  - bash -c 'grep -q "pauseFromActivity" src/InputHandler.cpp && echo "an activity Escape enters the pause screen"'
  # RED TODAY: no quit dialog exists
  - bash -c 'grep -q "Quit Game" src/GameRenderer.cpp && echo "the quit dialog is drawn"'
  - bash -c 'grep -q "quitDialog" src/Game.cpp && echo "the quit dialog is a named state"'
  # RED TODAY: the tagged group does not exist
  - bash -c 'ctest --test-dir build -R "Escape:stack:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the escape-stack cases are GREEN, not merely registered"'
  # RED TODAY: RESULT.md carries no ESCAPE-STACK: line
  - bash -c 'grep -q "^ESCAPE-STACK:" RESULT.md && echo "the escape contract is on the record"'
  # THE FELT ROW MUST NOT MOVE: it already matches the operator's rule
  - bash -c 'grep -q "pause: enter the pause screen, Resume row selected" src/InputHandler.cpp && echo "the felt pause row is byte-identical"'
  # FLOOR, NOT THE FEATURE GATE
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 867 at 3441873)"; test "$n" -ge 867'
DONE_WHEN: Escape pauses inside every activity and resumes into the same activity with no state
  advanced; a submenu Escape goes back a step; Escape on the main menu opens "Quit Game?" whose
  Yes saves-then-quits and whose second Escape closes it; the felt's row is unchanged; every
  Escape site is listed in the report with its branch; suite >= floor. Write
  `.summaries/0.8/RESULT_E6a.md`; do NOT rewrite root RESULT.md.
COMMIT: feat(E6a): Escape pauses in every activity and asks before quitting from the menu
DRIVER: verify
```


---

OPERATOR DECISION (2026-12-07, ROUND 2) -- GROUP 6 is ANSWERED; the calls above are CLOSED.
- **Q13: yes** -- the pause screen inside an activity shows **Resume / Restart / Quit to menu**,
  with the middle row NAMED for the activity (a drill restarts the drill, the sim setup restarts
  the setup, the rules/stats/achievements/history screens drop the middle row and offer
  Resume / Quit to menu).
- **Q14: yes -- pausing FREEZES the tournament clock and a drill's question timer.** A timed
  tournament that keeps running behind the pause menu is a fairness bug, so assert the clock and
  the timer are unchanged across a pause/resume cycle, same seeded shoe.
- **Q15: yes** -- "back a step" lands on **the screen the submenu opened from**, not always the
  main menu. The leg names the screens it treats as submenus (rules, stats, achievements, sim
  setup, history) and asserts the return target for each, including one opened from the Daily.
- **Q16: yes** -- the window's **X saves and quits** (today's `Game::persistOnExit()` behaviour,
  `Game.cpp:269-271`); the "Quit Game?" dialog is the **Escape key's** door on the main menu, not
  the window button's.
  RUBRIC: the felt's Escape row stays byte-identical; Escape in every activity enters the pause
screen and Resume returns to the SAME activity with nothing advanced (no round state, no clock,
no drill timer, no tween); pause writes NO profile, quit-to-menu writes it exactly once; the
main-menu dialog has Yes/No (default No), Enter on Yes = save-then-quit, a second Escape closes
the dialog. The report's table of Escape sites (from `grep -n "Key::Escape" src/InputHandler.cpp`)
must be complete, including the daily summary, sim setup, name entry and shoe-code entry.

