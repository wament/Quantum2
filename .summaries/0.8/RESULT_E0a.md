DEALER-SOFT-RULE: the dealer hits iff `(total < 17) || (total == 17 && isSoft && !standsOnSoft17)` -- it stands on every hard total >= 17, and **a soft total above 17 can never draw under either setting**.

# RESULT: E0a -- the dealer hits ONLY soft 17; the stand decision is one pure predicate

## Changed (file:line)

| file | line | what |
| --- | --- | --- |
| `include/DealerPolicy.hpp` | NEW :1-23 | `#pragma once`, no SFML, no `Game&`; `namespace dealer { inline bool shouldHit(int total, bool isSoft, bool standsOnSoft17) }` -- the header-only predicate, three values in, one bool out |
| `src/Game.cpp` | 6 | `#include "DealerPolicy.hpp"` with the other includes |
| `src/Game.cpp` | 2770 | the ONLY code change: the 8-line ladder at old 2763-2770 replaced by one predicate call; line 2771 (`shouldHit = shouldHit && !doNotDraw && !dealer.isBlackjack();`) kept verbatim |
| `src/Game.cpp` | 2759-2769 | the two comment sentences that described the ladder rewritten to describe the rule (and the `::` note); no `dealer::shouldHit` token in a comment |
| `src/GameRules.cpp` | 44 | rules-panel value strings -> the operator's language (E0a-1): `"Dealer stands on any 17"` / `"Dealer hits on soft 17"` |
| `tests/test_text_overlap_guard.cpp` | 337 | the `widest_value` literal follows the panel: `"Dealer stands on soft 17"` -> `"Dealer stands on any 17"` |
| `tests/test_text_overlap_guard.cpp` | 76-77 | the matching comment (it named the old string as the flapping measurement) |
| `tests/test_simulator.cpp` | 235-243, 252, 311-330 | the `[Slow]` convergence pin moved to the post-fix measurement + the two adjacent sentences updated (step 6/7) |
| `tests/test_dealer_soft_total.cpp` | NEW | the `Dealer:soft:` group, 9 cases |
| `CMakeLists.txt` | 351-354 | appended the new TU to the explicit `Blackjack2Tests` source list before the closing `)` |

Untouched, verified by `git diff`: `src/Hand.cpp`, `include/Hand.hpp`, `tests/test_hand.cpp` -> **0 bytes of diff** (milestone 5). Also untouched: `include/Game.hpp`, `include/PresentationLayout.hpp`, `include/Constants.hpp`, `include/GameRules.hpp`, `src/ShoeCode.cpp`, `src/RoundDealer.cpp`, `src/RoundEngine.cpp`, `tests/test_game_rules.cpp`.

## The predicate and the old-ladder vs new-predicate table (16-21 x H17/S17)

`include/DealerPolicy.hpp:21`, the operator's predicate (E0a-2) in his shape:

```cpp
return total < 17 || (total == 17 && isSoft && !standsOnSoft17);
```

`Game::dealerTurn()`'s only call site (`src/Game.cpp:2770`) passes the three inputs it already
read -- `dealer.getValue()`, `dealer.isSoft()`, `gameRules_.dealerStandsOnSoft17`:

```cpp
bool shouldHit = ::dealer::shouldHit(dealer.getValue(), dealer.isSoft(), gameRules_.dealerStandsOnSoft17);
```

The leading `::` is required, not decoration: this member function already owns a member named
`dealer` (the hand), which hides the namespace of the same name. Without it the compiler reads
`dealer` as the member ("`'dealer' is not a class, namespace, or enumeration`"). A comment at the
call site says so. The postcheck token `dealer::shouldHit` still appears exactly once (`grep -c`
= 1, at :2770), and no comment carries it.

The old ladder (`src/Game.cpp:2763-2770`, pre-fix, kept here for the table):

