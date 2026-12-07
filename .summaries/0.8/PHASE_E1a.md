# PHASE E1a -- all-in: a wager over the bankroll clamps to the stack, and 0 chips means no double, no split (critiques.md:11, :12)

PHASE: E1a. GOAL: make the table behave like a table -- a wager bigger than what the seat owns is
CLAMPED to the stack (all in) instead of silently refused, the seat says "ALL IN" in red by its
bankroll, and a seat with nothing left to commit cannot double or split. DEPENDS_ON: E0c (both
items gate the same two action doors). Exemplar: `.summaries/0.7/PHASE_D0a.md`.

THE GROUND TRUTH (measured at `3441873`): the operator asks for the clamp ("If a player tries to
bet more chips than they have, it should automatically clamp to their bankroll (all in). We should
add the 'all in' text in red by their bankroll") and reports the money bug ("I doubled while all
in, and I won, earning me money on the double down bet that I should not have been able to
place"). Both trace to the escrow shape:
- Refusal, not clamp: `Game::confirmBet()` (`src/Game.cpp`, the block that logs
  `"Not enough bankroll. Available: "`) RETURNS when `currentBet > players[0].getAvailableBankroll()`.
  `Player::placeBet(int amount)` is `return amount <= bankroll;` (`src/Player.cpp:133`) -- a
  predicate, never a clamp.
- The stake is escrowed, not deducted: `Player::getAvailableBankroll()` is
  `bankroll - pendingMainBet - pendingSideBet` (`include/Player.hpp:132`) and `commitMainBet` only
  records the round's total. So a seat that bets its whole stack keeps `bankroll` where it was and
  `getAvailableBankroll()` goes to 0.
- The double's only money gate is `if (!p.placeBet(initialBet))` (`src/Game.cpp:1881-1885`), which
  compares against `bankroll` -- the number the escrow never lowered. A seat at 0 available
  therefore doubles freely, and `Hand::canDouble()` (`src/Hand.cpp:72`) has no money term at all.
  `Game::split()` gates the same way.
Prove it: `grep -n "Available: \" " src/Game.cpp` -> the refusal line;
`grep -rn "AvailableBankroll" src/Game.cpp | grep -c ""` -> every money gate that reads the escrow;
`grep -rn "Bet:allin:" tests/` -> EMPTY.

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
- ONE predicate for "can this seat put chips down": `getAvailableBankroll()` is already that
  predicate (`include/Player.hpp:132`). Every money gate reads it. Do NOT add a second bankroll
  comparison, and do NOT widen `placeBet` into a clamp that mutates the seat -- a predicate that
  changes the value it is testing is how a clamp becomes invisible.
- The clamp is a BETTING action, in the betting path, where the on-screen value is set, so the
  number the player sees IS the number that commits. Never clamp at `confirmBet` alone: a clamp
  there would leave the felt showing a wager the table refused.
- The table minimum stays a floor: a stack below `Constants::MINIMUM_BET` cannot be bet at all --
  that is an open decision, not a licence to accept a sub-minimum wager silently.
- ONE ENGINE, ONE RNG: headless `Game(true)`, `Deck::shuffleWithSeed`, `test_support::IsolatedHome`.
- ASCII into sf::Text ("ALL IN", never a Unicode dash/emoji). Colour is the operator's ask: red.
- Append, never insert: no enum, serialization, save-shape, or public-signature change.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 867` (measured at
  `3441873`, 2026-12-07). The floor is the harness's, NOT a number the coder writes.

```step0
ORDER: 4
ITEM: E1a
TITLE: all-in -- clamp the wager to the stack, name ALL IN in red, and block double/split at 0 available
GOAL: Make an over-stack wager land at the stack (all in) at the point the value is set, surface
  the state on the felt as red "ALL IN" text beside the seat's bankroll, and gate
  `Game::doubleDown()` and `Game::split()` on the seat having the chips to commit (the escrow
  predicate), so a doubled stake can never exceed what the seat owns.
SCOPE:
  - src/Game.cpp
  - src/Player.cpp
  - include/Player.hpp
  - src/GameRenderer.cpp
  - tests/test_all_in_betting.cpp
  - CMakeLists.txt
  - .summaries/0.8/RESULT_E1a.md
DO_NOT_TOUCH:
  - src/BettingHandler.cpp
  - src/RoundDealer.cpp
  - src/HandEvaluator.cpp
  - src/InputHandler.cpp
  - src/HUD.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - RESULT.md
  - any METRICS.jsonl
  - build/
TIMEOUT: 8700  # model leg-p90 x1.25 (70 recorded rounds; was 4800) -- medium round: a clamp in the betting path, two action gates, one felt label, one group
READ_BUDGET: src/Game.cpp BY RANGE ONLY (30,866 tok -- NEVER open whole): lines 2154-2175
  (`confirmBet`'s escrow + refusal), lines 2295-2320 (`placeSideBet`'s availability gate),
  lines 1846-1900 (`doubleDown`'s gates), lines 1915-1955 (`split`'s gates) -- ~7,400 B ~ 1,850 tok.
  include/Player.hpp WHOLE (1,759) -- `getAvailableBankroll`, the escrow fields, `placeBet`.
  src/Player.cpp WHOLE (2,838) -- `placeBet` and the bet strategies. src/GameRenderer.cpp BY RANGE
  ONLY (29,725 tok -- NEVER open whole): lines 690-710 (the seat's name+bankroll label),
  lines 1229-1258 (the end-of-round summary rows) -- ~3,300 B ~ 825 tok. include/Constants.hpp
  BY RANGE: lines 100-260, `MINIMUM_BET`/`MAXIMUM_BET`/`DEALER_STAND`. tests/test_game.cpp WHOLE
  (4,288) -- the headless style. tests/test_support.hpp WHOLE (3,050).
  tests/test_betting_controls_hint.cpp WHOLE (427). CMakeLists.txt BY RANGE: lines 220-285.
  .summaries/0.7/PHASE_D0a.md WHOLE (~2,100) -- the format. Estimated read 15,600 tok.
  NEVER open src/InputHandler.cpp (27,820), tests/test_deal_timing.cpp (17,478),
  include/nlohmann/json.hpp (~230,000), .summaries/0.4/CONTEXT.md, any METRICS.jsonl.
FIRST_RED_TEST: tests/test_all_in_betting.cpp, red first, tagged `Bet:allin:`, all through a
  headless `Game(true)` with a seeded shoe: (a) a seat holding 30 chips that puts 50 down ends the
  commit with the wager AT 30 and the hand live -- not refused, not 50, and the on-screen value is
  the value that committed; (b) the same seat at 0 available cannot DOUBLE: `doubleDown()` returns
  false, the stake does not move, and the log names the reason; (c) the same seat cannot SPLIT
  (`split()` false) and the hand is unchanged; (d) a seat that can afford the double still doubles
  (the gate is the chips, not a blanket ban); (e) the ALL IN state is a named, readable fact of the
  seat (one predicate answers "is this seat all in this round") and the felt label carries the words
  "ALL IN" for exactly that seat; (f) the side-bet gate keeps refusing what the seat cannot cover.
  Quote the (b) red transcript -- the stake before and after -- in the report.
MILESTONES:
  - 1. The `Bet:allin:` cases are RED before the fix and GREEN after, with the red transcript in
    the report.
  - 2. `grep -c "getAvailableBankroll" src/Game.cpp` GROWS (the double and split gates join the
    escrow predicate) and no new raw `bankroll` comparison appears
    (`git diff -- src include | grep -E "^\\+.*getBankroll\\(\\)"` is empty).
  - 3. The clamp happens where the wager VALUE is set, so `confirmBet`'s refusal is unreachable for
    a human wager -- prove it with a case that commits an over-stack wager and shows the stored
    value equal to the stack.
  - 4. POSTCHECK 1 greps include/Player.hpp for the all-in predicate name: do not write that token
    in a comment in that header.
  - 5. "ALL IN" is drawn ONLY for a seat the predicate calls all-in, and the seat's bankroll text
    is untouched otherwise (`git diff -- src/GameRenderer.cpp` shows the label block, nothing else).
OPEN_DECISIONS: Record in .summaries/0.8/RESULT_E1a.md (a) what "all in" IS: `available == 0`
  (the whole stack is on the table) vs `bankroll == 0` (the operator's words) -- the escrow shape
  makes these different numbers, and the gate must name one; (b) a stack below the table minimum:
  clamp to the stack and accept, or refuse and say so; (c) does a clamped wager skip the
  table-minimum rule for that hand (a 15-chip stack at a 25 minimum), and what the felt says;
  (d) does the ALL IN label stay for the whole round, and does the human seat's NPC counterpart get
  it too. Do not decide silently.
POSTCHECK:
  # RED TODAY: no all-in predicate exists in Player (the escrow is read, the state is never named)
  - bash -c 'grep -qE "isAllIn|allInThisRound" include/Player.hpp && echo "the all-in state is one named predicate"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Bet:allin:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the all-in cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Bet:allin:" tests/test_all_in_betting.cpp && echo "the cases are tagged and named"'
  # RED TODAY: the felt never says ALL IN
  - bash -c 'grep -q "ALL IN" src/GameRenderer.cpp && echo "the felt names the all-in seat"'
  # RED TODAY: RESULT.md carries no ALL-IN-RULE: line
  - bash -c 'grep -q "^ALL-IN-RULE:" RESULT.md && echo "the clamp and gate contract is on the record"'
  # FLOOR, NOT THE FEATURE GATE: it counts tests and is green at baseline by design (trap 32)
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 867 at 3441873)"; test "$n" -ge 867'
DONE_WHEN: The `Bet:allin:` cases went red first and are green; an over-stack wager lands at the
  stack and commits; a seat with 0 available cannot double or split, and can when it has the chips;
  the felt says "ALL IN" in red for that seat; one predicate answers the question everywhere;
  suite >= floor. Write the report at `.summaries/0.8/RESULT_E1a.md` -- the harness folds it into
  root RESULT.md before the postchecks. Do NOT rewrite root RESULT.md.
COMMIT: fix(E1a): all-in -- the wager clamps to the stack, the seat says ALL IN, and 0 chips blocks double/split
DRIVER: verify
```


---

OPERATOR DECISION (2026-12-07) -- answered in `.summaries/0.8/DECISIONS_08.md`, applied here.
- **E1a-1: yes** -- all-in = the clamp fired; the label lives while that is true.
- **E1a-2: yes** -- clamp and PLACE the wager, and show the new number.
- **E1a-3: REPLACED -- and this is the one answer that changes the item's shape.** He rejected
  the below-minimum all-in: "the player doesn't have enough money to bet. Display a message 'You
  Lose. Restart?'... returns them to the main menu, and resets their bankroll to the default
  value. This stat should be tracked 'numRestarts'." That is its own item, **`PHASE_E1c.md`
  (night C)**. E1a therefore: clamps a wager ABOVE the stack to the stack (critiques:11), and at a
  stack BELOW the minimum it routes to E1c's bust state -- E1a must NOT implement a
  below-minimum clamp, and must NOT strand the seat silently.
- **E1a-4: yes, and also on the HUD panel for the player** -- every all-in seat (NPCs included)
  from the first frame of the round to its end, PLUS the player's own HUD panel.
- **E1a-5: he could still double at 0 chips -- "I was able to double during my testing.
  Investigate further."** E1a's job is to name the mechanism with a measurement, using what is
  measured in the tree: `Hand::canDouble()` (`src/Hand.cpp:72`) is
  `cards.size() == 2 && !doubledDown` -- NO bankroll term; the money gate is
  `p.placeBet(initialBet)` INSIDE `Game::doubleDown()` (`src/Game.cpp:1881-1885`, which logs
  "double down but cannot afford the bet" and returns false); and the NPC caller then does
  `if (!doubleDown()) hit();` (`:2483-2485`). So a "successful" double at 0 chips is either a path
  that bypasses `placeBet`, a seat whose chips were ON the table (so `availableToBet()` !=
  `getBankroll()`), a SPLIT hand's stake, or the UI showing DOUBLE as available when the engine
  refused. Reproduce it, name which, and gate it in the ENGINE (the action unavailable, not
  merely refused) with the UI saying why.
SCOPE CHANGE: the bust branch belongs to E1c; the ALL IN label has a second home (the HUD panel);
E1a-5 is an investigation with a named-mechanism rubric, not a one-line gate.

