# RESULT — B2a: the pure `DecisionFork` module

## What changed (file:line)

- `include/DecisionFork.hpp` (new, 132 lines) — the pure surface. `#pragma once`; includes only
  `<vector> <cstddef> <string> <memory>` + `"Card.hpp" "Deck.hpp" "GameRecord.hpp" "GameRules.hpp"`.
  `class Game;` is forward-declared at line 22 and NOT included — postcheck 4 greps the header for
  `SFML` and `grep -n SFML include/DecisionFork.hpp` exits 1 (no hit). `~DecisionFork();` is
  declared at line 106 and defined out-of-line in the .cpp (a defaulted header destructor needs
  the complete type and would not compile). Public surface in `namespace fork`: `DeckState`,
  `deckStateAtDeal(seed,decks,n)` + the shoe-taking overload, `cardsConsumedByAction`,
  `ForkMarker`, `forkMarkers`, `Refusal` + `refusalName`, `DecisionFork` with `gameForTest()`.
  - lines 28-31 / 129-133: the namespace is really `blackjack2 { fork { … } }` closed by
    `using namespace blackjack2;`. A global `namespace fork` does not compile: `tests/test_support
    .hpp:19` pulls `<unistd.h>`, which declares `__pid_t fork()`, and GCC rejects a namespace and
    a function of the same name in one scope ("redeclared as different kind of entity"). Nesting
    one level and re-exporting keeps every `fork::` spelling working, so the carry-over names B2b
    consumes are unchanged.
- `src/DecisionFork.cpp` (new, 309 lines) — line 26 `dealPointBefore` (the dealt set derived from
  the record's own rounds, counted as DRAWS); lines 47-73 `dropFromBack` (the cut-card double-pop,
  the same shape as `Deck::draw()` at src/Deck.cpp:165-185); line 75 the shoe overload; lines 83-98
  the seed overload (`create` + `shuffleWithSeed`, replay `draw()` n times, `cardsRemoved =
  before - deck.size()`, `cutCardConsumed = reachedCutCard()`); lines 104-127 `cardsConsumedByAction`;
  lines 130-172 `forkMarkers` (human seat only, insurance from its own fields); lines 174-188
  `refusalName`; line 233 the refusal-then-reconstruct path; line 247 the `setDeck` reversal.
- `tests/test_decision_fork.cpp` (new, 458 lines) — the six named `[DecisionFork]` cases.
- `CMakeLists.txt:117` — `src/DecisionFork.cpp` appended to `target_sources(Blackjack2 PRIVATE …)`
  after `src/ActionEV.cpp`; `CMakeLists.txt:177` — the same in `add_executable(Blackjack2Tests …)`
  (explicit source list, not a glob); `CMakeLists.txt:235` — `tests/test_decision_fork.cpp` after
  `tests/test_leak_report.cpp`.

## Test count before / after

- Before this round: **521** (`ctest --test-dir build -N | tail -1` → `Total Tests: 521`, HEAD
  `9ca45bd`).
- After: **527** (`ctest --test-dir build -N | tail -1` → `Total Tests: 527`). The six new cases
  are #522-#527.
- The full gate: `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure` →
  `100% tests passed, 0 tests failed out of 527`. The `-j4` build is clean too.
- The developer's real profile is unmoved across the suite:
  `md5sum ~/.local/share/blackjack/saves/player_profile.json` =
  `ac722a6ae5db5ebbde28fac94239fb09` before and after the suite.

## The A9 answers (recorded before any module code was written)

- **(a) fork depth = ONE decision, not a walk.** A fork resolves the single chosen decision, that
  hand, and the dealer, and produces exactly ONE `RoundRecord`. Rest-of-shoe is v2 and drifts — a
  different action consumes a different number of cards, so from the next round on everyone gets
  different cards. `DecisionFork` implements exactly this: one `startTestRound(1)`, one action call,
  drive to settlement, read `currentRoundRecordForTest()`.
- **(b) the cut-card question.** A fork point is a *player decision*, never a card index.
  `deckStateAtDeal` counts **draws**, and models the double-pop: 288 draws remove **289** cards,
  because `Deck::draw()` pops `cards.back()` and, when that card `isCutCard()`, pops a second and
  returns that one (src/Deck.cpp:173-182). It reports `cutCardConsumed`, and a fork whose deal
  point sits past a consumed cut card is **refused** — `Refusal::CutCardCrossed` — because the cut
  card is consumed silently, so a fork at the cut is not a fork at a round.

## The red, before any module code

The required red is the compiler naming the missing header. Command run (needs no build window):

```
g++ -std=c++17 -fsyntax-only -I include -I tests -I build/_deps/catch2-src/src -I build/_deps/catch2-build/generated-includes tests/test_decision_fork.cpp
```

Exact output (exit 1):

```
tests/test_decision_fork.cpp:9:10: fatal error: DecisionFork.hpp: No such file or directory
    9 | #include "DecisionFork.hpp"
      |          ^~~~~~~~~~~~~~~~~~
compilation terminated.
```

## The fixture assertions, with the exact numbers

