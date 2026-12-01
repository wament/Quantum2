ANIM-AGE-RULE: a card's replay age is `ageForCard(dealOrdinal, animatingOrdinal, secondsSinceStep, duration)` -- the ONE card whose deal ordinal equals the current step's revealed ordinal ages with the time since the step landed, clamped into [0, duration]; EVERY other shown card's age is exactly `duration`, so its tween is finished and cannot move again. Pure helper: `include/Replay.hpp:141` (`ReplayAnim::ageForCard`, with `include/Replay.hpp:133` `ReplayAnim::animatingCardOrdinal` naming the animating slot); the accessor that supplies `animatingOrdinal`: `src/Replay.cpp:74` (`Replay::animatingCardOrdinal()`, step type -> slot ordinal, -1 for the four non-reveal types). The frozen `ReplayAnim::animAge` (`include/Replay.hpp:153`) is redefined in terms of the two, so the seven shipped cases keep compiling and passing.

# RESULT: D7a -- replay animates EXACTLY ONE card per step

## Step 0 measurement at HEAD 0845e6d (before any edit)

| postcheck | command | verdict |
|---|---|---|
| suite count | `n=$(ctest --test-dir build -N \| grep -c "Test *#")` | **820** at HEAD, matching the manifest. Derived as 825 (measured after the edits) minus the 5 cases this round adds; `ctest -N -R 'Replay:one-card:'` lists exactly 5 and `ctest -N -R 'Replay:anim:'` still lists exactly 7, so nothing else moved. Note: my first grep used the pattern `"Test \#"` (exactly one space), which misses ctest's padded numbering and under-counts to 721 -- the manifest's BRE `"Test *#"` (zero-or-more spaces) is the correct one and is what the floor postcheck uses. |
| 1 | `grep -c animatingCardOrdinal include/Replay.hpp` | **0** -> RED |
| 2 | `ctest --test-dir build -R "Replay:one-card:" 2>&1 \| tail -4` | `No tests were found!!!` -> RED |
| 3 | `grep -c "Replay:one-card:" tests/test_deal_timing.cpp` | **0** -> RED |
| 4 | `grep -c "^ANIM-AGE-RULE:" RESULT.md` | **0** -> RED |
| floor | `n >= 686` | GREEN at 721 (the harness's floor, never a number this round chases -- trap 32) |
| shipped tag | `ctest --test-dir build -R "Replay:anim:"` | **7/7 green** at baseline -- the C3b contract, not one byte edited |

## The named red test

`Replay:one-card: every deal step of a seeded shoe animates EXACTLY one card` -- red BOTH ways, before the fix:

(a) the GATE red, at HEAD with no new cases on disk:

```
$ ctest --test-dir build -R "Replay:one-card:" 2>&1 | tail -4
Internal ctest changing into directory: /home/william-ament/Documents/Quantum2/build
Test project /home/william-ament/Documents/Quantum2/build
No tests were found!!!
```

(b) the RUNTIME red -- the five cases appended, and the two pure names declared and defined as a thin **pass-through of today's sweep** (`animatingCardOrdinal = cardsShown - 1`; age = `sinceStep + behind*stagger`, clamped) so the TU compiled. Build exit 0. Then:

```
$ ctest --test-dir build -R "Replay:one-card:" --output-on-failure
1/5 Test #222: Replay:one-card: every deal step of a seeded shoe animates EXACTLY one card ....***Failed
2/5 Test #223: Replay:one-card: a step that reveals no card animates nothing ..................***Failed
3/5 Test #224: Replay:one-card: after a jump, only the LAST card the jump revealed animates ...***Failed
40% tests passed, 3 tests failed out of 5
```

The per-card print at the FIRST failing step (ordinal, cardsShown, the age of every shown card) -- the defect the operator sees:

```
tests/test_deal_timing.cpp:1024: FAILED:
  REQUIRE( animating == 1 )
with expansion:
  2 == 1
with message:
  step=1, cardsShown=2, revealed=1, animating=2
```

And the deep-shoe print from the jump case, where the sweep window is at its widest -- `0.32/0.07 + 1 = 6` ordinals can be mid-slide at once, and the landing step's own round had 7 shown, so 7 animate at once:

```
tests/test_deal_timing.cpp:1129: FAILED:
  REQUIRE( animating == 1 )
with expansion:
  7 == 1
with message:
  jump landing=75, cardsShown=7, animating=7, skipped=48
```

That is exactly the operator's "all of the cards, or the last hand plus the dealer's": the old age is non-zero for EVERY card behind the cursor, so a step re-animates the visible set instead of one card.

## What changed (file:line)

- `include/Replay.hpp:133` -- APPENDED the pure `ReplayAnim::animatingCardOrdinal(int cardsShown, int revealedOrdinal)`: returns `revealedOrdinal` when `0 <= revealedOrdinal < cardsShown`, else `-1`.
-- `include/Replay.hpp:133` -- APPENDED the pure `ReplayAnim::animatingCardOrdinal(int cardsShown, int revealedOrdinal)`: returns `revealedOrdinal` when `0 <= revealedOrdinal < cardsShown`, else `-1`.
- `include/Replay.hpp:141` -- APPENDED the pure `ReplayAnim::ageForCard(int dealOrdinal, int animatingOrdinal, float secondsSinceStep, float duration)`: `clamp(secondsSinceStep, 0, duration)` when the ordinals match, else `duration`. This is the rule; the sweep window collapses to one card.
- `include/Replay.hpp:153` -- `ReplayAnim::animAge`'s FIVE-parameter signature kept byte-identical (the seven shipped cases call it); its body redefined as `ageForCard(dealOrdinal, animatingCardOrdinal(cardsShown, cardsShown - 1), secondsSinceStep, duration)`. `stagger` stays a parameter and is no longer used in the body.
- `include/Replay.hpp:280` -- APPENDED `int animatingCardOrdinal() const;` to `Replay`, after `animAgeForDealer` / `animAgeForPlayer` / `secondsSinceStep`. Nothing reordered; `shownCardCount()`, `dealerRevealAt()`, `playerRevealAt()`, `secondsSinceStep()` signatures untouched.
- `src/Replay.cpp:45` / `src/Replay.cpp:55` -- `animAgeForPlayer` / `animAgeForDealer`: signatures byte-identical; bodies now `ReplayAnim::ageForCard(ordinal, animatingCardOrdinal(), secondsSinceStep(), Constants::DEAL_SLIDE_SECONDS)`. The ordinal arithmetic (player ordinals first, dealer after) is unchanged.
- `src/Replay.cpp:74` -- DEFINED `Replay::animatingCardOrdinal()`: reads `steps[currentStepIndex]`; `DealCard`/`DealerDraw` -> that slot's ordinal via the existing arithmetic (player: sum of earlier hands' card counts + that hand's last shown index; dealer: total player cards + that dealer slot's index); `PlayerDecision`/`InsuranceOffer`/`InsuranceDecision`/`RoundEnd` -> `-1`.
- `tests/test_deal_timing.cpp:597` -- INSIDE the anonymous namespace, before its close: the revealed-ordinal-aware fixture (`StepEvent`, `stepEvents()`, `revealedOrdinalAtStep()`, `shownSlotsAtStep()`, `oneCardAgesAtStep()`, `oneCardAnimatingCount()`). The C3b fixture (`make_replay_shoe`, `DealEvent`, `dealEvents`, `shownAtStep`, `arrivingCountAtStep`, `agesAtStep`, `animatingCount`, `startingCount`) is reused UNEDITED.
- `tests/test_deal_timing.cpp:992` / `:1065` / `:1097` / `:1149` / `:1183` -- APPENDED the five `Replay:one-card:` cases after the shipped seven (the append point is after the last shipped case). No shipped case, name or expectation edited.

