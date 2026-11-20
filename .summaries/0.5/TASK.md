# TASK: B3 — the determinism harness: generalise the trainer's seeded-shoe variant into one tests/ harness, and convert every shoe-dependent test to pin through it

## Files in scope
- `tests/test_support/DeterministicShoe.hpp` (new — the harness header; the directory `tests/test_support/` does not exist yet, create it)
- `tests/test_determinism_harness.cpp` (new — the harness's own test TU)
- `tests/test_strategy_trainer.cpp`
- `tests/test_analytics.cpp`
- `tests/test_shoe_import.cpp`
- `tests/test_game_rules.cpp`
- `tests/test_reko_counting.cpp`
- `CMakeLists.txt`
- `.summaries/0.5/NEXT_STEPS.md`

Everything else is off-limits. **Every file above WILL be written** — `scope_complete` fails a declared literal file the round never changes, `scope_respected` fails an edit outside this list. `tests/test_game_rules.cpp` and `tests/test_reko_counting.cpp` are **added** to the manifest's list on purpose: milestone 4 is "the `startNewShoeForTest` path re-seeds after a boundary crossing", and `grep -rln startNewShoeForTest tests/*.cpp` today returns `test_analytics.cpp`, `test_game_rules.cpp`, `test_reko_counting.cpp` — two of those three were not in the manifest's SCOPE, so the milestone was unachievable as written. Record that in `RESULT.md`. `include/Game.hpp` is on the manifest's DO NOT TOUCH list, so the boundary seam is **read-only** through the accessors that already exist (`shoeGenerationForTest`, `deckCardsForTest`); no production header moves.

## Read first
Total ranged reading ≈ 96,500 chars (~24.1k tokens) — inside the 25,000-token project cap (PHASE_A.md rule 1: a bigger window does not fix a reading round, it enlarges it). Read NOTHING outside this list. Never open `src/Game.cpp` (19.9k tokens), `src/GameRenderer.cpp`, `include/nlohmann/json.hpp` (225k), `include/Game.hpp` whole, `.summaries/0.4/IDEAS.md`, `LEDGER.md`, `METRICS.jsonl` or `CONTEXT.md`.

- `include/Deck.hpp` whole (71 lines) — the seam this round is about: `shuffleWithSeed`, `shuffleSeed()`, `shoeDecks()`, the private shared body `shuffleWith`. Read-only.
- `src/Deck.cpp` whole (207 lines) — `shuffleShoe` (program-defined Fisher-Yates), `uniformIndex`, `shuffleWith` (cut card at index 25, `activeShoeRecord`), `setCards`, `draw` (pops back-to-front, cut card consumes a second card). This file must stay byte-identical; read it to know exactly what a pinned shoe is.
- `include/Game.hpp` lines 125-210 — the test seams the harness builds on: `setDeck`, `startTestRound(int seats)`, `deckSizeForTest()`, `deckCardsForTest()` (the shoe fingerprint), `shoeGenerationForTest()` (the boundary signal), `startNewShoeForTest()`, `startNewShoeWithSeedForTest(seed)`, `nextRoundForTest()`. Read-only.
- `include/Game.hpp` lines 760-780 — `resetShoeAnalytics` / `startNewShoe` / `startNewShoeWith` comments: the ONE place a shoe boundary is handled, and why an engaged `seed` is the only difference. Read-only.
- `include/StrategyTrainer.hpp` lines 47-115 — the variant being generalised: `startSessionWithSeedForTest(deckCount, seconds, seed)`, `setDeckForTest`, `remainingCardsForTest()`, `questionHandForTest()`, the private `startSessionWith` shared body.
- `src/StrategyTrainer.cpp` lines 63-96 — `startSessionWith`: `deck.create(deckCount)` then `shuffleWithSeed(*seed)` / `shuffle()`. This is the shape the harness generalises; do not edit it.
- `tests/test_support.hpp` whole (249 lines) — the conventions the new header must match: header-only + `inline`, the `_WIN32` shims (`env_set`/`env_get`, no bare `<unistd.h>`), `make_card`, `seed_deck`, `settleRound`, `IsolatedHome`, `ProcessHomeIsolation`. Do not edit it.
- `tests/test_process_isolation.cpp` whole (46 lines) — the process-scope HOME lock and the test that guards it. Read to understand the rule; **do not edit, do not delete, do not add a per-test HOME guard anywhere.**
- `tests/test_deck.cpp` lines 296-328 — the frozen golden order of the `0xC0FFEE` six-deck shoe (first eight cards + the cut card at index 25 + "same seed, second Deck ⇒ identical"). This is the reference the harness's pin must match; read-only.
- `tests/test_strategy_trainer.cpp` whole (275 lines) — conversion target 1. The B18 seed sweep is lines 222-245; the B19 injected-shoe case is 261-275; `startSession(6, 0)` sites are 65, 82, 102, 123, 137, 159, 176, 190, 209, 215, 264.
- `tests/test_analytics.cpp` lines 1-110 — includes, the shared fixtures (`padWithEights`, `humanLosesShoe`, `RoundRecord` builders) and the first seeded round.
- `tests/test_analytics.cpp` lines 148-265 — the two shoe-boundary cases: "Every stat box except Bankroll restarts at the shoe boundary" (boundary at 174, **no re-pin after**) and "Streaks and std dev do not leak from one shoe into the next" (boundary at 250, re-seeded by hand at 251).
- `tests/test_analytics.cpp` lines 272-300 — "Both counting systems restart at the shoe boundary": boundary at 290 with **no re-pin** and no further play.
- `tests/test_analytics.cpp` lines 796-855 — "A whole shoe of ordinary rounds keeps the edge inside the expected band": the B18 five-seed sweep (`startNewShoeWithSeedForTest`) to convert.
- `tests/test_analytics.cpp` lines 935-1012 — "U12: the session accumulator spans shoes…": the B20 case. Boundary at 985 re-pinned with the all-8s controlled deck. **The lesson is written at 978-984: a seeded real shuffle is NOT enough where the assertions are exact round counts — that case needs a CONTROLLED deck, not merely a repeatable one.** The harness must offer both.
- `tests/test_shoe_import.cpp` lines 230-375 — the fixtures `neutral_shoe()` (240), `drive_rounds()` (250), `seat_persisting_human()` (261), `guest_setup()` (268), and the two wiring cases with boundaries at 312 and 360 (each followed by a hand `seed_deck`).
- `tests/test_game_rules.cpp` lines 203-216 — "A configurable deck count rebuilds the shoe with that many decks": `startNewShoeForTest()` at 213, asserts `deckSizeForTest() == numDecks*52+1`.
- `tests/test_reko_counting.cpp` lines 60-100 — "Reko seed follows the live deck-count rule": `startNewShoeForTest()` inside a loop over 1/2/4/6/8 decks at 79.
- `CMakeLists.txt` lines 141-245 — `add_executable(Blackjack2Tests …)` with the **explicit** test source list (no glob), `target_include_directories(Blackjack2Tests PRIVATE tests)` (so `#include "test_support/DeterministicShoe.hpp"` resolves), the C++20 target property, `catch_discover_tests`.
- `.summaries/0.5/NEXT_STEPS.md` lines 585-611 — the B3 section to strike. **The manifest's `READ_BUDGET` cites 555-584; that range is B2's tail — B3 is 585-611.** Use 585-611 and record the drift.
- `.summaries/0.5/ideas/_seed-ideas.md` whole — item 4, "A determinism harness for the whole suite", the idea this round is.
- `.summaries/0.5/ideas/_rules.md` whole — the eight rules every change inherits (rule 1: a shoe is its seed; rule 3: new RNG goes through `Deck::shuffleWithSeed`).

## Do exactly
0. **Opening report in `RESULT.md` BEFORE any code** (this is where the round's open decision is answered — see Guardrails): measure and paste `git rev-parse --short HEAD` (measured **`78c30d0`** at plan time), `ctest --test-dir build -N | tail -1` (measured **533**; the manifest's floor is **508** at `df2959d`), and `md5sum ~/.local/share/blackjack/saves/player_profile.json` (baseline `ac722a6ae5db5ebbde28fac94239fb09`). Then answer, in writing, the open decision: **what the harness does when a test crosses a shoe boundary and does not re-seed.** The answer to adopt and implement: **it fails loudly, by name** — the harness throws a named `test_support::determinism::BoundaryViolation` whose message names the harness, the rule (B18/B20) and the number of unreseeded crossings; Catch2 reports it against the test case's own name. **A silent re-seed is forbidden** — it hides the exact defect this round exists to retire. Record the answer before the code, not after.
1. **Write the failing test FIRST and confirm it is red.** Create `tests/test_determinism_harness.cpp` and register it in `CMakeLists.txt` inside the `add_executable(Blackjack2Tests …)` source list (the suite is an explicit list, not a glob — an unregistered TU looks like coverage and is nothing). Name the three cases exactly (ids land at **#534+**; locate by **name**, ids shift on insertion):
   - `the harness pins an identical shoe across two runs of the same seed` `[Determinism][Harness]`
   - `the harness's shoe is identical under -j8: no process state enters the shoe` `[Determinism][Harness][Concurrency]`
   - `a test that crosses a shoe boundary and forgets to re-seed is CAUGHT by name` `[Determinism][Harness][Boundary]`

   Confirm red **without a build** with the windowless syntax check (verified working on this tree):
   `g++ -std=c++20 -fsyntax-only -I include -I tests -I build/_deps/catch2-src/src -I build/_deps/catch2-build/generated-includes tests/test_determinism_harness.cpp`
   It is red because `tests/test_support/DeterministicShoe.hpp` does not exist — the compiler names the missing header. Paste the exact compiler output into `RESULT.md`.
2. **Write `tests/test_support/DeterministicShoe.hpp`** (header-only, `inline`, `namespace test_support`, no SFML type, no `Game&` beyond a reference parameter, no `<unistd.h>` — match `test_support.hpp`'s platform discipline). It must provide, at minimum:
   - `determinism::kShoeSeed` = `0xC0FFEEULL` (the golden shoe from `tests/test_deck.cpp:299`) and `determinism::kSweepSeeds[]` = `{1, 7, 42, 1234, 99991}` — the suite pins **named** seeds, never a private literal per file.
   - `determinism::ShoeFingerprint { std::size_t cards; unsigned long long digest; }` + `fingerprint(const std::vector<Card>&)` — a pure, order-sensitive digest of a shoe, and `operator==`.
   - `class PinnedShoe` constructed from `Game&` (+ seed, defaulting to `kShoeSeed`): the constructor pins through **`Game::startNewShoeWithSeedForTest`** (the generalised trainer variant — no new RNG, no `std::shuffle`, no `std::random_device`). Members: `pin(seed)`, `pinControlled(const std::vector<Card>&)` (through `Game::setDeck` — the B20 remedy for exact-count assertions), `reseeded()`, `unreseededCrossings()`, `check()`, `shoe()` (fingerprint of `deckCardsForTest()`), and a destructor that calls `check()`.
   - **Boundary detection without touching `Game`:** store `game.shoeGenerationForTest()` at every pin; every harness call and the destructor compare the live generation to the stored one; each increment is one crossing; any `pin`/`pinControlled` clears the debt. `check()` throws `BoundaryViolation` (message names the harness, the rule, and the count) when `unreseededCrossings() > 0`. The destructor calls `check()` and **never re-seeds**.
   - `pinTrainer(StrategyTrainer&, int deckCount, int seconds, unsigned long long seed)` → `startSessionWithSeedForTest`, so the trainer's own sweep goes through the same front door.
3. **Make the three cases green**, and prove each non-vacuous:
   - Case 1: pin `kShoeSeed` in two separate `Game(true)` instances and assert `shoe()` is identical; assert the pinned order equals a hand-built `Deck::create(6) + shuffleWithSeed(seed)` card for card (this is the anti-parallel-engine assertion); assert the first eight cards and the cut card at index 25 match the frozen golden values in `tests/test_deck.cpp:312-321`.
   - Case 2: freeze the digest as a constant computed once from the real code, and assert the pinned fingerprint equals that constant **after** (a) 200 driven rounds of real play, (b) an active `test_support::IsolatedHome`, and (c) a second pin in the same process — i.e. no PID, clock, address, prior-RNG state enters the shoe. Each ctest case is its own process, so the frozen constant **is** the cross-process / `-j8` oracle. Record the constant and the command that produced it in `RESULT.md`, and prove non-vacuity by pinning `kShoeSeed + 1` and watching the digest check go red.
   - Case 3: cross a boundary (`game.startNewShoeForTest()`) inside a nested scope, then `REQUIRE_THROWS_AS(watch.check(), test_support::determinism::BoundaryViolation)` and assert the message names the rule; then re-pin and assert `unreseededCrossings() == 0` and that the same `check()` no longer throws. Prove the destructor path too: a deliberately-violating watch in a nested scope must fail the case when the re-pin is removed — run it once, record the red, restore.
4. **Convert the three `random_device` files** (milestone 3): `tests/test_strategy_trainer.cpp`, `tests/test_analytics.cpp`, `tests/test_shoe_import.cpp`. Route every shoe pin through the harness (`PinnedShoe` / `pinTrainer` / `pinControlled`), replacing the hand-rolled seed arrays and `seed_deck` calls that stand in front of a boundary. **The postcheck is `grep -rln "random_device" tests/*.cpp` and it must return 0 files — it matches COMMENTS too.** Today all four hits (`test_strategy_trainer.cpp:224`, `test_analytics.cpp:800`, `:978`, `test_shoe_import.cpp:308`) are prose inside B18/B20 comments; reword them (e.g. "the unseeded OS shuffle") so the literal string is gone. Keep each test's original intent: the B18 sweep at `test_analytics.cpp:798` and `test_strategy_trainer.cpp:222` must keep sweeping a **real shuffled** shoe over the same five named seeds; the B20 case at `test_analytics.cpp:935` must keep the **controlled all-8s** deck (a seeded real shuffle makes it fail deterministically — the comment at 978-984 says so). Do not weaken, widen or delete an assertion to make a conversion pass.
5. **Convert the `startNewShoeForTest` path** (milestone 4): `tests/test_analytics.cpp` (boundaries at 174, 250, 290, 985), `tests/test_game_rules.cpp:213`, `tests/test_reko_counting.cpp:79`. Every crossing is followed by a re-pin through the harness, and every one of those tests carries a `PinnedShoe` so an unreseeded crossing fails loudly by name. `test_reko_counting.cpp` loops the boundary over 1/2/4/6/8 decks — re-pin inside the loop. `test_game_rules.cpp:213` asserts only a card count, so it needs the pin, not a controlled deck.
6. **Strike B3 in `.summaries/0.5/NEXT_STEPS.md`** (lines 585-611): what shipped, what was deliberately **not** built (no production-code change, no `Game.hpp` seam, no `reshuffleWithRemainingWithSeed`, no conversion of the tests that never cross a boundary), and what it made cheap (B4's pinned shoe, A2's two-replay comparison, B2's fork reconstruction).
7. **Re-run the full gate and record every number in `RESULT.md`**: `cmake --build build -j4 && ctest --test-dir build --output-on-failure`, then `-j8`, then a 10× `-j8` soak, then a clean configure + build into a fresh directory (`cmake -B /tmp/bj_clean -S . && cmake --build /tmp/bj_clean -j8`), then `ctest --test-dir build -N | tail -1`. Profile md5 before and after the suite. `git diff --quiet src/Deck.cpp && echo deck-untouched`. Commit message: `test(B3): determinism harness -- every shoe-dependent test pins its shoe through Deck::shuffleWithSeed`. **Record the proof in `RESULT.md`; run no harness command, never write `TASK.md`, no mutating git.**

## Acceptance
- The three named cases in `tests/test_determinism_harness.cpp` went **red first** (compiler names the missing header — the exact output is in `RESULT.md`) and are green **by name**; the TU is registered in `CMakeLists.txt`.
- The harness pins a shoe **through `Deck::shuffleWithSeed`** (via `Game::startNewShoeWithSeedForTest` / `StrategyTrainer::startSessionWithSeedForTest`): the pinned order equals a hand-built `create + shuffleWithSeed` shoe card for card and matches the frozen golden order, so there is provably no second RNG.
- A test that crosses a shoe boundary and does not re-seed is **CAUGHT, loudly, by name** (`BoundaryViolation`, message names the harness + the B18/B20 rule + the crossing count) — proven non-vacuous by a measured red. No code path in the harness re-seeds silently.
- Every test that needs a known shoe pins one through the harness: `test_strategy_trainer.cpp`, `test_analytics.cpp`, `test_shoe_import.cpp`, `test_game_rules.cpp`, `test_reko_counting.cpp` — and every `startNewShoeForTest` crossing in them is followed by a re-pin.
- `grep -rln "random_device" tests/*.cpp` → **0 files** (was 3: `test_strategy_trainer`, `test_analytics`, `test_shoe_import`); `grep -q tests/test_determinism_harness CMakeLists.txt` passes; `grep -rn 'setenv("HOME"' tests/*.cpp` finds **nothing**; `tests/test_process_isolation.cpp` is present and unmodified.
- `shuffleShoe` is byte-identical: `git diff --quiet src/Deck.cpp` exits 0 (likewise `include/Deck.hpp`, `src/Game.cpp`, `include/Game.hpp`, `src/HandEvaluator.cpp`).
- Suite green at **or above 508** (measured 533 at start — never finish below the starting count), clean at `-j4` **and** `-j8**, 10× `-j8` soak is **10 clean / 0 failing**, the developer's profile md5 is unchanged across the suite, and a clean configure + build into a fresh directory exits 0.
- `RESULT.md` carries: the opening report with the boundary answer, the red compiler output, the frozen digest constant + how it was produced, the non-vacuity reds, the measured counts, and the note that the manifest's `NEXT_STEPS.md` range (555-584) is stale (B3 is 585-611) and that two test files were added to scope.
- `NEXT_STEPS.md` B3 is struck with the shipped / deliberately-not-built note. `git status --porcelain` is empty at the end.

## Guardrails
- **Seed the shuffle, never change it.** New RNG goes through `Deck::shuffleWithSeed`; the shuffle is program-defined (`shuffleShoe`), not `std::shuffle`. **No new RNG engine, no parallel engine, no `std::random_device`, no `std::mt19937` in test code, no change to `shuffleShoe`** — `src/Deck.cpp` stays byte-identical.
- **Test infrastructure only.** No production code, no persisted field, no schema change. `include/Game.hpp` is read-only: use the existing `*ForTest()` accessors (`shoeGenerationForTest`, `deckCardsForTest`, `deckSizeForTest`), do not add a seam.
- **Never add a per-test HOME guard.** Isolation is process-scope (`test_support::ProcessHomeIsolation`, instantiated in `tests/test_process_isolation.cpp`); a per-test guard is a defect. `IsolatedHome` may be *used*, never re-implemented, and `setenv("HOME"` must not appear in any `tests/*.cpp`.
- **A test that crosses a shoe boundary re-seeds the deck afterwards** (B18/B20). The harness detects the crossing; it does not paper over it.
- **Register every new test TU in `CMakeLists.txt`** — explicit source list, not a glob.
- **Headless-first:** `Game(true)`, no display, no audio device, no filesystem outside the isolated temp `$HOME`.
- **The B20 lesson binds:** where a test asserts exact round counts, pin a **controlled** deck (`pinControlled`, all-8s ⇒ no naturals, no insurance prompt), not merely a repeatable seeded shuffle.
- **Do not weaken a test to convert it.** No widened bands, no deleted assertions, no `guard` caps raised, no seed sweep shortened. A conversion that changes what a test proves is a new defect with a green suite.
- **One item only.** No B4 `BetPolicy`, no fork work, no `Simulator`, no `reshuffleWithRemainingWithSeed`, no "while I'm here" edits, no `.summaries/0.4/*` writes, no harness/Python changes.
- Keep test names and tags ASCII (grep-ability; `ctest -R` matches names, not files).
- Do not invent numbers — measure them. Do not call `ask_question`; record decisions in `RESULT.md`.

## Do NOT touch
- `src/Deck.cpp`
- `include/Deck.hpp`
- `src/Game.cpp`
- `include/Game.hpp`
- `src/HandEvaluator.cpp`
- `tests/test_process_isolation.cpp`
- `include/nlohmann/json.hpp`
- `.summaries/0.4/CONTEXT.md`
- `.summaries/0.4/first_handoff.md`
- `.summaries/0.4/LEDGER.md`

Also off-limits this round (they exist and are read-only reference): `tests/test_support.hpp` (the shared infra — the harness is a **new** header, not an edit to it), `tests/test_deck.cpp` (the frozen golden order), `tests/test_achievements.cpp`, `tests/test_persists_progress.cpp`, `tests/test_profile_settings.cpp`, `tests/test_shoe_code.cpp`, `include/StrategyTrainer.hpp`, `src/StrategyTrainer.cpp`, every file under `src/` and `include/` not named in scope, every file under `tools/`, and every `.summaries/0.5/` doc except `NEXT_STEPS.md`.

## Carry over
- **B3 has never run.** Both overnight passes scored "no postchecks ran — nothing measures this item's own goal" and the preserved dir is empty of source: `/home/william-ament/.cache/hetero_phase/halted/B3-20261120-052520/MANIFEST.txt` says "NO SOURCE WORK". This is a fresh start, not a resume.
- The `random_device` postcheck greps **comments**: all four current hits are prose inside B18/B20 comments, so the conversion must reword them, not just delete code.
- `Game::shoeGenerationForTest()` (`include/Game.hpp:176`) is the boundary signal the harness can poll with no production change; `deckCardsForTest()` (`:150`) is the shoe fingerprint. `Game::setDeck` does **not** bump `shoeGeneration`, so `pinControlled` must clear the crossing debt itself.
- The frozen golden order for seed `0xC0FFEE` is `tests/test_deck.cpp:299-328` (values `{12,7,13,3,1,7,4,6}`, suits `{3,1,1,3,0,1,0,2}`, cut card at index 25, 313 cards) — the harness's pin must match it, which is also the anti-parallel-engine proof.
- `test_analytics.cpp:978-984` is the B20 lesson in the coder's own file: a seeded real shuffle makes the exact-count case fail **deterministically**; that case needs the controlled all-8s deck.
- Suite floor **508** (manifest, at `df2959d`); measured **533** at `78c30d0`. Test ids shift on insertion and not uniformly — locate by **name**, get counts from `ctest -N`.
- The manifest's `READ_BUDGET` cites `NEXT_STEPS.md` 555-584; B3 is **585-611** (555-584 is B2's tail). Say so in `RESULT.md` so the manifest gets fixed.
- `tests/test_support/` is a new directory next to the existing `tests/test_support.hpp`; the include path `tests` is already on the test target. If a compiler resolves `#include "test_support.hpp"` to the directory, record it in `RESULT.md` and use a relative include — do not rename `test_support.hpp`.
- The new header is included by ~6 TUs and the release workflow compiles every target on MSVC: keep it header-only/`inline` and use `test_support.hpp`'s `env_*` shims, never a bare `<unistd.h>`.
- B4 (the Simulation Lab) and A2 (#4b) both want this seam; keep the API's names stable and documented in the header's own comment block.
