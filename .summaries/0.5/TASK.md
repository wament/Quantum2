# TASK: B2a — add the pure `DecisionFork` module (`include/DecisionFork.hpp` + `src/DecisionFork.cpp`) with `deckStateAtDeal` exact seed reconstruction (back-drop, cut-card double-pop), fork markers, the continuation-shoe refusal, and the byte-identical-profile test, registered in `CMakeLists.txt`

## Files in scope
- include/DecisionFork.hpp
- src/DecisionFork.cpp
- tests/test_decision_fork.cpp
- CMakeLists.txt
- .summaries/0.5/RESULT.md (the handoff answer file — write it; the harness exempts it from scope)

## Read first
- `.summaries/0.5/TASK.md` lines 1-1 — you are reading it; everything you need is in here
- `tests/fixtures/fork_shoe_seed42.txt` lines 1-641 — **THE RECONSTRUCTION TARGET, supplied as data.** Structure: `seed 42` (line 6), `decks 6` (7), `shoe_size 313` (8), `shoe` block = lines 10-322 (313 cards, `end` at 323), `dealt 288` (324), `drawn` block = lines 326-613 (288 cards, `end` at 614), `remaining_size 24` (615), `remaining` block = lines 617-640 (24 cards, `end` at 641). Card = `value,suit`. The cut card `14,0` sits at **shoe index 25** (file line 35) and appears **nowhere** in the `drawn` block. `remaining` == shoe indices 0-23. **Match this data; never derive a card order by running the game.**
- `include/Deck.hpp` lines 1-72 — `create`, `shuffleWithSeed`, `setCards`, `draw`, `getCards`, `shuffleSeed`, `shoeDecks`, and the private `cards` vector whose order `deckStateAtDeal` must reproduce
- `src/Deck.cpp` lines 1-207 — `Deck::draw()` (lines 165-185) is the whole cut-card question: it pops `cards.back()`, and if that card `isCutCard()` it pops a **second** card and returns *that*. 288 draws therefore remove **289** cards. `shuffleWith` (74-99) inserts the cut card at index 25
- `include/GameRecord.hpp` lines 135-176 — `HandOutcome` (`cards`, `actions`, `wager`, `payout`, `won`, `surrendered`, `insuranceBet`, `insuranceTaken`, `playerIndex`) and `RoundRecord` (`dealerCards`, `playerHands`, `cardsRemaining`)
- `include/GameRecord.hpp` lines 191-228 — `ShoeRecord`: `rounds`, `isContinuation`, `mode`, `shuffleSeed`, `shoeDecks`, `shoeCardCount`, and the comment naming `isContinuation` as the reconstruction boundary for forks
- `include/Game.hpp` lines 101-110 — `enum class RoundState { PlaceBets, OfferInsurance, PlayerTurn, DealerTurn, Cleanup }`
- `include/Game.hpp` lines 118-152 — `Game(bool headless)`, `setDeck`, `startTestRound(int seats)`, `testPlayer`, `deckCardsForTest`, `roundStateForTest`, `currentRoundRecordForTest`, `startNewShoeWithSeedForTest`
- `include/Game.hpp` lines 255-272 — the public actions you fork between: `hit()`, `stand()`, `doubleDown()`, `split()`, `surrender()`
- `include/Game.hpp` lines 300-322 — `persistsProgress()` / `setPersistsProgress(bool)`: the shared non-persisting predicate (rule 5) and the three paths it gates
- `include/Game.hpp` lines 725-770 — `advanceTurnState(float)`, `confirmBet()`, `confirmInsurance()`, `declineInsurance()` (all public, headless-safe)
- `include/Card.hpp` lines 1-26 — `Card{value, Suit}`, `isAce()`, `isCutCard()`
- `include/Hand.hpp` lines 1-45 — `Hand(std::vector<Card>)`, `getValue()`, `isSoft()`, `isBust()`, `canSplit()`, `canDouble()`, `size()`, `getCard(i)`
- `include/GameRules.hpp` lines 28-42 — `GameRules` (7 fields) and `surrenderEnabled()`; the card-count model reads surrender/DAS from here
- `include/ShoeShare.hpp` lines 55-69 — the action-token charset, stated in the comment: `actions` is a **vector of tokens**, `Game.cpp` pushes exactly `"H" "S" "D" "P" "R"`, and **insurance lives in its own fields, not in the action list**
- `include/PresentationLayout.hpp` lines 113-122 — `isSfmlSafeAscii()` (U13); assert it on every new string **from the test TU**, never from the module header
- `tests/test_support.hpp` lines 66-122 — `make_card`, `seed_deck`, `start_round`, `tickFrame`, `advanceToDealerTurn`, `settleRound` (the sanctioned headless drivers)
- `tests/test_support.hpp` lines 148-192 — `test_support::IsolatedHome` and `home.profilePath()`: the HOME guard the profile test must use (B17)
- `tests/test_persists_progress.cpp` lines 118-160 — the byte-identical-profile test to copy: phase 1 ordinary play creates a real profile, phase 2 `setPersistsProgress(false)` + a full run leaves the bytes **and** `testPlayer(0).saveWriteCount` unchanged, phase 3 proves the gate is reversible
- `CMakeLists.txt` lines 80-120 — `target_sources(Blackjack2 PRIVATE ...)`: append `src/DecisionFork.cpp` after `src/ActionEV.cpp` (line 115)
- `CMakeLists.txt` lines 140-180 — `add_executable(Blackjack2Tests ...)`: the explicit **source list, not a glob**; append `src/DecisionFork.cpp` after `src/ActionEV.cpp` (line 175), and note the `tests/*.cpp` list begins at line 177
- `CMakeLists.txt` lines 228-236 — the tail of the test list: append `tests/test_decision_fork.cpp` after `tests/test_leak_report.cpp` (line 232)
- `.summaries/0.5/ideas/01-decision-fork-what-would-have-happened.md` lines 45-86 — the settled design detail and the four gotchas (cut card = two cards, mid-shoe reshuffle, card drift, surrender/insurance)
- `.summaries/0.5/ideas/_rules.md` lines 9-30 — rules 1-3 (a shoe is its seed; a seed describes a *fresh* shoe only; the shuffle is program-defined so a seed means the same shoe everywhere)
- **NEVER open:** `include/nlohmann/json.hpp` (225k), `src/Game.cpp` (19.9k), `src/GameRenderer.cpp`, `src/Replay.cpp`, `src/ReplayView.cpp`, `include/Game.hpp` **whole** (50k — range-read only), `include/Serialization.hpp` whole, `src/PlayerProfile.cpp`, `.summaries/0.4/CONTEXT.md`, `.summaries/0.4/IDEAS.md` whole, `.summaries/0.5/NEXT_STEPS.md` whole, `.summaries/0.5/CONTEXT.md`, `.summaries/0.5/PHASE_B2.md`. Everything you need from those is stated above.

