STAGE-GATE2: src/RoundEngine.cpp:52-58 — RoundEngine::tick's autoplay auto-bet block prices the human wager with Constants::MINIMUM_BET (=10, include/Constants.hpp:233) while Game::confirmBet refuses anything below Game::activeMinBet() (src/Game.cpp:2121-2123, =15 from stage 2 on), so at AutoPlay/Hyper/Gamer the stage-2 floor (15) refuses the 10-unit auto-wager and the round stays parked in RoundState::PlaceBets with gameState == Started — which in turn makes the N key a no-op (src/Game.cpp:2438 bails on `Started`). Secondary gate: src/RoundEngine.cpp:35-48 answers a parked tournament shoe with startNewShoe() (ShoeMode::Regular at src/Game.cpp:1263, gameRules_.numDecks = 6 -> 313 cards, floor back to MINIMUM_BET), never the seam.

# RESULT: D5a — tournament stages advance at EVERY game speed

## 1. The measured per-speed table (printed by the case, BEFORE any source edit)

Command: `./build/Blackjack2Tests "Tournament:stage2: the per-speed table names the state reached and the gate that blocked it"`

```
STAGE-GATE-TABLE Normal   | stage 2 | gameState Started | roundState PlaceBets | wager 15 | activeMinBet 15 | canAdvance false | selfDealt false | blocking gate none
STAGE-GATE-TABLE AutoPlay | stage 2 | gameState Started | roundState PlaceBets | wager 10 | activeMinBet 15 | canAdvance false | selfDealt false | blocking gate RoundEngine::tick auto-bet priced below activeMinBet (src/RoundEngine.cpp:52-58)
STAGE-GATE-TABLE Hyper    | stage 2 | gameState Started | roundState PlaceBets | wager 10 | activeMinBet 15 | canAdvance false | selfDealt false | blocking gate RoundEngine::tick auto-bet priced below activeMinBet (src/RoundEngine.cpp:52-58)
STAGE-GATE-TABLE Gamer    | stage 2 | gameState Started | roundState PlaceBets | wager 10 | activeMinBet 15 | canAdvance false | selfDealt false | blocking gate RoundEngine::tick auto-bet priced below activeMinBet (src/RoundEngine.cpp:52-58)
```

Read of the table: at every speed the machine REACHES the boundary (stage 2, a fresh
4-deck Tournament shoe, activeMinBet 15) — the stage counter moves on its own. What
does NOT happen at the three autoplay tiers is the next hand: the human seat is driven
by RoundEngine, whose auto-bet block prices the wager at the table minimum (10), and
`Game::confirmBet` refuses anything below the stage floor (15), so the round never
leaves `PlaceBets` (`selfDealt false`, `wager 10`). At Normal the block is gated out
and the manual driver reaches the boundary with a legal 15-unit seat.

## 2. The verbatim RED output (recorded BEFORE any source edit)

Command: `ctest --test-dir build -R "Tournament:stage2:"`

```
Internal ctest changing into directory: /home/william-ament/Documents/Quantum2/build
Test project /home/william-ament/Documents/Quantum2/build
    Start 361: Tournament:stage2: a full autoplay run opens stage 2 and deals its first hand at every autoplay speed
1/4 Test #361: Tournament:stage2: a full autoplay run opens stage 2 and deals its first hand at every autoplay speed ...***Failed    0.14 sec
    Start 362: Tournament:stage2: the per-speed table names the state reached and the gate that blocked it
2/4 Test #362: Tournament:stage2: the per-speed table names the state reached and the gate that blocked it .............   Passed    0.14 sec
    Start 363: Tournament:stage2: autoplay never converts a parked tournament stage into an ordinary shoe
3/4 Test #363: Tournament:stage2: autoplay never converts a parked tournament stage into an ordinary shoe ..............***Failed    0.10 sec
    Start 364: Tournament:stage2: the N key opens stage 2 at AutoPlay speed
4/4 Test #364: Tournament:stage2: the N key opens stage 2 at AutoPlay speed ............................................   Passed    0.10 sec

50% tests passed, 2 tests failed out of 4

Total Test time (real) =   0.51 sec

The following tests FAILED:
	361 - Tournament:stage2: a full autoplay run opens stage 2 and deals its first hand at every autoplay speed (Failed)
	363 - Tournament:stage2: autoplay never converts a parked tournament stage into an ordinary shoe (Failed)
Errors while running CTest
```

