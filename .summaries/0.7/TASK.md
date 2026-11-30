# TASK: D5c — tournaments refuse AutoPlay, Hyper and Gamer, say so on screen, and restore the player's speed exactly on exit

## Files in scope
- `src/Game.cpp`
- `include/Game.hpp`
- `src/InputHandler.cpp`
- `include/InputHandler.hpp`
- `src/GameRenderer.cpp`
- `include/LayoutDump.hpp`
- `tests/test_tournament_mode.cpp`
- `.summaries/0.7/RESULT_D5c.md`

**DROPPED from the manifest's SCOPE**
- `src/Tournament.cpp` — D5b never landed: both its passes scored FAIL and its work is PRESERVED, uncommitted, at `/home/william-ament/.cache/hetero_phase/halted/D5b-20261130-000751`. Measured on this tree (`4c1c94d`): `grep -c tournamentSpeed include/Tournament.hpp` → **0**, so there is no tournament-owned speed on the run to write. The refusal gate lives in `Game`/`InputHandler`; the pure machine must stay untouched (milestone 4).
- `include/Tournament.hpp` — same reason: nothing this round reads or writes the machine, and the manifest's own HARD_RULES forbid rewriting it.
- `CMakeLists.txt` — `tests/test_tournament_mode.cpp` is already registered at `CMakeLists.txt:251`; this round appends cases to that TU and adds no new test TU, so the file is never changed. Declaring it would make `scope_complete` demand an edit that must not happen.

## Read first
Ranged reads only. Never open whole: `src/Game.cpp`, `src/InputHandler.cpp`, `src/GameRenderer.cpp`, `include/Game.hpp`, `tests/test_tournament_mode.cpp`, and **never open `include/nlohmann/json.hpp`** (229,993 tok, larger than your window — HTTP 400), `.summaries/0.4/CONTEXT.md`, `.summaries/0.6/METRICS.jsonl`, anything under `build/`. D5b failed on `forbidden_whole_reads`; do not repeat it. Estimated total ≈ 18,200 tok.

