# TASK: D6a — restore the preserved live-table drill, make the 5 RED checks green, write RESULT_D6a.md
## Files in scope
- `include/StrategyTrainer.hpp`
- `include/DrillScorer.hpp`
- `src/StrategyTrainer.cpp`
- `src/DrillScorer.cpp`
- `tests/test_practice_drill.cpp`
- `.summaries/0.7/RESULT_D6a.md`

**DROPPED from the manifest's SCOPE**
- `include/PracticeChooser.hpp` — the branch enum is append-only and needs no new value; the drill's seat count lives in `DrillScorer.hpp` (`drill::TABLE_SEATS`), so this file is never written.
- `src/GameRenderer.cpp` — the table is drawn inside `StrategyTrainer::draw()` (the Counting branch already owns its screen at `src/StrategyTrainer.cpp:320-331`); the seat bands come from a new `countingSeatRects(w,h)` on the trainer, the same shape as `chooserRowRects`. No renderer edit.
- `src/InputHandler.cpp` — the arm site already arms the drill (`drill::liveDrill().beginDrill(DrillType::BetToEdge, 6, 0xB5B5ULL, scale)` + `game.setPersistsProgress(false)` at `src/InputHandler.cpp:858` and `:897`); the tests drive that real door, so nothing here changes.
- `src/Game.cpp` — the drill holds no `Game&`; it calls the ONE advisor primitive `BasicStrategy::getRecommendedAction` directly (the same one `Game::giveBasicStrategyAdvice` wraps at `src/Game.cpp:2102`, the same decision shape `Game::npcTakeTurn` drives at `src/Game.cpp:2452`). No engine edit.
- `include/Game.hpp` — no new member, no new accessor, no new `AppMode` value.
- `CMakeLists.txt` — `tests/test_practice_drill.cpp` is ALREADY registered (`CMakeLists.txt:303`) and `catch_discover_tests(Blackjack2Tests)` (`CMakeLists.txt:370`) turns each `TEST_CASE` name into a ctest test (verified: `ctest -R "Practice:available"` runs 5 cases by name). New cases go in the registered TU, so the file is never written.

