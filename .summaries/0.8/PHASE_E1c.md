# PHASE E1c -- out of chips is a LOSE, not a dead table: "You Lose. Restart?" + the numRestarts stat (operator DECISION 2026-12-07, answer E1a-3; critiques.md:11)

PHASE: E1c. GOAL: when the human seat cannot cover the table minimum, the game SAYS SO with a
"You Lose. Restart?" prompt; restarting returns to the main menu with the stack reset to the
default, and the event is counted in a `numRestarts` stat. DEPENDS_ON: E1a (the clamp rules that
decide when a stack is unusable). Exemplar: `.summaries/0.6/PHASE_C3b.md` (a modal screen with
rows), `.summaries/0.7/PHASE_D5c.md` (a mode-exit that restores state).

THE GROUND TRUTH (measured at `3441873`): the operator REJECTED the below-minimum all-in
recommendation. His call, verbatim: "the player doesn't have enough money to bet. Display a
message 'You Lose. Restart?'. The player can 'restart', which returns them to the main menu, and
resets their bankroll to the default value. This stat should be tracked 'numRestarts'." Measured:
(a) the default stack is `Constants::GameConfig::STARTING_BANKROLL = 10000`
(`include/Constants.hpp:329`) and the practice stack reseeds from it
(`include/DrillScorer.hpp:136`); (b) the career record is `PlayerStats`
(`include/GameRecord.hpp:37-71`) -- plain ints written to the profile, with additive json hooks
(the shape `include/GameRules.hpp:47-56` shows), so `numRestarts` has one obvious home;
(c) every exit route saves through ONE choke point, `Game::persistOnExit()` (used at
`src/InputHandler.cpp:181` inside `returnToMainMenu`; `Game.cpp:269-271` documents it as the B7
single save point); (d) the main menu is `AppMode::MainMenu` + `MenuOption::PlayGame`
(`src/InputHandler.cpp:199-201`); (e) the tree already owns a row-modal with measured bands --
the pause menu: `pauseMenuItems()`, `pausePanelLayout`, `pauseMenuRowYForTest`
(`src/GameRenderer.cpp:1316-1322`) and its `RowBand` table (`:1358-1361`) -- that is the authored
shape a two-row prompt should reuse, NOT a new pixel table. Prove it: `grep -n STARTING_BANKROLL
include/Constants.hpp`, `grep -rn numRestarts include src` (EMPTY).

COORDINATION (read it): E6a (night C) adds the "Quit Game?" dialog -- the SAME two-row modal
shape. The manifest whose leg runs FIRST names the shared modal band helper; the second one MUST
reuse it, not write a second table. Record which order you saw.

HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" -E "Bench|Slow" 2>&1 | tail -4 |
  grep -q "100% tests passed"`. Never count tests as the gate.
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable).
- APPEND, never INSERT: `AppMode`, `MenuOption`, `RoundState` keep their bytes (append only if a
  modal state is needed -- prefer a `Game` flag); `PlayerStats`' json hooks stay ADDITIVE (a
  profile saved before this build must load; `include/GameRules.hpp:45-47` is the precedent).
- The reset touches the STACK, not the RECORD: career `PlayerStats`, shoe history, achievements
  and the Daily's record stay (assert it) -- unless the operator's D2 says otherwise.
- The save ordering is fixed: persist the finished run FIRST (`persistOnExit()`), THEN reset and
  leave -- so the run the player just lost is in the profile and the reset is in too. Assert both
  by reloading.
- ONE ENGINE, ONE RNG: headless `Game(true)`, `Deck::shuffleWithSeed`, `IsolatedHome`; the lose
  condition is reached by playing a seeded shoe, never by poking the bankroll.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `-ge 867` (measured at `3441873`). FLOOR, not the feature gate.

```step0
ORDER: 18
ITEM: E1c
TITLE: the bust prompt -- "You Lose. Restart?" -> main menu + stack reset to STARTING_BANKROLL + numRestarts
GOAL: one detectable state (the human seat cannot cover the table minimum and has no live bet),
  one prompt that says "You Lose." and asks "Restart?", one restart action (persist -> reset the
  stack to `Constants::GameConfig::STARTING_BANKROLL` -> `AppMode::MainMenu`), and one new career
  stat `numRestarts` bumped exactly once per restart and shown on the stats dashboard.
SCOPE:
  - src/Game.cpp
  - include/GameRecord.hpp
  - src/StatsDashboard.cpp
  - include/StatsDashboard.hpp
  - src/GameRenderer.cpp
  - src/InputHandler.cpp
  - include/Serialization.hpp
  - tests/test_bankrupt_restart.cpp
  - CMakeLists.txt
  - .summaries/0.8/RESULT_E1c.md
DO_NOT_TOUCH:
  - include/nlohmann/json.hpp
  - include/PresentationLayout.hpp
  - src/Simulator.cpp
  - src/SimLabSurface.cpp
  - src/StrategyTrainer.cpp
  - .summaries/0.4/CONTEXT.md
  - RESULT.md
  - any METRICS.jsonl
  - build/