- `.summaries/0.7/RESULT_D5b.md` lines 1-12 — what D5b *would* have shipped (the `tournamentSpeed` index, the `T` key, the D0b `tournament_tempo` spec) and the fact it is **not in the tree**; this is why D5c clamps to a playable `GameSpeed` instead of handing over a tournament speed.
- `include/Constants.hpp` lines 1-30 and 108-121 — the `GameSpeed` enum `{Fast,Normal,Slow,AutoPlay,Hyper,Gamer}` and `GameTiming::isAutoPlaying` (the single source naming the three continuous-autoplay tiers). **Read-only: this file is in Do NOT touch.**
- `tests/test_tournament_mode.cpp` lines 1-30 — includes and the stdout-print precedent the per-speed table must copy (INFO only reaches the console on failure).
- `tests/test_tournament_mode.cpp` lines 165-352 — the fixtures you must reuse: `makeStageShoe`, `stageShoe(cutAtDealIndex)`, `playStageToCutCard`, `parkTableAtShoeEnd`, `keyEvent`.
- `tests/test_tournament_mode.cpp` lines 415-450 — the shipped banner contract `REQUIRE(lines.size() == 3)` / `lines[2] == "N: start the next stage"`; your refusal line must not break it.
- `tests/test_tournament_mode.cpp` lines 585-640 — the shipped layout case with `REQUIRE(baseRows.size() == 4)` at 1600x900/1600x1800 (the assertion your new named slot forces to 5).
- `tests/test_tournament_mode.cpp` lines 642-740 — the D5a block: `stageSpeeds[]`, `stageSpeedName`, `stageCfg()`, `driveUntilRoundOpens`, `stageGateReached`.
- `tests/test_tournament_mode.cpp` lines 955-1054 — the shipped layout case with `REQUIRE(rows.size() == 4)` at 1280x720/1024x640, the per-speed label loop at 1009-1016 (must stay green), and the N-key-at-AutoPlay case (the exit/restore pattern to mirror).
- `include/Game.hpp` lines 225-245, 255-265, 415-435, 770-790, 900-912 — `tournamentScreenLines()`, `gameSpeedForTest()/setGameSpeedForTest()`, the `canPlaceBets()/canAdvanceTournamentStage()` declaration shape to copy, `tournamentActive_` (where your new members go), `toastQueue`.
- `src/Game.cpp` lines 265-300 — `persistOnExit()` / `saveProgress()`: what an exit route writes.
- `src/Game.cpp` lines 345-370 — `Game::startTournamentSession()`: the entry point that must snapshot and clamp.
- `src/Game.cpp` lines 2215-2235 — `if (activePlayerIndex > 0 || GameTiming::isAutoPlaying(gameSpeed))`: the seat-NPC-isation the operator was stuck in.
- `src/Game.cpp` lines 2295-2330 — `canPlaceBets()` and `canAdvanceTournamentStage()`: the named-predicate shape `tournamentAllowsAutoPlay` must copy.
- `src/Game.cpp` lines 2475-2500 — `Game::tournamentScreenLines()`: the one pure accessor the screen, the dump and the tests all read.
- `src/Game.cpp` lines 2735-2761 — the autoplay shoe-boundary branch (proof the tournament plays the ordinary machine).
- `src/InputHandler.cpp` lines 44-70 — `returnToMainMenu(game, fromMode)`: the exit route that must restore the speed.
- `src/InputHandler.cpp` lines 205-235 — `case MenuOption::Tournament:` — the real entry path (`startTournamentSession()` then `appMode = AppMode::Tournament`).
- `src/InputHandler.cpp` lines 505-535 — `activatePauseOption`'s `QuitToMenu`: the tournament's second exit route.
- `src/InputHandler.cpp` lines 565-640 — `cycleGameSpeed()` (the 6-value order) and `adjustValue()`: the lever to gate.
- `src/InputHandler.cpp` lines 940-980 — `processTournamentEvents()`: Escape → `returnToMainMenu(game, "tournament mode")`, the route your restore test drives.
- `src/InputHandler.cpp` lines 1595-1645 — `processMenuEvents()`: the Left/Right speed keys and the wheel (main game, must keep all three).
- `src/InputHandler.cpp` lines 1715-1745 — the `isAutoPlaying` bail-out in `processGameEvents` (why an autoplay tournament seat is NPC-driven).
- `include/InputHandler.hpp` lines 17-35 and 100-160 — the public per-mode test doors (the convention) and the private `static void cycleGameSpeed(Game&, int)` your new door wraps.
- `src/GameRenderer.cpp` lines 1168-1240 — `drawTournamentBanner()`: the `lines`/`sizes[]`/`colors[]`/`keys[]` loop capped at 3, and `layoutdump::tournamentSlotYAt`.
- `include/LayoutDump.hpp` lines 95-125 and 175-205 — `tournamentSlotYAt()` (banner/stage/nextstage/leaderboard fractions) and the tournament section of `dump()`; your refusal line needs a 5th named key here.
- `include/Tournament.hpp` whole — proof the machine holds no speed value, and the pure surface you must not touch.