## Do exactly
1. **Write the failing test FIRST and confirm it is red.** Create `tests/test_decision_fork.cpp` (Catch2, `#include <catch2/catch_all.hpp>` + `"test_support.hpp"`) with these six named cases, register it in `CMakeLists.txt` (line ~232), and record the red. The required red is the compiler naming the missing header — run the isolated syntax check that needs no window:
   `g++ -std=c++17 -fsyntax-only -I include -I tests -I build/_deps/catch2-src/src -I build/_deps/catch2-build/generated-includes tests/test_decision_fork.cpp`
   Paste the exact `fatal error: DecisionFork.hpp: No such file or directory` output into `RESULT.md` before writing any module code. The cases (all `[DecisionFork]`, all asserted against the **supplied fixture**, never a derived order):
   - **`"deckStateAtDeal(seed=42, decks=6, dealt=288) reproduces the fixture's remaining section exactly" [DecisionFork][Reconstruct]`** — parse the fixture with the established path pattern `fs::path(__FILE__).parent_path() / "fixtures" / "fork_shoe_seed42.txt"` (the binary runs from `build/`, so a bare repo-relative path will not resolve — see `tests/test_profile_settings.cpp:158-160`). Require `deckStateAtDeal(42ULL, 6, 288).remaining` to equal the 24 `remaining` cards, in order, and `.cardsRemoved == 289`.
   - **`"cutCardDoublePop: 288 draws remove 289 cards and the 288th drawn card is 4,1, not the cut card 14,0" [DecisionFork][CutCard]`** — name the case after the bug. Assert `deckStateAtDeal(42,6,288).cardsRemoved == 289` (not 288), `.cutCardConsumed == true`, that the fixture's 288th `drawn` entry is `4,1` (shoe index 24) and **not** `14,0` (the cut card at index 25), and that `14,0` appears in **no** `drawn` line.
   - **`"the fork-marker set equals the set of rounds where the human had a choice" [DecisionFork][Markers]`** — build a `ShoeRecord` in the test with a mix: a human hand with `actions = {"H","S"}`, a human hand with `actions = {}` (blackjack, no choice), an NPC hand (`playerIndex = 1`) with actions, a surrendered hand (`actions = {"R"}`), and a round whose `dealerCards[1].isAce()` with `insuranceTaken = true`. Require `forkMarkers(shoe)` to match the expected set **by size AND by membership** — no more, no less.
   - **`"surrender and insurance change the card count: modelled explicitly" [DecisionFork][CardCount]`** — assert `cardsConsumedByAction` per token: `'H'`=1, `'D'`=1, `'S'`=0, `'P'`=2 (one card to each of the two split hands), `'R'`=0, insurance=0; and assert a surrender fork's deck state is exactly one card shallower than a hit fork's at the same deal point.
   - **`"forking past a reshuffle refuses by name: isContinuation is a reconstruction boundary" [DecisionFork][Continuation]`** — a `ShoeRecord` with `isContinuation = true` yields `refusal() == Refusal::ContinuationShoe` and `refusalName()` == the literal `"continuation-shoe"`, with **no** `RoundRecord` invented; a `mode == ShoeMode::DailyChallenge` shoe refuses by name too (rule 8).
   - **`"a fork leaves the saved profile byte-identical" [DecisionFork][Persist]`** — under `test_support::IsolatedHome`, phase 1: a persisting `Game(true)` plays past `Constants::AUTO_SAVE_EVERY_HANDS` so a real profile exists, read its bytes; phase 2: run the fork (its own `Game(true)` with `setPersistsProgress(false)`), then require the file bytes **unchanged** and `saveWriteCount` unchanged; phase 3: the gate is reversible (a normal session writes again), so the assertion is not satisfiable by a game that never writes.