## Read first
Apply the patch FIRST (step 1/3 below); the ranges for the five in-scope files are the POST-APPLY line numbers.
- `.summaries/0.7/PHASE_D6a.md` lines 1-67 — the item: ground truth, HARD_RULES, milestones, POSTCHECKs, DONE_WHEN
- `/home/william-ament/.cache/hetero_phase/halted/D6a-20261130-025255/MANIFEST.txt` lines 1-20 — what the prior attempt shipped and why it halted (do NOT run its `rm -rf` line)
- `include/StrategyTrainer.hpp` lines 100-216 (post-apply, 216 lines) — the four new seams + the existing `countingScreenLines`/`chooserRowRects`/`DRILL_ROUND_SECONDS`
- `include/DrillScorer.hpp` lines 100-254 (post-apply, 254 lines) — the new table API, `SeatView`/`SeatAction`, `TABLE_SEATS`, the private members
- `src/StrategyTrainer.cpp` lines 1-30, 230-275, 300-400, 575-690 (post-apply, ~689 lines) — includes; the cadence round; the table drawing; `countingScreenLines` + the four delegating seams
- `src/DrillScorer.cpp` lines 10-80, 165-435 (post-apply, 503 lines) — `liveDrill`/`reset`/`beginDrill` (the ONE shoe + the 3 seats); the table round, the ONE draw, `shoeIsOver`, `summaryLines`
- `tests/test_practice_drill.cpp` lines 16-113, 195-540 (post-apply, 804 lines) — the file-local helpers (`keyEvent`, `PracticeTool`, `seat_persisting_human`, `drive_rounds`, `read_whole_file`) and the six `Counting:table:` cases
- `tests/test_practice_chooser.cpp` lines 330-392 — the two shipped C4a cases that must STAY green (`live.practiceBankroll() != GameConfig::STARTING_BANKROLL` at `:382`, `sampleSizeForTest() >= 1`)
- `include/Hand.hpp` whole — the hand API the seats use (`addCard`, `takeLastCard`, `canSplit`, `canDouble`, `setSplit`, `setFinished`, `isSoft`, `isBust`, `isBlackjack`, `getCard`, `size`)
- `include/Card.hpp` whole — `Card{value,suit}`, `getBlackjackValue`, `getBlackjackValueToString`, `isCutCard`
- `include/Deck.hpp` lines 40-62 — `size()`, `reachedCutCard()`, `shoeDecks()` (the cut-card state is the end-of-shoe signal)
- `src/Deck.cpp` lines 72-100, 160-200 — the cut card is inserted at index 25 (`:90`); `draw()` pops the cut card AND the card behind it (`:165-186`) — the depth the report records
- `include/BasicStrategy.hpp` lines 10-52 — `getRecommendedAction(playerValue, dealerUpValue, hasAce, isPair, pairValue)` and `updateCount` — the ONE strategy table
- `src/BasicStrategy.cpp` lines 233-270 — `updateCount`/`computeTrueCount`/`estimateEdgePercent`, the count the test re-walks
- `include/Constants.hpp` lines 195-235, 325-349 — `CARD_WIDTH`, `CARD_X_PADDING`, `CUT_CARD_VALUE`, `MAX_SPLIT_HANDS`, `MINIMUM_BET`/`MAXIMUM_BET`, `GameConfig::NPC_CONFIGS` (the seat names)
- `include/Graphics.hpp` lines 1-20 — `Graphics::makeCardSprite`, the ONE card renderer
- `tests/test_support.hpp` lines 60-130, 175-200 — `make_card`, `seed_deck`, `settleRound`, `IsolatedHome::profilePath()`
- `src/Game.cpp` lines 2100-2115 — `giveBasicStrategyAdvice`: the exact five advisor inputs the seat record stores
- Estimated read: ~23,600 tokens. Read NOTHING outside this list.

## Do exactly
1. **Write the failing test FIRST and confirm it is red.** The tree is at baseline (verified: `grep -n "countingSeats\|shoeIsOver\|Counting:table" include/StrategyTrainer.hpp src/StrategyTrainer.cpp tests/test_practice_drill.cpp` prints nothing). Put the six `Counting:table:` cases into `tests/test_practice_drill.cpp` by restoring ONLY the test TU from the preserved copy — do not re-author them:
   `cd /home/william-ament/Documents/Quantum2 && git apply --include='tests/*' /home/william-ament/.cache/hetero_phase/halted/D6a-20261130-025255/work.patch`
   (verified to apply clean today). Then `cmake --build build -j13 2>&1 | tail -30` and `ctest --test-dir build -R "Counting:table:" 2>&1 | tail -4`. **Confirm red and name it:** the case `Counting:table: the drill seats 3 NPC seats and deals them cards from a seeded shoe` cannot exist, because the seams it calls (`countingSeats`, `shoeIsOver`, `countingSummaryLines`, `countingSeatRects`, `drill::SeatView`) are not declared — the build fails naming them, and at baseline `ctest -R "Counting:table:"` prints `No tests were found!!!` (verified). Paste both into `.summaries/0.7/RESULT_D6a.md`. Do NOT run the full suite at red.
