# PHASE B3 — the determinism harness (S) — infrastructure, not a feature

Source section: `.summaries/0.5/NEXT_STEPS.md:555-584` (range-read; 16.5k whole). Shared
rules and measured thresholds: `PHASE_B.md`.

**One round.** It is small, it is infrastructure, and splitting it would separate the
harness from the tests that prove it -- which is the whole point of the round.

**Run it before B2 and B4.** Both of those build on the seed seam, and the suite's history
is shuffle-related flakes: B18 (three tests asserting against an unseeded OS RNG), B20
(`#175` flaked under `-j8` because `startNewShoeForTest()` → `startNewShoe()` discards the
seeded deck and shuffles from the OS RNG), B19, and the fixed-`floor(rounds/5)` autosave
assertion that was wrong because a split round settles **two** hands. This retires that
class once, and it is cheap while the seam is fresh.

**The rule that governs every line of it: seed the shuffle, never change it.** New RNG goes
through `Deck::shuffleWithSeed`. The shuffle is program-defined (`shuffleShoe`), not
`std::shuffle`, whose output is implementation-defined -- that is what makes a seed mean the
same shoe on every machine and a shoe code portable. **Never add a parallel engine.**

```step0
ORDER: 1
ITEM: B3
TITLE: The determinism harness -- any test that needs a known shoe pins one
GOAL: Generalise the trainer's deterministic-seed variant into one harness every test can use, and convert the tests that today depend on an unseeded OS RNG to pin a shoe through it. A test that crosses a shoe boundary re-seeds the deck afterwards. No new RNG engine, no change to shuffleShoe.
SCOPE:
  - tests/test_support/DeterministicShoe.hpp
  - tests/test_determinism_harness.cpp
  - tests/test_strategy_trainer.cpp
  - tests/test_analytics.cpp
  - tests/test_shoe_import.cpp
  - CMakeLists.txt
  - .summaries/0.5/NEXT_STEPS.md
DO_NOT_TOUCH:
  - src/Deck.cpp
  - include/Deck.hpp
  - src/Game.cpp
  - include/Game.hpp
  - src/HandEvaluator.cpp
  - tests/test_process_isolation.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.4/first_handoff.md
  - .summaries/0.4/LEDGER.md
TIMEOUT: 2400  # per-agent leg; small round
READ_BUDGET: include/Deck.hpp whole (3,449) and src/Deck.cpp whole (6,310) -- the seam is the subject. The three test files whole (they are the work). include/Game.hpp by range ONLY: grep -n 'startNewShoeForTest' then +/-30 lines (12.4k whole). CMakeLists.txt whole (8,986). Strike NEXT_STEPS.md B3 by range 555-584. NEVER open src/Game.cpp (19.9k), src/GameRenderer.cpp (21.2k), include/nlohmann/json.hpp (225k), IDEAS.md whole. Target: <=15k tokens read.
FIRST_RED_TEST: tests/test_determinism_harness.cpp, red first, three named cases: (1) a test using the harness produces the identical shoe across two runs; (2) the same test is identical under -j8; (3) a test that FORGETS to re-seed after crossing a shoe boundary is CAUGHT -- the harness detects the boundary crossing, it does not silently pass.
MILESTONES:
  - 1. The harness header exists and the three named cases are red.
  - 2. The harness pins a shoe through Deck::shuffleWithSeed and the cases go green.
  - 3. test_strategy_trainer.cpp, test_analytics.cpp, test_shoe_import.cpp no longer call std::random_device (3 files today).
  - 4. The startNewShoeForTest path (3 test files + include/Game.hpp) re-seeds after a boundary crossing.
  - 5. NEXT_STEPS.md B3 struck with the shipped/deliberately-not-built note.
OPEN_DECISIONS: Record in RESULT.md: what the harness does when a test crosses a boundary and does not re-seed (fail loudly, by name -- a silent re-seed hides the defect this round exists to retire).
POSTCHECK:
  - bash -c 'n=$(grep -rln "random_device" tests/*.cpp | wc -l); echo "test files still using random_device: $n (was 3: test_strategy_trainer, test_analytics, test_shoe_import)"; test "$n" -le 0'
  - bash -c 'grep -q tests/test_determinism_harness CMakeLists.txt && echo "the harness test is registered"'
  - bash -c '! grep -rn "setenv(\"HOME\"\|setenv(.HOME." tests/*.cpp && echo "NO per-test HOME guard was added -- isolation is process-scope (test_support::IsolatedHome), a per-test guard is a defect"'
  - bash -c 'test -f tests/test_process_isolation.cpp && echo "the process-scope isolation lock is still present"'
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 508 at df2959d)"; test "$n" -ge 508'
DONE_WHEN: Every test that needs a known shoe pins one through the harness; the three named cases are green by name; the 10x -j8 soak is 10 clean / 0 failing; NO per-test HOME guard was added; shuffleShoe is byte-identical (git diff --quiet src/Deck.cpp); the suite is green at or above 508. Record the proof in RESULT.md -- run no harness command.
COMMIT: test(B3): determinism harness -- every shoe-dependent test pins its shoe through Deck::shuffleWithSeed
DRIVER: verify
```

**What this unlocks:** A2 (#4b, the two-replay comparison) reuses this machinery, and #3's
reference line and #2's simulation both want a pinned shoe.