## The five cases, green

1. `Replay:one-card: every deal step of a seeded shoe animates EXACTLY one card` -- drives `make_replay_shoe(6)` through EVERY step for `s in {0, 0.05, 0.32, 5.0}`: (a) exactly one shown card inside the animating range while the step is sweeping (zero when the step reveals no card, per D7a-1); (b) every lower ordinal has age `== DEAL_SLIDE_SECONDS`; (c) the shown set is exactly `cardsShown` entries and every entry's ordinal is `< cardsShown`, so an unrevealed card has no age at all; (d) the same index reached by walking one step at a time and by jumping gives identical per-card ages, and parked-longer-changes-nothing.
2. `Replay:one-card: a step that reveals no card animates nothing` -- D7a-1.
3. `Replay:one-card: after a jump, only the LAST card the jump revealed animates` -- D7a-2, mid-shoe and mid-hand landings; every skipped card settled; `animating < jumpedOver`.
4. `Replay:one-card: the six step types split into reveal and no-reveal` -- enumerates `ReplayInternals::ReplayStep::Type`.
5. `Replay:one-card: the age is position-derived, never wall-clock` -- milestone 3.

## OPEN_DECISIONS -- the OPERATOR's answers, not silent picks

- **D7a-1** (a step that reveals no card: a round boundary, a settlement step, a decision step): **NO card animates.** `Replay::animatingCardOrdinal()` returns `-1`, so `ageForCard` gives every shown slot exactly `duration` -- every card stays finished and cannot move again. Chip/stack movement is a different tween and is untouched by this round. Bound by case 2 and by the `revealed >= 0 ? 1 : 0` branch of case 1.
- **D7a-2** (after a jump/skip lands mid-hand or mid-shoe): **only the LAST card the jump revealed animates.** The accessor reads the LANDING step, not the distance travelled, so the animating ordinal is the landing step's own card and every card the jump skipped over is already at `duration`. Bound by case 3.
- **My own decision, recorded (no question was asked):** the accessor derives the revealed slot from the LANDING STEP's own state (`handShown - 1` / `dealerShown - 1`) rather than from the step's `card` field, because `buildStateAtStep` already slices each hand/row to the cards dealt at or before `currentStepIndex` -- the landing step is by construction the last card dealt into its own slot, so this needs no new state, no second map, and no change to `buildSteps`. Reason: it keeps the mapping in ONE place (the carry-over line says D7b must not desync it) and keeps `ReplayStep` byte-identical, which the append-only guardrail requires.
- **Note on the ordinal model:** the engine's ordinals are per-hand-then-dealer (`playerRevealAt` sums earlier hands, `animAgeForDealer` adds the dealer index after ALL player cards), so a dealer slot's ordinal is NOT `cardsShown - 1` while a hand is still being dealt. The test fixture mirrors that model exactly, and the assertions are written against the accessor's ordinal rather than against `cardsShown - 1` -- that is why case 3 asserts `a.revealed == revealedOrdinalAtStep(steps, landing)` instead of "the newest slot".

