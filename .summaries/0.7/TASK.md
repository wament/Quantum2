# TASK: D5b — a tournament-only speed on the tournament run, changed by clicking the D0b `tournament_tempo` control or pressing `T`, with `gameSpeed` byte-identical in both directions

## Files in scope
- include/Tournament.hpp
- src/Tournament.cpp
- include/Game.hpp
- src/Game.cpp
- src/InputHandler.cpp
- src/GameRenderer.cpp
- src/RoundEngine.cpp
- tests/test_tournament_mode.cpp
- .summaries/0.7/RESULT_D5b.md

**DROPPED from the manifest's SCOPE**
- `include/Constants.hpp` — this round must NOT change it: the guard postcheck counts the `GameSpeed` enum MEMBERS (6 today) and goes red on a 7th value, and the tournament speed is required to live in `Tournament.hpp`. Declaring it would make `scope_complete` demand an edit that the guard forbids.
- `CMakeLists.txt` — no new test TU: the cases go in the already-registered `tests/test_tournament_mode.cpp` (`CMakeLists.txt:251`). Declaring it would make `scope_complete` demand an edit that never happens.

## Read first
Read ONLY these ranges. Never open a whole file, and never open `src/GameRenderer.cpp`, `src/Game.cpp`, `src/InputHandler.cpp`, `include/Game.hpp`, `include/nlohmann/json.hpp`, `.summaries/0.4/CONTEXT.md`, `.summaries/0.6/METRICS.jsonl` or `.summaries/0.7/LEDGER.md` outside the ranges below — the last round failed `read_budget` + `forbidden_whole_reads` for exactly this. Total ≈ 88,400 bytes ≈ 22,100 tokens.
- include/Tournament.hpp lines 1-76 — the whole controller; where `tournamentSpeed` must be declared (postcheck 1 greps this file)
- src/Tournament.cpp lines 1-87 — `start()` and the file-local table namespace where the value table lands
- include/Constants.hpp lines 1-50 — the 6-member `GameSpeed` enum and `GameTiming`'s NPC delay magnitudes to mirror
- include/Constants.hpp lines 110-121 — `GameTiming::isAutoPlaying`, the three tiers a tournament refuses
- include/ValueControl.hpp lines 42-145 — D0b's published `Scope`, `Spec`, `StepResult`, `Context`, `rect`/`clickAction`/`slotYAt`/`dumpSection` signatures (this header is DO NOT TOUCH — consume as published)
- src/ValueControl.cpp lines 95-135 — `rect`/`hit`/`clickAction`: left half Down, right half Up, outside None
- src/ValueControl.cpp lines 155-200 — `authoredControls()`, including the already-authored `tournament_tempo` row (label "Tempo", 0-3 step 1 default 1, key 84 'T', `Scope::Tournament`)
- src/ValueControl.cpp lines 215-252 — `slotYAt` (rect centre) and `dumpSection` (the `valuecontrol\t-1\<name>\<y>` lines)
- include/LayoutDump.hpp lines 99-130 — `tournamentSlotYAt`, the 5 shipped tournament rows
- include/LayoutDump.hpp lines 185-205 — the tournament section and the `valuecontrol` append at the end of `dump()` (default `Context{}` ⇒ the tempo row is ABSENT)
- include/InputHandler.hpp lines 15-50 — the public test seams: `processTournamentEvents`, `cycleGameSpeedForTest`
- include/Game.hpp lines 130-150 — the include block (where a `ValueControl.hpp` include goes)
- include/Game.hpp lines 255-300 — `gameSpeedForTest`/`setGameSpeedForTest`, the D5c entry-snapshot accessor, the `*ForTest()` convention
- include/Game.hpp lines 390-400 — the tournament `*ForTest()` accessors
- include/Game.hpp lines 430-445 — `canAdvanceTournamentStage`, `tournamentAllowsAutoPlay`, `restoreSpeedAfterTournament` (D5c, shipped)
- include/Game.hpp lines 615-630 — the friend list (`RoundEngine`, `InputHandler`, `GameRenderer` are friends of `Game`)
- include/Game.hpp lines 710-725 — `std::unique_ptr<Tournament> tournament;`
- include/Game.hpp lines 785-820 — `npcActionDelay`, `tournamentActive_`, and D5c's `gameSpeedAtTournamentEntry_` / `tournamentSpeedSnapshot_` / `tournamentSpeedRefusal_`
- src/Game.cpp lines 352-400 — `speedName` and `startTournamentSession` (D5c's entry snapshot + clamp, already shipped)
- src/Game.cpp lines 2309-2385 — `canPlaceBets`, `canAdvanceTournamentStage`, `tournamentAllowsAutoPlay`, `restoreSpeedAfterTournament`: the nullptr-guarded, tournament-gated seam shape to copy
- src/Game.cpp lines 2545-2570 — `tournamentScreenLines` (3 lines + the armed refusal as a 4th)
- src/Game.cpp lines 1495-1515 — `update()`'s RoundEngine delegation (the tournament plays like Playing)
- src/InputHandler.cpp lines 44-72 — `returnToMainMenu`: D5c ALREADY calls `game.restoreSpeedAfterTournament()` here
- src/InputHandler.cpp lines 295-345 — D2c's authored-control CLICK pattern (`mapPixelToCoords` → world, `valuecontrol::clickAction`)
- src/InputHandler.cpp lines 400-420 — D2c's authored-KEY pattern (compare `pressed->code == static_cast<sf::Keyboard::Key>(s.key)`, never a literal)
- src/InputHandler.cpp lines 600-660 — `cycleGameSpeed` and D5c's in-tournament lever gate (the 6-value table is not edited)
- src/InputHandler.cpp lines 1000-1025 — `processTournamentEvents`: where the `T` case and the click path go, before the completion gate
- src/GameRenderer.cpp lines 1171-1205 — `drawTournamentBanner`: the ONLY place the control is drawn (it early-returns outside a live tournament)
- src/RoundEngine.cpp lines 155-195 — the ONE NPC pacing site (`npcActionDelay` selection)
- tests/test_tournament_mode.cpp lines 1-40 — includes and the file's helper-namespace convention
- tests/test_tournament_mode.cpp lines 275-355 — `stageShoe`, `playStageToCutCard`, `parkTableAtShoeEnd`, `keyEvent` (reuse, do not rebuild)
- tests/test_tournament_mode.cpp lines 585-645 — the 4-tab dump parser (`rowsOf`) and the world-unit doubling assertion
- tests/test_tournament_mode.cpp lines 690-735 — `stageCfg()`, `driveUntilRoundOpens`, the per-speed table pattern
- tests/test_tournament_mode.cpp lines 1026-1075 — the `N`-key-at-a-parked-table case: the key-handling precedent
- tests/test_tournament_mode.cpp lines 1068-1150 — the D5c helper namespace (`refusedSpeeds`, `liveGameSpeed`, the printed-table recipe)
- tests/test_tournament_mode.cpp lines 1330-1405 — the shipped D5c exit-restore case: the exit contract you must not duplicate
- .summaries/0.7/RESULT_D5b.md lines 1-16 — the prior attempt's `TEMPO-SURFACE:` line and contract list (a preserved copy of the halted round; amend, do not rewrite from scratch)
- .summaries/0.7/RESULT_D5b.md lines 141-163 — the three open decisions as previously answered, and the carried-over notes
- .summaries/0.7/RESULT_D0b.md lines 1-8 — D0b's published `CONTROL-SURFACE:` block: the exact Spec/step/rect/dump contract this item consumes

## Do exactly
0. **State first, in the report, before any code.** `git rev-parse --short HEAD`, `ctest --test-dir build -N | grep -c "Test *#"` (measured 792 today; floor 686), `awk '/enum class GameSpeed/,/^};/' include/Constants.hpp | grep -cE "^ *[A-Za-z]+,?$"` (6), `grep -c tournamentSpeed include/Tournament.hpp` (0), `ctest --test-dir build -R "Tournament:speed:" 2>&1 | tail -4` (`No tests were found!!!`), `grep -c '^TEMPO-SURFACE:' RESULT.md` (0). Record the two already-green checks as green-at-baseline and DO NOT rebuild, rewrite or tidy anything that satisfies them: the 6-member enum and the suite floor.
1. **Write the failing test FIRST and confirm it is red.** Append the cases to `tests/test_tournament_mode.cpp`, every name starting `Tournament:speed:` with tags `[Tournament][speed]`. **First red test id: `Tournament:speed: the run carries its own speed, distinct from gameSpeed`.** Confirm red two ways and paste both outputs into the report: (a) `ctest --test-dir build -R "Tournament:speed:" 2>&1 | tail -4` → `No tests were found!!!`; (b) `cmake --build build -j8` → compile failure naming `Tournament::tournamentSpeedCount` / `tournamentSpeedName` / `tournamentSpeedDelay` (the value does not exist). Cases, in this order:
   - (a) *the run carries its own speed, distinct from `gameSpeed`*: set `gameSpeed` to Fast BEFORE `startTournamentSession`, then require the run's own index to be its own default (1) and `!= game.gameSpeedForTest()`; require the count is 4 and the names are `Slow`, `Normal`, `Fast`, `Instant`; require every delay `> 0.0f`; print `TEMPO-TABLE:` with the count, each index, name and seconds, and the run's index vs the main speed's index.
   - (b) *the `T` key steps the tournament speed through its own values*: drive the real key through `InputHandler::processTournamentEvents(keyEvent(static_cast<sf::Keyboard::Key>(spec.key)))` — read the key from the authored Spec, never a literal `84` — and require the walk `1 → 2 → 3 → 3 → 3` (D0b's `stepUp`/`stepDown` **CLAMP, never wrap**; the manifest's "wraps inside them" predates D0b — record that deviation in the report). Require the key still works from `parkTableAtShoeEnd(game)`, and that `gameSpeedForTest()` never moved.
   - (c) *the HUD control's click steps the tournament speed*: at 1280x720 and 1024x640, `valuecontrol::rect` is non-empty, `clickAction` is Down on the left half, Up on the right half, None outside; feed each through the SAME step seam the key takes; require clamp at the ends.
   - (d) *BI-DIRECTIONAL ISOLATION*: capture `gameSpeedForTest()`, set every tournament speed index, require `gameSpeed` unchanged each time; then walk the real lever with `InputHandler::cycleGameSpeedForTest(±1)` (public seam, `include/InputHandler.hpp:30`) and require the tournament index unchanged and `gameSpeed` back where it started. Print both series.
   - (e) *entering and leaving a tournament leaves `gameSpeed` exactly as it was*: for all six `GameSpeed` values, enter, step the tempo, drive the machine, exit via `processTournamentEvents(keyEvent(Escape))`, require `gameSpeedForTest() == the entry value`. **D5c's `Game::restoreSpeedAfterTournament()` already does this from `returnToMainMenu` (`src/InputHandler.cpp:59`) and the pause QuitToMenu (`:539`) — assert it, do NOT add a second restore.**
   - (f) *the control resolves BY NAME in the tournament section and is ABSENT elsewhere*: at 1280x720 and 1024x640, `valuecontrol::dumpSection(w, h, {inTournament=true})` has exactly one `tournament_tempo` row at the rect's centre y with index `-1`; `dumpSection(..., Context{})` has ZERO; `layoutdump::dump()` still has exactly **5** `tournament` rows (D5c added `noautoplay` — the prior draft asserted 4 and that assertion is now wrong) and zero `tournament_tempo` rows; require exactly one `Scope::Tournament` control exists.
   - (g) *the tempo changes NPC pacing, and no value is zero or negative*: for each index, headless `Game(true)`, `startTournamentSession(stageCfg())`, set the index, `setDeck(stageShoe(45))` (re-seed every row, B18/B20), `setGameSpeedForTest(GameSpeed::AutoPlay)` AFTER entry so every seat self-acts, and step time at **0.1f** (not 100.0f — at 100.0f every tempo measures one frame and the pacing is unobservable). Measure frames to `RoundState::DealerTurn`; require the slowest strictly exceeds the fastest and by ≥ 4x; print each index's frames and measured interval.
2. **The value lives on the run.** In `include/Tournament.hpp` add, in the public section beside the existing read-outs: `static int tournamentSpeedCount();`, `static const char* tournamentSpeedName(int);`, `static float tournamentSpeedDelay(int);`, `int tournamentSpeed() const { return speed_; }`, `void setTournamentSpeed(int);`, and the `*ForTest()` pair `tournamentSpeedForTest()` / `setTournamentSpeedForTest(int)`. Add `int speed_ = 1;` in the private block. **The token `tournamentSpeed` must appear ONLY in these real declarations in that file — never in a comment** (postcheck 1 greps the file). In `src/Tournament.cpp` add the file-local table `kSpeedCount = 4`, `kSpeedNames = {"Slow","Normal","Fast","Instant"}`, `kSpeedDelays = {2.0f, 1.0f, 0.3f, 0.05f}` (the magnitudes `GameTiming` already ships at `include/Constants.hpp:15-19`, mirrored so the tables cannot drift), the out-of-line accessors with an out-of-range guard, a clamped setter, and `speed_ = 1;` at the end of `start()` so a fresh run never inherits the last one's pace.
3. **Game's HUD-facing seam** (the shape copied from `canAdvanceTournamentStage()`, `src/Game.cpp:2309`): declare in `include/Game.hpp` `int tournamentTempoForTest() const;`, `void setTournamentTempoForTest(int);`, `void stepTournamentTempo(int direction);`, `const valuecontrol::Spec* tournamentTempoSpec() const;` and add `#include "ValueControl.hpp"` to the include block at `:130-150`. Define all four in `src/Game.cpp` after `restoreSpeedAfterTournament()`: every one nullptr-guarded AND `tournamentActive_`-gated, so ordinary play never reaches any of it; `stepTournamentTempo` steps through `valuecontrol::stepUp`/`stepDown` on the authored Spec (the grid, the clamp and the on-screen control cannot drift; no hand-rolled bounds compare); `tournamentTempoSpec()` looks the row up BY NAME in `valuecontrol::authoredControls()`. **Nothing in Game reads or writes `gameSpeed`.**
4. **The pacing site** — `src/RoundEngine.cpp:171-174`: insert one branch ahead of the existing selection, `if (game.tournamentActive_ && game.tournament) game.npcActionDelay = game.tournament->tournamentSpeedDelay(game.tournament->tournamentSpeed());` then `else if (game.gameSpeed == GameSpeed::Gamer) ...` unchanged. NPC pacing only: dealer reveal, summary overlay and deal-animation scale stay keyed to `gameSpeed`.
5. **The key and the click** — `src/InputHandler.cpp`, inside `processTournamentEvents` (`:1000-1025`): add the `T` case BEFORE the `N` case and before the completion gate, comparing `pressed->code == static_cast<sf::Keyboard::Key>(tempo->key)` from `game.tournamentTempoSpec()`, calling `game.stepTournamentTempo(+1)`; and add the click path in the mouse branch, mirroring D2c's block at `:300-345` (world units via `mapPixelToCoords`, `valuecontrol::clickAction`, the SAME `stepTournamentTempo` seam). Do not touch `returnToMainMenu`, `cycleGameSpeed`, `processGameEvents` or any other mode's handler.
6. **The draw** — `src/GameRenderer.cpp`, at the end of `drawTournamentBanner` (`:1171-1205`): if `g.tournamentTempoSpec()` is non-null, draw `label + " " + valuecontrol::valueString(...)` at `valuecontrol::slotYAt(spec->name, worldH)` with `spec->fontPx`. No hand-rolled rect, no new `layoutdump` key, no new banner line in `tournamentScreenLines`, ASCII only (U13).
7. **Amend `.summaries/0.7/RESULT_D5b.md`** (that file, NOT root `RESULT.md` — root is shared and one round already destroyed its predecessors). Keep ONE line starting exactly `TEMPO-SURFACE:` at column 0 (the harness folds this fragment into root `RESULT.md` before the postchecks run, which is what makes the `^TEMPO-SURFACE:` check pass), naming the value, its ordered values and seconds, the key, and the D0b Spec it consumes. Answer the three open decisions: (a) the value set and names — `Slow` 2.0s / `Normal` 1.0s / `Fast` 0.3s / `Instant` 0.05s, default index 1, the operator named none; (b) persistence — NOT durable, reset by `Tournament::start()`, and say plainly that a stored profile value would be a NEW durable write and this round adds none (the only durable tournament write stays `commitTournamentShoe`); (c) visibility — drawn only from `drawTournamentBanner`, `Scope::Tournament`, ABSENT from the default dump, asserted at both sizes. Record the red-first outputs, the printed value list, both measured intervals, the isolation series, the round-trip table, and the non-vacuity proof (break the RoundEngine branch → case (g) goes red; delete the `T` case → case (b) goes red; restore both).
8. **Re-run the full suite**: `cmake --build build -j8 && ctest --test-dir build --output-on-failure`, then `ctest --test-dir build -N | grep -c "Test *#"`, then the five postcheck command lines verbatim. `md5sum ~/.local/share/blackjack/saves/player_profile.json` before and after the suite.

## Acceptance
- The `Tournament:speed:` cases went red first (both red kinds printed), print the value list and both measured intervals, and `ctest --test-dir build -R "Tournament:speed:" 2>&1 | tail -4` reports `100% tests passed`.
- `grep -q tournamentSpeed include/Tournament.hpp` succeeds, and the token appears in that file only in real declarations.
- The tournament has its own speed on the run; `T` cycles it; the click steps it (left half down, right half up); the control resolves BY NAME at 1280x720 and 1024x640 in a tournament context and is ABSENT from the default dump.
- `gameSpeed` is byte-identical in BOTH directions and across a tournament round-trip; `include/Constants.hpp`'s `GameSpeed` enum still has exactly 6 members and is byte-identical.
- The only durable write stays `commitTournamentShoe`; the developer's profile md5 is unchanged across the suite.
- `.summaries/0.7/RESULT_D5b.md` carries a line starting `TEMPO-SURFACE:` (the harness folds it into root `RESULT.md`, where the postcheck greps it).
- Suite count at or above the starting 792 and at or above the floor 686; `git status --porcelain` shows only the nine scope files.

## Guardrails
- Gates RUN their cases: `ctest -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. The test COUNT is a floor, never the gate (trap 32).
- NO new `GameSpeed` value, NO new `AppMode`, NO new `MenuOption`, NO new `Tab`/`ShoeMode`/`Branch` value. The tournament speed is a separate stored value on the tournament run.
- The control is D0b's, consumed as published: do not hand-roll a rect, do not re-declare a stepper, do not edit `include/ValueControl.hpp` or `src/ValueControl.cpp`, do not add an authored row.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`; re-seed the deck after any case that crosses a shoe boundary (B18/B20); every test driving a real `Game` runs under `test_support::IsolatedHome` (B17), with NO per-test HOME guard.
- WORLD UNITS, never window pixels; the control resolves BY NAME at 1280x720 and 1024x640. ASCII only into `sf::Text`. NEVER touch `~/.local/share/blackjack/saves/`.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file (`tournamentSpeed` in `Tournament.hpp`; `TEMPO-SURFACE:` only in the report fragment; `Tournament:speed:` only in `TEST_CASE` names).
- READ_BUDGET: read only the ranges above (~22,100 tokens of a ~126,241 window). Do not open a whole file.
- Do not rewrite root `RESULT.md`. Do not run any git mutation (`git apply`, `checkout`, `stash`, `rm`, `commit`) — the harness commits. Do not restore the halted cache copy; the tree already contains D5c's shipped boundary and the prior report.
- Do not start any other Part A / Part B item, and write nothing outside the declared scope.

## Do NOT touch
- src/StatsDashboard.cpp
- src/Replay.cpp
- src/StrategyTrainer.cpp
- include/ValueControl.hpp
- include/nlohmann/json.hpp
- .summaries/0.4/CONTEXT.md
- .summaries/0.6/LEDGER.md
- .summaries/0.6/METRICS.jsonl
- include/Constants.hpp (the 6-member `GameSpeed` enum and the `GameTiming` tables stay byte-identical)
- CMakeLists.txt (the test TU is registered at `:251`)
- src/InputHandler.cpp's `returnToMainMenu` restore and `cycleGameSpeed` lever gate (D5c shipped them; assert them, do not duplicate)
- RESULT.md (root — the harness's to fold)

## Carry over
- The prior attempt is preserved at `/home/william-ament/.cache/hetero_phase/halted/D5b-20261130-000751`; it failed on `read_budget`, `forbidden_whole_reads` and `coder_finished_clean`, NOT on a postcheck — the code shape in it is sound, the reading discipline was not.
- Its `tests/test_tournament_mode.cpp` block asserted **4** `tournament` dump rows; D5c added `noautoplay`, so the shipped count is **5** (`include/LayoutDump.hpp:193`, asserted at `tests/test_tournament_mode.cpp:615`).
- Its `InputHandler::returnToMainMenu` restore is now redundant: D5c's `Game::restoreSpeedAfterTournament()` already runs from `returnToMainMenu` (`src/InputHandler.cpp:59`) and the pause QuitToMenu (`:539`).
- D5c clamps the RUN to a playable tier at entry and arms the refusal line; D5b's tempo is orthogonal — the tempo drives NPC pacing, the tier drives the human seat's ability to act.
- Dealer reveal pacing, summary overlay duration and deal-animation scale remain keyed to `gameSpeed`; the rest of the tournament speed surface is D5c's.
- No `tools/visual_check/check_tournament*.py` resolves the `valuecontrol` section for the tournament screen yet — the named follow-up is `tools/visual_check/harness.py:row_y(rows,"valuecontrol","tournament_tempo")`.
