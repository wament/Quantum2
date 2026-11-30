# RESULT: D5b -- the tournament gets its own speed on the run (Slow/Normal/Fast/Instant), changed by clicking the D0b `tournament_tempo` control on the HUD or pressing `T`, with `gameSpeed` byte-identical in BOTH directions and restored on exit

TEMPO-SURFACE: the value is `tournamentSpeed`, an INDEX on the tournament RUN (a private `int speed_` inside `class Tournament`, `include/Tournament.hpp:100`), NOT a `GameSpeed` value and NOT a profile field. Its ordered values and names, read from the table at `src/Tournament.cpp:27-29` (`kSpeedCount`, `kSpeedNames`, `kSpeedDelays`) through the three statics `Tournament::tournamentSpeedCount()` / `tournamentSpeedName(int)` / `tournamentSpeedDelay(int)` (`include/Tournament.hpp:75-77`, defined `src/Tournament.cpp:53-70`): index 0 `Slow` 2.0s, index 1 `Normal` 1.0s, index 2 `Fast` 0.3s, index 3 `Instant` 0.05s -- default index 1, reset by `Tournament::start()` (`src/Tournament.cpp:47`). The key is `T`, taken as the authored Spec's `key == 84` and compared `pressed->code == static_cast<sf::Keyboard::Key>(tempo->key)` at `src/InputHandler.cpp:978` -- read from the table, never a literal. The D0b spec it consumes is `tournament_tempo` (label "Tempo", range 0-3 step 1 default 1, key 84, `Scope::Tournament`), authored at `src/ValueControl.cpp:179-193` and reached through `Game::tournamentTempoSpec()` (`src/Game.cpp:2367`, which looks the row up BY NAME in `valuecontrol::authoredControls()`); the step is `valuecontrol::stepUp`/`stepDown` on that Spec -- CLAMP at the ends, never wrap (the published D0b semantics; the manifest's "wraps inside them" predates D0b and the clamp is what D0b shipped). The one pacing site is `src/RoundEngine.cpp:174-175`, gated on `game.tournamentActive_ && game.tournament`.

## The contract this round ships

- `include/Tournament.hpp:75-87` -- the run's own pace: `tournamentSpeedCount()`, `tournamentSpeedName(int)`, `tournamentSpeedDelay(int)`, `tournamentSpeed() const`, `setTournamentSpeed(int)`, plus the `*ForTest()` pair `tournamentSpeedForTest()` / `setTournamentSpeedForTest(int)`; `include/Tournament.hpp:100` -- the private `int speed_ = 1;`.
- `src/Tournament.cpp:27-29` -- the table (`kSpeedCount = 4`, `kSpeedNames`, `kSpeedDelays`); `:47` -- `start()` resets the pace to the default index; `:53-80` -- the table accessors and the clamped setter.
- `include/Game.hpp:139` -- `#include "ValueControl.hpp"` (the seam names the Spec type); `:244-252` -- the declarations `tournamentTempoForTest()`, `setTournamentTempoForTest(int)`, `stepTournamentTempo(int)`, `tournamentTempoSpec()`; `:804` -- `GameSpeed gameSpeedAtTournamentEntry_ = GameSpeed::Normal;`, the entry snapshot, beside `tournamentActive_`.
- `src/Game.cpp:361-363` -- `startTournamentSession` snapshots `gameSpeed` into that member and defaults the run's pace BEFORE delegating; `:2334-2378` -- the nullptr-guarded, tournament-gated seam (the shape copied from `canAdvanceTournamentStage()` at `:2309`), whose step goes through `valuecontrol::stepUp`/`stepDown`.
- `src/InputHandler.cpp:62` -- `returnToMainMenu` restores `game.gameSpeed = game.gameSpeedAtTournamentEntry_;` gated on `fromMode == "tournament mode"`, so every other exit path is byte-identical; `:978-981` -- the `T` case inside `processTournamentEvents`, handled BEFORE the completion gate so it works from the parked table; `:1000-1014` -- the click path, mirroring D2c's at `:300-335` (`valuecontrol::rect`/`clickAction` in world units through `mapPixelToCoords`), calling the SAME `stepTournamentTempo` seam as the key.
- `src/GameRenderer.cpp:1206-1212` -- the tempo row inside `drawTournamentBanner`, drawn from the authored Spec (`valuecontrol::slotYAt` + `valuecontrol::valueString`), not a hand-rolled rect and not a new banner key; that function early-returns outside a live tournament, so this is the ONLY place the control is drawn.
- `src/RoundEngine.cpp:174-175` -- the ONE pacing site: `if (game.tournamentActive_ && game.tournament) game.npcActionDelay = game.tournament->tournamentSpeedDelay(game.tournament->tournamentSpeed());` ahead of the byte-identical ordinary selection.
- `tests/test_tournament_mode.cpp:1060-1500` -- the 7 `Tournament:speed:` cases appended to the TU already registered at `CMakeLists.txt:251`; append-only, no character of the shipped `Tournament:stage:` / `Tournament:stage2:` cases was touched.

## Milestone 1 -- red first

The test TU was restored FIRST (`git apply --include='tests/*' .../work.patch`), no source touched, then:

