# TASK: C4b — restore the preserved stage seam, make the 7 `Tournament:stage:` cases red-then-green, and put `STAGE-GATE:` on the record

## Files in scope
- `src/Game.cpp` — the named seam `Game::startNextTournamentStage()` / `startNextTournamentStageWith(seed)`, `Game::tournamentScreenLines()`, the `finishTournamentShoe` call site
- `include/Game.hpp` — the seam declarations + the `*ForTest()` seams (`setGameStateForTest`, `startNextTournamentStageForTest`, `startNextTournamentStageWithSeedForTest`)
- `src/InputHandler.cpp` — the operator's `N` key in `processTournamentEvents`
- `src/GameRenderer.cpp` — the banner draws from the pure accessor, at world-unit slots
- `include/LayoutDump.hpp` — **ADDED to the manifest's SCOPE**: the `tournament` section that makes the control's label resolve **by name** from `--print-layout` (milestone 4); pure header, no window, no `Game&`, the only place the row table is exposed
- `tests/test_tournament_mode.cpp` — the tagged `Tournament:stage:` cases (append-only below the pure-machine cases)
- `RESULT.md` (repo root) — POSTCHECK 4 greps `RESULT.md` at the repo root (cwd is the repo), so the `STAGE-GATE:` line must be in the **root** file; it is tracked, so declare it

**DROPPED from the manifest's SCOPE** (declared-literal files this round will NOT write — `scope_complete` fails a declared file that is never changed; the prior round FAILed exactly this, with 5 of 13 declared files untouched):
- `include/Tournament.hpp`, `src/Tournament.cpp` — the pure machine is **not** rewritten (milestone 3); read-only reference
- `src/SessionLifecycle.cpp` — the durable write stays exactly `commitTournamentShoe` (milestone 5); read-only reference
- `tests/test_session_lifecycle.cpp` — no case added there
- `CMakeLists.txt` — `tests/test_tournament_mode.cpp` is already registered at `CMakeLists.txt:241`; this round adds **no new TU**

Everything else is off-limits. `.summaries/0.6/RESULT.md` is the handoff artifact the orchestrator writes from your final message — do not declare it, do not hand-edit it.

## Read first
Read ONLY these ranges, in this order. **The prior attempt is preserved and its patch applies cleanly to this tree (verified this round: `git apply --check` exits 0). Do NOT read the patch file — apply it and read the post-apply ranges below.** The prior round died at 186,363 tokens of reading (148% of its window) and never finished; reading is the thing that killed it.

Verified state at `515e7ed` (measured this round, do not re-derive): `ctest --test-dir build -N | grep -c "Test *#"` → **656**; `ctest --test-dir build -R "Tournament:stage:"` → `No tests were found!!!` (so the `-R` gate is **RED today**, contrary to its note); `grep -n startNextTournamentStage src/Game.cpp` → empty; `grep -c "Tournament:stage:" tests/test_tournament_mode.cpp` → 0; `grep -c "^STAGE-GATE:" RESULT.md` → 0. The `-ge 608` floor is **green** at 656 and is the harness's — never write a floor number.

