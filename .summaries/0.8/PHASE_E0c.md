# PHASE E0c -- a hand that reaches 21 by splitting stays hittable (critiques.md:9)

PHASE: E0c. GOAL: 21 is 21 -- a hand whose total is 21 is finished, whoever dealt the card that
made it, so HIT and DOUBLE are refused on it. Today the auto-finish is a side effect of the hit
path only, and a 21 built by a split's follow-up card is wide open. DEPENDS_ON: none.
Exemplar: `.summaries/0.7/PHASE_D0a.md`.

THE GROUND TRUTH (measured at `3441873`): the operator split face cards, the first hand was dealt
an Ace, and "instead of forcing me to stand ... I was able to hit". The rule they want:
"you cannot hit or double, and it is not a natural blackjack so it doesn't pay 3:2. It is just a
21, and should be an automatic stand." The auto-finish today lives INSIDE the hit:
`src/Game.cpp:1820-1827` -- after dealing, `if (hand.isBust()) setFinished(true); else if
(hand.getValue() == 21) setFinished(true);`. `Game::hit()`'s entry gate is only
`if (hand.isFinished()) return;` (`src/Game.cpp:1799-1800`), and `Game::doubleDown()`'s gate is
`isFinished`, split-ace, DAS, `canDouble()` (`src/Game.cpp:1851-1875`) -- a two-card
King+Ace-from-a-split hand passes every one of them (`Hand::canDouble()` is
`cards.size() == 2 && !doubledDown`, `src/Hand.cpp:72`). The precedent shape already exists in
the same function: the split-ace forced stand at `src/Game.cpp:1802-1811` finishes the hand and
logs the 'S'. `Hand::isBlackjack()` is `cards.size() == 2 && getValue() == 21 && !split`
(`src/Hand.cpp:38`), so the 3:2 exclusion the operator cites is ALREADY true -- assert it, do not
rebuild it. Prove it: `grep -n "getValue() == 21" src/Game.cpp` -> hits ONLY inside `hit()`;
`grep -rn "Hand:stand21:" tests/` -> EMPTY.

HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Read discipline (measured 2026-12-07 from 70 recorded rounds): the strongest single
  driver of a long round is how many files the round keeps opening -- files_opened
  correlates +0.80 with the round-time residual (median 146 opens per round, p90 260;
  coder input median 7.0M tokens, p90 13.4M). Cap yourself near 120 opens, then WRITE:
  reading is not progress, and the round that reads 260 files is the round that times out.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" -E "Bench|Slow" 2>&1 | tail -4 |
  grep -q "100% tests passed"`. Never count tests as the gate.
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- ONE forced stand, named once: the predicate is `Hand::isFinished()`-adjacent and lives in
  `src/Hand.cpp`/`include/Hand.hpp` as a new method (e.g. `standsAtTwentyOne()`), called by
  `Game::hit()` and `Game::doubleDown()`. Do NOT copy the check into both call sites -- two
  copies of "is this hand over" is how the tree got two soft-17 rules (E0a).
- Append, never insert: `Hand` gains a method; no existing signature, enum value, serialization
  shape or save format moves. `src/Game.cpp`'s settlement math is NOT touched: a 21 built off a
  split pays even money because `isBlackjack()` is false -- verified, pinned, unchanged.
- The NPC path is the same door: `RoundEngine.cpp:145-147` deals the split follow-up card, and
  `npcTakeTurn()` asks `hand.isFinished()` at `src/Game.cpp:2456-2457` -- prove the NPC cannot act
  on a 21 either, in the same case file.
- ONE ENGINE, ONE RNG: headless `Game(true)`, `Deck::shuffleWithSeed`, `test_support::IsolatedHome`.
- ASCII into sf::Text and the logger.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 867` (measured at
  `3441873`, 2026-12-07). The floor is the harness's, NOT a number the coder writes.