```cpp
bool standsAt17 = (dealer.getValue() >= Constants::DEALER_STAND);   // Constants::DEALER_STAND = 17
bool shouldHit;
if (!standsAt17)                  shouldHit = true;
else if (dealer.isSoft())         shouldHit = !gameRules_.dealerStandsOnSoft17;
else                              shouldHit = false;
```

| total | kind | H17 (`standsOnSoft17 = false`) -- OLD | H17 -- NEW | S17 -- OLD | S17 -- NEW | changed? |
| --- | --- | --- | --- | --- | --- | --- |
| 16 | hard | hit | hit | hit | hit | no |
| 17 | hard | stand | stand | stand | stand | no |
| 18 | hard | stand | stand | stand | stand | no |
| 19 | hard | stand | stand | stand | stand | no |
| 20 | hard | stand | stand | stand | stand | no |
| 21 | hard | stand | stand | stand | stand | no |
| 16 | soft | hit | hit | hit | hit | no |
| 17 | soft | **hit** | **hit** | **stand** | **stand** | no |
| 18 | soft | **hit** | **stand** | stand | stand | **YES (H17)** |
| 19 | soft | **hit** | **stand** | stand | stand | **YES (H17)** |
| 20 | soft | **hit** | **stand** | stand | stand | **YES (H17)** |
| 21 | soft | **hit** | **stand** | stand | stand | **YES (H17)** |
| 22 (bust) | hard | stand | stand | stand | stand | no |

Every HARD answer is byte-identical -- the table's hard rows are the same four values in both
columns. The only cells that change are the four soft totals above 17 under H17, which is the
defect. A range on the soft side (`total <= 17`) would have flipped the hard-17 row instead;
equality keeps that row, which the break test below proves.

## E0a-1/2/3 -- the operator's decisions, answered

**(a) E0a-1 -- the rules-panel wording, the operator's own language, no policy change.** No soft-17
policy was changed: H17 still hits a soft 17, S17 still stands on all 17s. The words he supplied
now live in the panel (`src/GameRules.cpp:44`), ASCII only:

| setting | panel string (was) | panel string (now) | measured advance width @24pt, NotoSans-Regular | `rulesValueColumnWidth` |
| --- | --- | --- | --- | --- |
| S17 | `"Dealer stands on soft 17"` (273.6) | `"Dealer stands on any 17"` | **271.18** | 277.5 -- fits |
| H17 | `"Dealer hits soft 17 (H17)"` (305.93) | `"Dealer hits on soft 17"` | **240.05** | 277.5 -- fits |

Widths are the same basis `measuredStringWidth` uses (sum of `getGlyph(...).advance` at the drawn
size, the advance metrics the layout budgets against, not the tight ink box).
**`include/PresentationLayout.hpp` is NOT touched** -- both new strings fit the existing column.
The capitals form he wrote, `"Dealer stands on ANY 17"`, measures **277.8** and does NOT fit the
277.5 column, so the lowercase "any" is what ships; if he wants `ANY`, the column constant
(`include/PresentationLayout.hpp:404-436`) has to move first, together with
`tests/test_text_overlap_guard.cpp:337`'s literal. The `(H17)` suffix is also dropped from the
hits form for the same reason -- `"Dealer hits on soft 17 (H17)"` = 305.93, over the column.
The abbreviations H17/S17 are recorded here, in the report, not on the panel.

**(b) E0a-2 -- equality on the soft side, his predicate verbatim.** `total == 17 && isSoft`, never
a range: `total <= 17` would reach 16 and make a hard 17 hit. Implemented exactly that shape and
quoted above.

**(c) E0a-3 -- yes, stated in one line:** a soft total ABOVE 17 has no case at all under S17; it
can never draw under either setting, because the exception clause names soft SEVENTEEN and no other
soft total. Asserted by `Dealer:soft: soft 18/19/20/21 stand under BOTH rule settings` (the pure
predicate over both flag values) and by the three `Game`-driven soft-20/21 cases.

## Step 1 -- the red transcript (the group went red FIRST, with the engine still running the ladder)