## Do exactly
1. **Write the failing tests FIRST and confirm they are red.** Append six cases to `tests/test_tournament_mode.cpp`, tag `"[Tournament][noautoplay]"`, names exactly:
   `Tournament:noautoplay: entering on AutoPlay leaves the human seat able to act`;
   `Tournament:noautoplay: entering on Hyper and Gamer leaves the human seat able to act`;
   `Tournament:noautoplay: the speed key inside a tournament never lands on AutoPlay, Hyper or Gamer`;
   `Tournament:noautoplay: the refusal is on screen by name at 1280x720 and 1024x640`;
   `Tournament:noautoplay: the player's speed is restored exactly on exit, for each refused speed`;
   `Tournament:noautoplay: the main game still reaches AutoPlay, Hyper and Gamer outside a tournament`.
   Every case runs under `test_support::IsolatedHome` with `Game game(true)` and `game.setDeck(stageShoe(45))`; set the speed with `setGameSpeedForTest` **before** `startTournamentSession(cfg)` (the clamp is an entry property). Case 3/6 drive a new public door `InputHandler::cycleGameSpeedForTest(int direction)`; case 4 reads `layoutdump::dump(1280,720)` / `dump(1024,640)` for the tournament row named **`noautoplay`**; case 5 exits with `InputHandler(game).processTournamentEvents(keyEvent(sf::Keyboard::Key::Escape))`. Build with `cmake --build build -j4` and **confirm red**: the unresolved symbols are `Game::tournamentAllowsAutoPlay`, `Game::tournamentSpeedRefusalLineForTest`, `InputHandler::cycleGameSpeedForTest` (compile-red, the D5b precedent) — paste the compiler output into the report. In the same pass, print the per-speed table to `std::cout`, one row per speed, prefixed `NO-AUTOPLAY-TABLE` with: entry speed, in-tournament `gameSpeedForTest()`, `GameTiming::isAutoPlaying`, `canPlaceBets()`, the refusal line, the speed after exit, and whether the main game reaches that speed. *(milestone 1)*