```step0
ORDER: 3
ITEM: E0c
TITLE: a 21 is finished -- HIT and DOUBLE refused on any hand at 21, split hands included
GOAL: Name the rule in the data model (`Hand` answers "is this hand finished at 21?") and enforce
  it at the two action doors. A hand that reaches 21 by a split's follow-up card is auto-finished,
  the round advances to the next hand, and a direct `hit()`/`doubleDown()` call on it is a logged
  no-op. A natural blackjack (two cards, not split) keeps paying 3:2; a split-made 21 pays 1:1.
SCOPE:
  - src/Hand.cpp
  - include/Hand.hpp
  - src/Game.cpp
  - include/GameRules.hpp
  - src/GameRules.cpp
  - tests/test_stand_at_twentyone.cpp
  - tests/test_game_rules.cpp
  - CMakeLists.txt
  - .summaries/0.8/RESULT_E0c.md
DO_NOT_TOUCH:
  - src/RoundDealer.cpp
  - src/HandEvaluator.cpp
  - src/BasicStrategy.cpp
  - include/Serialization.hpp
  - src/SessionLifecycle.cpp
  - src/GameRenderer.cpp
  - src/InputHandler.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - RESULT.md
  - any METRICS.jsonl
  - build/
TIMEOUT: 6300  # model leg-p90 x1.25 (70 recorded rounds; was 4200) -- grew from 3,600 on 2026-12-07: the operator's answer added a CUSTOM RULE (a
               # GameRules field + its json + a rules-screen row + the gate reading it)
READ_BUDGET: include/Hand.hpp WHOLE (670 tok) -- the surface the method is appended to.
  src/Hand.cpp WHOLE (752 tok). tests/test_hand.cpp WHOLE (661) -- the pinned `Hand` cases.
  include/GameRules.hpp WHOLE (1,361) -- the struct at :28-41 AND its ADDITIVE json hooks at
  :47-56 (the profile stores the whole `GameRules` object, so the new field rides THESE hooks:
  `include/Serialization.hpp` (6,468 tok) and `src/SessionLifecycle.cpp` (7,596) are NOT in scope
  and must NOT be opened -- if the field genuinely needs them, stop and record that).
  src/GameRules.cpp WHOLE (1,098) -- the row table and the toggle precedent
  (`:40` the DAS row's words, `:82` the flip).
  src/Game.cpp BY RANGE ONLY (30,866 tok -- NEVER open whole): lines 1795-1832 (`hit`, the 21
  auto-finish), lines 1846-1900 (`doubleDown`'s gates), lines 1915-1935 (`split`'s gates)
  -- ~5,900 B ~ 1,475 tok. src/RoundEngine.cpp WHOLE (2,436) -- the NPC's split-follow-up deal at
  :145-147. tests/test_game.cpp WHOLE (4,288) -- the headless style + the compliance cases.
  tests/test_game_rules.cpp BY RANGE ONLY (5,051 tok): the rows + toggle cases (locate with
  `grep -n "doublesAfterSplit\\|toggle" tests/test_game_rules.cpp`, read +/- 20 lines).
  tests/test_support.hpp WHOLE (3,050). CMakeLists.txt BY RANGE: lines 220-285.
  .summaries/0.7/PHASE_D0a.md WHOLE (~2,100) -- the format. Estimated read 16,600 tok.
  NEVER open src/GameRenderer.cpp (29,725), src/InputHandler.cpp (27,820),
  include/Serialization.hpp (6,468), src/SessionLifecycle.cpp (7,596), include/Game.hpp (18,845),
  include/nlohmann/json.hpp (~230,000), .summaries/0.4/CONTEXT.md, any METRICS.jsonl.

FIRST_RED_TEST: tests/test_stand_at_twentyone.cpp, red first, tagged `Stand21:`. Assert: (a) a
  SPLIT hand whose follow-up card makes 21 is FINISHED -- a direct `hit()` is a logged no-op and
  adds no card (critiques.md:9, the exact complaint: "I was able to hit"); (b) `doubleDown()` on
  that hand is refused, and the split-made 21 pays 1:1 NOT 3:2, while a dealt two-card non-split
  21 keeps 3:2 (E0c-3); (c) with a second live hand, the finished hand auto-advances AND the live
  hand still takes input (E0c-2 = (b): auto-advance the finished hand, never skip a live hand's
  input); (d) the gate is `>= 21` under the DEFAULT rules, and with the operator's NEW custom rule
  ON a soft 21 can be hit -- the toggle flips the gate, and the default keeps (a)-(c) green; (e) a
  profile saved BEFORE the new rule field loads with the default, no throw (additive json); (f) the
  auto-stand puts the status word ("STAND") in the state the renderer reads (E0c-4), asserted from
  the HUD state, not from a screenshot.
MILESTONES:
  - 1. The `Hand:stand21:` cases are RED before the fix and GREEN after, with the red transcript
    in the report (the operator's exact hand: King + King, split, Ace to the first hand).
  - 2. The forced stand is stated ONCE (in `Hand`), and both `Game::hit()` and
    `Game::doubleDown()` call it -- `grep -c "getValue() == 21" src/Game.cpp` does not grow.
  - 3. A split-made 21 pays 1:1 and a natural pays 3:2: the settlement numbers are pinned by new
    cases, and `git diff -- src/HandEvaluator.cpp src/RoundDealer.cpp` is EMPTY.
  - 4. The split-ace forced stand (`src/Game.cpp:1802-1811`) is untouched and its cases stay green.
  - 5. POSTCHECK 1 greps include/Hand.hpp for the new method name: do not write that token in a
    comment there.
OPEN_DECISIONS: Record in .summaries/0.8/RESULT_E0c.md (a) whether the forced stand is "total
  == 21" (the operator's words) or "total >= 21" (which folds in the bust path already in `hit()`);
  (b) whether the round ADVANCES automatically to the next hand after a split hand hits 21, or
  waits for the player to press Stand -- the operator said "moving onto the next hand", which is
  the auto-advance; (c) whether the same rule applies to the DOUBLE gate on a two-card 21 from a
  SPLIT (the operator says "you cannot hit or double", so yes) and on a two-card 21 from the
  ordinary deal (a natural, which doubles in some rule sets). Do not decide silently.
POSTCHECK:
  # RED TODAY: the 21 auto-finish is a side effect inside hit(), and no Hand method names it
  - bash -c 'grep -qE "standsAtTwentyOne|finishedAtTwentyOne" include/Hand.hpp && echo "the 21 rule is named in the data model"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Hand:stand21:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the 21 forced-stand cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Hand:stand21:" tests/test_stand_at_twentyone.cpp && echo "the cases are tagged and named"'
  # RED TODAY: hit()/doubleDown() gate on isFinished() alone
  - bash -c 'test "$(grep -c "getValue() == 21" src/Game.cpp)" -le 1 && echo "the 21 check is not copied across the call sites"'
  # RED TODAY: RESULT.md carries no STAND-AT-21: line
  - bash -c 'grep -q "^STAND-AT-21:" RESULT.md && echo "the forced-stand contract is on the record"'
  # FLOOR, NOT THE FEATURE GATE: it counts tests and is green at baseline by design (trap 32)
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 867 at 3441873)"; test "$n" -ge 867'
DONE_WHEN: The `Hand:stand21:` cases went red first and are green; a split hand at 21 cannot be
  hit or doubled and advances the round; a natural still pays 3:2 and a split-made 21 pays 1:1;
  the split-ace rule is untouched; the rule is stated once; suite >= floor. Write the report at
  `.summaries/0.8/RESULT_E0c.md` -- the harness folds it into root RESULT.md before the
  postchecks. Do NOT rewrite root RESULT.md.
COMMIT: fix(E0c): a 21 is finished -- hit and double refused on any hand at 21, split hands included
DRIVER: verify
```