TIMEOUT: 4200  # medium: a state, a modal, a profile write, a stat, a dashboard row
READ_BUDGET: src/Game.cpp BY RANGE ONLY (30,866 tok -- NEVER open whole): lines 260-300
  (persistOnExit, ~1,600 B ~400 tok), lines 1840-1940 (the bet/refusal gates), lines 2150-2350
  (the commit gate + deal, ~8,000 B ~2,000 tok). include/GameRecord.hpp BY RANGE (5,533): lines
  30-140 (the struct + its json), lines 200-320 (the aggregation helpers). include/Player.hpp
  WHOLE (1,759). include/Constants.hpp BY RANGE (4,181): lines 300-340 (STARTING_BANKROLL :329).
  include/GameRules.hpp WHOLE (1,361) -- the additive-json precedent.
  include/StatsDashboard.hpp BY RANGE (re-measure with wc -c first). src/StatsDashboard.cpp BY
  RANGE: the row table only. src/GameRenderer.cpp BY RANGE ONLY (29,725): lines 1300-1400 (the
  pause-menu bands to copy -- measured, not re-derived), lines 1120-1180 (the Daily banner band).
  src/InputHandler.cpp BY RANGE ONLY (27,820): lines 78-130 (the key table), lines 172-210
  (returnToMainMenu), lines 1940-1990 (the menu rows). tests/test_support.hpp WHOLE (3,050).
  tests/test_game.cpp WHOLE (4,288) -- the headless style. CMakeLists.txt BY RANGE: lines 220-285.
  Estimated read 14,500 tok. NEVER open include/Game.hpp (18,845), include/nlohmann/json.hpp
  (~230,000), src/StrategyTrainer.cpp (20,040), .summaries/0.4/CONTEXT.md, any METRICS.jsonl.
FIRST_RED_TEST: tests/test_bankrupt_restart.cpp, red first, tagged `Lose:restart:`. Assert: (a) a
  seeded shoe that takes the human seat below the table minimum puts the game in the bust state
  and the prompt's words are "You Lose." and "Restart?"; (b) activating Restart bumps
  `numRestarts` by exactly 1, sets the stack to `Constants::GameConfig::STARTING_BANKROLL` and
  lands in `AppMode::MainMenu` with `MenuOption::PlayGame`; (c) the career record from the lost
  run SURVIVES the restart (hands/wins/losses unchanged -- reload the profile and check) and
  `numRestarts` is in the saved profile; (d) a profile written BEFORE this change loads with
  `numRestarts` defaulted, no throw (the additive-json gate); (e) restarting twice counts 2, and
  the prompt is not reachable with money on the table; (f) the dashboard row prints the number
  (assert the label text the screen builds). Print the measured stack before/after and the reload
  transcript.

MILESTONES:
  - 1. The `Lose:restart:` cases went RED first and are GREEN after, red transcript quoted.
  - 2. The bust predicate is ONE named function, called by the deal gate, and the report prints
    the minimum it compares against (the table minimum) and the seat's number -- `availableToBet()`
    and `getBankroll()` differ once a bet is down (E1a's ground truth); name which one governs.
  - 3. The prompt is drawn with the shared modal bands (the pause-menu shape,
    `src/GameRenderer.cpp:1316-1322`) and is legible at 1280x720 AND 1024x640.
  - 4. `numRestarts` is in `PlayerStats`, in the json, and on the dashboard -- one line each in
    the report with file:line.
  - 5. E6a coordination: name the shared modal helper created (or reused) in the report so the
    quit dialog does not write a second band table.
OPEN_DECISIONS: Record, do not invent. (D1) which modes show the prompt -- the regular table, the
  Daily (which runs a FIXED stack and ignores custom rules, `include/DailyChallenge.hpp:99`), the
  tournament (its own leaderboard end), practice, the drills (the practice stack reseeds itself,
  `include/DrillScorer.hpp:136`); (D2) what the restart resets -- stack only, or also the
  shoe/session record; are career stats kept (Rec: stack only); (D3) is `numRestarts` a CAREER
  (profile) int, a session int, or both; (D4) does the reset write the profile immediately, and
  does the lost run's record book first (Rec: yes -- `persistOnExit()` first); (D5) the exact rows
  and keys -- one row activated by Enter, or Yes/No rows, and what Escape does (E6a's rule says
  Escape closes a pop-up -- keep the two consistent); (D6) the table minimum that defines "cannot
  cover", and what happens to chips already on the table at the moment of bust; (D7) does a bust
  end a practice/free-roll session at all.
POSTCHECK:
  # RED TODAY: the stat does not exist anywhere
  - bash -c 'grep -rq "numRestarts" include src && echo "the restart stat exists in code"'
  # RED TODAY: no lose-prompt text anywhere
  - bash -c 'grep -rqi "You Lose" src/GameRenderer.cpp && echo "the lose prompt is drawn"'
  # RED TODAY: the tagged group does not exist
  - bash -c 'ctest --test-dir build -R "Lose:restart:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the bust/restart cases are GREEN, not merely registered"'
  # RED TODAY: no named bust predicate
  - bash -c 'grep -q "isBusted" src/Game.cpp && echo "the bust condition is one named predicate"'
  # RED TODAY: RESULT.md carries no BUST-RESTART: line
  - bash -c 'grep -q "^BUST-RESTART:" RESULT.md && echo "the restart contract is on the record"'
  # FLOOR, NOT THE FEATURE GATE
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 867 at 3441873)"; test "$n" -ge 867'
DONE_WHEN: A seat that cannot cover the minimum sees "You Lose. Restart?"; Restart persists the
  run, resets the stack to 10,000, returns to the main menu, and bumps a saved `numRestarts` that
  the dashboard prints; an old profile still loads; the lost run's record survives; suite >=
  floor. Write `.summaries/0.8/RESULT_E1c.md`; do NOT rewrite root RESULT.md.
COMMIT: feat(E1c): busting shows "You Lose. Restart?" and counts numRestarts
DRIVER: verify
```