`cmake --build build -j4 && ctest --test-dir build -R "Dealer:soft:" -E "Bench|Slow"` -- before any
change to `src/Game.cpp`. NOT "100% tests passed": the four pure-predicate cases pass (they read the
new header), the five `Game`-driven cases exercise today's ladder, and two of them are the defect.

```
1/9 Test #868: Dealer:soft: soft 18/19/20/21 stand under BOTH rule settings ......   Passed    0.01 sec
2/9 Test #869: Dealer:soft: soft 17 is the only soft total that hits, ...H17 .....   Passed    0.01 sec
3/9 Test #870: Dealer:soft: soft 20 stands under H17 (operator's 9 + Ace) ........   Passed    0.01 sec
4/9 Test #871: Dealer:soft: every hard total's answer is unchanged ... ...........   Passed    0.01 sec
5/9 Test #874: Dealer:soft: the same soft-20 layout stands under S17 too .........   Passed    0.53 sec
6/9 Test #872: Dealer:soft: a soft 20 stands and draws nothing under the default H17 rules ...***Failed 0.53 sec
7/9 Test #873: Dealer:soft: the operator's 2-8-Ace dealer ends on 21, never reaching 24 ......***Failed 0.53 sec
8/9 Test #876: Dealer:soft: soft 17 keeps its two cards once the rule stands on 17 ..........  Passed 0.57 sec
9/9 Test #875: Dealer:soft: soft 17 still draws one card under H17 and stands once hard ......  Passed 0.57 sec

78% tests passed, 2 tests failed out of 9

The following tests FAILED:
	872 - Dealer:soft: a soft 20 stands and draws nothing under the default H17 rules (Failed)
	873 - Dealer:soft: the operator's 2-8-Ace dealer ends on 21, never reaching 24 (Failed)
```

Pre-registration the same command matches zero tests, which is why the gate runs the cases rather
than counting them.

## The soft-21 transcript -- the total the dealer ended on, before and after

`Dealer:soft: the operator's 2-8-Ace dealer ends on 21, never reaching 24`, same seeded layout
both times (`player 10,5 / dealer up 2 / player / dealer hole 8 / draw 1(Ace) / fillers 3,10`):

**Before the fix** (ladder restored in `src/Game.cpp`, `ctest -R "Dealer:soft:" --output-on-failure`):

```
CHECK( game.testDealer().getValue() == 21 )    expansion: 24 == 21
CHECK_FALSE( game.testDealer().isBust() )      expansion: !true
CHECK( game.testDealer().size() == 3 )         expansion: 5 == 3
CHECK( game.testDealer().isSoft() )            expansion: false
```

The dealer walked 2 -> 8 (=10) -> Ace (= soft 21, and the ladder asked it again) -> 3 (= 24 hard)
-> 10, ending on **24**, bust, with five cards. That is the operator's observation, reproduced.
The soft-20 case read `3 == 2` (it ate one filler) and `false` for `isSoft()` -- it stood only
after taking the hit.

**After the fix**: the dealer ends on **21**, `isBust() == false`, exactly **3** cards
(2, 8, Ace), `isSoft() == true` -- it drew its way to a soft 21 and stopped, because 21 is not 17.

## The Simulator pin (step 6) -- its consequence, measured

`#704 Simulator: flat betting over a seeded run converges to the theoretical edge within the stated
band (Slow, not gate)` went RED on the first full-suite pass after the fix -- exactly what its own
comment predicts: "If this goes RED, somebody closed the gap -- that is the fix landing, and the pin
above must then move to the documented centre."

Pre-fix the case pinned `kPinnedMeasuredEdgePercent = 1.36971` (player-favourable, ~5.4 sigma above
`Constants::BASE_PLAYER_EDGE_PERCENT = -0.5`) and asserted the DISAGREEMENT,
`CHECK(std::fabs(edge - centre) > halfWidth)`. That +1.37% was this defect: the dealer paid itself
a free extra card on every soft 18/19/20/21.

Re-measured post-fix (`ctest -R "Simulator: flat betting"`, the printed CONVERGENCE line):

