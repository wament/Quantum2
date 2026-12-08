# PHASE E0a -- the dealer stands on every soft total >= 17; the H17 rule over-hits (critiques.md:14)

PHASE: E0a. GOAL: make the dealer's stand decision say what the rule says -- hit soft 17 only,
never soft 18/19/20/21, under BOTH rule settings -- by moving the ladder out of `Game::dealerTurn()`
into one pure, testable predicate. DEPENDS_ON: none. Exemplar: `.summaries/0.7/PHASE_D0a.md`
(new-pure-header shape), `.summaries/0.6/PHASE_C1b.md` (investigate-then-name shape).

THE GROUND TRUTH (measured at `3441873`): the operator ran "dealer shows 2, hole 8 -> 10, draws
Ace -> 21, keeps drawing -> 24" and "dealer shows 9 with an Ace under it -> soft 20, takes a
hit". The ladder is `src/Game.cpp:2763-2770`: `bool standsAt17 = (dealer.getValue() >=
Constants::DEALER_STAND);` then `if (!standsAt17) shouldHit = true; else if (dealer.isSoft())
shouldHit = !gameRules_.dealerStandsOnSoft17; else shouldHit = false;`. `Hand::isSoft()`
(`src/Hand.cpp:40-57`) is true for ANY total with an ace still counted as 11 -- soft 18, 19, 20
and 21 included. So the `else if` applies the **soft-17** rule to **every** soft total >= 17, and
the app default is H17 (`include/GameRules.hpp:31` `dealerStandsOnSoft17 = false`). Under the
default the dealer draws on a soft 21 and busts itself. Prove it before writing:
`grep -n "else if (dealer.isSoft())" src/Game.cpp` -> one hit; `grep -rn "Dealer:soft:" tests/` -> EMPTY.

HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Read discipline (measured 2026-12-07 from 70 recorded rounds): the strongest single
  driver of a long round is how many files the round keeps opening -- files_opened
  correlates +0.80 with the round-time residual (median 146 opens per round, p90 260;
  coder input median 7.0M tokens, p90 13.4M). Cap yourself near 120 opens, then WRITE:
  reading is not progress, and the round that reads 260 files is the round that times out.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" -E "Bench|Slow" 2>&1 | tail -4 |
  grep -q "100% tests passed"`. Never count tests as the gate.
- Point-in-time claims: `git cat-file -e <sha>:<path>`, never `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: the predicate lands in a NEW header; `Game::dealerTurn()`'s signature,
  `RoundState`, `AppMode`, `MenuOption` and every save/serialization shape keep their bytes.
  `include/Game.hpp` is NOT touched: the predicate takes values, not a `Game&`.
- ONE ENGINE, ONE RNG: headless `Game(true)`, `Deck::shuffleWithSeed`, `test_support::IsolatedHome`.
- The fix is the LADDER, not the data: `Hand::getValue()`/`isSoft()` are correct as measured (they
  stay byte-identical) and the tests that pin them stay green and unedited.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 867` (measured
  by the harness at `3441873`, 2026-12-07). The floor is the harness's, NOT a number the coder writes.