2. **Record the A9 answers in `.summaries/0.5/RESULT.md` before writing any module code** (this is the opening report; v1 is this-round-only per the settled constraints — record, do not re-open the scope): **(a) fork depth = one decision, not a walk** — a fork resolves the single chosen decision, that hand, and the dealer, and produces exactly one `RoundRecord`; rest-of-shoe is v2 and drifts. **(b) the cut-card question** — a fork point is a *player decision*, never a card index; `deckStateAtDeal` counts **draws** and models the double-pop (288 draws = 289 cards removed), reports `cutCardConsumed`, and a fork whose deal point sits past a consumed cut card is **refused** (`Refusal::CutCardCrossed`), because the cut card is consumed silently and a fork at the cut is not a fork at a round.
3. **Write `include/DecisionFork.hpp` — pure, no SFML.** `#pragma once`; include only `<vector> <cstddef> <string> <memory>` plus `"Card.hpp" "Deck.hpp" "GameRecord.hpp" "GameRules.hpp"`. **Forward-declare `class Game;` and do NOT include `"Game.hpp"`** — `include/Game.hpp:3` is `#include <SFML/Graphics.hpp>`, and postcheck 4 greps the header for `SFML` and fails on a hit. Because `Game` is incomplete in the header, hold it as `std::unique_ptr<Game>` and declare `~DecisionFork();` **out-of-line in the .cpp** (a header `= default` destructor needs the complete type and will not compile). No window type, no `sf::` type, no `Game&` member. Expose `Game* gameForTest();` (a pointer to the incomplete type is fine) so the profile test can drive the fork's own `Game`. Public surface, in `namespace fork`:
   - `struct DeckState { std::vector<Card> remaining; std::size_t cardsRemoved = 0; bool cutCardConsumed = false; };` — `remaining` is in **Deck's internal order**: index 0 is the deepest card, `back()` is the next card `draw()` returns.
   - `DeckState deckStateAtDeal(unsigned long long seed, int decks, std::size_t cardsDealtSoFar);` and the shoe-taking overload `DeckState deckStateAtDeal(const std::vector<Card>& shoe, std::size_t cardsDealtSoFar);`
   - `int cardsConsumedByAction(char action, const GameRules& rules);`
   - `struct ForkMarker { int roundIndex; int handIndex; char action; bool insurance; };` and `std::vector<ForkMarker> forkMarkers(const ShoeRecord& shoe);`
   - `enum class Refusal { None, ContinuationShoe, DailyMode, CutCardCrossed, NotADecisionPoint };` and `const char* refusalName(Refusal);` (stable ASCII literals; the continuation one is exactly `"continuation-shoe"`)
   - `class DecisionFork { public: DecisionFork(const ShoeRecord&, int roundIndex, int handIndex, char action, const GameRules&); ~DecisionFork(); DecisionFork(DecisionFork&&) noexcept; bool ok() const; Refusal refusal() const; const DeckState& deckState() const; const RoundRecord& result() const; std::string verdict() const; Game* gameForTest(); private: std::unique_ptr<Game> game_; DeckState deck_; RoundRecord result_; Refusal refusal_ = Refusal::None; };`