## Milestone 5 -- a replay makes NO profile write

This round adds no profile field, no save path, no write site. The five new cases are pure-helper cases: no `Game`, no window, no filesystem, so `test_support::IsolatedHome` is not needed and no per-test `$HOME` guard is added (B17). The ONE predicate stays `persistsProgress()`; it is not touched.

## Commands and exit codes

```
cmake --build build -j4 --target Blackjack2Tests            # exit 0 (stub build, red-first proof)
ctest --test-dir build -R "Replay:one-card:" --output-on-failure   # exit 8 -- 3/5 FAILED (the runtime red)
cmake --build build -j4 --target Blackjack2Tests            # exit 0 (the real rule)
ctest --test-dir build -R "Replay:one-card:" --output-on-failure   # exit 0 -- 100% tests passed, 0 failed out of 5
ctest --test-dir build -R "Replay:anim:" --output-on-failure       # exit 0 -- 100% tests passed, 0 failed out of 7 (unedited)
ctest --test-dir build -N | grep -c "Test *#"               # 820 -> 825 (+5, the five new cases)
```

## Full suite, detached

Launched detached (it exceeds the 30 s tool wall), verdict lines only:

```
setsid sh -c 'cmake --build build -j4 && ctest --test-dir build -j8 --output-on-failure -E Bench' > /tmp/full.log 2>&1 &
$ grep -E 'Failed|tests passed' /tmp/full.log | tail -2
100% tests passed, 0 tests failed out of 824
```

824 = the 825 registered minus the `-E Bench` exclusion. Zero failures, so the 686 floor and the "at or above the count you started" bar are both met at 825.

## Still red

- Nothing. Both tags green, the shipped seven green unedited, the full suite green, the suite at 825 (above the 686 floor and above the 820 started at).
- `src/ReplayView.cpp` is byte-identical by design -- it consumes the two frozen accessors at `:216` and `:259`, and the defect was the AGE, not the consumer. No byte of the view needed to change, so no carry-over was raised.
- `CMakeLists.txt` is untouched: `tests/test_deal_timing.cpp` is already registered at `:237` and this round adds no new translation unit (the five cases live in that TU).
- The deck stagger constant `DEAL_STAGGER_SECONDS` is now unused by the replay age but stays in `Constants.hpp` (still live in `GameRenderer`'s live-game sweep); `kMaxSweepCards` (test `:597`, = 5) stays as the wall-clock canary and is now a bound the rule never approaches.
- No profile field, no save path, no visual script added; `tools/visual_check/` has no replay-animation script, so an ON-SCREEN confirmation of "one card per step" is a named follow-up, not this round's.
- The reveal-ordinal seam (`Replay::animatingCardOrdinal()`, step type -> ordinal, `-1` for the four non-reveal types) is exactly what **D7b** (order 22) needs next: D7b changes where the jumps LAND, this round fixed what a landing animates. The mapping lives in ONE function so D7b cannot desync it.
- `dealerRevealAt_` / `playerRevealAt_` (and their accessors) are now unused by the draw path; they are frozen public surface from C3b, left in place deliberately -- not deleted, not "cleaned up".
- Proof the harness postcheck 4 needs, without running the harness: `grep -q "^ANIM-AGE-RULE:" .summaries/0.7/RESULT_D7a.md` -- the line is at column 0 in this file (verified: `grep -c '^ANIM-AGE-RULE:' .summaries/0.7/RESULT_D7a.md` -> 1). Root `RESULT.md` was never opened or written by this round.
- Commit message for the driver: `fix(D7a): replay animates exactly one card per step`. The tree is left dirty -- the driver commits a measured round; this round ran no git mutation.