2. **Restore the implementation** (milestones 3-5 ride on it — it is the prior attempt's 868 lines, not new work):
   `git apply --include='include/*' --include='src/*' /home/william-ament/.cache/hetero_phase/halted/D6a-20261130-025255/work.patch`
   (verified to apply clean). It adds `drill::TABLE_SEATS = 3`, `SeatView`/`SeatAction`, `dealTableRound`/`dealTableCard`/`seats()`/`dealerCards()`/`countedCards()`/`shoeIsOver()`/`handsPlayed()`/`cardsDealt()`/`summaryLines()` to the pure module; `countingSeats()`/`shoeIsOver()`/`countingSummaryLines()`/`countingSeatRects(w,h)` to the trainer as thin delegations; replaces the two `live.dealRound()` calls in `update()` with ONE `live.dealTableRound()`; draws the seats + the dealer's up-card through the ONE `makeCardSprite` renderer; appends the summary to `countingScreenLines()` only once the shoe is over.
3. **Build, then run the tagged cases:** `cmake --build build -j13 && ctest --test-dir build -R "Counting:table:" 2>&1 | tail -4` → must read `100% tests passed, 0 tests failed out of 6`. Capture the `COUNTING-TABLE seat ... hands=... cards=...` lines the first case prints (`ctest --test-dir build -R "the drill seats 3 NPC seats" -V 2>&1 | grep COUNTING-TABLE`) into the report — that is the seat list milestone 1 asks for.
4. **Re-run the FULL suite** — the gate the harness uses, verbatim: `cmake --build build -j13 && ctest --test-dir build -j32 --output-on-failure -E "Bench" 2>&1 | tail -40`. The prior round's ONLY acceptance failure that mattered was `gate_passed` (the coder died mid-round). Diagnose from the tail; the prime suspects are the shipped C4a assertions that the practice stack MOVED (`tests/test_practice_chooser.cpp:382`, `tests/test_practice_drill.cpp` post-apply ~:783) — with the table each round deals ~25 cards instead of 2, so the count swings far harder and the settle `round(wager * edgePercent / 100)` goes non-zero; if a case is red, fix it **inside the six in-scope files only**, and NEVER weaken a shipped assertion, a POSTCHECK, or a `DO_NOT_TOUCH` entry. Re-run until `100% tests passed` and the count is ≥ 799 (measured today) + 6.
5. **Write the report at `.summaries/0.7/RESULT_D6a.md`** (NEW file — the prior round declared it and never wrote it, which is the one postcheck that stayed red). First line `# RESULT: D6a -- <one line>`. Then, as its OWN line starting at column 0 (milestone 2, POSTCHECK 5 greps root `RESULT.md` for `^TABLE-SEAM:` and the harness folds this fragment in):
   `TABLE-SEAM: the drill reuses the ONE engine — the shoe is `DrillScorer::shoe_`, built by `Deck::create` + `Deck::shuffleWithSeed` (`src/Deck.cpp:67`, `:72`) and drawn by `Deck::draw` (`src/Deck.cpp:165`), the same `Deck` the live table uses; the ONE NPC driver is the decision shape of `Game::npcTakeTurn` (`src/Game.cpp:2452`, max-split fallback `:2467-2473`, D/P/R degrading to a hit) over the ONE advisor primitive `BasicStrategy::getRecommendedAction`, spelled as `Game::giveBasicStrategyAdvice` spells it (`src/Game.cpp:2102`); the ONE card renderer is `Graphics::makeCardSprite` (`include/Graphics.hpp:12`), used by `StrategyTrainer::draw`'s hoisted `drawCardAt`. No second table, card layout, strategy table, seat type, AppMode value or RNG.`
   Then record ONLY: the **cut card depth** (the cut card is inserted at index 25 from the front of a 313-card 6-deck shoe, `src/Deck.cpp:90`, drawn from the back, so ~288 cards are dealt before it turns; `Deck::draw` also pops the card behind it, `src/Deck.cpp:173-185`) and the **summary fields** (final running count, true count, penetration as cards-dealt of 313 with a percent, hands played, seat count, practice stack, cards left). Plus: the red-first evidence from step 1, the printed seat list, the measured suite count, the `Counting:table:` run, the layout sizes asserted, and what was deliberately NOT built (the count quiz D6c, the NPC prompt D6d, the deck control D6e, any human seat, any new `AppMode`). Do NOT write, edit, append to or rewrite the repo-root `RESULT.md` — the harness folds your fragment in.
6. **Milestone 4 check:** `countingScreenLines()` keeps every line it emits today; the summary is APPENDED, only once `shoeIsOver()`. Prove it: `ctest --test-dir build -R "the Counting screen draws the drill's lines" 2>&1 | tail -3` → green.
7. **Milestone 5 check:** the seat bands come from `countingSeatRects(w,h)` — world units from the `w`/`h` parameters only, never `window.getSize()` — and the first case asserts 3 non-overlapping bands inside the window at **1280x720 and 1024x640**.
8. **Milestone 6 check:** `grep -n countingSeats include/StrategyTrainer.hpp` and `grep -n shoeIsOver include/StrategyTrainer.hpp` must each print ONLY real declarations — the tokens appear NOWHERE in a comment in that header. Same rule for `Counting:table:` (only in `TEST_CASE` names/tags in the test TU) and `TABLE-SEAM:` (only in the report fragment).
9. `git status --porcelain` at the end: only the six in-scope files, plus the pre-dirty `.summaries/0.7/LEDGER.md` / `PHASE_LEDGER.md`. Leave the commit to the driver: `feat(D6a): counting drill runs a live table with 3 NPC seats`.

## Acceptance
- The six `Counting:table:` cases went RED first (the seams did not exist; `ctest -R "Counting:table:"` printed `No tests were found!!!`), printed the seat list, and are GREEN: `ctest --test-dir build -R "Counting:table:" 2>&1 | tail -4` → `100% tests passed, 0 tests failed out of 6`.
- A seeded drill deals cards to 3 NPC seats on basic strategy — every recorded seat action equals `BasicStrategy::getRecommendedAction` for the inputs it recorded; the count is driven by exactly the cards on the table (the counted list equals the seats' cards plus the dealer's, and re-walking `BasicStrategy::updateCount` over them reproduces `runningCount()`); the shoe STOPS at the cut card (`shoeIsOver()`, deals `>0` and `<313` cards, `shoeRemaining() > 0`, and further `update()` calls deal nothing more) and the summary names the final count, the penetration and the hands played; the saved profile is byte-identical, via the ONE predicate `persistsProgress()`.
- ONE engine, ONE RNG, ONE strategy table, ONE card renderer; layout asserted at 1280x720 and 1024x640, no overlap, world units.
- All five RED checks green: `grep -q countingSeats include/StrategyTrainer.hpp`; `ctest --test-dir build -R "Counting:table:" 2>&1 | tail -4 | grep -q "100% tests passed"`; `grep -q "Counting:table:" tests/test_practice_drill.cpp`; `grep -q shoeIsOver include/StrategyTrainer.hpp`; `grep -q "^TABLE-SEAM:" RESULT.md` (the harness folds `.summaries/0.7/RESULT_D6a.md` in — write the fragment, not the root file).
- The floor check stays green: `n=$(ctest --test-dir build -N | grep -c "Test *#")` ≥ 686 (measured 799 today; +6 from this round).
- Full suite `100% tests passed` at `-j32 -E "Bench"`; the developer's profile is untouched (`~/.local/share/blackjack/saves/player_profile.json` does not exist today — record that, and that no run created it).
- `.summaries/0.7/RESULT_D6a.md` exists and is non-empty (the prior round's `scope_complete` FAIL was exactly this file being declared and never written).

## Guardrails
- READ_BUDGET: ~23,600 tokens of ranged reading, hard cap 25,000. The prior round read 135,828 tokens (108% of the window) by opening `src/Game.cpp` (121,403), `src/InputHandler.cpp` (91,740) and `include/Game.hpp` (74,147) WHOLE, and died mid-round twice. NEVER open `src/GameRenderer.cpp`, `src/Game.cpp`, `src/InputHandler.cpp`, `include/Game.hpp`, `include/nlohmann/json.hpp` (~229,993 tok — bigger than your whole window, HTTP 400), `.summaries/0.4/CONTEXT.md`, `.summaries/0.6/METRICS.jsonl` whole. Read only the ranges in 'Read first'. No scratch files; read command stdout, not temp files.
- ONE ENGINE, ONE RNG: the SAME `Deck` shoe, `Deck::shuffleWithSeed`, the same advisor primitive, the same `Graphics::makeCardSprite`. No second table, card renderer, strategy implementation, seat type, RNG, `std::random_device` or `mt19937`. `persistsProgress()` is the ONE write predicate.
- APPEND, never INSERT: `practice::Branch` and the trainer row table are append-only; this item needs NO new `AppMode`, no new `ShoeMode`, `MenuOption` or `Tab` value. Do not widen `GameRules`.
- WORLD UNITS, never window pixels: every position derives from the `w`/`h` parameters. ASCII only into `sf::Text` (U13) — the test asserts `PresentationLayout::isSfmlSafeAscii` on every summary line.
- NEVER touch `~/.local/share/blackjack/saves/`. Any test driving a real `Game`/`Player` runs under `test_support::IsolatedHome`; a test crossing a shoe boundary re-seeds the deck (B18/B20); NEVER add a per-test HOME guard. `Player::getProfile()` returns by value — never bind it to `const auto&`.
- Do NOT weaken, narrow or remove a POSTCHECK or a `DO_NOT_TOUCH` entry, and do NOT delete or relax a shipped test to get green — acceptance compares those sets before/after and a shrink is a hard FAIL. The suite floor counts tests; the `-R "Counting:table:"` check RUNS them (trap 32) — a registered case that never runs certifies nothing.
- Do NOT rewrite the repo-root `RESULT.md` (one shared file; a prior round destroyed two predecessors). Write only `.summaries/0.7/RESULT_D6a.md`.
- Do NOT run the `rm -rf /home/william-ament/.cache/hetero_phase/halted/D6a-20261130-025255` line in the preserved MANIFEST.txt — the patch is this round's input.
- Do NOT `git apply` the same subset twice (check `git status --porcelain -- include src tests` first). Do not `git commit`; leave it to the driver.
- One item only: no D6b/D6c/D6d/D6e work, no "while I'm here" changes, nothing outside the six in-scope files.
- Manifest amendments made by the planner (recorded, not hidden): SCOPE narrowed to the six files the round writes, with six files dropped in the labelled block above; TIMEOUT raised 5400 → 7200 (the prior leg died at 4,978 s); no POSTCHECK and no DO_NOT_TOUCH entry removed.

## Do NOT touch
- `src/StatsDashboard.cpp`
- `src/Replay.cpp`
- `src/SimLabSurface.cpp`
- `include/nlohmann/json.hpp`
- `.summaries/0.4/CONTEXT.md`
- `.summaries/0.6/LEDGER.md`
- `.summaries/0.6/METRICS.jsonl`
- `RESULT.md` (repo root — the harness writes it, never the coder)
- `tests/test_practice_chooser.cpp` (read-only: its shipped C4a cases are the regression net)
- `tests/test_leak_report.cpp` (read-only: it drives `dealShoeRoundsForTest`, which this round must not break)
- `CMakeLists.txt` (the TU is already registered at `:303`; `catch_discover_tests` at `:370` does the rest)

## Carry over
- The prior attempt is intact at `/home/william-ament/.cache/hetero_phase/halted/D6a-20261130-025255/work.patch` (868 lines, 5 files) and applies cleanly to HEAD `4c8f6c1` in two `--include` passes; 5 of its 6 postchecks were green when it halted — it died on `gate_passed` + an unwritten report, not on design.
- The drill's deck count is hardcoded 6 at the arm site (`src/InputHandler.cpp:858`, `:897`, seed `0xB5B5ULL`); D6e owns the deck control. The seat record stores the exact five advisor inputs, which is what D6d's NPC prompt needs without a second advice call.
- `countingDrillActiveForTest()` now reports `!shoeIsOver()` instead of `shoeRemaining() > 0`; no test asserts it (verified by grep).
- The Counting branch's `draw()` no longer prints `"Esc: back to menu"` (it returns after the table); no test asserts that string (verified by grep).
- Suite measured at 799 today (`ctest --test-dir build -N`), floor 686 at `c815905`; expect 805 after this round.
- The developer's profile file does not exist today (`md5sum: No such file`); record that as the before/after baseline.
- D6b (the reveal), D6c (the count quiz), D6d (the NPC prompt) and D6e (the deck control) are separate items — this round builds none of them.