```
CONVERGENCE hands=100000 wagered=1137460 net=-7560 edge=-0.664639% centre=-0.5%
  sigma_units/hand=1.08186 SE=0.342113% k=3 band=[-1.52634, 0.52634]
```

Edits in `tests/test_simulator.cpp`, minimal and only the two the step named:

- `:252` `kPinnedMeasuredEdgePercent` : `1.36971` -> **`-0.664639`** (the printed `edge=` value).
- The adjacent sentences (:235-243 comment block): the pre-fix measurement is now attributed to the
  over-hitting dealer, the post-fix numbers (edge/sigma/SE/band) and the resulting
  **0.1646-point** gap are stated, and D7 in the simulator's notes is recorded as a gap of one
  sixth of a band instead of five sigma.
- The "(2) more than one band apart" claim (`:326`): `CHECK(std::fabs(edge - centre) > halfWidth)`
  -> `< halfWidth`, with its comment and the printed message inverted to match. The claim was
  a fact about this build, and this build is the fix; keeping `>` would have left a red gate whose
  only meaning is "the fix landed", which the acceptance layer reads as a failure.
- NOT changed: the band is still `kBandSigmas = 3.0` and derived from the run's own sigma (not
  widened), `Constants::BASE_PLAYER_EDGE_PERCENT` untouched, the case not deleted, `sigma_units/hand`
  derivation untouched (it now prints 1.08186, inside its own 0.9-1.4 statement).

Every other test in the group's neighborhood stayed green: no OTHER test's expectation was a
consequence of the dealer standing on a soft total, so no other expectation needed touching. Full
before/after for every expectation this item touched: `tests/test_simulator.cpp:252`
`1.36971` -> `-0.664639` and `:326` `>` -> `<` (step 6, the [Slow] pin, reported above);
`tests/test_text_overlap_guard.cpp:337` `"Dealer stands on soft 17"` -> `"Dealer stands on any 17"`
(step 5, self-consistency with the panel string, and its :76 comment). **No other test needed an
edit**: the first post-fix full-suite pass had exactly one red -- `#704`, the [Slow] pin -- so there
was no other fallout to explain. Nothing was tuned away.

## Suite counts and results

| point | registered | result |
| --- | --- | --- |
| baseline (`b52046f`, and measured again at start) | **867** | 866/866 green excluding Bench |
| after registering the new TU, before the fix | 876 (+9) | 78% of the `Dealer:soft:` group -- 2 red (the defect) |
| after the fix, gate `-E "Bench|Slow"` | 876 | **100% tests passed, 0 failed out of 874** (27.34 s) |
| full suite, first pass (old pin) | 876 | 1 red: `#704` `[Slow]` (the expected pin) |
| full suite, second pass (new pin) | 876 | **100% tests passed, 0 tests failed out of 876** (643.93 s) |
| full suite, third pass (final tree) | 876 | **100% tests passed, 0 failed out of 876** (508.06 s, ctest exit **0**) |

Floor: `ctest --test-dir build -N | grep -c "Test *#"` = **876 >= 867** -- the new group raised it,
never lowered it. No POSTCHECK removed, narrowed or rewritten; no new gate; the `-E "Bench|Slow"`
exclusion left exactly as the harness sets it. `#707` is `[Bench][!mayfail]` and was left alone.

## The non-vacuity proof (a broken predicate goes red)

`include/DealerPolicy.hpp:21` temporarily set to the range shape `total <= 17`, rebuilt with `-j8`
against the same binary:

```
56% tests passed, 4 tests failed out of 9
	869 - Dealer:soft: soft 17 is the only soft total that hits, and only under H17 (Failed)
	871 - Dealer:soft: every hard total's answer is unchanged by the rule (Failed)
	875 - Dealer:soft: soft 17 still draws one card under H17 and stands once hard (Failed)
	876 - Dealer:soft: soft 17 keeps its two cards once the rule stands on 17 (Failed)
```