---

OPERATOR DECISION (2026-12-07) -- answered in `.summaries/0.8/DECISIONS_08.md`, applied here.
- **E0c-1: yes to `>= 21` as the gate -- PLUS a NEW CUSTOM RULE:** "In addition, I want to add
  this as a custom rule. Players can enable/disable hitting soft 21s." So the gate is
  rule-driven, not a literal: add a field to `GameRules` (`include/GameRules.hpp:28-41`, the
  struct that already carries `dealerStandsOnSoft17`, `doublesAfterSplitAllowed`,
  `resplitAcesAllowed`, `maxSplitHands`) with ADDITIVE json (the pattern at `:47-56` -- a profile
  saved before this build must load), a row in the rules/settings screen that toggles it (the
  precedent at `src/GameRules.cpp:79`), and the engine gate reads it. The default must keep
  today's shipped behaviour (21 is not hittable) -- state the default in the report.
  Naming note for the label: his words are "hitting soft 21s"; a 21 reached with an ace counted as
  11 is the soft case, and a HARD 21 does not exist, so the rule's label and the gate's predicate
  must agree -- print both.
- **E0c-2: (b)** auto-advance the finished hand, never skip a live hand's input.
- **E0c-3: yes** -- the split-21 closes DOUBLE too; a dealt natural keeps 3:2.
- **E0c-4: yes** -- one status word ("STAND") via `drawStatusLabel`, no modal.

SCOPE CHANGE: the custom-rule toggle (struct field + json + settings row + engine gate + the
Daily's fixed rules, which IGNORE the player's custom rules -- `include/DailyChallenge.hpp:99`,
`include/SessionLifecycle.hpp:78`: say explicitly what the Daily uses) is now IN this item, so
`TIMEOUT` went 3,600 -> 4,200 and `include/GameRules.hpp` (the struct AND its additive json
hooks at `:47-56`) + `src/GameRules.cpp` (the row table at `:40`, the flip at `:82`) joined SCOPE.
The profile stores the whole `GameRules` object, so `include/Serialization.hpp` and
`src/SessionLifecycle.cpp` are NOT in scope and stay closed -- if the new field proves to need
them, STOP and record that rather than opening a 6,468 / 7,596 tok file. If the leg is at the
wall, the gate + tests land first and the settings row is reported as the unfinished half.

OPERATOR DECISION (2026-12-07, ROUND 2) -- **Q18 CONFIRMED**: the "hit on soft 21" custom rule
**defaults OFF** (today's shipped behaviour: 21 is not hittable), and it is **inert in the Daily**,
which runs its own fixed rules and ignores the player's custom rules (`include/DailyChallenge.hpp:99`,
`include/SessionLifecycle.hpp:78`). The json field is additive, so a profile saved before this
build loads with the default. Assert three things: default OFF, the toggle flips the gate, and a
Daily run ignores the toggle.

Daily's fixed rules, which IGNORE the player's custom rules -- `include/DailyChallenge.hpp:99`,
`include/SessionLifecycle.hpp:78`: say explicitly what the Daily uses) is now IN this item, so
`TIMEOUT` went 3,600 -> 4,200 and `include/GameRules.hpp` (the struct AND its additive json
hooks at `:47-56`) + `src/GameRules.cpp` (the row table at `:40`, the flip at `:82`) joined SCOPE.
The profile stores the whole `GameRules` object, so `include/Serialization.hpp` and
`src/SessionLifecycle.cpp` are NOT in scope and stay closed -- if the new field proves to need
them, STOP and record that rather than opening a 6,468 / 7,596 tok file. If the leg is at the
wall, the gate + tests land first and the settings row is reported as the unfinished half.


