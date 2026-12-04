# PHASE D5b -- a tournament-only speed, editable on the HUD by click or key `T` (answer D5a-2)

PHASE: D5b. GOAL: the tournament gets a speed of its own, changed by CLICKING a HUD control or pressing **T**, and the main game's speed is untouched in both directions. DEPENDS_ON: D0b (the control), D5a (the stage seam). Exemplar: `.summaries/0.6/PHASE_C4b.md`.
THE GROUND TRUTH: the app has ONE speed. `GameSpeed` is `{ Fast, Normal, Slow, AutoPlay, Hyper, Gamer }` (`include/Constants.hpp`) and `cycleGameSpeed()` is `src/InputHandler.cpp:506-560`; the human seat may act only when `activePlayerIndex == 0 && !GameTiming::isAutoPlaying(gameSpeed)` (`src/Game.cpp:2148-2153`), and `src/InputHandler.cpp:1610-1611` blocks player actions in AutoPlay. So a player in a tournament, who cannot act, waits on every NPC turn with no lever. The operator's purpose is exact: "the tournament-specific speed variable is for when the player cannot autoplay, but also doesn't want to wait for npcs to take a long turn." The value must live on the TOURNAMENT RUN, not in `GameSpeed` -- a new enum value would leak into the main game, the drill and the Lab, all of which read the one speed. `T` is free: it is bound nowhere in `src/InputHandler.cpp`.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. never count tests as the gate.
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- NO new `GameSpeed` value, NO new `AppMode`, NO new `MenuOption`. The tournament speed is a SEPARATE stored value on the tournament run.
- BI-DIRECTIONAL ISOLATION, asserted: setting the tournament speed leaves `gameSpeed` byte-identical, and `cycleGameSpeed()` leaves the tournament speed byte-identical. Exiting the tournament restores the main speed exactly.
- The control is D0b's, consumed as published -- do not hand-roll a rect, do not re-declare a stepper.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`; the ONLY durable tournament write stays `commitTournamentShoe` -- career stats untouched.
- WORLD UNITS, never window pixels; the control resolves BY NAME from `--print-layout` at 1280x720 and 1024x640. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No $HOME guard per test.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (at c815905). The floor COUNTS tests; the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 14
ITEM: D5b
TITLE: A tournament-only speed, editable on the HUD by click or by key `T`
GOAL: Give the tournament a speed of its own on the tournament run, changed by clicking a D0b control on the HUD or pressing **T**. The main game's `gameSpeed` is byte-identical before and after, in BOTH directions, and leaving the tournament restores it. The point is the operator's: a tournament player cannot act and must not have to wait out every NPC turn.
SCOPE:
  - include/Tournament.hpp
  - src/Tournament.cpp
  - include/Game.hpp
  - src/Game.cpp
  - src/InputHandler.cpp
  - src/GameRenderer.cpp
  - include/Constants.hpp
  - tests/test_tournament_mode.cpp
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D5b.md
DO_NOT_TOUCH:
  - src/StatsDashboard.cpp
  - src/Replay.cpp
  - src/StrategyTrainer.cpp
  - include/ValueControl.hpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 3600  # medium round: one stored value, one key, one HUD control
