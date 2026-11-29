ACHIEVEMENT-TABLE:
id | name | threshold | feeder signal | near-miss
0 | First Deal | career_.hands == 1 (literal) | recordHandAchievements on any settled round | none shipped
1 | Natural 21 | career_.blackjacks >= 1 | handIsNaturalBJ(h.cards) | a non-natural 21
2 | Split Success | career_.splitWins >= 1 (split AND won) | seat0Outcomes > 1 && h.won | a LOSING split (proven in the tier file: unlocks FirstSplit, not this)
3 | Counter's Edge | shoe_.positiveCountStreak >= kCountStreak (10) | round.trueCount > 0 | a non-positive hand breaks the streak
4 | Big Bet | bet >= kBigBetRatio (0.10) * bankrollAfter | h.wager, live bankroll | a 3% wager
5 | Kelly Master | kellyFullAllShoe over kKellyHands >= 1 | game.deviationsThisRound_ / bet fraction | one non-full-Kelly hand; an empty shoe resolves nothing
6 | Comeback King | kComebackThreshold 500.0 down then 500.0 up | e.bankrollAfter walk | only $200 down
7 | Perfect Shoe | no bust && last > start | e.busted, e.bankrollAfter | a bust; a flat shoe
8 | Split Master | shoe_.splitWins >= kSplitTotal (5) | seat0Outcomes > 1 && h.won | 4 splits
9 | Blackjack Streak | shoe_.blackjacks >= kStreakBjs (3) | handIsNaturalBJ | 2 blackjacks
10 | Textbook Player | career_.perfectStreak >= kTextbookStreak (50) | game.deviationsThisRound_ == 0 | a deviation resets the streak
11 | Deviation Free | !shoe_.anyDeviationThisShoe over a played shoe | game.deviationsThisRound_ | one deviation this shoe
12 | First Win | kFirstWin = 1 | e.wonAny from h.won | a push / five losses
13 | Two In A Row | kWinStreak = 2 | e.wonAny (career_.winStreak) | win / non-win / win (broken streak); one win
14 | First Split | kFirstSplit = 1 | e.splitHand (seat0Outcomes > 1) | four wins, no split; and the direction proof: a LOSING split unlocks FirstSplit and NOT SplitSuccess
15 | First Double | kFirstDouble = 1 | e.doubled from h.actions containing "D" (the token src/Challenge.cpp:412 reads) | a round whose actions carry only "S"
16 | No Free Money | shoe_.hands > kSurrenderFreeShoeRounds (1) && shoe_.surrenders == 0 | e.surrendered from h.surrendered | a shoe that surrendered one hand; an EMPTY shoe (onNewShoe() stays empty)
17 | Eight-Deck Debut | shoe_.shoeDecks >= kEightDeckShoe (8) | e.shoeDecks = game.deck.shoeDecks() | shoeDecks = 6 (Constants::NUM_DECKS); shoeDecks = 0 (unknown)
18 | Patience Pays | career_.patienceStands >= kPatienceStands (1) | e.stoodSixteenVsTen mirroring Challenge.cpp:395-401 (!isSoft && !isBJ && value==16 && dealerUp==10 && size==2) AND e.wonAny | the same stand that LOSES; a 16 vs dealer NINE

# D4b — the achievements tier: the seven simple feats the operator moved out of challenges

## Step 1 — the red-first proof (recorded verbatim, before any source was touched)

```
$ ctest --test-dir build -R "Achievements:tier:" 2>&1 | tail -4
Internal ctest changing into directory: /home/william-ament/Documents/Quantum2/build
Test project /home/william-ament/Documents/Quantum2/build
No tests were found!!!

$ grep -cE "^ +[A-Za-z0-9_]+ = [0-9]+" include/Achievement.hpp
12

$ ctest --test-dir build -N | grep -c "Test *#"
751
```

Red for the right reason: the tag matched nothing that could pass, and the enum body carried 12 ids, not 19.

## What changed (file:line)

- `include/Achievement.hpp:30` — `DeviationFree = 11` gains only a trailing comma (the append point);
  `:31-37` appends the seven ids 12..18. `:61-65` appends the four `HandEvent` fields
  (`doubled`, `surrendered`, `stoodSixteenVsTen`, `shoeDecks`), every one defaulting to "did not happen".
  `:110-114` appends `CareerProgress{wins, winStreak, splits, doubles, patienceStands}`;
  `:125-126` appends `ShoeProgress{surrenders, shoeDecks}`. No shipped id, name or threshold is edited.
- `src/Achievement.cpp:13-21` appends the seven named thresholds; `:32-38` appends the seven table
  rows; `:91-92` appends the two `resetPerShoe()` resets; `:110-122` appends the career tallies;
  `:141-144` appends the two per-shoe counters; `:177-181` appends the five inline unlocks;
  `:197-202` appends the two shoe-end resolves INSIDE the existing `shoe_.hands > 0` gate.
  The `reLock` list is untouched — it stays exactly `CountersEdge`, `BlackJackStreak`, `SplitMaster`.
- `src/AchievementFeeder.cpp:41-52` sets the four new signals INSIDE the one existing seat-0 loop
  (`e.doubled` from the record's `"D"` action token, `e.surrendered` from `h.surrendered`,
  `e.stoodSixteenVsTen` mirroring `Challenge::factsFromRecord`), and `:63` sets `e.shoeDecks =
  game.deck.shoeDecks()` once after the loop. One pass over the record, no new call site, no new event.
- `tests/test_achievements_tier.cpp` is NEW — 12 cases, every name starting with the literal
  `Achievements:tier:`, tagged `[Achievements][tier]`.
- `tests/test_achievements.cpp:34,37,307` — the three shipped count locks move 12 -> 19. Nothing else
  in that file is touched (`git diff` shows exactly those three lines).
