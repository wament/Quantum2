# RESULT: D5c -- tournaments refuse AutoPlay, Hyper and Gamer, say so on screen by name, and restore the player's speed exactly on exit

NO-AUTOPLAY-RULE: the boundary is `src/Game.cpp:2358` (`bool Game::tournamentAllowsAutoPlay(GameSpeed) const` -- false only when `tournamentActive_` is true AND `GameTiming::isAutoPlaying(speed)` is true, i.e. the three refused values `GameSpeed::AutoPlay`, `GameSpeed::Hyper`, `GameSpeed::Gamer`); the entry clamp is `src/Game.cpp:386` inside `Game::startTournamentSession` (snapshot `gameSpeedAtTournamentEntry_`/`tournamentSpeedSnapshot_` at `:378-379`, then the clamp `gameSpeed = GameSpeed::Normal` and the armed refusal line at `:386-392` once the session is live); the restore path is `src/InputHandler.cpp:61` (`game.restoreSpeedAfterTournament()` inside `InputHandler::returnToMainMenu`, right after `persistOnExit()`) and `src/InputHandler.cpp:537` (the same call in `activatePauseOption`'s `QuitToMenu` case), both gated on `tournamentActive_ && tournamentSpeedSnapshot_` inside `Game::restoreSpeedAfterTournament` (`src/Game.cpp:2371`).

## OPEN DECISIONS (answered before the code)

(a) **Refuse + clamp to `GameSpeed::Normal` + say so** -- NOT a prompt, and NOT a handover to D5b's tournament speed. D5b never landed: both its passes scored FAIL and its work is PRESERVED uncommitted at `/home/william-ament/.cache/hetero_phase/halted/D5b-20261130-000751`; measured on this tree (`4c1c94d`), `grep -c tournamentSpeed include/Tournament.hpp` is **0**, so there is no tournament-owned speed on the run to hand over. `Normal` is the playable tier the shipped `Tournament:stage:` / `Tournament:stage2:` cases already play at, so the clamp keeps every shipped case green. When D5b re-lands, its re-run replaces the clamp target and keeps this gate.

(b) A tournament entered from the main menu keeps **no** autoplay speed for its duration: the player's request is remembered at entry and restored EXACTLY on exit. There is no lobby/multiplayer path in the tree to answer for -- `grep -rn 'Lobby\|Multiplayer' src` is empty -- so "a tournament started from a lobby" reduces to "a tournament started from the main menu", which is the path `src/InputHandler.cpp:221` takes (`game.startTournamentSession()` then `appMode = AppMode::Tournament`), and it goes through the same clamp.

(c) The refusal is a **HUD banner line on the tournament screen at a named layout slot** (`noautoplay`), not a toast and not a blocking dialog. The toast queue (`include/Game.hpp:904`, fed only by `AchievementFeeder`) has no `--print-layout` name, so a toast could not resolve by name; a blocking dialog would need a new `MenuOption`/`AppMode`, which the guardrails forbid. The banner line comes from the one pure accessor `Game::tournamentScreenLines()` that the screen, the dump and the tests already share (rule 7).

## What changed (file:line)

- `include/Game.hpp:266-270` -- the public test doors `gameSpeedAtTournamentEntryForTest()` / `tournamentSpeedRefusalLineForTest()` beside `gameSpeedForTest()`.
- `include/Game.hpp:442` -- the declaration `bool tournamentAllowsAutoPlay(GameSpeed speed) const;` beside `canAdvanceTournamentStage()` (`:435`).
- `include/Game.hpp:466` -- `void restoreSpeedAfterTournament();` beside `persistOnExit()` (`:460`).
- `include/Game.hpp:810-812` -- the members `gameSpeedAtTournamentEntry_`, `tournamentSpeedSnapshot_`, `tournamentSpeedRefusal_` beside `tournamentActive_` (`:795`).
- `src/Game.cpp:353-369` -- the file-local `speedName(GameSpeed)` (the only naming site; ASCII only, U13).
- `src/Game.cpp:373-392` -- `Game::startTournamentSession`: snapshot `gameSpeedAtTournamentEntry_` / `tournamentSpeedSnapshot_` at `:378-379` BEFORE the session is built, then clamp + arm the refusal at `:386-392` once it is live (the predicate is tournament-scoped; `SessionLifecycle` sets `tournamentActive_` as the last thing its own startTournamentSession does, `src/SessionLifecycle.cpp:88`, and the session's build never reads `gameSpeed`, so no round is dealt at the refused tier).
- `src/Game.cpp:2358-2364` -- the named predicate, next to `canAdvanceTournamentStage()` (`:2313`).
- `src/Game.cpp:2371-2377` -- `Game::restoreSpeedAfterTournament()`: gated on `tournamentActive_ && tournamentSpeedSnapshot_`, assigns `gameSpeed = gameSpeedAtTournamentEntry_`, clears the refusal and the snapshot.
- `src/Game.cpp:2556-2562` -- `Game::tournamentScreenLines()` appends the refusal as a **4th** element only when armed (3 lines otherwise, so the shipped cases at `tests/test_tournament_mode.cpp:431` and `:1015` stay green).
- `src/InputHandler.cpp:61` -- `returnToMainMenu` calls the restore after `persistOnExit()`.
- `src/InputHandler.cpp:537` -- `activatePauseOption`'s `QuitToMenu` case calls the same restore.
- `src/InputHandler.cpp:582-599` -- the file-local `speedNameOf(GameSpeed)` for the lever's refusal line.
- `src/InputHandler.cpp:619-637` -- `InputHandler::cycleGameSpeed`: the gate at `:624-637` (`if (game.tournamentActive_)`, the playable three at `:626`, the refusal armed at `:636`). The 6-value `order[]` table (`:594`) is NOT edited.
- `include/InputHandler.hpp:30` -- the public door `void cycleGameSpeedForTest(int direction) { cycleGameSpeed(game, direction); }` in the public test-door block, mirroring `openPracticeToolForTest()`.
- `include/LayoutDump.hpp:111-112` -- `tournamentSlotYAt` key `"noautoplay"` at `worldH * 0.1044f` (94/900, clear of `nextstage` at 0.0822).
- `include/LayoutDump.hpp:194` -- the tournament key list is now `{"banner", "stage", "nextstage", "noautoplay", "leaderboard"}` (5 named rows).
- `src/GameRenderer.cpp:1193-1201` -- `drawTournamentBanner`: `sizes[]`/`colors[]`/`keys[]` extended to 4 entries and the loop cap 3 -> 4; world units only.
- `tests/test_tournament_mode.cpp:1056-1405` -- the D5c block: the six `Tournament:noautoplay:` cases (names exactly as the manifest demands, at `:1147`, `:1189`, `:1217`, `:1268`, `:1330`, `:1376`) plus the `NO-AUTOPLAY-TABLE` printer and the shared fixtures (`refusedSpeeds`, `playableSpeeds`, `noautoplaySpeedName`, `liveGameSpeed`, `expectedRefusal`).
- `tests/test_tournament_mode.cpp:618-619` and `:990` -- the ONLY shipped-test edit: `REQUIRE(baseRows.size() == 4)` / `REQUIRE(wideRows.size() == 4)` -> `== 5`, `REQUIRE(rows.size() == 4)` -> `== 5`. Every other character of the shipped `Tournament:stage:` / `Tournament:stage2:` cases is byte-identical; `src/Tournament.cpp` / `include/Tournament.hpp` untouched.

## Red first (the D5b precedent: compile-red on the unresolved symbols)

The six cases were appended BEFORE any implementation existed. Compiling only the test TU (`cmake --build build -j1 --target 'tests/test_tournament_mode.o'`) failed with exactly the three unresolved symbols the manifest names:

```
tests/test_tournament_mode.cpp:1120:46: error: 'class Game' has no member named 'tournamentSpeedRefusalLineForTest'; did you mean 'std::string Game::tournamentSpeedRefusal_'? (not accessible from this context)
tests/test_tournament_mode.cpp:1121:36: error: 'class Game' has no member named 'gameSpeedAtTournamentEntryForTest'; did you mean 'GameSpeed Game::gameSpeedAtTournamentEntry_'? (not accessible from this context)
tests/test_tournament_mode.cpp:1132:23: error: 'class InputHandler' has no member named 'cycleGameSpeedForTest'; did you mean 'static void InputHandler::cycleGameSpeed(Game&, int)'? (not accessible from this context)
tests/test_tournament_mode.cpp:1169:24: error: 'class Game' has no member named 'tournamentAllowsAutoPlay'
tests/test_tournament_mode.cpp:1207:28: error: 'class Game' has no member named 'tournamentAllowsAutoPlay'
```

(The full red log is at `/tmp/red.log`; the same run also reports the private-member errors for `gameSpeedAtTournamentEntry_` / `tournamentSpeedRefusal_`, i.e. the accessors do not exist yet.)

## The NO-AUTOPLAY-TABLE (printed to stdout, one row per speed)

```
NO-AUTOPLAY-TABLE Fast | entry tournament | in-tournament speed Fast | isAutoPlaying false | canPlaceBets true | refusal "" | speed after exit Fast | entry snapshot Fast | main game reaches it true
NO-AUTOPLAY-TABLE Normal | entry tournament | in-tournament speed Normal | isAutoPlaying false | canPlaceBets true | refusal "" | speed after exit Normal | entry snapshot Normal | main game reaches it true
NO-AUTOPLAY-TABLE Slow | entry tournament | in-tournament speed Slow | isAutoPlaying false | canPlaceBets true | refusal "" | speed after exit Slow | entry snapshot Slow | main game reaches it true
NO-AUTOPLAY-TABLE AutoPlay | entry tournament | in-tournament speed Normal | isAutoPlaying false | canPlaceBets true | refusal "AutoPlay is refused in a tournament - speed is Normal" | speed after exit AutoPlay | entry snapshot AutoPlay | main game reaches it true
NO-AUTOPLAY-TABLE Hyper | entry tournament | in-tournament speed Normal | isAutoPlaying false | canPlaceBets true | refusal "Hyper is refused in a tournament - speed is Normal" | speed after exit Hyper | entry snapshot Hyper | main game reaches it true
NO-AUTOPLAY-TABLE Gamer | entry tournament | in-tournament speed Normal | isAutoPlaying false | canPlaceBets true | refusal "Gamer is refused in a tournament - speed is Normal" | speed after exit Gamer | entry snapshot Gamer | main game reaches it true
```

## The runs (commands, exit codes)

- `cmake --build build -j4 > /tmp/b.log 2>&1` -> **exit 0** (green build; `/tmp/b.log` ends `[100%] Built target Blackjack2Tests`, `grep -cE 'error:' /tmp/b.log` = 0).
- `ctest --test-dir build -R "Tournament:noautoplay:" --output-on-failure > /tmp/t1.log 2>&1` -> **exit 0**, `100% tests passed, 0 tests failed out of 6`.
- `ctest --test-dir build -R "Tournament:" --output-on-failure > /tmp/t2.log 2>&1` -> **exit 0**, `100% tests passed, 0 tests failed out of 25` (every shipped `Tournament:stage:` / `Tournament:stage2:` case stays green with only the two documented row-count numbers changed).
- `ctest --test-dir build -j4 --output-on-failure > /tmp/t.log 2>&1` -> **exit 0**, `100% tests passed, 0 tests failed out of 775`, `Total Test time (real) = 536.58 sec`.
- `ctest --test-dir build -N | grep -c "Test *#"` -> **775** (baseline at dispatch was **769** at `4c1c94d`; the +6 are exactly the new `Tournament:noautoplay:` cases; floor 686).
- `grep -q tournamentAllowsAutoPlay src/Game.cpp` -> green; the token appears at `src/Game.cpp:386` (the call) and `:2358` (the definition) only -- never in a comment in that file (the comment at `:380-383` names the predicate's declaration site without the token).
- `grep -q AutoPlay include/Constants.hpp && grep -q Gamer include/Constants.hpp` -> green; `include/Constants.hpp` is byte-identical (never opened for editing, never in `git status`).
- `git status --porcelain` shows only the declared scope: `include/Game.hpp`, `include/InputHandler.hpp`, `include/LayoutDump.hpp`, `src/Game.cpp`, `src/GameRenderer.cpp`, `src/InputHandler.cpp`, `tests/test_tournament_mode.cpp` (plus the harness's own `.summaries/0.7/*` bookkeeping, which this round did not write).

## The 4 -> 5 layout edit (milestone 4)

The tournament layout section now has **5** named rows (`banner`, `stage`, `nextstage`, `noautoplay`, `leaderboard`). The two shipped layout cases were changed ONLY in their row counts: `tests/test_tournament_mode.cpp:618-619` (`baseRows`/`wideRows` 4 -> 5) and `:990` (`rows` 4 -> 5). Any future case that counts them must say 5.

## Still red / carried over

- Nothing is red: the full suite is 775/775 green and every acceptance grep above is green.
- The window-close route (`src/InputHandler.cpp:677-686`, `Event::Closed`) saves and closes WITHOUT restoring the speed, so a mid-tournament window close persists the clamped `Normal` via `rememberTableSettings`. Recorded, not fixed here: that path has no public test door (rule 9 -- no new door outside the declared scope).
- The pause `QuitToMenu` restore is exercised by code inspection only -- `processPauseEvents` and `activatePauseOption` are private with no public test door; a future round that adds one should assert the restore on that route too.
- `tools/visual_check/` has no tournament script, so this round's on-screen proof is the by-name layout resolution at 1280x720 / 1024x640 (case 4), and that limit is stated here.
- The only durable tournament write is still `sessionLifecycle_.commitTournamentShoe` (`src/Game.cpp:2387-2430` untouched -- `git diff src/Game.cpp` contains no `commitTournamentShoe` line); career stats stay untouched (the shipped `Tournament: a stage shoe is recorded on the career file and never touches career stats` case is green).

## Proof the operator can run

`ctest --test-dir build -R "Tournament:noautoplay:" 2>&1 | tail -4 | grep -q "100% tests passed"` and `ctest --test-dir build -N | grep -c "Test *#"` (expect 775). The `--print-layout` handle on the refusal row is `layoutdump::dump(1280.f, 720.f)` / `dump(1024.f, 640.f)` -- the `tournament\t-1\tnoautoplay` row at `worldH * 0.1044f`; the harness's own `--print-layout` flag reaches the same `layoutdump::dump` (rule 9: this round ran no harness).