```step0
ORDER: 1
ITEM: E0a
TITLE: dealer stand rule -- hit ONLY soft 17, never soft 18/19/20/21, under both rule settings
GOAL: Replace the in-place ladder in `Game::dealerTurn()` with one pure predicate
  `dealer::shouldHit(int total, bool isSoft, bool standsOnSoft17)` in a new header, so the answer
  is a function of the rule and the total and is assertable with NO window. `Game::dealerTurn()`
  calls it with the same three inputs it already reads. Every HARD total's answer is byte-for-byte
  what it is today. Publish the contract in the report so E0b (NPC soft play) reads one truth.
SCOPE:
  - include/DealerPolicy.hpp
  - src/Game.cpp
  - tests/test_dealer_soft_total.cpp
  - CMakeLists.txt
  - .summaries/0.8/RESULT_E0a.md
DO_NOT_TOUCH:
  - include/Game.hpp
  - src/Hand.cpp
  - include/Hand.hpp
  - src/RoundDealer.cpp
  - src/RoundEngine.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - RESULT.md
  - any METRICS.jsonl
  - build/
TIMEOUT: 6300  # model leg-p90 x1.25 (70 recorded rounds; was 4200) -- medium round: pure predicate + a new test group + one call-site swap
READ_BUDGET: src/Game.cpp BY RANGE ONLY (30,866 tok -- NEVER open whole): lines 2740-2830
  (~2,700 B ~ 675 tok), `dealerTurn` end to end. src/Hand.cpp WHOLE (752 tok) -- getValue/isSoft
  as they must stay. include/Hand.hpp WHOLE (670). include/GameRules.hpp WHOLE (1,361) -- the rule
  flag and its serialization. include/Constants.hpp BY RANGE (4,181): lines 205-220,
  `DEALER_STAND = 17` at :213. tests/test_game.cpp WHOLE (4,288) -- the headless-Game style to
  copy. tests/test_support.hpp WHOLE (3,050) -- `IsolatedHome`, `seed_deck`. tests/test_hand.cpp
  WHOLE (661) -- the pinned value cases. CMakeLists.txt BY RANGE: lines 220-285, the explicit test
  source list. .summaries/0.7/PHASE_D0a.md WHOLE (~2,100) -- the manifest/report format.
  Estimated read 13,400 tok. NEVER open src/GameRenderer.cpp (29,725), src/InputHandler.cpp
  (27,820), include/Game.hpp (18,845), include/nlohmann/json.hpp (~230,000),
  .summaries/0.4/CONTEXT.md, any METRICS.jsonl.
FIRST_RED_TEST: tests/test_dealer_soft_total.cpp, red first, tagged `Dealer:soft:`. Assert from
  the pure predicate AND from a headless Game: (a) soft 20 STANDS under H17 -- the operator's
  9+Ace hand; (b) soft 21 NEVER draws under H17 -- the operator's 2+8+Ace hand, and it must never
  reach 24; (c) soft 17 DRAWS under H17 and STANDS under S17; (d) soft 18 and 19 stand under BOTH
  settings; (e) every HARD total's answer is UNCHANGED from today's ladder (16 draws, 17-21 stand,
  a bust is never asked); (f) through `Game(true)` with a seeded shoe, a dealer sitting on soft 20
  takes no card. Print the (b) transcript -- the total the dealer ended on -- into the report.
MILESTONES:
  - 1. The `Dealer:soft:` cases are RED before the fix (the group matches zero tests today) and
    GREEN after, with the red transcript quoted in the report.
  - 2. `include/DealerPolicy.hpp` declares `shouldHit`; `Game::dealerTurn()` is the ONLY call site
    changed, and the three inputs it passes are the three it already read.
  - 3. The hard-total answers are identical to the pre-fix ladder, shown as a table in the report
    (16/17/18/19/20/21 x H17/S17) computed from the OLD ladder and the NEW predicate.
  - 4. POSTCHECK 1 greps include/DealerPolicy.hpp for `shouldHit`: do not write that token in a
    comment there.
  - 5. `git diff -- src/Hand.cpp include/Hand.hpp tests/test_hand.cpp` is EMPTY.
OPEN_DECISIONS: Record in .summaries/0.8/RESULT_E0a.md (a) whether a soft total ABOVE 17 has any
  case at all under S17 (it cannot draw under either setting -- state that in one line); (b)
  whether the predicate names soft 17 explicitly (`total == 17 && isSoft`) or by a range
  (`total <= 17`), because a range that reaches 16 changes a HARD answer. The operator's report
  (critiques.md:14) demands "the dealer should stay" on soft 20; do not extend that into a
  soft-17 policy change, which is a rules feature, not this bug. Do not decide silently.
POSTCHECK:
  # RED TODAY: no DealerPolicy header exists, and the stand decision is inline in dealerTurn
  - bash -c 'test -f include/DealerPolicy.hpp && grep -q "shouldHit" include/DealerPolicy.hpp && echo "the stand decision is a named pure predicate"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Dealer:soft:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the soft-total stand cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Dealer:soft:" tests/test_dealer_soft_total.cpp && echo "the cases are tagged and named"'
  # RED TODAY: dealerTurn reads the ladder, not the predicate
  - bash -c 'grep -q "dealer::shouldHit" src/Game.cpp && echo "dealerTurn calls the predicate"'
  # RED TODAY: RESULT.md carries no DEALER-SOFT-RULE: line
  - bash -c 'grep -q "^DEALER-SOFT-RULE:" RESULT.md && echo "the stand contract is on the record"'
  # FLOOR, NOT THE FEATURE GATE: it counts tests and is green at baseline by design (trap 32)
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 867 at 3441873)"; test "$n" -ge 867'
DONE_WHEN: The `Dealer:soft:` cases went red first and are green; soft 18/19/20/21 stand under
  BOTH rule settings; soft 17 is the only soft total that can draw, and only under H17; every hard
  answer is unchanged; `Hand` is untouched; suite >= floor. Write the report at
  `.summaries/0.8/RESULT_E0a.md` -- the harness folds it into root RESULT.md after the leg and
  BEFORE the postchecks, so every POSTCHECK grepping root RESULT.md sees it. Do NOT rewrite root
  RESULT.md: it is one shared file.
COMMIT: fix(E0a): the dealer hits ONLY soft 17 -- the stand decision is one pure predicate
DRIVER: verify
```


---

OPERATOR DECISION (2026-12-07) -- answered in `.summaries/0.8/DECISIONS_08.md`, applied here.
- **E0a-1: (a)** fix ONLY the over-hit, no soft-17 policy change. The operator supplied the
  LANGUAGE to use, and it goes in the rules panel: **H17 = "dealer Hits on soft 17"**, **S17 =
  "dealer stands on ANY 17"**. The panel's strings live at `src/GameRules.cpp:38`
  (`"Dealer stands on soft 17"` / `"Dealer hits soft 17 (H17)"`), toggled at `:79` -- restate them
  in the operator's words as part of this item, ASCII only.
- **E0a-2: equality on the soft side, with his predicate VERBATIM:**
  `if (total == 17 && isSoft || total < 17) hit();` -- hit ONLY (soft 17) or (total < 17); a HARD
  17 NEVER hits. Implement exactly that shape and quote it in the report; no range reaching 16.
- **E0a-3: yes** -- the report states in one line that a soft total ABOVE 17 can never draw under
  either setting, and a case asserts it (soft 18/19/20/21 stand under BOTH H17 and S17).
SCOPE CHANGE: the rules-panel wording step is now part of the rubric. If a suite test pins a
  panel string that contradicts the operator's definitions, say so in the report and pin the NEW
  words -- do not silently keep a string he has re-defined.