The failing assertions, verbatim from the case output (all three autoplay tiers, same
three lines):

```
test_tournament_mode.cpp:781: FAILED: CHECK( opened != 0 )                       with expansion: 0 != 0
test_tournament_mode.cpp:782: FAILED: CHECK( game.roundStateForTest() != RoundState::PlaceBets )   with expansion: 0 != 0
test_tournament_mode.cpp:783: FAILED: CHECK( game.testHand(0, 0).getBet() >= game.activeMinBet() ) with expansion: 10 >= 15
```

Baseline before the work: `grep -c 'Tournament:stage2:' tests/test_tournament_mode.cpp` -> 0,
`grep -c canAdvanceTournamentStage include/Game.hpp` -> 0, `grep -c '^STAGE-GATE2:' RESULT.md` -> 0,
`ctest --test-dir build -N | grep -c "Test *#"` -> 763, `ctest --test-dir build -R "Tournament:stage2:"` -> `No tests were found!!!`

## 3. The autoplay question, answered from the measured gate

**Does it have anything to do with being on autoplay? YES.** The measured gate is
`src/RoundEngine.cpp:52-58`: at AutoPlay/Hyper/Gamer the human seat's wager is priced
by `RoundEngine::tick` with `Constants::MINIMUM_BET` (=10) — a constant, not the table's
floor — while `Game::confirmBet` (`src/Game.cpp:2118-2123`) refuses anything below
`Game::activeMinBet()`, which is 15 from stage 2 on (`src/Game.cpp:2109-2116` reads
`tournament->minBetForStage(currentStage())`). The auto-wager is therefore refused, the
round stays in `RoundState::PlaceBets`, and the operator's N key becomes a no-op because
`Game::startNextTournamentStageWith` bails on `gameState == Started` (`src/Game.cpp:2438`)
— the table is live-but-stuck, not parked. The key itself is NOT gated out by autoplay:
`src/InputHandler.cpp:964-965` handles N inside `processTournamentEvents` BEFORE the
autoplay bail-out at `src/InputHandler.cpp:1728-1729`, which lives in `processGameEvents`
and is only reached through the `:966-967` fall-through. That is proven against the
UNEDITED `src/InputHandler.cpp` by the case `Tournament:stage2: the N key opens stage 2 at
AutoPlay speed`, which is green on the untouched file — so the residual is not the key,
it is the wager.

## 4. Open decisions (recorded before the code, per the standing brief)

- **D5a-1 = (a)** — the next stage starts AUTOMATICALLY at the shoe end under autoplay,
  and the key still works. The seam already fires from `src/Game.cpp:2416`
  (`finishTournamentShoe` -> `startNextTournamentStage()`); it now also fires from
  `src/RoundEngine.cpp:35-48` when `game.canAdvanceTournamentStage()` is true. The N
  key at `src/InputHandler.cpp:964-965` keeps working from a parked table at any speed.
  Reason: the operator's complaint is that they cannot advance while the table is
  autoplaying; making them press a key they cannot see working is not a fix.
- **D5a-2 = (a)** — autoplay is ALLOWED in tournaments; the seam is fixed here. Refusing
  autoplay on tournament entry is D5c, and answer 6 puts it IN 0.7. Nothing here refuses
  a speed; the unbuilt refusal is left to D5c.
- **Decision (mine, not asked): the per-speed table is printed with `std::cout` from a
  dedicated `[Tournament][stage2]` case, not with Catch2 `INFO`.** Reason: Catch2's INFO
  reaches the console only for FAILING assertions (measured: the shipped
  `Tournament:stage: the stage banner names the next-stage control and the key` case prints
  none of its INFO lines at default verbosity), and the table has to survive in the ctest
  output whether the case is red or green. The precedent for printing a table this way is
  already in the tree: `tests/test_challenge_special.cpp:34` includes `<iostream>` and
  `:233` prints `CHALLENGE-TABLE (name | unit | target | why-hard)` to stdout. The
  behavioural cases keep their INFO lines; the table case is additive and asserts nothing
  new about behaviour.