- `tests/test_tournament_mode.cpp` **whole, post-apply** (634 lines, ~26,700 chars, ~6,666 tok) — the 5 pure cases, the `makeStageShoe` fixture, the `[Tournament][Session]` booking recipe, and the 7 appended `Tournament:stage:` cases. **Lines 75-84 (pre-apply 69-78) are the pure-machine `advanceStage` true/true/false contract: byte-identical, unedited.**
- `include/Tournament.hpp` **whole** (76 lines, ~1,143 tok) — `TournamentConfig` (stages / decksPerShoe / minBetStage1 / minBetGrowth), `minBetForStage`, `advanceStage()`, `isComplete()`, the `*ForTest()` block
- `src/Game.cpp` **BY RANGE ONLY** (file 26,752 tok — NEVER open whole), ~3,270 tok:
  - **1050-1060** — `resetShoeAnalytics()` sets `gameState = GameState::Started` (:1058) — the un-parking the seam relies on
  - **1093-1135** — `startNewShoeWith(seed)`: the shared shoe-boundary shape to mirror (create + shuffle + record stamp + reset)
  - **1225-1245** — `nextRound()`: `p.resetRound(initialBet)` + `roundState = RoundState::PlaceBets` — why `initialBet = activeMinBet()` must precede it
  - **1561-1570** — `setDeck()`: reverses into deal order (`Deck::draw()` pops the **back**)
  - **1955-1975** — `activeMinBet()`: the escalating floor is `minBetForStage(currentStage())`
  - **2228-2340 (post-apply)** — `finishTournamentShoe` + **the seam** `startNextTournamentStage` / `startNextTournamentStageWith` + `tournamentScreenLines()`
  - **2335-2355 (post-apply)** — `afterDraw()`: cut card → `GameState::LastHand`
  - **2550-2590 (post-apply)** — `dealerTurn()`'s LastHand branch: `gameState = GameState::GameOver`, capture `finishedShoe`, `finishTournamentShoe(finishedShoe)`
