# RESULT — B3: the determinism harness

## 0. Opening report (measured BEFORE any code)

```
$ git rev-parse --short HEAD
78c30d0
$ ctest --test-dir build -N | tail -1
Total Tests: 533
$ md5sum ~/.local/share/blackjack/saves/player_profile.json
ac722a6ae5db5ebbde28fac94239fb09  /home/william-ament/.local/share/blackjack/saves/player_profile.json
```

Manifest floor is 508 at `df2959d`; measured here is **533** at `78c30d0`. The round must never
finish below 533.

### The open decision, answered BEFORE the code

**What the harness does when a test crosses a shoe boundary and does not re-seed:**
it **fails loudly, by name**. `PinnedShoe::check()` throws
`test_support::determinism::BoundaryViolation`, whose message names (a) the harness,
(b) the rule it violates — "B18/B20: a test that crosses a shoe boundary must re-seed the deck
afterwards" — and (c) the number of unreseeded crossings. Catch2 reports the throw against the
test case's own name, so the failure is attributable without a log hunt.

**A silent re-seed is forbidden**, and there is no code path in the harness that re-seeds on a
crossing: the destructor calls `check()` and never re-seeds. A silent re-seed would hide exactly
the defect this round exists to retire (B18, B20, the fixed-`floor(rounds/5)` autosave assertion).

Boundary detection is done **without touching `Game`**: the harness stores
`game.shoeGenerationForTest()` at every pin and compares the live generation to the stored one
at every harness call and in the destructor; each increment is one crossing. `Game::setDeck`
does **not** bump `shoeGeneration`, so `pinControlled()` clears the crossing debt itself.

### Scope notes recorded for the manifest

- `tests/test_game_rules.cpp` and `tests/test_reko_counting.cpp` were **added** to the manifest's
  SCOPE list: `grep -rln startNewShoeForTest tests/*.cpp` returns
  `test_analytics.cpp`, `test_game_rules.cpp`, `test_reko_counting.cpp`, so milestone 4
  ("the `startNewShoeForTest` path re-seeds after a boundary crossing") was unachievable as
  written. Both files are now in scope and both are converted.
- The manifest's `READ_BUDGET` cites `NEXT_STEPS.md` **555-584**; that range is B2's tail.
  **B3 is 585-611.** The manifest needs fixing.
- `tests/test_support/` is a new directory next to the existing `tests/test_support.hpp`.
  `#include "test_support/DeterministicShoe.hpp"` resolves to the directory entry, so the new
  TU includes the shared header as `#include "test_support.hpp"` and the harness as a
  **relative** include `#include "DeterministicShoe.hpp"` from inside that directory —
  `test_support.hpp` is not renamed.
---

## B3 repair round (gate-failure follow-up)

**What was red:** the gate `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure` failed with six TU compile errors, all the same defect, reported against `tests/test_support/DeterministicShoe.hpp:212:28` — `no matching function for call to BoundaryViolation(<brace-enclosed initializer list>)`, with the candidate list showing only the implicit default/copy/move constructors and `candidate expects 0 arguments, 1 provided`. The throw site at line 206 builds the message as a `std::string`, but `BoundaryViolation : std::exception { std::string message; ... }` is an aggregate WITH A BASE, so brace-init tried to initialise the `std::exception` base from the string — `no known conversion for argument 1 from std::__cxx11::basic_string<char> to const BoundaryViolation&`.

**What I changed (one file, one site):**
- `tests/test_support/DeterministicShoe.hpp:106-117` — gave `BoundaryViolation` an explicit message constructor, `explicit BoundaryViolation(std::string msg) : message(std::move(msg)) {}`, so the string is a MEMBER and the `throw BoundaryViolation{ std::string(...) }` at line 206 resolves. `what()` still returns it, so Catch2 still prints the message and the type is still caught by name (`REQUIRE_THROWS_AS(..., test_support::determinism::BoundaryViolation)`). No other file touched; no test weakened.

**Test count before / after:** 536 → 536. The build was red before this round (0 tests ran); after the fix the suite is **536/536 passing**.

**Exact commands run and exit codes:**
- `g++ -std=c++20 -fsyntax-only -I include -I tests -I build/_deps/catch2-src/src -I build/_deps/catch2-build/generated-includes tests/test_determinism_harness.cpp` → exit 0 (was the failing TU)
- same syntax check for `test_reko_counting / test_strategy_trainer / test_shoe_import / test_analytics / test_game_rules` → all exit 0
- `cmake --build build -j8 > /tmp/b.log 2>&1` → exit 0
- `ctest --test-dir build -j8 --output-on-failure > /tmp/t.log 2>&1` → exit 0, verdict line `100% tests passed, 0 tests failed out of 536`

**Still red:** nothing. `git status --porcelain` left dirty on purpose — the round's edits are the evidence; the DRIVER commits a measured round.