2. **The named predicate** — in `include/Game.hpp` declare `bool tournamentAllowsAutoPlay(GameSpeed speed) const;` beside `canAdvanceTournamentStage()` (lines 415-435) and define it in `src/Game.cpp` next to `canAdvanceTournamentStage()` (lines 2295-2330): returns `false` when `tournamentActive_` is true and `GameTiming::isAutoPlaying(speed)` is true, `true` otherwise. **The token `tournamentAllowsAutoPlay` must appear in `src/Game.cpp` only as real code — never in a comment there** (POSTCHECK 1 greps that file). *(milestone 6)*
3. **Refuse at entry** — in `Game::startTournamentSession` (`src/Game.cpp` 345-370), before delegating to `sessionLifecycle_`, snapshot `gameSpeedAtTournamentEntry_ = gameSpeed;` and set `tournamentSpeedSnapshot_ = true;`. If `!tournamentAllowsAutoPlay(gameSpeed)`, set `gameSpeed = GameSpeed::Normal;` and arm `tournamentSpeedRefusal_` with one ASCII line naming the refused speed and the replacement, e.g. `"AutoPlay is refused in a tournament - speed is Normal"` (build the name from a file-local `const char* speedName(GameSpeed)` in `Game.cpp`; no non-ASCII, U13). Add the members beside `tournamentActive_` (`include/Game.hpp` 770-790) and the accessors `tournamentSpeedRefusalLineForTest()` / `gameSpeedAtTournamentEntryForTest()` in the public block.
4. **Gate the lever** — in `InputHandler::cycleGameSpeed` (`src/InputHandler.cpp` 565-640), when `game.tournamentActive_` is true, step only through the three playable values `{Fast, Normal, Slow}` and, if the requested step would have landed on AutoPlay, Hyper or Gamer, arm the same refusal line. The 6-value `order[]` table itself is **not** edited. Add the public door `void cycleGameSpeedForTest(int direction) { cycleGameSpeed(game, direction); }` to `include/InputHandler.hpp` in the public test-door block (17-35), mirroring `openPracticeToolForTest()`.
5. **Restore exactly on exit** — add `void Game::restoreSpeedAfterTournament();` in `Game.cpp`: gated on `tournamentActive_ && tournamentSpeedSnapshot_`, it assigns `gameSpeed = gameSpeedAtTournamentEntry_;`, clears `tournamentSpeedRefusal_` and `tournamentSpeedSnapshot_`. Call it from `InputHandler::returnToMainMenu` (`src/InputHandler.cpp` 44-70, after `persistOnExit()`) and from `activatePauseOption`'s `QuitToMenu` case (505-535). `tournamentActive_` is cleared by `SessionLifecycle::beginExclusiveSession()` on every other entry (B25), so a stale snapshot can never fire outside a tournament — do not touch `src/SessionLifecycle.cpp`.
6. **Say so on screen, by name** — in `Game::tournamentScreenLines()` (`src/Game.cpp` 2475-2500) append the refusal line as a **4th** element only when armed (3 lines otherwise, so the shipped cases at 431 and 1015 stay green). In `include/LayoutDump.hpp` add key `"noautoplay"` to `tournamentSlotYAt` (`worldH * 0.1044f`, i.e. 94/900, clear of `nextstage` at 0.0822) and to the tournament key list in `dump()` (175-205). In `GameRenderer::drawTournamentBanner` (`src/GameRenderer.cpp` 1168-1240) extend `keys[]`/`sizes[]`/`colors[]` to 4 entries and the loop cap from 3 to 4. World units only, never window pixels.
7. **Minimal shipped-test edit** — in the two shipped layout cases change **only** the row count: `REQUIRE(baseRows.size() == 4)` → `== 5`, `REQUIRE(wideRows.size() == 4)` → `== 5` (lines 618-619) and `REQUIRE(rows.size() == 4)` → `== 5` (line 990). Every other character of the shipped `Tournament:stage:` / `Tournament:stage2:` cases stays byte-identical, and `src/Tournament.cpp` / `include/Tournament.hpp` stay untouched. Record the 4→5 edit in the report. *(milestone 4)*
8. **Write the report** at `.summaries/0.7/RESULT_D5c.md` (that path, never the repo-root `RESULT.md`). Its first non-heading line must start at column 0 with `NO-AUTOPLAY-RULE:` naming the boundary (`src/Game.cpp:<line>` of `tournamentAllowsAutoPlay`), the three refused values, the entry clamp, and the restore path (`src/InputHandler.cpp:<line>` in `returnToMainMenu` + `activatePauseOption`). Include: the verbatim red compiler output, the printed `NO-AUTOPLAY-TABLE` rows, the green `-R "Tournament:noautoplay:"` run, the 4→5 layout edit, and the three OPEN_DECISIONS answers — (a) **refuse + clamp to `Normal` + say so**, not a prompt, because D5b's tournament speed is not in the tree; (b) a tournament started from the main menu keeps **no** autoplay speed for its duration (the request is remembered and restored on exit) — there is no lobby/multiplayer path in the tree (`grep -rn 'Lobby\|Multiplayer' src` is empty); (c) the refusal is a **HUD banner line on the tournament screen at a named layout slot**, not a toast and not a blocking dialog (the toast queue has no `--print-layout` name, and the manifest demands a by-name resolution). *(milestone 2)*
9. **Re-run the full suite**: `cmake --build build -j4 && ctest --test-dir build --output-on-failure`, then `ctest --test-dir build -N | grep -c "Test *#"` (baseline today: **769** at `4c1c94d`; floor 686). Confirm the only durable tournament write is still `sessionLifecycle_.commitTournamentShoe` (`src/Game.cpp` 2387-2430 untouched) and that a tournament run leaves career stats untouched. *(milestone 5)*