- `include/Game.hpp` **BY RANGE ONLY** (file 16,703 tok — NEVER open whole), ~3,200 tok: **170-240 post-apply** (`deckSizeForTest`, `roundStateForTest`, `gameStateForTest`, `setGameStateForTest`, `playersForTest`, `testHand`, `startNewShoeForTest`, `finishTournamentShoeForTest`, `startNextTournamentStageForTest`, `startNextTournamentStageWithSeedForTest`, `tournamentScreenLines`, `nextRoundForTest`), **355-370** (`tournamentActiveForTest`, `currentTournamentStageForTest`, `isTournamentCompleteForTest`), **400-406** (`activeMinBet`), **455-462** (`startTournamentSession`), **765-790** (private `setPlayerCount` :769, private `initialBet` :784 — the two that made the prior round's tests fail), **903-910** (`currentShoeRecordForTest`), **935-970 post-apply** (the seam decls + private `finishTournamentShoe`)
- `src/SessionLifecycle.cpp` **BY RANGE ONLY** (file 7,596 tok), ~760 tok: **45-90** — `startTournamentSession` (`setPersistable(false)`, 4-deck shoe, `mode = ShoeMode::Tournament`, `roundState = PlaceBets`, and the guarantee that a tournament table already has ≥2 seats — which is why tests must NOT call the private `setPlayerCount`); **545-575** — `commitTournamentShoe()`, the run's ONLY durable write
- `src/InputHandler.cpp` **BY RANGE ONLY** (file 17,697 tok — NEVER open whole), ~875 tok: **852-890 post-apply** — `processTournamentEvents` (Escape → menu; **`N` → `game.startNextTournamentStage()`, handled before the `isComplete()` gate**; live stage → `processGameEvents`; after completion Escape only) and **1476-1500** — ordinary play's R-at-`GameOver` handler, with the Daily's "R opens the summary" as the precedent for a mode's own end-of-shoe key
- `include/InputHandler.hpp` lines **11-30** (~275 tok) — `InputHandler(Game&)` and the public per-mode handlers, incl. `processTournamentEvents` (a test calls it directly)
- `src/GameRenderer.cpp` **BY RANGE ONLY** (file 27,599 tok — NEVER open whole), ~1,025 tok: **44-60** — `GameRenderer::worldSizeOf(game)` and the file's own WORLD-UNITS rule (never `window.getSize()`); **144-156** — `table[AppMode::Tournament]`: banner while `!isComplete()`, leaderboard once complete (the dispatch key the final-stage case leans on); **1183-1215 post-apply** — `drawTournamentBanner` drawing `g.tournamentScreenLines()` at `layoutdump::tournamentSlotYAt(key, worldH)`; **1275-1290 post-apply** — the leaderboard title's slot
- `include/LayoutDump.hpp` **BY RANGE ONLY** (file 2,167 tok), ~1,375 tok: **12-30** — the pure contract (`section\tindex\tkey\ty-in-world-units`, one table shared by renderer + harness + tests); **84-110 post-apply** — `tournamentSlotYAt(key, worldH)`; **140-187 post-apply** — the `simlab` pattern and the new `tournament` section (`banner`, `stage`, `nextstage`, `leaderboard`)
- `tests/test_support.hpp` lines **60-125** and **148-175** (~1,100 tok) — `make_card(int, Suit)`, `settleRound(game)` (sets `game.deltaTime` then ticks), `IsolatedHome` + `Player::savePath()`
- `src/Deck.cpp` lines **71-99** and **160-185** (~402 tok) — `shuffleWith()`: the cut card is inserted 25 from the **front** while `draw()` pops the **back** and consumes one extra card past the cut; `setCards()` clears `cutCardReached`
- `include/Constants.hpp` lines **205-215** (~63 tok) — `CUT_CARD_VALUE = 14`
- `tests/test_practice_chooser.cpp` lines **26-45** (~200 tok) — the SFML-3 `keyEvent(sf::Keyboard::Key)` recipe for driving a mode's handler headlessly
- `.summaries/0.6/critiques.MD` lines **1-3** (~63 tok) — the operator's own words: "The tournament mode doesn't progress to the next stage once the first one is over. How do we start the next stage of the tourament?"
- `.summaries/0.5/ideas/_rules.md` **whole** (80 lines, ~1,598 tok) — the rules every change inherits: a shoe is its seed (1), one RNG via `Deck::shuffleWithSeed` (3), name the mode you read (4), `persistsProgress()` is the ONE predicate (5), extract the helper then test it (7), append-only enums, world units, ASCII
- **NEVER open**: `include/nlohmann/json.hpp` (~230,000 tok — LARGER THAN THE CODER'S WHOLE 131,072-tok WINDOW: opening it dies with HTTP 400), `src/Game.cpp` whole, `src/InputHandler.cpp` whole, `src/GameRenderer.cpp` whole, `include/Game.hpp` whole, `include/GameRenderer.hpp` whole, `include/PlayerProfile.hpp` whole, `include/GameRecord.hpp` whole, `tests/test_analytics.cpp`, `tests/test_daily_challenge.cpp`, `build/_deps/**`, `.summaries/0.4/CONTEXT.md`, `.summaries/0.4/IDEAS.md`, `.summaries/0.5/NEXT_STEPS.md`, `.summaries/0.5/LEDGER.md`, `.summaries/0.6/LEDGER.md`, `.summaries/0.6/PHASE_LEDGER.md`, anything under `build/`
- Budget: the ranges above total **~22,000 tokens** (~88,000 chars). The cap is 25,000 tok — a project rule, not a fraction of the window; every byte is re-sent on every iteration (PHASE_A.md rule 1). The prior round read 37 files / 186,363 tok and died mid-round: **if you are opening files not on this list, stop.**

## Do exactly
1. **Write the failing test FIRST and confirm it is red.** Record the red baseline first (`git rev-parse --short HEAD`, `ctest --test-dir build -N | grep -c "Test *#"`, and the four gate commands' failing output verbatim). Then bring in the tests **alone** — production code must not exist yet:
   `git apply --include=tests/test_tournament_mode.cpp /home/william-ament/.cache/hetero_phase/halted/C4b-20261125-020528/work.patch`
   `cmake --build build -j8 2>&1 | tail -30` → **compile red**: the 7 cases call `Game::startNextTournamentStageForTest()`, `Game::startNextTournamentStageWithSeedForTest()`, `Game::tournamentScreenLines()`, `Game::setGameStateForTest()` and `layoutdump::tournamentSlotYAt()`, none of which exist. **Name the red test id in RESULT.md: `Tournament:stage: a seeded headless tournament reaches stage 2 at the shoe end, not GameOver`** (plus the other six ids), with the compiler output quoted. Do NOT `rm -rf` the cache dir.
2. **Milestone 2 — name the reason on the record.** Apply the production half:
   `git apply --exclude=tests/test_tournament_mode.cpp /home/william-ament/.cache/hetero_phase/halted/C4b-20261125-020528/work.patch`
   (it applies cleanly to this tree; it writes only the six in-scope files). It appends the C4b report to root `RESULT.md`, including a line at column 0:
   `STAGE-GATE: src/Game.cpp:2494-2503 (Game::dealerTurn) — ...`
   POSTCHECK 4 is `grep -q "^STAGE-GATE:" RESULT.md` — the token must **start a line** in the **repo-root** file. Verify the line numbers in that sentence against the post-apply file (the boundary is at post-apply 2554-2585, `afterDraw`'s `LastHand` at 2350, the seam at 2267-2311) and correct them if they drifted; a citation you did not check is a claim, not evidence.
3. **Milestone 3 — the pure machine is NOT rewritten.** `tests/test_tournament_mode.cpp:75-84` (pre-apply 69-78) stays byte-identical; `include/Tournament.hpp` / `src/Tournament.cpp` stay untouched. Build: `cmake --build build -j8`. If the restored TU reports compile errors, fix them **only inside `tests/test_tournament_mode.cpp`** and record each fix with its reason. The eight contract mismatches the prior round hit, and their resolutions, so you do not re-derive them: `make_card` takes `(int, Suit)` → `static_cast<Suit>(...)`; `Game::setPlayerCount` is **private** (`include/Game.hpp:769`) → never call it, the session builds the ≥2-seat table itself (assert via `playersForTest()`); `initialBet` is private → the seam sets it from inside `Game`; Catch2 rejects `&&` inside an assertion → decompose into separate `CHECK`s; bare `Approx` is not in scope → `Catch::Approx`; a 4-deck shoe is `4*52+1` cards (208 + the cut card), not `4*52`; a parked-table case must **book the finished stage first** (`finishTournamentShoeForTest(makeStageShoe(...))`) so the machine is at stage 2 with only the TABLE parked; a duplicated helper block at global scope is a redefinition — one `namespace { }` block.
4. **Milestone 4 — the control is discoverable.** Run `./build/Blackjack2 --print-layout=1600x900 | grep tournament` and paste the rows: the four slots (`banner`, `stage`, `nextstage`, `leaderboard`) must resolve **by name**, in world units, and the tagged dump case must show every y doubling when the view height doubles. The banner's third line is `N: start the next stage` (ASCII only, U13).
5. **Milestone 5 — the durable write stays exactly one.** Run the gate: `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure -E "Bench"` → **exit 0** (this is the harness's exact `--check-cmd`; the prior round's `gate_passed` FAIL is the one failure this round must actually clear). Then `ctest --test-dir build -R "Tournament:stage:" --output-on-failure` and quote the `100% tests passed, 0 tests failed out of 7` line, and `n=$(ctest --test-dir build -N | grep -c "Test *#")` (656 → 663). The run's only durable write stays `sessionLifecycle_.commitTournamentShoe` — one record per stage, `tournamentsCompleted` incremented exactly once, career half untouched; touch nothing in `src/SessionLifecycle.cpp`.
6. **Milestone 6 — token discipline.** POSTCHECK 3 greps `src/Game.cpp` for `startNextTournamentStage`: that token may appear there **only as code** (the definition, the delegating call, the call site) — **never in a comment**, and leave no comment there narrating the old defect.
7. **Prove the probes non-vacuous.** Make `startNextTournamentStageWith`'s body a bare `return;`, rebuild, and show the stage-2 cases go **runtime** red with their `INFO` lines printing `gameStateForTest()`, `roundStateForTest()`, `currentTournamentStageForTest()`, `deckSizeForTest()`, `activeMinBet()` — that printout is the stage-end condition milestone 1 demands. Restore, rebuild, re-run green. Record the break/restore and both outputs.
8. **Answer the OPEN_DECISION at the top of RESULT.md**: the next stage starts **automatically at the shoe end** (the seam fires from `finishTournamentShoe`, so a stage can never silently die) **and** the operator gets a visible key — **`N`** — that re-fires the same seam from a parked table; the banner names it. Say what the operator now sees and presses. Then re-run the full suite once more and leave the tree dirty (do not `git commit`; do not run any `hetero_*.py`).

## Acceptance
- The `Tournament:stage:` cases went **red first** (compile red recorded with the ids, runtime red recorded from the non-vacuity break), **printed the condition that failed to end/advance the stage**, and are green: `ctest --test-dir build -R "Tournament:stage:"` prints `100% tests passed` — the cases RUN, not merely register.
- A seeded headless tournament reaches **stage 2** with the **escalated minimum bet in force for the next hand** (`activeMinBet() == 15`, the seat re-opened at it) and is **not** parked at `GameOver` (`gameState == Started`, `roundState == PlaceBets`, a fresh 4-deck shoe = 209 cards, the shoe record stamped `Tournament` with `shoeDecks`/`shuffleSeed`/`shoeCardCount`).
- The **final stage ends the run** with the leaderboard (`isComplete()` true, `tournamentScreenLines()` empty, no third shoe).
- **One shoe record per stage** in tournament history, `tournamentsCompleted == 1`, **career stats unmoved** (bankroll, `getLongHistory()`, `applyRollup().wins`, `getDailyShoes().empty()`); the only durable write is `commitTournamentShoe`.
- The pure machine's existing cases (`tests/test_tournament_mode.cpp:75-84`) are **untouched and green**.
- `grep -q startNextTournamentStage src/Game.cpp` passes with the token **only as code**; root `RESULT.md` carries a line starting `STAGE-GATE:` naming the condition with its `file:line` and function; the opening report answers auto-vs-key and records the key (`N`).
- The control's label resolves **by name** from `--print-layout` (the `tournament` section), in **world units**, ASCII; the gate command exits 0; the suite is at or above 656 (663 expected) and `ctest -R "Tournament:stage:"` runs 7/7.

## Guardrails
- **Gates RUN their cases.** `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"` — never count tests as the gate (trap 32). The `-ge 608` floor is the harness's, measured at `af48711`; a coder that picks its own floor has no floor. The floor is **green today** — leave it alone; the `-R` gate is **red today** (`No tests were found!!!`) and is the feature gate.
- **Rule 0:** every claim about the current red state is measured, not asserted. Point-in-time claims are `git cat-file -e <sha>:<path>`, never `! test -f <path>` (trap 31).
- **READ_BUDGET** is `wc -c / 4`; stay under ~25,000 tok. A copy of a document is a second read of the same bytes and is billed. Do not read the preserved patch — apply it.
- **APPEND, never INSERT:** `AppMode`'s last value keys the dispatch table at `src/GameRenderer.cpp:82-145`; `MenuOption`'s last value keys `:1765-1841`. **Add no new `AppMode`, `MenuOption`, `Tab` or `ShoeMode` value** — the stage seam is a state inside the existing Tournament mode.
- **ONE ENGINE, ONE RNG:** headless `Game(true)`, seed via `Deck::shuffleWithSeed`; production never calls a `*ForTest()` accessor. A tournament run's ONLY durable write is `sessionLifecycle_.commitTournamentShoe` — career stats stay untouched; do not widen the write.
- **WORLD UNITS, never window pixels.** **ASCII only** into `sf::Text`. **NEVER** touch `~/.local/share/blackjack/saves/`. **No per-test `$HOME` guard** — `test_support::IsolatedHome` covers it (B17). A test that crosses a shoe boundary re-seeds the deck afterwards (B18/B20).
- `Player::getProfile()` returns **by value** — never bind it to `const auto&`, and no per-frame consumer of it (B28).
- Register every new test **file** in `CMakeLists.txt` — this round adds **no** new TU, so `CMakeLists.txt` is not written.
- One item only: no other Part A / Part B / 0.6 item, no "while I'm here" changes, no re-litigating anything 0.4 cleared. Do not invent a number — measure it.
- A POSTCHECK that greps a file for a token: that token must not appear in a comment in that file.

## Do NOT touch
- `src/StatsDashboard.cpp`
- `include/StatsDashboard.hpp`
- `src/ShoeShare.cpp`
- `src/Replay.cpp`
- `src/PlayerProfile.cpp`
- `include/Serialization.hpp`
- `include/nlohmann/json.hpp`
- `.summaries/0.4/CONTEXT.md`
- `.summaries/0.5/NEXT_STEPS.md`
- `.summaries/0.5/LEDGER.md`
- Additionally off-limits this round: `include/Tournament.hpp`, `src/Tournament.cpp`, `src/SessionLifecycle.cpp`, `tests/test_session_lifecycle.cpp`, `CMakeLists.txt`, `tests/test_layout_dump.cpp`, `tests/test_input_return_to_main_menu.cpp`, `tests/test_tournament_mode.cpp:75-84` (the pure-machine contract, append-only below it), `~/.local/share/blackjack/saves/`, `/home/william-ament/.cache/hetero_phase/**` (apply from it, never delete it), anything under `build/`.

## Carry over
- The prior attempt is at `/home/william-ament/.cache/hetero_phase/halted/C4b-20261125-020528/work.patch` and **applies cleanly to `515e7ed`**; it is the post-fix state (the 18 compile errors and the 8 contract mismatches were already repaired in its leg 2), so restore it — do not rewrite the seam from scratch.
- That round scored FAIL on four axes: `gate_passed` (the harness's gate command exited non-zero), `scope_complete` (5 of 13 declared files never changed — fixed by the narrowed scope above), `read_budget` (186,363 tok, 148% of the window), `coder_finished_clean` (leg 1 hit the 2700 s wall while researching). All five postchecks were green in it.
- The seam is `Game::startNextTournamentStage()` → `startNextTournamentStageWith(optional seed)`: idempotent (no-op while `gameState == Started`, no-op once `isComplete()`), stamps `currentShoeRecord` with `mode`/`shoeDecks`/`shuffleSeed`/`shoeCardCount`, calls `resetShoeAnalytics()` (which restores `GameState::Started`), sets `initialBet = activeMinBet()`, then `nextRound()`.
- The operator's key is **`N`**, bound in `InputHandler::processTournamentEvents` **before** the `isComplete()` gate, so it works from the parked table; Escape's shared `returnToMainMenu` collapse and the leaderboard's Escape-only rule are unchanged.
- The `tournament` section of `layoutdump::dump()` is the harness's handle on the tournament screen — a future `tools/visual_check/` script must resolve `banner`/`stage`/`nextstage`/`leaderboard` by name, never a pixel literal (U15's class).
- `drawTournamentBanner` switched from `g.window.getSize()` to `GameRenderer::worldSizeOf(g)` — the tournament banner was one of the last A3-class window-pixel sites; the other `window.getSize()` sites in that file (:401, :549, :1210, :1531, :1590, :1622) are **not** this round's and stay untouched.
- Suite count at round start: **656** discovered at `515e7ed` (harness floor 608 at `af48711`); 663 expected after. Re-sync the build dir before replaying the `-R` gate by hand — a stale dir reports a stale count.
- Not built this round (deliberate): a stage-by-stage scoreboard between stages, a per-stage leaderboard screen, and any continuation-shoe reconstruction — a stage shoe is a fresh seeded shoe.
