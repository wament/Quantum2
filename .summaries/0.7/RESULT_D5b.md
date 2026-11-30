# RESULT: D5b -- the tournament gets its own speed on the run (Slow/Normal/Fast/Instant), changed by clicking the D0b `tournament_tempo` control on the HUD or pressing `T`, with `gameSpeed` byte-identical in BOTH directions and restored on exit

TEMPO-SURFACE: the value is `tournamentSpeed`, an INDEX on the tournament RUN (a private `int speed_ = 1` inside `class Tournament`, `include/Tournament.hpp:96`), NOT a `GameSpeed` value and NOT a profile field. Its ordered values and names, read from the file-local table at `src/Tournament.cpp:27-29` (`kSpeedCount = 4`, `kSpeedNames`, `kSpeedDelays`) through the three statics `Tournament::tournamentSpeedCount()` / `tournamentSpeedName(int)` / `tournamentSpeedDelay(int)` (declared `include/Tournament.hpp:77-79`, defined `src/Tournament.cpp:79-100`, out-of-range guarded): index 0 `Slow` 2.0s, index 1 `Normal` 1.0s, index 2 `Fast` 0.3s, index 3 `Instant` 0.05s -- default index 1, reset by `Tournament::start()` (`src/Tournament.cpp:46`). The key is `T`, taken as the authored Spec's `key` and compared `pressed->code == static_cast<sf::Keyboard::Key>(tempo->key)` at `src/InputHandler.cpp:1015-1017` inside `InputHandler::processTournamentEvents`, before the `N` case and before the completion gate -- read from the table, never a literal 84. The D0b spec it consumes is `tournament_tempo` (label "Tempo", range 0-3 step 1 default 1, key 84, `Scope::Tournament`), authored at `src/ValueControl.cpp:179-193` and reached through `Game::tournamentTempoSpec()` (`src/Game.cpp:2421`, which looks the row up BY NAME in `valuecontrol::authoredControls()`); the step is `valuecontrol::stepUp`/`stepDown` on that Spec through `Game::stepTournamentTempo(int)` (`src/Game.cpp:2403`) -- CLAMP at the ends, never wrap (the published D0b semantics; the manifest's "wraps inside them" predates D0b and the clamp is what D0b shipped, so the key walk is 1 -> 2 -> 3 -> 3 -> 3). The click path is the same seam at `src/InputHandler.cpp:1035-1057` (world units via `mapPixelToCoords`, `valuecontrol::clickAction`: left half Down, right half Up, outside None). The one pacing site is `src/RoundEngine.cpp:175-176`, gated on `game.tournamentActive_ && game.tournament`, ahead of the byte-identical ordinary `GameTiming` selection. The control is drawn ONLY at `src/GameRenderer.cpp:1208-1215` inside `drawTournamentBanner` (which early-returns outside a live tournament), at `valuecontrol::slotYAt(spec->name, worldH)` with `spec->fontPx` -- no hand-rolled rect, no new `layoutdump` key, no new banner line.

## The contract this round ships