## Acceptance
- The six `Tournament:noautoplay:` cases went **red first** (compile-red output in the report), printed the per-speed table, and are green: `ctest --test-dir build -R "Tournament:noautoplay:"` reports `100% tests passed`.
- A tournament never runs on AutoPlay, Hyper or Gamer: entering on each leaves `GameTiming::isAutoPlaying(gameSpeed)` false and `canPlaceBets()` true at the human seat.
- Pressing the speed lever inside a tournament never lands on AutoPlay, Hyper or Gamer.
- The refusal is on screen by name: the `noautoplay` tournament row resolves from `--print-layout` at 1280x720 **and** 1024x640, ASCII-only, naming the refused speed.
- On exit the player's speed is **exactly** what it was, for each of the three refused speeds.
- The main game keeps all three: outside a tournament the cycle reaches AutoPlay, Hyper and Gamer, and `include/Constants.hpp` is byte-identical (`grep -q AutoPlay include/Constants.hpp && grep -q Gamer include/Constants.hpp` green).
- The pure machine is untouched: `src/Tournament.cpp` / `include/Tournament.hpp` unmodified, every shipped `Tournament:stage:` / `Tournament:stage2:` case green, with only the two documented row-count numbers changed.
- `grep -q tournamentAllowsAutoPlay src/Game.cpp` is green and the token appears in no comment in that file; `RESULT.md` (folded from `.summaries/0.7/RESULT_D5c.md`) carries a `^NO-AUTOPLAY-RULE:` line.
- Suite count ≥ 686 and ≥ the 769 you started from; the developer's real profile md5 unchanged across the suite; `git status --porcelain` shows only the declared scope.

## Guardrails
- ONE item. No other Part A/Part B item, no "while I'm here" change.
- NO new `GameSpeed` value, NO new `AppMode`, NO new `MenuOption`. The main game KEEPS AutoPlay, Hyper and Gamer: this gates them at the tournament boundary, it does not delete them.
- The pure tournament machine is NOT rewritten; the existing stage-advance cases stay green and unedited.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`; the ONLY durable tournament write stays `commitTournamentShoe`; career stats untouched.
- WORLD UNITS, never window pixels; the refusal resolves BY NAME from `--print-layout` at 1280x720 and 1024x640. ASCII only into `sf::Text`. NEVER touch `~/.local/share/blackjack/saves/`. No per-test `$HOME` guard (the process-scope guard covers it).
- Gates RUN their cases (`ctest -R "<tag>" … | tail -4 | grep -q "100% tests passed"`); the floor only COUNTS tests (trap 32) and is the harness's number, never one you pick.
- A POSTCHECK greps a file for a token: do not write that token in a comment in that file (`tournamentAllowsAutoPlay` in `src/Game.cpp`).
- The report goes in `.summaries/0.7/RESULT_D5c.md` ONLY. Do NOT rewrite the repo-root `RESULT.md` — it is one shared file and a round that rewrites it erases its predecessors (C4a destroyed C2a's and C3b's).
- Ranged reads only for the big files; `READ_BUDGET` ≈ 25,000 tok measured as `wc -c / 4`.

## Do NOT touch
- `src/StatsDashboard.cpp`
- `src/Replay.cpp`
- `src/StrategyTrainer.cpp`
- `include/Constants.hpp`
- `include/nlohmann/json.hpp`
- `.summaries/0.4/CONTEXT.md`
- `.summaries/0.6/LEDGER.md`
- `.summaries/0.6/METRICS.jsonl`

## Carry over
- **D5b is NOT in the tree** (both passes FAIL, work PRESERVED at `/home/william-ament/.cache/hetero_phase/halted/D5b-20261130-000751`): no `tournamentSpeed`, no `T` key, no `tournament_tempo` control. D5c therefore clamps to `GameSpeed::Normal`; when D5b re-lands, its re-run must replace that clamp with the tournament's own speed and keep this gate.
- The window-close route (`src/InputHandler.cpp:677-686`, `Event::Closed`) saves and closes without restoring the speed, so a mid-tournament window close persists the clamped speed via `rememberTableSettings`; recorded in the report, not fixed here (no public test door for that path).
- The pause `QuitToMenu` restore is exercised by code inspection only — `processPauseEvents` and `activatePauseOption` are private with no public test door; a future round that adds one should assert the restore on that route too.
- The tournament layout section now has **5** named rows (`banner`, `stage`, `nextstage`, `noautoplay`, `leaderboard`); any future case that counts them must say 5.
- `tools/visual_check/` has no tournament script; the on-screen proof for this round is the by-name layout resolution at 1280x720/1024x640, and that limit is stated in the report.
- Suite baseline at dispatch: **769** tests at `4c1c94d`; floor 686 (measured at `c815905`).