All four are checked against `tests/fixtures/fork_shoe_seed42.txt` as SUPPLIED data — no card order
is derived by running the game, and the fixture was not edited.

- `deckStateAtDeal(42ULL, 6, 288)`: `cardsRemoved == 289`, `remaining.size() == 24`, and the
  24-card key equals the fixture's `remaining` block exactly, in order. Each of the 24 also equals
  `shoe[i]` for `i` in 0..23 — the deepest cards, untouched.
- The double-pop: `cardsRemoved == 289 != dealt (288)`, `cutCardConsumed == true`, the fixture's
  288th drawn entry (`drawn[287]`) is `4,1` = shoe index 24, `shoe[25]` is `14,0`, and no drawn
  line is a cut card. The shoe-taking overload applied to the fixture's 313-card `shoe` block
  reproduces the same 24-card remainder and the same 289.
- The card-count model: `'H'`=1, `'D'`=1, `'S'`=0, `'P'`=2, `'R'`=0, insurance (`'\0'`)=0; a
  surrender fork's deck state is exactly one card shallower than a hit fork's at the same deal
  point (`surrenderFork.remaining.size() == hitFork.remaining.size() + 1`,
  `surrenderFork.cardsRemoved + 1 == hitFork.cardsRemoved`).
- The marker set: 4 markers for the mixed shoe — `0:0:H`, `0:0:S`, `1:0:R`, `3:0:-:I` — asserted
  by size AND membership; the human blackjack hand (no actions) and the NPC seat
  (`playerIndex == 1`) contribute nothing.

## The refusal names

`refusalName` returns stable ASCII literals: `ContinuationShoe` → `"continuation-shoe"` (the
literal the acceptance layer asks for), `DailyMode` → `"daily-challenge"`,
`CutCardCrossed` → `"cut-card-crossed"`, `NotADecisionPoint` → `"not-a-decision-point"`,
`None` → `""`. A refused fork invents nothing: `result().playerHands` and `result().dealerCards`
are empty and `verdict()` is empty. `PresentationLayout::isSfmlSafeAscii` is asserted on each
name from the TEST TU, never from the module header.

## The byte-identical result

Under `test_support::IsolatedHome("fork_bytes")`: phase 1 a persisting `Game(true)` plays
`Constants::AUTO_SAVE_EVERY_HANDS + 1` rounds, so a real profile exists (`saveWriteCount >= 1`);
phase 2 the fork — its own `Game(true)` with `setPersistsProgress(false)`, the shared predicate —
runs, and the profile bytes and `saveWriteCount` are unchanged (the fork's own
`testPlayer(0).saveWriteCount` is 0); phase 3 re-enables the gate and the next ordinary session
writes again, so the byte-identical assertion is not satisfiable by a game that never writes.

## Commands run and exit codes

- `g++ -std=c++17 -fsyntax-only -I include -I tests -I build/_deps/catch2-src/src -I build/_deps/catch2-build/generated-includes tests/test_decision_fork.cpp` → exit **1** (the red above).
- `cmake --build build -j4` → exit **0** (`/tmp/b.log`).
- `ctest --test-dir build -R "deckStateAtDeal|cutCardDoublePop|fork-marker|surrender and insurance|isContinuation|byte-identical" --output-on-failure` → exit **0**, `100% tests passed, 0 tests failed out of 527`.
- `cmake --build build -j8` → exit **0**.
- `ctest --test-dir build -j8 --output-on-failure` → exit **0**, `100% tests passed, 0 tests failed out of 527` (re-run four times; identical).
- `ctest --test-dir build -N | tail -1` → `Total Tests: 527`, exit **0**.
- `grep -rn reshuffleWithRemainingWithSeed src include` → no matches, exit **1** (as required).
- `grep -n SFML include/DecisionFork.hpp` → no matches, exit **1** (as required).

## Still red / notes for the operator

- Nothing is red. The suite is green at 527, above the 508 floor.
- One flake to be honest about: a single `-j8` ctest run during this round reported
  `69% tests passed, 164 tests failed out of 527`, with every failure tagged `BAD_COMMAND` and
  every one of them an existing test (Daily/layout/U12 cases), never a `[DecisionFork]` one.
  `BAD_COMMAND` appears nowhere in this repo's sources, and the identical command re-run four times
  in the same tree returned `100% tests passed, 0 tests failed out of 527` each time. That reads
  as a harness/environment artifact under concurrency, not a regression from this round. The
  command the operator should run to re-measure is
  `ctest --test-dir build -j8 --output-on-failure`.
- The fixture was NOT touched and looks consistent: `shoe_size 313` = 6·52 + 1 for the cut card,
  the cut card at shoe index 25, 288 drawn, 24 remaining = shoe indices 0-23, and 288 + 1 = 289
  removed. It matches what `create(6) + shuffleWithSeed(42)` produces through the real `draw()`.
- Out of scope and untouched, as required: no `AppMode::ReplayFork` (B2b), no strip/markers/docs
  (B2c), no mode/key/cap store, no schema change, no `Serialization.hpp` edit, no
  `reshuffleWithRemainingWithSeed`.