4. **Write `src/DecisionFork.cpp`.** `deckStateAtDeal(seed, decks, n)`: `Deck d; d.create(decks); d.shuffleWithSeed(seed);` then loop `n` times calling `d.draw()` and count every card `draw()` **removed** (the cut-card pop counts too — that is the double-pop, and it is why `cardsRemoved` can exceed `n`); return `d.getCards()` as `remaining`, the removal count, and `d.reachedCutCard()`. The shoe-taking overload drops from the **back** of the supplied vector (`cards.back()` is what `draw()` pops) applying the same double-pop when the dropped card `isCutCard()`. **Never** drop from the front.
5. **Wire the fork onto the live headless `Game`.** In the constructor: refuse first (check `shoe.isContinuation`, then `shoe.mode == ShoeMode::DailyChallenge`, then the marker membership, then `cutCardConsumed`) and return with `refusal_` set — invent nothing. Otherwise `game_ = std::make_unique<Game>(true); game_->setPersistsProgress(false);` (the shared predicate, **not** a fork-specific conditional), `game_->setDeck(...)`, `startTestRound(1)`, `confirmBet()`, apply the forked action, drive with `test_support`-style ticking (`advanceTurnState`, `deltaTime` is a public `Game` member) until the round settles, and read `currentRoundRecordForTest()` into `result_`. **The `setDeck` trap:** `Game::setDeck` (src/Game.cpp:1001-1004) reverses its argument into `Deck::setCards`, and `draw()` pops `back()`, so the **first card dealt is `injected.front()`**. `DeckState::remaining` holds the next-dealt card at the **back**, so pass `std::vector<Card>(deck_.remaining.rbegin(), deck_.remaining.rend())`. Getting this backwards deals the shoe from the wrong end and every outcome is confidently wrong.
6. **Model surrender and insurance explicitly** (milestone 4): `cardsConsumedByAction` returns 0 for `'R'` and for insurance, 1 for `'H'`/`'D'`, 2 for `'P'`; insurance is read from `HandOutcome::insuranceTaken` / `insuranceBet`, **never** from `actions` (the token list is only `H S D P R`); the insurance marker fires when `round.dealerCards.size() >= 2 && round.dealerCards[1].isAce()` (the up-card is `dealerCards[1]`, the convention `src/Replay.cpp:389` uses).
7. **Markers = human choice only** (milestone 5): one marker per action token of every hand with `playerIndex == 0` and a non-empty `actions`, plus the insurance marker; skip NPC seats and hands with no choice. Keyed `(roundIndex, handIndex)`.
8. **Register and build.** `cmake --build build -j4 && ctest --test-dir build -R "DecisionFork" --output-on-failure` → green. Then the **full** gate: `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure`, and `ctest --test-dir build -N | tail -1`. Record the counts in `RESULT.md`.
9. **Write the proof to `.summaries/0.5/RESULT.md`**: the A9 answers (step 2), the red compiler output, the four fixture assertions with the exact numbers they compare (289 removed, 24 remaining, `4,1` at 288), the refusal names, the byte-identical result, and the final suite count. **Run no harness command** — the orchestrator runs the postchecks.

## Acceptance
- The six named cases went **red first** (compile error naming the missing `DecisionFork.hpp`, pasted in `RESULT.md`) and are **green**.
- `deckStateAtDeal(42, 6, 288)` reproduces the fixture's `remaining` section **exactly** — the 24 cards, shoe indices 0-23, in order — and reports `cardsRemoved == 289`.
- The cut-card double-pop is modelled explicitly: 288 draws remove 289 cards, the 288th drawn card is `4,1` (index 24) and not `14,0` (index 25), and the cut card never appears in the drawn sequence.
- Surrender and insurance are modelled explicitly and change the card count; the marker set equals the human-choice set exactly, asserted by **size AND membership**.
- `isContinuation` is detected and forking past a reshuffle **refuses by name** (`Refusal::ContinuationShoe` / `"continuation-shoe"`); the Daily refuses too; nothing is invented.
- A fork runs on a headless `Game(true)` with `setPersistsProgress(false)` and leaves the saved profile **byte-identical** (file bytes and `saveWriteCount` unchanged), with the reversibility phase so the check is non-vacuous.
- `include/DecisionFork.hpp` contains **no** `SFML` substring; `src/DecisionFork.cpp` compiles into both targets; `reshuffleWithRemainingWithSeed` appears **nowhere** in `src/` or `include/`.
- `include/DecisionFork.hpp`, `src/DecisionFork.cpp`, `DecisionFork` and `tests/test_decision_fork` are all present in `CMakeLists.txt`; the suite is green at **≥ 508** (measured **521** at `9ca45bd` before this round; the new cases should raise it), clean at `-j4` and `-j8`, and the developer's real profile md5 is unmoved across the suite.