The range reaches 16, so a HARD 17 flips to hit -- #871's `CHECK(dealer::shouldHit(17, false, ...))`
fails, and the engine's soft-17 cases fail with it. Equality restored, the group is 9/9 green. The
cases therefore own the equality, not only the stand.

## Commands run, and their exit codes

```
cmake -S . -B build                                              exit 0
cmake --build build -j4                                         exit 0
ctest --test-dir build -R "Dealer:soft:" -E "Bench|Slow"        exit 1  (78%, 2 red -- the step-1 red proof)
cmake --build build -j8                                         exit 1  ('dealer' is not a class -- member/namespace shadow)
cmake --build build -j8                                         exit 0
ctest --test-dir build -j8 --output-on-failure                  exit 1  (1 red: #704 [Slow] pin, expected)
ctest --test-dir build -R "Simulator: flat betting"             (printed the new CONVERGENCE edge above)
cmake --build build -j8 && ctest -R "Dealer:soft:" -E "Bench|Slow"  exit 0  (9/9 after the fix)
cmake --build build -j8                                         exit 0  (predicate broken to total <= 17)
ctest --test-dir build -R "Dealer:soft:" -E "Bench|Slow"        exit 1  (4 red -- non-vacuity proof)
cmake --build build -j8 && ctest -R "Dealer:soft:" -E "Bench|Slow"  exit 0  (9/9, predicate restored)
cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure -E "Bench|Slow"  exit 0  (874/874)
ctest --test-dir build -j8 --output-on-failure                  exit 0  (876/876)
```

The developer profile guardrail held: `md5sum ~/.local/share/blackjack/saves/player_profile.json`
read before and after the suite is **`527b5c07b85a0b69aa6aa035221fbc00`**, unchanged -- every
`Game`-driving case here is wrapped in `test_support::IsolatedHome`.

## Deliberately NOT built

- No soft-17 POLICY change (E0a-1(a)): H17 still hits soft 17, S17 still stands on it. That is a
  rules feature, not this bug.
- No `GameRules` field added and nothing widened -- `dealerStandsOnSoft17` already existed; the
  predicate takes it as a value.
- No change to `Hand` (`src/Hand.cpp`, `include/Hand.hpp`) or to the tests that pin it. `isSoft()`
  was correct; the ladder misused it.
- `src/ShoeCode.cpp:273` left as-is -- it still prints "dealer stands on soft 17"/"dealer hits
  soft 17" in the **shoe-code summary**, not the rules panel. Unifying that surface is a separate
  rules-surface item; say so when the operator asks.
- No E0b (NPC soft play), no other "while I'm here" work.
- `include/PresentationLayout.hpp` untouched -- both new panel strings fit the existing 277.5
  value column.
- `tests/test_game_rules.cpp`'s shipped `[GameRules][Soft17]` pair stayed green and unedited;
  `include/Constants.hpp`, `include/Game.hpp`, `src/RoundDealer.cpp`, `src/RoundEngine.cpp`
  untouched; `Game::dealerTurn()`'s signature, `RoundState`, `AppMode`, `MenuOption` and every
  save/serialization shape keep their bytes (the predicate lives in a NEW header, appended).
- `src/DailyChallenge.cpp:133` and `include/ActionEV.hpp` keep their own H17 assumptions; E0b must
  read `dealer::shouldHit`, not a second ladder -- this header is the one truth for it.

## Still red / open

Nothing is red. `ctest --test-dir build -j8 --output-on-failure` ->
`100% tests passed, 0 tests failed out of 876`, exit 0. The only item left open is the operator's
game-balance question the `[Slow]` case names (D7): the run's -0.664639% and the documented
`BASE_PLAYER_EDGE_PERCENT = -0.5` now AGREE to 0.1646 points, so the gap is closed by this fix
rather than argued away -- `include/ActionEV.hpp:15-18`'s "dealer stands on soft 17" EV table is
now much closer to the engine's actual play, and the simulator's notes put the remaining balance
work in D7, not here.