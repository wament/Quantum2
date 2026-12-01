SKIP-CONTRACT: "H" = ReplaySkip::nextPlayerLanding (include/Replay.hpp -- the first PlayerDecision after the cursor in the round whose handIndex is above the last played hand, else the round's first DealerDraw after the cursor, else the NEXT round's START per OPERATOR D7b-1 = (b), else -1), reached through the named per-player seam void Replay::skipToNextPlayer() (src/Replay.cpp) behind the skipHand() dispatcher; "R" = ReplaySkip::skipRoundLanding (include/Replay.hpp -- the current round's end step when the cursor is before it, else the next round's start, else the cursor unchanged at the shoe's end per OPERATOR D7b-2 = (a)) through Replay::skipRound() (src/Replay.cpp), which sets statusMessage_ = "End of shoe - R does not loop" and moves nothing there; the refusal is drawn by ReplayView::drawStepSummary (src/ReplayView.cpp) on the summary line and the legend names the keys as "H Next Player" / "R Next Round" (src/ReplayView.cpp).

# D7b -- replay skip keys: H walks post-deal then player by player; R lands at the next round's start

## Measured baseline (HEAD before any edit)

- suite: `ctest --test-dir build -N | grep -c "Test *#"` -> **825** (the 686 floor is the harness's, never chased -- trap 32)
- postcheck 1 RED: `grep -c skipToNextPlayer src/Replay.cpp` -> 0
- postcheck 2 RED: `ctest --test-dir build -R "Replay:skip:"` -> `No tests were found!!!`
- postcheck 3 RED: `grep -c "Replay:skip:" tests/test_deal_timing.cpp` -> 0
- postcheck 4 RED: no `SKIP-CONTRACT:` line anywhere
- shipped contract green and untouched: `-R "Replay:one-card:"` -> `100% tests passed, 0 tests failed out of 5`; `-R "Replay:anim:"` -> `100% tests passed, 0 tests failed out of 7`

## Red-first proof (both ways)

**(a) the gate red** -- the tag matched nothing:

```
$ ctest --test-dir build -R "Replay:skip:" 2>&1 | tail -4
Internal ctest changing into directory: /home/william-ament/Documents/Quantum2/build
Test project /home/william-ament/Documents/Quantum2/build
No tests were found!!!
```

**(b) the runtime red** -- the `ReplaySkip` names were first declared as a thin pass-through of TODAY's jumps (`nextPlayerLanding` = `findHandStartStep(round, currentHand+1)` falling to the first `DealerDraw`; `skipRoundLanding` = `findRoundEndStep(round)`, idempotent), the TU compiled, and the named case
`Replay:skip: the two reported jumps -- H lands post-deal, R twice reaches the next round's start`
FAILED, printing the landing table (step index, round, hand, acting seat, shown counts) for the operator's whole sequence `H, H, H, H, R, R, R`:

```
$ ./build/Blackjack2Tests "Replay:skip:*" -v high
  shoe: 3 rounds x 3 player hands, steps=48
  (a) one H lands on the post-deal action point | landing table:
  press 0 'H -> step=1  round=0 hand=1 acting_seat=-1 type=D shown_per_hand=1,1,
  press 1 'H -> step=2  round=0 hand=2 acting_seat=-1 type=D shown_per_hand=1,1,1,
  press 2 'H -> step=13 round=0 hand=0 acting_seat=2 type=X shown_per_hand=3,2,2,
  press 3 'H -> step=13 round=0 hand=0 acting_seat=2 type=X shown_per_hand=3,2,2,
  press 4 'R -> step=14 round=0 hand=0 acting_seat=2 type=E shown_per_hand=3,2,2,
  press 5 'R -> step=14 round=0 hand=0 acting_seat=2 type=E shown_per_hand=3,2,2,
  press 6 'R -> step=14 round=0 hand=0 acting_seat=2 type=E shown_per_hand=3,2,2,
FAILED: REQUIRE( table[0].at == postDeal )  with expansion: 1 == 8
test cases:  1 |  0 passed | 1 failed
```

Both reported jumps are visible: press 0 `'H'` lands on step 1, a `DealCard` of the NEXT hand mid-deal (`shown_per_hand=1,1,` -- the first hand left with one card, every player action skipped), and press 5 `'R'` is a no-op -- the same step index 14 twice (`type=E`, the round's end step re-landed).