## Guardrails
- **One item only.** B2a is the pure module. Do not start B2b (`AppMode::ReplayFork`), B2c (the strip/markers/docs), or any Part A item. No "while I'm here" edits.
- **The reconstruction inputs are SUPPLIED data — match them, never derive them.** Do not run the game, a scratch binary, or a `/tmp` script to discover card orders; the first Part B night died exactly that way. The fixture is the target.
- **Do not write `reshuffleWithRemainingWithSeed(played, seed)`** — postcheck 5 greps `src include` and fails if it exists. Detect `isContinuation` and refuse.
- **Forks are never authoritative**: no `PlayerStats`, no `longHistory`, no achievements, no bankroll; gate with the shared `Game::persistsProgress()` predicate, not a fork-specific conditional.
- **Legal fork points are player decisions only** (hit/stand/double/split/surrender/insurance). No betting what-ifs (the postponed #5). **Forks live in memory only** — no schema change, no `forks` array on `ShoeRecord`, no `Serialization.hpp` edit.
- **No parallel engine, no second RNG.** Point the existing headless `Game(true)` at the question; seed only through `Deck::shuffleWithSeed`.
- **No SFML in the header** (postcheck 4 greps it) — forward-declare `Game`, keep the destructor out-of-line.
- **ASCII only** for every string the module returns (the refusal names, the verdict line); assert `PresentationLayout::isSfmlSafeAscii` from the test TU.
- Any test driving a real `Game`/`Player` runs under `test_support::IsolatedHome` (B17); **never add a per-test HOME guard**. A test that crosses a shoe boundary re-seeds the deck afterwards (B18/B20).
- `Player::getProfile()` returns by value — never bind it to `const auto&`, and never read shoe history per frame.
- Do not touch the developer's real profile; do not invent a number — measure (`ctest -N`, `git rev-parse --short HEAD`, `md5sum`).
- The suite is one Catch2 binary with an **explicit source list, not a glob** — an unregistered test TU is not built and not run.

## Do NOT touch
- src/Deck.cpp
- include/Deck.hpp
- src/GameRenderer.cpp
- src/ReplayView.cpp
- src/Replay.cpp
- include/Serialization.hpp
- src/PlayerProfile.cpp
- include/nlohmann/json.hpp
- .summaries/0.4/CONTEXT.md
- .summaries/0.4/first_handoff.md
- .summaries/0.4/LEDGER.md

## Carry over
- B2b consumes exactly these names: `fork::deckStateAtDeal`, `fork::DeckState{remaining, cardsRemoved, cutCardConsumed}`, `fork::ForkMarker{roundIndex, handIndex, action, insurance}`, `fork::forkMarkers(const ShoeRecord&)`, `fork::Refusal` + `fork::refusalName`, `fork::cardsConsumedByAction`, `fork::DecisionFork`, `fork::DecisionFork::gameForTest()`. Keep them stable.
- `DeckState::remaining` is in **Deck internal order** (next-dealt at `back()`); `Game::setDeck` reverses its argument, so the deal-order vector is `reverse(remaining)`. B2b will hit this trap too.
- A9 answers as recorded in `RESULT.md`: fork depth = **one decision** (walk is v2); the cut card is a **refusal boundary**, and the reconstruction counts **draws** (288 draws = 289 cards), not cards.
- The cap of 8 stored concurrent forks per shoe, the `(shoeIndex, roundIndex, handIndex)` key, the in-memory-only rule and the `AppMode::ReplayFork` append are **B2b's**, not this round's — B2a writes no mode, no key store, no cap.
- The study label, the `>>` ASCII marker, the two-line strip, the drift caveat, `tools/visual_check/check_fork.py` and marking `IDEAS.md` #1 Built are **B2c's**; B2a touches no docs.
- `tests/fixtures/fork_shoe_seed42.txt` is committed and read-only for this round — it is not in scope, so do not edit it; if it looks wrong, say so in `RESULT.md` rather than "fixing" it.
- Suite floor for the postcheck is 508; the measured count at round start is **521** at HEAD `9ca45bd` (`.summaries/0.5/LEDGER.md` is pre-dirty by the orchestrator — not this round's doing).