- **Decision (mine): the gate is a method on `Game`, not a flag and not a `Tournament`
  member.** `canAdvanceTournamentStage()` is declared in `include/Game.hpp` beside
  `canPlaceBets()` and defined beside it in `src/Game.cpp`; the pure `Tournament` machine
  stays untouched (milestone 3). No new `AppMode`/`MenuOption`/`ShoeMode`/`Tab` value.

## 5. What changed (file:line)

Lines below are POST-edit (measured with `grep -n`); the pre-edit positions are the ones the manifest names.

- `include/Game.hpp:427` — declared `bool canAdvanceTournamentStage() const;` in the public block beside
  `canPlaceBets()` (declaration at `:422` pre-edit). The token appears in this file ONLY as that declaration
  (measured: `grep -c canAdvanceTournamentStage include/Game.hpp` -> 1, the declaration, no comment).
- `src/Game.cpp:2309-2313` — defined it beside `canPlaceBets()` (`:2300-2303`): false unless
  `tournamentActive_ && tournament && !tournament->isComplete()`, true only when the table is parked
  (`gameState == GameState::GameOver`).
- `src/Game.cpp:2449-2450` — `startNextTournamentStageWith` now reads the gate: the two inline guards at
  the pre-edit `:2433-2438` are replaced by `if (!canAdvanceTournamentStage()) return;` — same behaviour
  (the boundary sets GameOver at `:2705-2709` before calling the seam, `resetShoeAnalytics()` restores
  Started), one named predicate.
- `src/RoundEngine.cpp:75` — the autoplay auto-bet block (pre-edit `:52-58`) now prices the wager with
  `game.activeMinBet()` where `Constants::MINIMUM_BET` was passed. `clampBet` (`src/BetPolicy.cpp:33-39`)
  returns `max(minBet, …)`, so the auto-wager is >= the stage floor at every stage and `confirmBet` accepts
  it; ordinary play is byte-identical because `activeMinBet() == Constants::MINIMUM_BET` outside a tournament.
- `src/RoundEngine.cpp:35-58` — inside the existing `if (!tournamentDone && afterShoeTimer <= 0)` block, a
  live stage parked at the shoe end now advances through the SEAM (`game.canAdvanceTournamentStage()` at
  `:44` -> `game.startNextTournamentStage()` at `:47`, which re-opens betting and calls `nextRound()` itself —
  no second `nextRound()` added); `startNewShoe(); nextRound();` stays for ordinary play and the `tournamentDone`
  bail-out still holds the completed run's leaderboard for Escape.
- `tests/test_tournament_mode.cpp` — APPENDED ONLY (`git diff --numstat` -> `420  0`, i.e. zero deletions): the
  D5a block at `:643-1054` (six `Tournament:stage2:` cases + the shared helpers) plus one include line at
  `:20` (`<iostream>` for the printed table, with its reason comment at `:17-19`). The shipped `Tournament:stage:`
  cases and the shipped include block are otherwise byte-identical.
- `.summaries/0.7/RESULT_D5a.md` — this report (never root `RESULT.md`).

## 6. The per-speed table AFTER the fix (the gate, run)

```
STAGE-GATE-TABLE Normal   | stage 2 | gameState Started | roundState PlaceBets   | wager 15 | activeMinBet 15 | canAdvance false | selfDealt false | blocking gate none
STAGE-GATE-TABLE AutoPlay | stage 2 | gameState Started | roundState PlayerTurn  | wager 15 | activeMinBet 15 | canAdvance false | selfDealt true  | blocking gate none
STAGE-GATE-TABLE Hyper    | stage 2 | gameState Started | roundState PlayerTurn  | wager 15 | activeMinBet 15 | canAdvance false | selfDealt true  | blocking gate none
STAGE-GATE-TABLE Gamer    | stage 2 | gameState Started | roundState PlayerTurn  | wager 15 | activeMinBet 15 | canAdvance false | selfDealt true  | blocking gate none
```

`canAdvance false` in the row is correct: the row is taken AFTER the seam ran, so the table is live
(`Started`) and the gate is false again — that is what keeps the seam idempotent. The gate's TRUE
state at the shoe end is asserted by the fourth case (`CHECK(game.canAdvanceTournamentStage())` at
Normal/AutoPlay/Hyper/Gamer, then `CHECK_FALSE` after the seam and on a completed run).

## 7. Test counts and the exact commands