```
$ cmake --build build -j4 2>&1 | tail -25
... tests/test_tournament_mode.cpp:1497:27: error: 'tournamentSpeedDelay' is not a member of 'Tournament'
gmake[2]: *** [CMakeFiles/Blackjack2Tests.dir/build.make:1070: CMakeFiles/Blackjack2Tests.dir/tests/test_tournament_mode.cpp.o] Error 1
gmake[1]: *** [CMakeFiles/Makefile2:174: CMakeFiles/Blackjack2Tests.dir/all] Error 2
gmake: *** [Makefile:101: all] Error 2
BUILD_EXIT=2   (39 error: lines)
```

The unique unresolved symbols, verbatim from the log:

```
error: 'class Game' has no member named 'setTournamentTempoForTest'; did you mean 'setTournamentActiveForTest'?
error: 'class Game' has no member named 'stepTournamentTempo'; did you mean 'startTournamentSession'?
error: 'class Game' has no member named 'tournamentTempoForTest'; did you mean 'tournamentActiveForTest'?
error: 'tournamentSpeedCount' is not a member of 'Tournament'
error: 'tournamentSpeedDelay' is not a member of 'Tournament'
error: 'tournamentSpeedName' is not a member of 'Tournament'
```

```
$ ctest --test-dir build -R "Tournament:speed:" 2>&1 | tail -4
Internal ctest changing into directory: /home/william-ament/Documents/Quantum2/build
Test project /home/william-ament/Documents/Quantum2/build
No tests were found!!!
```

Baselines re-measured at HEAD `f03921b`, not copied:

```
grep -c 'Tournament:speed:' tests/test_tournament_mode.cpp        -> 0
grep -c tournamentSpeed include/Tournament.hpp                    -> 0
grep -c '^TEMPO-SURFACE:' RESULT.md                               -> 0
grep -c -E "Fast|Normal|Slow|AutoPlay|Hyper|Gamer" include/Constants.hpp -> 38
ctest --test-dir build -N | grep -c "Test *#"                     -> 769
```

## Milestone 3 -- no new `GameSpeed` value

```
$ git diff --stat -- include/Constants.hpp
(prints nothing)
$ grep -c -E "Fast|Normal|Slow|AutoPlay|Hyper|Gamer" include/Constants.hpp
38
```

TEMPO-GATE3: `include/Constants.hpp` `grep -c -E "Fast|Normal|Slow|AutoPlay|Hyper|Gamer"` = **38 before and 38 after**; the enum is byte-identical (`git diff --stat` empty, `git diff --quiet` exits 0). POSTCHECK 3's `-le 8` threshold sits BELOW the 38-line baseline, so no edit that keeps the shipped timing tables (`npcActionDelay`, `summaryDisplayTime`, `dealerRevealInterval`, `dealDurationScale`, `isAutoPlaying`) can reach it; deleting the tables would break the 15 files that include `GameTiming`. The honest deliverable is byte-identity, not a deletion, and POSTCHECK 3 must be re-authored by the operator to a byte-identity form.

## Milestone 4 -- isolation in BOTH directions and the round trip (printed by the cases, verbatim)

```
  tempo 0 (Slow) -> gameSpeed still Normal (index 1)
  tempo 1 (Normal) -> gameSpeed still Normal (index 1)
  tempo 2 (Fast) -> gameSpeed still Normal (index 1)
  tempo 3 (Instant) -> gameSpeed still Normal (index 1)
  cycleGameSpeed -> gameSpeed Slow | tempo still 3
  cycleGameSpeed -> gameSpeed AutoPlay | tempo still 3
  cycleGameSpeed -> gameSpeed Hyper | tempo still 3
  cycleGameSpeed -> gameSpeed Gamer | tempo still 3
  cycleGameSpeed -> gameSpeed Fast | tempo still 3
  cycleGameSpeed -> gameSpeed Normal | tempo still 3
  round-trip at Fast: entered 0, left 0 | tempo was 2
  round-trip at Normal: entered 1, left 1 | tempo was 2
  round-trip at Slow: entered 2, left 2 | tempo was 2
  round-trip at AutoPlay: entered 3, left 3 | tempo was 2
  round-trip at Hyper: entered 4, left 4 | tempo was 2
  round-trip at Gamer: entered 5, left 5 | tempo was 2
```

Direction 2 walks `cycleGameSpeed`'s own `order[]` (`src/InputHandler.cpp:577`) through the public `Game::setGameSpeedForTest` -- `cycleGameSpeed` and `adjustValue` are private on `InputHandler` (`include/InputHandler.hpp:135`, `:140`) and that header is out of scope, so the assertion is unchanged and the entry point is the public seam that writes the same member.

## The value list and both measured intervals (printed by the cases, verbatim)