- `CMakeLists.txt:240-241` registers the new TU beside `tests/test_achievements.cpp`.

## Test count before and after

Before: 751 tests, 0 matching `Achievements:tier:` (the tag matched nothing).
After: 763 tests (+12), all green at `-j4` and `-j8`.

## The exact commands and their exit codes

```
cmake --build build -j4                       # exit 0
ctest --test-dir build -R "Achievements:tier:" > /tmp/t.log 2>&1; tail -4 /tmp/t.log
  -> 100% tests passed, 0 tests failed out of 12   (exit 0)
ctest --test-dir build -j8 --output=none > /tmp/d4b_suite.log 2>&1
  -> 100% tests passed, 0 tests failed out of 763  (exit 0)
./build/Blackjack2 --print-layout=1024x640 | grep -c '^ach'   -> 21   (19 rows + title + footer)
./build/Blackjack2 --print-layout=1280x720 | grep -c '^ach'   -> 21
grep -cE "^ +[A-Za-z0-9_]+ = [0-9]+" include/Achievement.hpp  -> 19
```

## Measured layout numbers (step 7f, asserted against the UNTOUCHED function)

`achievementListLayout` / `achievementsLayout` at rowCount 19:

```
1280x720:  rowHeight=30.736841  visibleRows=19  fits=true   (>= kAchievementsMinLineHeight 26)
1024x640:  rowHeight=26.526316  visibleRows=19  fits=true   (>= 26)
```

Both above the 26-world-unit floor, so no layout file is edited and no `AppMode` value is added.
`tests/test_layout_dump.cpp:271-290`'s `visibleRows < count` clip case stays green at 19 rows (it
reads the count, never a literal 12) — it clips at 420x300, which is where the list stops fitting.

## Append-only proof (git diff --stat)

```
 CMakeLists.txt              |  2 ++
 include/Achievement.hpp     | 32 ++++++++++++++++++-
 src/Achievement.cpp         | 76 +++++++++++++++++++++++++++++++++++++++++++++
 src/AchievementFeeder.cpp   | 21 +++++++++++++
 tests/test_achievements.cpp |  6 ++--
```

`git diff src/Achievement.cpp | grep -E '^-[^-]'` and the same over `src/AchievementFeeder.cpp`
print NOTHING — those two files are pure appends. The header's single removed line is
`DeviationFree = 11`, re-added as `DeviationFree = 11,` (the comma the enum needs before the
appended ids); no name, description or threshold changes. `tests/test_achievements.cpp`'s three
changed lines are the count locks.

## Open decisions

**(a) The seven feats and their named thresholds, with the "<= 2 in its unit" bar (D4a-1) per feat.**
The operator's words are binding (R2-2, 2026-11-28): "The challenges your proposed could be good
additions to the achievments tab, but are two simple for a challenge." Every threshold is a named
constant in `src/Achievement.cpp`'s anonymous namespace, and each unit is at most two:

| feat | threshold | unit | units used |
|---|---|---|---|
| First Win | `kFirstWin = 1` | career rounds won | 1 |
| Two In A Row | `kWinStreak = 2` | consecutive winning rounds | 2 |
| First Split | `kFirstSplit = 1` | split attempts | 1 |
| First Double | `kFirstDouble = 1` | doubled rounds | 1 |
| No Free Money | `kSurrenderFreeShoeRounds = 1` | a shoe must play MORE than 1 hand and surrender 0 | 1 |
| Eight-Deck Debut | `kEightDeckShoe = 8` | the shoe's own deck count | 1 |
| Patience Pays | `kPatienceStands = 1` | won hard-16-vs-ten stands | 1 |

All seven are <= 2 in their unit except Eight-Deck Debut, whose 8 is a property of the shoe the
operator named ("Eight-Deck Debut"), not a grind target — the feat is one shoe.

**(b) The candidates DROPPED as duplicates.** "Clean Hands / finish a shoe with 0 leaks" IS
`DeviationFree` (`include/Achievement.hpp:30`, `src/Achievement.cpp:32` — "Finish a shoe with zero
strategy deviations (shoe)"), and the "50 perfect hands" tier IS `TextbookPlayer`
(`:29`, `:31` — "Play 50 consecutive hands per basic strategy"). Neither is booked. `Patience Pays`
IS kept because `TextbookPlayer` never fires on a single hand: it needs 50 consecutive
strategy-following hands, so a one-hand 16-vs-10 stand is a different question. The tier file
asserts the distinctness directly (`no new entry duplicates Deviation Free or Textbook Player`).

**(c) The three DEFERRED and NOT booked here.** Count Checked -> D6c, History Keeper -> D2c,
Speed Reader -> D6b. None appears in the table; the table is 12 shipped + 7 = 19.

**Decision I had to make (no question was asked):** `kSurrenderFreeShoeRounds` is named `= 1` and
the predicate reads `shoe_.hands > kSurrenderFreeShoeRounds`, i.e. a shoe must have played more
than one hand to be judged surrender-free. The reason is measured, not stylistic: with `>=`, the
shipped `tests/test_achievements.cpp:532` toast-lifetime case — which settles exactly ONE round
per boundary and then asserts the popup CLEARS after its lifetime — gains a second queued toast
("No Free Money"), and `ToastQueue::tick` promotes the next entry to a full lifetime when the
front retires, so the banner is still on screen at the frame the case asserts is empty. A
single handed round is not a shoe worth a badge of. The constant keeps the value the manifest
names; the comparison is the honest reading.

## Still red

Nothing. The tier gate prints `100% tests passed, 0 tests failed out of 12`, the full suite
prints `100% tests passed, 0 tests failed out of 763`, and `git status --porcelain` lists only
the seven declared files.