- Before: `ctest --test-dir build -N | grep -c "Test *#"` -> **763**; `ctest --test-dir build -R "Tournament:stage2:"` -> `No tests were found!!!`
- After: **769** (763 + the 6 appended cases). Full suite: `cmake --build build -j4 && ctest --test-dir build -j8 --output-on-failure` ->
  `100% tests passed, 0 tests failed out of 769`, **exit code 0**. Verdict lines only (the log is 1538 lines; only the
  verdict was read): `grep -E 'tests passed|FAILED' /tmp/t.log` -> `100% tests passed, 0 tests failed out of 769` / `EXIT=0`.
- The gate for this item: `ctest --test-dir build -R "Tournament:stage2:"` -> `100% tests passed, 0 tests failed out of 6`.
- The pure machine stays green: `ctest --test-dir build -R "Tournament:stage:"` -> `100% tests passed, 0 tests failed out of 7`.
- Milestone 3, measured: `git diff --stat` shows ZERO hunks in `src/Tournament.cpp`, `include/Tournament.hpp`,
  `src/SessionLifecycle.cpp`, `src/InputHandler.cpp`, `src/GameRenderer.cpp`, `CMakeLists.txt`;
  `git diff --numstat tests/test_tournament_mode.cpp` -> `420  0` (append-only).
- `git status --porcelain` lists ONLY the five declared files (`include/Game.hpp`, `src/Game.cpp`,
  `src/RoundEngine.cpp`, `tests/test_tournament_mode.cpp`, `.summaries/0.7/RESULT_D5a.md`) plus the
  four `.summaries/0.7/*` files the driver had already dirtied before this round (LEDGER.md, METRICS.jsonl,
  PHASE_LEDGER.md, TASK.md — not touched by me). No commit.

## 8. Milestones

1. RED first, per-speed table printed, then green — done (the verbatim red output is section 2, the tables are sections 1 and 6).
2. `STAGE-GATE2:` line naming the gate with its file:line — the first non-blank line of this file.
3. The pure machine NOT rewritten — zero hunks in the machine; the shipped `Tournament:stage:` cases are byte-identical and 7/7 green.
4. The only durable write stays `commitTournamentShoe` (`src/SessionLifecycle.cpp:554`, called once from `src/Game.cpp:2399`) —
   untouched this round (`git diff --stat` shows zero hunks in `src/SessionLifecycle.cpp`). The shipped
   `Tournament:stage: one shoe record per stage, career stats unmoved` case stays green and is the record
   proof (2 records, `tournamentsCompleted == 1`, career half untouched); the gate case adds a completed-run
   `CHECK_FALSE(game.canAdvanceTournamentStage())` so a finished run can never advance again.
5. The next-stage control's label resolves BY NAME at 1280x720 and 1024x640 — the sixth case dumps both sizes and
   asserts a `tournament` row keyed `nextstage` whose y is the shared slot fraction (`worldH * 0.0822f`), plus the
   ASCII label `"N: start the next stage"` at all four speeds. The renderer and the dump are untouched: the label has
   no speed term, so milestone 5 is proven by the new case, not by a renderer edit.
6. `canAdvanceTournamentStage` appears in `include/Game.hpp` only as the declaration — measured: 1 hit, the declaration.

## 9. Still red

Nothing. All four postchecks are green and the full suite is 769/769 (up from the 763 baseline, above the 686 floor).
The 1,000,000-hand bench (`Simulator: 1,000,000-hand observation run`, Test #655) is a bench, not a gate; it ran to
completion inside the same ctest invocation and reported Passed.

## 10. Proof the operator can run (nothing was run here for DONE_WHEN beyond the gates above)

- `ctest --test-dir build -R "Tournament:stage2:" 2>&1 | tail -4` -> `100% tests passed, 0 tests failed out of 6`
- `ctest --test-dir build -R "Tournament:stage:" 2>&1 | tail -4` -> `100% tests passed, 0 tests failed out of 7`
- `n=$(ctest --test-dir build -N | grep -c "Test *#"); test "$n" -ge 686` -> 769
- Optional CLI label check (NOT run here: the app needs an SFML context for `--print-layout`, and the rule says do not
  install anything and do not start Xvfb): `./build/Blackjack2 --print-layout=1280x720 | grep '^tournament'` and the
  same at `1024x640`. The headless `layoutdump::dump(1280.f, 720.f)` / `dump(1024.f, 640.f)` case above is the proof.