READ_BUDGET: include/Tournament.hpp whole (1,143 tok). src/Tournament.cpp whole (709 tok). include/Constants.hpp whole (4,182 tok) -- the GameSpeed tables :2-105. include/Game.hpp BY RANGE ONLY (17,134): grep -n 'Tournament|gameSpeed' +/-25 x2. src/Game.cpp BY RANGE ONLY (27,522): grep -n 'isAutoPlaying|npcTakeTurn|gameSpeed' +/-40 x2 ~= 1,200. src/InputHandler.cpp BY RANGE ONLY (20,641): grep -n 'cycleGameSpeed|Key::T|isAutoPlaying' +/-40 x2 ~= 900 (: :506-560 :1610). the header D0b publishes -- read `.summaries/0.7/RESULT_D0b.md`'s CONTROL-SURFACE block (~700), then the header it names. NEVER open src/GameRenderer.cpp (28,825 tok), src/Game.cpp, src/InputHandler.cpp, include/nlohmann/json.hpp (~229,993 tok: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl. Estimated read 9,446 tok.
FIRST_RED_TEST: tests/test_tournament_mode.cpp, red first, tagged `Tournament:speed:`. Headless, seeded: (a) the tournament run exposes its OWN speed value, distinct from `gameSpeed` -- today red, no such value exists; (b) the key path for **T** cycles the tournament speed through its own ordered values and wraps inside them; (c) BI-DIRECTIONAL ISOLATION: capture `gameSpeed`, set the tournament speed, assert `gameSpeed` unchanged; then `cycleGameSpeed()`, and assert the tournament speed unchanged; (d) entering and leaving a tournament leaves `gameSpeed` exactly as it was; (e) the HUD control's rect resolves BY NAME from `--print-layout` at 1280x720 and 1024x640 and is non-empty; (f) the tournament speed changes NPC pacing -- assert the measured turn interval differs between the fastest and slowest value, and that NO value is zero or negative. Print the value list and both measured intervals into RESULT_D5b.md.
MILESTONES:
  - 1. Red, printing the absence of a tournament speed.
  - 2. RESULT_D5b.md carries a `TEMPO-SURFACE:` line: the value's name, its ordered values, the key, and the D0b spec it consumes.
  - 3. NO new `GameSpeed` value: `include/Constants.hpp`'s enum is byte-identical.
  - 4. Isolation is asserted in BOTH directions, and the round-trip through a tournament is proven.
  - 5. The only durable write stays `commitTournamentShoe`; career stats untouched.
  - 6. POSTCHECK 1 greps Tournament.hpp for `tournamentSpeed`: never in a comment.
OPEN_DECISIONS: Record in RESULT_D5b.md (a) the tournament speed's value set and names (the operator named none), (b) whether it persists between tournaments (a stored profile value is a NEW durable write -- say so, do not add one silently), and (c) whether the HUD shows it only during a tournament. OPERATOR DECISION (2026-11-28): Answer 5 + D5a-2: a TOURNAMENT-ONLY speed, editable on the HUD by click and by the key T (T is free in every mode). 'Shown only during the tournament, never otherwise' -- the control must be ABSENT outside a tournament, and --print-layout must show it in the tournament section and NOT in the main-menu / gameplay sections, so the absence is asserted. It is a stored value on the tournament run, NOT a new GameSpeed value.
POSTCHECK:
  # RED TODAY: grep -n tournamentSpeed include/Tournament.hpp is empty
  - bash -c 'grep -q tournamentSpeed include/Tournament.hpp && echo "the tournament speed is a named, testable value"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Tournament:speed:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the tempo cases are GREEN, not merely registered"'
  # GUARD, green at baseline: counts the enum MEMBERS (6), not every textual mention of a
  # speed name. The old check grepped the whole file and counted 38 mentions -> red at
  # baseline and unachievable (Mode-D manifest defect, fixed 2026-11-30). Goes red ONLY if a
  # 7th value (e.g. Tournament) is added to the global GameSpeed enum -- the tournament speed
  # must live in Tournament.hpp, not as a new GameSpeed enumerator.
  - bash -c 'n=$(awk "/enum class GameSpeed/,/^};/" include/Constants.hpp | grep -cE "^ *[A-Za-z]+,?$"); test "$n" -le 6 && echo "no new GameSpeed value leaked in (enum has $n members)"'
  # RED TODAY: RESULT.md carries no TEMPO-SURFACE: line
  - bash -c 'grep -q "^TEMPO-SURFACE:" RESULT.md && echo "the value set, the key and the control are on the record"'
  # FLOOR, not the gate: it counts tests, green at baseline (trap 32). Floor measured at c815905, never by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the value list and intervals, and are green; the tournament has its own speed on the run; **T** cycles it; the HUD control resolves by name at both sizes; `gameSpeed` is byte-identical in both directions and across a tournament round-trip; no new enum value; one durable write; suite >= floor. Write the report at `.summaries/0.7/RESULT_D5b.md`; the harness folds it into root RESULT.md. Do NOT rewrite root RESULT.md.
COMMIT: feat(D5b): tournament-only speed on the HUD, cycled by T
DRIVER: verify

```