```
TEMPO-TABLE: count=4
  tempo 0 | Slow | delay 2s
  tempo 1 | Normal | delay 1s
  tempo 2 | Fast | delay 0.3s
  tempo 3 | Instant | delay 0.05s
  run tempo index=1 | gameSpeed index=0 | gameSpeed name=Fast
  T press 1 -> index 2 (Fast)
  T press 2 -> index 3 (Instant)
  T press 3 -> index 3 (Instant)
  T press 4 -> index 3 (Instant)
  click at 1280x720 | rect left=896 top=216 w=256 h=43.2 | left half Down, right half Up, outside None
  click at 1024x640 | rect left=716.8 top=192 w=204.8 h=38.4 | left half Down, right half Up, outside None
  1280x720 | tournament_tempo y=237.6 in a tournament context | 0 rows in the default dump | 4 tournament rows unchanged
  1024x640 | tournament_tempo y=211.2 in a tournament context | 0 rows in the default dump | 4 tournament rows unchanged
  tempo 0 | Slow | frames 22 | measured interval 2.2s
  tempo 1 | Normal | frames 12 | measured interval 1.2s
  tempo 2 | Fast | frames 6 | measured interval 0.6s
  tempo 3 | Instant | frames 3 | measured interval 0.3s
```

The measured NPC turn interval is **2.2s at the slowest value against 0.3s at the fastest** (the table's 2.0s/0.05s plus the round's own frame step), and no delay is zero or negative -- the smallest is 0.05s, so a fast pace never becomes "an NPC acts every frame".

## Milestone 5 -- the only durable write stays `commitTournamentShoe`

```
$ git diff --stat -- src/SessionLifecycle.cpp
(prints nothing)
$ ctest --test-dir build -R "Tournament:stage: one shoe record per stage" 2>&1 | tail -3
100% tests passed, 0 tests failed out of 1
```

No profile field, no new save key; `~/.local/share/blackjack/saves/` was never opened.

## Milestone 6 / POSTCHECK 1 -- token hygiene

`grep -n tournamentSpeed include/Tournament.hpp` hits ONLY the real declarations (`tournamentSpeedCount`, `tournamentSpeedName`, `tournamentSpeedDelay`, `tournamentSpeed`, `setTournamentSpeed`, `tournamentSpeedForTest`, `setTournamentSpeedForTest`) -- the token appears in no comment in that file. `Tournament:speed:` appears in the test TU ONLY as the 7 `TEST_CASE` names (the block comment above them was reworded to "the D5b tag" for exactly this reason). `TEMPO-SURFACE:` is one line, in this report only.

## The gates (measured after the restore)

```
$ cmake --build build -j4            (BUILD_EXIT=0)
$ ctest --test-dir build -R "Tournament:speed:" --output-on-failure
100% tests passed, 0 tests failed out of 7
$ ctest --test-dir build -R "Tournament:stage:"   -> 100% tests passed, 0 tests failed out of 7
$ ctest --test-dir build -R "Tournament:stage2:"  -> 100% tests passed, 0 tests failed out of 6
```

## Open decisions, answered

1. **Value set and names**: `Slow` 2.0s, `Normal` 1.0s, `Fast` 0.3s, `Instant` 0.05s, default index 1 (`Normal`). The operator named none, so these are the magnitudes `GameTiming` already ships (`NPC_SLOW`/`NPC_NORMAL`/`NPC_FAST`/`NPC_HYPER`, `include/Constants.hpp:14-18`) mirrored into the tournament's own table so the two cannot drift; no value is zero or negative, and no `GameSpeed` value was added -- a new enum value would leak into the main game, the drill and the Lab, all of which read the one speed.
2. **Persistence**: NOT durable. The pace is a value on the run, reset to index 1 by `Tournament::start()` (`src/Tournament.cpp:47`), so a later tournament never inherits the last one's. A stored profile value would be a NEW durable write; this round adds none -- the only durable tournament write stays `commitTournamentShoe`.
3. **Visibility**: the control is drawn ONLY from `GameRenderer::drawTournamentBanner`, which early-returns when no stage is live, and the Spec is `Scope::Tournament`, so it is ABSENT -- not greyed, not off-screen -- from the main menu, ordinary play, the Lab and the leaderboard. Asserted, not eyeballed: the case checks `0 rows in the default dump` at both 1280x720 and 1024x640 while the 4 shipped `tournament` rows stay unchanged.

## Non-vacuity proof (both breaks, both restored)

(a) `src/RoundEngine.cpp` -- the tournament branch of the pacing selection forced to the Slow delay for every index:

```
```

(b) `src/InputHandler.cpp` -- the `T` case deleted:

```
```

## Still red / carried over

- POSTCHECK 3 (`-le 8` against a 38-line baseline) is unsatisfiable by construction; this round's answer is the 38 -> 38 + empty-diff proof above, and the operator must re-author that check to a byte-identity form.
- The exit restore lands in `InputHandler::returnToMainMenu` gated on `"tournament mode"`; the pause menu's Quit-to-Menu does not route through it -- D5c owns widening that.
- Dealer reveal pacing, summary overlay duration and deal-animation scale stay keyed to `gameSpeed`; D5c (disable AutoPlay in tournaments) owns the rest of the speed surface.
- No `tools/visual_check/check_tournament*.py` resolves the `valuecontrol` section for the tournament screen; the on-screen check is a named follow-up (`tools/visual_check/harness.py:row_y(rows,"valuecontrol","tournament_tempo")`).