# PHASE C3b -- Replay deal-animation sync when stepping / jumping (critiques.MD:11)

PHASE: C3b. GOAL: card animations step in sync with the replay, including after a jump into the middle of a shoe. DEPENDS_ON: B2c landed. Exemplar: `.summaries/0.5/PHASE_B4.md`.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. Never count tests as the gate.
- Point-in-time claims are `git cat-file -e <sha>:<path>`, NEVER `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4. Coder window 131,072 tok (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: AppMode's last value keys the dispatch table at src/GameRenderer.cpp:82-145 (ReplayFork is the newest replay row at :137).
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`. A session that must not touch the profile uses the ONE predicate `persistsProgress()`.
- WORLD UNITS, never window pixels. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No per-test $HOME guard.
- A POSTCHECK that greps a file for a token: that token must NOT be written in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 608` (measured by the harness at af48711). The floor is the harness's, NOT a number the coder writes -- a coder that picks its own floor has no floor. The floor COUNTS tests; the `-R "<tag>"` check is what RUNS them (trap 32).

```step0
ORDER: 9
ITEM: C3b
TITLE: Replay deal-animation sync -- stepping and mid-shoe jumps must not desync the tweens
GOAL: Skipping hands to the middle of the shoe makes card animations delay or stop. The tween age is computed from a wall-clock replay clock (src/ReplayView.cpp:217,261 `tween.elapsed = replayClock() - revealAt`), so a jump leaves elapsed in the past (cards frozen) or far in the future (animations skipped). Make the animation age a function of the replay's stepped position, so every card animates exactly once per step, at any jump distance, in card-by-card and mid-hand modes.
SCOPE:
  - include/Replay.hpp
  - src/Replay.cpp
  - src/ReplayView.cpp
  - include/ReplayLayout.hpp
  - tests/test_deal_timing.cpp
  - tests/test_replay_layout.cpp
  - CMakeLists.txt
  - .summaries/0.6/RESULT_C3b.md
DO_NOT_TOUCH:
  - src/GameRenderer.cpp
  - src/InputHandler.cpp
  - src/StatsDashboard.cpp
  - include/ShoeShare.hpp
  - src/ShoeShare.cpp
  - include/Game.hpp
  - src/PlayerProfile.cpp
  - include/Serialization.hpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.5/NEXT_STEPS.md
  - .summaries/0.5/LEDGER.md
TIMEOUT: 4800  # medium-large round
READ_BUDGET: include/Replay.hpp whole (4,205 tok) -- replayClock() :209 is the clock under test. src/Replay.cpp BY RANGE ONLY (file 10,528 tok): grep -n 'replayDealClock_|revealAt|stepForward|jumpTo' then +/-30, four anchors ~= 1,200 tok. src/ReplayView.cpp BY RANGE ONLY (file 8,339 tok): grep -n 'tween.elapsed|revealAt' then +/-30 (anchors :209-217 :253-261) ~= 700 tok. include/ReplayLayout.hpp whole (2,423). tests/test_deal_timing.cpp BY RANGE ONLY (file 9,810 tok): grep -n 'TEST|elapsed' then +/-25, twice ~= 900 tok. tests/test_replay_layout.cpp whole (2,314). NEVER open src/Replay.cpp whole, src/ReplayView.cpp whole, src/GameRenderer.cpp (27,599), include/Game.hpp (16,703), include/nlohmann/json.hpp (230,000 tok -- LARGER THAN THE CODER'S WHOLE 131,072-tok WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md. Estimated read 10,865 tok.
FIRST_RED_TEST: tests/test_deal_timing.cpp, red first, tagged `Replay:anim:`. Drive a recorded shoe headlessly and assert, per step, that every card revealed at that step has an animation age in [0, duration] -- never negative (frozen) and never > duration (skipped) -- after (a) stepping one card at a time, (b) jumping forward to the middle of a shoe, (c) jumping into the middle of a hand, (d) jumping backward. Print the offending (step, card, elapsed) triples into .summaries/0.6/RESULT_C3b.md. A settled frame (elapsed >= duration) must land exactly on its slot, matching the pre-animation layout.
MILESTONES:
  - 1. The test is red and prints the frozen/skipped triples.
  - 2. The animation age derives from the stepped replay position, not from a wall clock that keeps running while the replay is parked.
  - 3. One animation per card per step: a jump of N hands plays the landing hand's cards, not N hands' worth.
  - 4. Card-by-card and mid-hand modes keep working -- assert both, do not remove them.
  - 5. No new clock: the fix reuses the replay's own step counter; no second time source.
  - 6. POSTCHECK 3 greps ReplayView.cpp for `animAge`: do not write that token in a comment there.
OPEN_DECISIONS: Record in .summaries/0.6/RESULT_C3b.md the behaviour chosen for a jump that lands mid-hand (animate the remaining cards of that hand, or show the hand settled and animate from the next card) -- the operator asked for sync, not for a specific rule.
POSTCHECK:
  # RED TODAY: the tween age is computed from the wall clock at src/ReplayView.cpp:217 (grep -n 'tween.elapsed' shows the subtraction, no stepped-position helper)
  - bash -c 'grep -q animAge src/ReplayView.cpp && echo "the tween age comes from the stepped replay position"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Replay:anim:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the sync cases are GREEN, not merely registered"'
  # RED TODAY: no test jumps into the middle of a hand and asserts an in-range tween age
  - bash -c 'grep -q "Replay:anim:" tests/test_deal_timing.cpp && echo "the sync cases are tagged and named"'
  # FLOOR, NOT THE FEATURE GATE: this counts tests and is green at baseline by design; the feature gate is the `-R "<tag>"` check above, which RUNS the cases (trap 32). The floor is the harness's, measured at af48711, never written by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 608 at af48711)"; test "$n" -ge 608'
DONE_WHEN: The tagged cases went red first, printed the offending triples, and are green; every card's animation age is in range after single-card steps, forward jumps, mid-hand jumps and backward jumps; one animation per card per step; card-by-card and mid-hand modes intact; no second clock; suite >= baseline. Proof in .summaries/0.6/RESULT_C3b.md -- run no harness command. Write the report at `.summaries/0.6/RESULT_C3b.md` -- the harness folds that file into the repo-root RESULT.md after the leg and BEFORE the postchecks, so every POSTCHECK grepping root RESULT.md for this item's token sees it. Do NOT rewrite the repo-root RESULT.md: it is one shared file, and a round that rewrites it can erase its predecessors' reports (on this slate C4a's round destroyed C2a's and C3b's).
COMMIT: fix(C3b): replay deal animation ages from the stepped position -- jumps no longer freeze or skip tweens
DRIVER: verify
```