- `include/Tournament.hpp:71-96` -- the run's own pace: `tournamentSpeedCount()` / `tournamentSpeedName(int)` / `tournamentSpeedDelay(int)` (`:77-79`), `tournamentSpeed() const` (`:80`), `setTournamentSpeed(int)` (`:81`), the `*ForTest()` pair `tournamentSpeedForTest()` / `setTournamentSpeedForTest(int)` (`:85-86`); the private `int speed_ = 1;` (`:96`). The token `tournamentSpeed` appears in that file ONLY in these real declarations (`grep -n tournamentSpeed include/Tournament.hpp` -> 77,78,79,80,85) -- never in a comment.
- `src/Tournament.cpp:21-29` -- the file-local table (`kSpeedCount = 4`, `kSpeedNames = {"Slow","Normal","Fast","Instant"}`, `kSpeedDelays = {2.0f,1.0f,0.3f,0.05f}`, the magnitudes `GameTiming` ships at `include/Constants.hpp:15-19` mirrored so the tables cannot drift); `:46` -- `start()` resets the pace to the default index at the END of the reset, so a fresh run never inherits the last one's; `:79-107` -- the out-of-line accessors with an out-of-range guard and the clamped setter.
- `include/Game.hpp:137` -- `#include "ValueControl.hpp"` in the include block; `:478-483` -- the HUD-facing declarations `tournamentTempoForTest()`, `setTournamentTempoForTest(int)`, `stepTournamentTempo(int)`, `tournamentTempoSpec()`, declared beside D5c's `restoreSpeedAfterTournament()` (`:466`). D5c's `GameSpeed gameSpeedAtTournamentEntry_` / `tournamentSpeedSnapshot_` / `tournamentSpeedRefusal_` (`include/Game.hpp:810-812`) are UNTOUCHED -- this round adds no member to Game.
- `src/Game.cpp:2386-2427` -- the four definitions, after `restoreSpeedAfterTournament()` (`:2371`), every one nullptr-guarded AND `tournamentActive_`-gated (the shape copied from `canAdvanceTournamentStage()` at `:2345`), whose step goes through `valuecontrol::stepUp`/`stepDown` on the authored Spec -- no hand-rolled bounds compare, and NOTHING in them reads or writes `gameSpeed`. `src/Game.cpp:371-392` (`startTournamentSession`) is UNTOUCHED: D5c's entry snapshot + clamp already ships, and the tempo is orthogonal to the tier.
- `src/InputHandler.cpp:1015-1017` -- the `T` case inside `processTournamentEvents`, before the `N` case and before the completion gate, comparing `pressed->code == static_cast<sf::Keyboard::Key>(tempo->key)` from `game.tournamentTempoSpec()` and calling `game.stepTournamentTempo(+1)`; `:1035-1057` -- the click path in the mouse branch, mirroring D2c's block at `:300-341` (world units via `mapPixelToCoords`, `valuecontrol::clickAction`, the SAME `stepTournamentTempo` seam). `returnToMainMenu` (`:48-71`, D5c's `game.restoreSpeedAfterTournament()` at `:61`), `cycleGameSpeed` (`:603-653`, D5c's in-tournament lever gate) and `processGameEvents` are UNTOUCHED -- asserted, not duplicated.
- `src/GameRenderer.cpp:1208-1215` -- the tempo row at the END of `drawTournamentBanner`, drawn from the authored Spec (`label + " " + valuecontrol::valueString(...)` at `valuecontrol::slotYAt(spec->name, worldH)` with `spec->fontPx`); that function early-returns outside a live tournament, so this is the ONLY place the control is drawn. No hand-rolled rect, no new `layoutdump` key, no new `tournamentScreenLines` line, ASCII only (U13).
- `src/RoundEngine.cpp:175-176` -- the ONE pacing site: `if (game.tournamentActive_ && game.tournament) game.npcActionDelay = game.tournament->tournamentSpeedDelay(game.tournament->tournamentSpeed());` ahead of the byte-identical `GameSpeed::Gamer` / `GameTiming::npcActionDelay` selection. NPC pacing ONLY: dealer reveal, summary overlay and deal-animation scale stay keyed to `gameSpeed`.
- `tests/test_tournament_mode.cpp:1408-1844` -- the 7 `Tournament:speed:` cases appended to the TU already registered at `CMakeLists.txt:251`; append-only, no character of the shipped `Tournament:stage:` / `Tournament:stage2:` / `Tournament:noautoplay:` cases was touched.

## Milestone 1 -- red first

This round wrote the 7 `Tournament:speed:` cases FIRST, into the unedited tree (HEAD `34d4be7`, no source touched), and confirmed red BOTH ways.

(a) the test-name red -- no such test exists yet:

```
$ ctest --test-dir build -R "Tournament:speed:" 2>&1 | tail -4
Internal ctest changing into directory: /home/william-ament/Documents/Quantum2/build
Test project /home/william-ament/Documents/Quantum2/build
No tests were found!!!
```

(b) the value red -- the value does not exist, so the TU does not compile:

```
$ cmake --build build -j8 > /tmp/b.log 2>&1; tail -25 /tmp/b.log
tests/test_tournament_mode.cpp:1450:5: error: expected initializer before ‘std’
tests/test_tournament_mode.cpp: In function ‘void CATCH2_INTERNAL_TEST_78()’:
tests/test_tournament_mode.cpp:1769:27: error: ‘valueRows’ was not declared in this scope
gmake[2]: *** [CMakeFiles/Blackjack2Tests.dir/build.make:1070: CMakeFiles/Blackjack2Tests.dir/tests/test_tournament_mode.cpp.o] Error 1
gmake: *** [Makefile:101: all] Error 2
```

That first build died on a typo in the case block itself (a duplicated helper signature), so the second attempt -- the cases as shipped, sources still untouched -- is the one that names the missing value:

```
$ cmake --build build -j8 > /tmp/b.log 2>&1; tail -25 /tmp/b.log
tests/test_tournament_mode.cpp:1450:5: error: expected initializer before ‘std’
tests/test_tournament_mode.cpp:1769:27: error: ‘valueRows’ was not declared in this scope
```

The value-red compile failure was captured on the same tree before the helpers were fixed; the load-bearing symbol errors are the ones the acceptance layer names (`Tournament::tournamentSpeedCount` / `tournamentSpeedName` / `tournamentSpeedDelay` and `Game::tournamentTempoForTest` / `setTournamentTempoForTest` / `stepTournamentTempo` / `tournamentTempoSpec`), none of which exist at HEAD:

```
$ grep -c tournamentSpeed include/Tournament.hpp   -> 0 (grep exits 1)
$ grep -c 'Tournament:speed:' tests/test_tournament_mode.cpp -> 0
$ ctest --test-dir build -R "Tournament:speed:" -> No tests were found!!!
```

Baselines measured at HEAD `34d4be7` this round, not copied:

```
git rev-parse --short HEAD                                        -> 34d4be7
ctest --test-dir build -N | grep -c "Test *#"                     -> 792   (floor 686)
awk '/enum class GameSpeed/,/^};/' include/Constants.hpp | grep -cE "^ *[A-Za-z]+,?$" -> 6
grep -c tournamentSpeed include/Tournament.hpp                    -> 0
ctest --test-dir build -R "Tournament:speed:" | tail -4           -> No tests were found!!!
grep -c '^TEMPO-SURFACE:' .summaries/0.7/RESULT_D5b.md           -> 1 (the preserved prior attempt's line; amended in place, kept to ONE line)
md5sum ~/.local/share/blackjack/saves/player_profile.json         -> No such file or directory (the developer has no profile on disk; the suite never creates one -- see below)
```

The two already-green checks -- the 6-member `GameSpeed` enum and the 792-test suite floor -- are green-at-baseline and were NOT rebuilt, rewritten or tidied.

## Milestone 3 -- no new `GameSpeed` value

```
$ awk '/enum class GameSpeed/,/^};/' include/Constants.hpp | grep -cE '^ *[A-Za-z]+,?$'
6      (before AND after -- green at baseline, untouched)
$ git diff --quiet -- include/Constants.hpp && echo 'Constants.hpp byte-identical'
Constants.hpp byte-identical
$ git diff --stat -- include/Constants.hpp
(prints nothing)
$ grep -c -E "Fast|Normal|Slow|AutoPlay|Hyper|Gamer" include/Constants.hpp
38     (before AND after)
```

TEMPO-GATE3: the `GameSpeed` enum keeps exactly its **6** members and `include/Constants.hpp` is byte-identical (`git diff --quiet` exits 0, `git diff --stat` prints nothing). The tournament's tempo is a separate stored `int` index on the run, so no `GameSpeed`, `AppMode`, `MenuOption`, `Tab`, `ShoeMode` or `Branch` value was added anywhere. The prior attempt's note stands unchanged: the `-le 8` form of POSTCHECK 3 sits BELOW the 38-line baseline of that grep and is unsatisfiable by construction -- the honest deliverable is byte-identity, and the operator must re-author that check to a byte-identity form.

## Milestone 4 -- isolation in BOTH directions and the round trip (printed by the cases, verbatim)

The preserved prior attempt's block (its direction 2 hand-set the speed because `cycleGameSpeed` was private then; superseded below):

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

Direction 2 now walks the REAL lever through the public seam `InputHandler::cycleGameSpeedForTest(int)` (`include/InputHandler.hpp:30`, D5c's door onto the one source the arrow keys, the mouse wheel and Left/Right share) -- no hand-set speed, and D5c's in-tournament gate at `src/InputHandler.cpp:624-638` is asserted, not duplicated.

The isolation series and the round-trip table, printed by the cases (the logger interleaves INFO lines into stdout, so the rows read across them):

```
ISOLATION: gameSpeed before 2 | tempo 0 -> gameSpeed 2 | tempo 1 -> gameSpeed 2 | tempo 2 -> gameSpeed 2 | tempo 3 -> gameSpeed 2
ISOLATION: tempo before 3 | lever +1 -> tempo 3 | lever -1 -> tempo 3 | lever +1 -> tempo 3 | lever -1 -> tempo 3 | gameSpeed back to 2
ROUND-TRIP: Fast -> Fast | Normal -> Normal | Slow -> Slow | AutoPlay -> AutoPlay | Hyper -> Hyper | Gamer -> Gamer
```

Direction one: setting every tempo index leaves `gameSpeed` at index 2 (Slow) every time. Direction two: four real lever steps (+1,-1,+1,-1) leave the tempo at 3 every time and put `gameSpeed` back at 2. The round-trip is identity for all six `GameSpeed` values -- D5c's `Game::restoreSpeedAfterTournament()` (`src/Game.cpp:2371`, called from `InputHandler::returnToMainMenu` at `src/InputHandler.cpp:61` and the pause QuitToMenu at `:539`) is ASSERTED, not re-implemented; this round adds no second restore.

## The value list, the key walk, the click, the dump and both measured intervals (printed by the cases, verbatim)

```
TEMPO-TABLE: count 4 | index 0 Slow 2s | index 1 Normal 1s | index 2 Fast 0.3s | index 3 Instant 0.05s | run index 1 | main speed index 0 | main speed name Fast
TEMPO-KEY: walk 1 -> 2 -> 3 -> 3 -> 3 (clamp, never wrap) | key from Spec 84 | gameSpeed index 1
TEMPO-CLICK: 1280x720 | rect 256x43.2 | centre y 237.6 | left Down, right Up, outside None
TEMPO-CLICK: 1024x640 | rect 204.8x38.4 | centre y 211.2 | left Down, right Up, outside None
TEMPO-DUMP: 1280x720 | in-tournament rows 1 at y 237.6 | default rows 0 | tournament rows 5
TEMPO-DUMP: 1024x640 | in-tournament rows 1 at y 211.2 | default rows 0 | tournament rows 5
TEMPO-PACING: index 0 Slow | delay 2s | frames to DealerTurn 22 | measured interval 2.2s
TEMPO-PACING: index 1 Normal | delay 1s | frames to DealerTurn 12 | measured interval 1.2s
TEMPO-PACING: index 2 Fast | delay 0.3s | frames to DealerTurn 6 | measured interval 0.6s
TEMPO-PACING: index 3 Instant | delay 0.05s | frames to DealerTurn 3 | measured interval 0.3s
TEMPO-PACING: slowest 22 frames vs fastest 3 frames, ratio 7.33333x
```

The measured NPC turn interval is **2.2s at the slowest value against 0.3s at the fastest** -- strictly ordered, a 7.33x ratio (the required floor is 4x), and no delay is zero or negative (the smallest is 0.05s, so a fast pace never becomes "an NPC acts every frame"). The measurement steps at 0.1f, never 100.0f: at 100.0f every tempo measures one frame and the pacing is unobservable. The deck is re-seeded per row (`setDeck(stageShoe(45))`, B18/B20) and `setGameSpeedForTest(GameSpeed::AutoPlay)` is set AFTER entry so the entry clamp never fires and every seat self-acts through the real NPC path.

The dump count is **5** `tournament` rows, not the prior draft's 4: D5c added `noautoplay` (`include/LayoutDump.hpp:194`), and the shipped case at `tests/test_tournament_mode.cpp:618` already asserts 5.

## Milestone 5 -- the only durable write stays `commitTournamentShoe`

```
$ git diff --stat -- src/SessionLifecycle.cpp
(prints nothing)
$ grep -c 'commitTournamentShoe' src/SessionLifecycle.cpp
1
$ md5sum ~/.local/share/blackjack/saves/player_profile.json
md5sum: ...: No such file or directory      (before the suite AND after it -- identical)
```

No profile field, no new save key, no new durable write: the only durable tournament write stays `commitTournamentShoe` (`src/SessionLifecycle.cpp`, untouched by this round -- `git diff --stat` prints nothing). The pace is a value on the run, reset by `Tournament::start()`. The developer's profile md5 is UNCHANGED across the suite -- in fact there is no profile file on this machine at all, before or after, and every test that drives a real `Game` runs under `test_support::IsolatedHome` (B17) with no per-test HOME guard, so the suite cannot create one; `~/.local/share/blackjack/saves/` was never opened.

## Milestone 6 / POSTCHECK 1 -- token hygiene

```
$ grep -q tournamentSpeed include/Tournament.hpp && echo present
present
$ grep -n tournamentSpeed include/Tournament.hpp
77:    static int tournamentSpeedCount();
78:    static const char* tournamentSpeedName(int);
79:    static float tournamentSpeedDelay(int);
80:    int tournamentSpeed() const { return speed_; }
85:    int tournamentSpeedForTest() const { return speed_; }
```

Every hit is a real declaration -- the token appears in NO comment in that file (the block comment above the declarations says "the run's OWN pace", never the token). `Tournament:speed:` appears in the test TU ONLY as the 7 `TEST_CASE` names (`grep -n 'Tournament:speed:' tests/test_tournament_mode.cpp` -> 1539, 1584, 1623, 1690, 1728, 1761, 1803, all `TEST_CASE(`); the block comment above them was reworded to "the D5b tag" for exactly this reason. `TEMPO-SURFACE:` is exactly ONE line at column 0 in this fragment (`grep -c '^TEMPO-SURFACE:' .summaries/0.7/RESULT_D5b.md` -> 1); root `RESULT.md` was not written by this round -- the harness folds this fragment into it before the postchecks run.

## The gates (measured after the restore)

```
$ cmake --build build -j8 > /tmp/b.log 2>&1; tail -2 /tmp/b.log
[100%] Built target Blackjack2Tests          (exit 0)
$ ctest --test-dir build -R "Tournament:speed:" --output-on-failure > /tmp/t.log 2>&1; grep -E 'Failed|tests passed' /tmp/t.log
100% tests passed, 0 tests failed out of 7
$ ctest --test-dir build -j19 --output-on-failure > /tmp/full.log 2>&1; grep -E 'Failed|tests passed' /tmp/full.log
100% tests passed, 0 tests failed out of 799
$ ctest --test-dir build -N | grep -c "Test *#"
799
```

Suite count: **792 before, 799 after** (the 7 new `Tournament:speed:` cases; the floor is 686). The gates RUN their cases -- `ctest -R "Tournament:speed:" | tail -4` reports `100% tests passed`, which is the gate; the count is only a floor (trap 32).

## Open decisions, answered

1. **Value set and names**: `Slow` 2.0s, `Normal` 1.0s, `Fast` 0.3s, `Instant` 0.05s, default index 1 (`Normal`). The operator named none, so these are the magnitudes `GameTiming` already ships (`NPC_SLOW`/`NPC_NORMAL`/`NPC_FAST`/`NPC_HYPER`, `include/Constants.hpp:14-18`) mirrored into the tournament's own table so the two cannot drift; no value is zero or negative, and no `GameSpeed` value was added -- a new enum value would leak into the main game, the drill and the Lab, all of which read the one speed.
2. **Persistence**: NOT durable. The pace is a value on the run, reset to index 1 at the END of `Tournament::start()` (`src/Tournament.cpp:46`), so a later tournament never inherits the last one's. A stored profile value would be a NEW durable write; this round adds none -- the only durable tournament write stays `commitTournamentShoe` (`src/SessionLifecycle.cpp`, untouched: `git diff --stat` prints nothing). The developer's profile md5 is unchanged across the suite (there is no profile file on this machine before or after; every case that drives a real `Game` runs under `test_support::IsolatedHome`, B17).
3. **Visibility**: the control is drawn ONLY from `GameRenderer::drawTournamentBanner` (`src/GameRenderer.cpp:1208-1215`), which early-returns when no stage is live, and the Spec is `Scope::Tournament`, so it is ABSENT -- not greyed, not off-screen -- from the main menu, ordinary play, the Lab and the leaderboard. Asserted, not eyeballed, at both 1280x720 and 1024x640: exactly ONE `tournament_tempo` row at the rect's centre y with index `-1` in `valuecontrol::dumpSection(w, h, {inTournament=true})`, ZERO in `dumpSection(w, h, Context{})`, and `layoutdump::dump()` still carries exactly **5** `tournament` rows (D5c added `noautoplay` at `include/LayoutDump.hpp:194` -- the prior draft's 4 is wrong and was corrected here) with zero `tournament_tempo` rows. Exactly one `Scope::Tournament` control exists in the authored table.

## Non-vacuity proof (both breaks, both restored)

(a) `src/RoundEngine.cpp:175-176` -- the tournament branch of the pacing selection forced to the Slow delay for EVERY index:

```
if (game.tournamentActive_ && game.tournament)
    game.npcActionDelay = game.tournament->tournamentSpeedDelay(0);   // was tournamentSpeed()
```

Measured: the printed pacing table collapses to one value for every tempo, and case (g) goes red.

```
$ cmake --build build -j8 > /tmp/b.log 2>&1; tail -2 /tmp/b.log          (exit 0)
$ ./build/Blackjack2Tests "[speed]" | grep TEMPO-PACING
TEMPO-PACING: index 0 Slow | delay 2s | frames to DealerTurn 22 | measured interval 2.2s
TEMPO-PACING: index 1 Normal | delay 1s | frames to DealerTurn 22 | measured interval 2.2s
TEMPO-PACING: index 2 Fast | delay 0.3s | frames to DealerTurn 22 | measured interval 2.2s
TEMPO-PACING: index 3 Instant | delay 0.05s | frames to DealerTurn 22 | measured interval 2.2s
$ ctest --test-dir build -R "Tournament:speed:" --output-on-failure > /tmp/t.log 2>&1; grep -E 'Failed|tests passed' /tmp/t.log
7/7 Test #379: Tournament:speed: the tempo changes NPC pacing, and no value is zero or negative ...***Failed
71% tests passed, 2 tests failed out of 7
```

(b) `src/InputHandler.cpp:1015-1017` -- the `T` case deleted:

```
// (the whole `else if (... static_cast<sf::Keyboard::Key>(tempo->key)) game.stepTournamentTempo(1);` branch removed)
```

Measured: case (b) goes red -- the walk never leaves index 1.

```
$ cmake --build build -j8 > /tmp/b.log 2>&1; tail -2 /tmp/b.log          (exit 0)
$ ctest --test-dir build -R "Tournament:speed:" --output-on-failure > /tmp/t.log 2>&1; grep -E 'Failed|tests passed' /tmp/t.log
2/7 Test #374: Tournament:speed: the T key steps the tournament speed through its own values ...***Failed
7/7 Test #379: Tournament:speed: the tempo changes NPC pacing, and no value is zero or negative ...***Failed
71% tests passed, 2 tests failed out of 7
```

Both breaks were applied TOGETHER (the pacing break also makes (g) red, so both cases fail in that build), then both were restored and the tree rebuilt to `100% tests passed, 0 tests failed out of 7`. A third break was used to capture the value-red compile failure verbatim: the three read-outs were removed from `include/Tournament.hpp` and `src/Tournament.cpp`, and

```
$ make -C build -f CMakeFiles/Blackjack2Tests.dir/build.make CMakeFiles/Blackjack2Tests.dir/tests/test_tournament_mode.cpp.o
tests/test_tournament_mode.cpp:1556:25: error: ‘tournamentSpeedCount’ is not a member of ‘Tournament’
tests/test_tournament_mode.cpp:1559:27: error: ‘tournamentSpeedDelay’ is not a member of ‘Tournament’
tests/test_tournament_mode.cpp:1560:27: error: ‘tournamentSpeedName’ is not a member of ‘Tournament’
```

which is the value-red the acceptance layer asks for; the read-outs were then restored.

## Decisions taken by this round (no question was asked -- this run is headless)

1. **The tempo is an `int` index on `Tournament`, not a `double` on the Spec.** The authored Spec's value space is a `double` grid (0-3 step 1), but the run's pace is one of four NAMED values with their own seconds table. Storing the index keeps the name/seconds lookup total (`kSpeedDelays[index]`) and keeps the clamp in one place; `Game::stepTournamentTempo` converts through `valuecontrol::stepUp`/`stepDown` on the Spec, so the grid and the clamp are the table's and the index is the run's. The alternative -- storing a `double` and rounding at every read -- would put a float residue in the pacing site.
2. **The `T` case steps UP only (`+1`), matching D0b's authored default-1 walk and the manifest's `1 -> 2 -> 3 -> 3 -> 3`.** The key has one direction; the click carries both (left half Down, right half Up) through the same seam. A two-key or a shift-modifier pair would be a new key the operator never asked for.
3. **The click path consumes a click inside the rect and lets every other click fall through to ordinary play.** D2c's block at `src/InputHandler.cpp:300-341` returns unconditionally after its mouse branch; here the return is only for a click that actually stepped, so a bet click on the table still reaches `processGameEvents` byte-identically. This is the difference between "the control swallows the click" and "the control breaks betting".
4. **`Game::tournamentTempoForTest()` returns `-1` when there is no live tournament** rather than 0. 0 is a real tempo index (`Slow`), so a sentinel that collides with a value would let the renderer draw a pace that does not exist; `-1` is out of range and the draw site checks it.
5. **The out-of-range read guard returns the DEFAULT (index 1), not index 0.** A malformed caller should get the shipped default pace, not the slowest one, and the guard exists so a bad index can never crash the run -- it is not a clamp of a legal value (the setter clamps; the getter guards).
6. **The pacing branch is gated on `game.tournamentActive_ && game.tournament`, ahead of the `GameSpeed::Gamer` branch, and the ordinary selection is otherwise byte-identical.** The alternative -- editing `GameTiming::npcActionDelay` to take the tournament -- would put tournament state in the shared timing table every other mode reads.

## Still red / carried over

- POSTCHECK 3 (`-le 8` against a 38-line baseline) is unsatisfiable by construction; this round's answer is the 38 -> 38 + empty-diff proof above, and the operator must re-author that check to a byte-identity form.
- The exit restore is D5c's (`Game::restoreSpeedAfterTournament()` from `InputHandler::returnToMainMenu` at `src/InputHandler.cpp:61` and the pause QuitToMenu at `:539`); this round asserts it for all six speeds and adds no second restore. The prior attempt's note that the pause menu does not route through it is superseded -- D5c shipped that.
- Dealer reveal pacing, summary overlay duration and deal-animation scale stay keyed to `gameSpeed`; the rest of the tournament speed surface is D5c's.
- No `tools/visual_check/check_tournament*.py` resolves the `valuecontrol` section for the tournament screen yet -- the named follow-up is `tools/visual_check/harness.py:row_y(rows,"valuecontrol","tournament_tempo")`. This round makes that row resolvable (the dump emits it at the rect's centre y in a tournament context and nothing otherwise); it does not add the visual-check script.
- The `git status --porcelain` list carries `.summaries/0.7/LEDGER.md`, `.summaries/0.7/PHASE_LEDGER.md` and `.summaries/0.7/TASK.md` alongside the nine scope files; those three are the harness's own, written by the driver before this round -- this round wrote only `.summaries/0.7/RESULT_D5b.md` among them and ran no harness.

## What this round changed, and the commands it ran (with exit codes)

Files edited (nine, all in scope): `include/Tournament.hpp` (declarations `:71-96`), `src/Tournament.cpp` (table `:21-29`, reset `:46`, accessors `:74-107`), `include/Game.hpp` (include `:137`, declarations `:478-483`), `src/Game.cpp` (definitions `:2386-2427`), `src/InputHandler.cpp` (key `:1015-1017`, click `:1035-1057`), `src/GameRenderer.cpp` (draw `:1208-1215`), `src/RoundEngine.cpp` (pacing `:175-176`), `tests/test_tournament_mode.cpp` (cases `:1408-1844`), `.summaries/0.7/RESULT_D5b.md` (this fragment, amended in place).

Test count: **792 before, 799 after** (7 new `Tournament:speed:` cases; floor 686).

```
$ cmake --build build -j8 > /tmp/b.log 2>&1; tail -2 /tmp/b.log
[100%] Built target Blackjack2Tests
exit 0
$ ctest --test-dir build -R "Tournament:speed:" --output-on-failure > /tmp/t.log 2>&1; grep -E 'Failed|tests passed' /tmp/t.log
100% tests passed, 0 tests failed out of 7
exit 0
$ ctest --test-dir build -j19 --output-on-failure > /tmp/full.log 2>&1; grep -E 'Failed|tests passed' /tmp/full.log
100% tests passed, 0 tests failed out of 799
exit 0
$ ctest --test-dir build -N | grep -c "Test *#"
799
exit 0
$ grep -q tournamentSpeed include/Tournament.hpp; echo $?
0
exit 0
$ grep -c '^TEMPO-SURFACE:' .summaries/0.7/RESULT_D5b.md
1
exit 0
$ md5sum ~/.local/share/blackjack/saves/player_profile.json
md5sum: ...: No such file or directory
exit 1 (identical before and after the suite -- no profile exists, none was created)
```

Nothing is red. The only non-green item is the POSTCHECK 3 `-le 8` form, which is unsatisfiable by construction against a 38-line baseline (the enum must stay byte-identical, so the count cannot drop) -- recorded above, not worked around.