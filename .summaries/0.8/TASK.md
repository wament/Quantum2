# TASK: E0b — `BasicStrategy::actionWhenUnavailable`: a refused D/P/R plays the book's answer for the hand as it stands (soft 18 STANDS), never a blind `hit()`

## Files in scope
- `include/BasicStrategy.hpp` — ONE new declaration of `actionWhenUnavailable` (existing signatures keep their bytes)
- `src/BasicStrategy.cpp` — the definition, appended as a new function; the book tables `HARD`/`SOFT`/`PAIRS`/`SURRENDER` are byte-frozen (additive diff only)
- `src/Game.cpp` — `Game::npcTakeTurn()` ONLY: the max-split branch body + the `D`/`P`/`R` fall-throughs (and their two comments)
- `tests/test_npc_soft_fallthrough.cpp` — NEW, the `Npc:soft:` group
- `CMakeLists.txt` — register the new TU in the explicit `Blackjack2Tests` source list
- `.summaries/0.8/RESULT_E0b.md` — NEW, this round's report (write THERE; never root `RESULT.md`)

All six are written by this round; `scope_complete` FAILS a declared literal file that is never changed, so do not leave any of them untouched.

## Read first
- `.summaries/0.8/PHASE_E0b.md` lines 1-172 — this item's manifest: ground truth, HARD_RULES, FIRST_RED_TEST, MILESTONES, OPERATOR DECISIONS E0b-1..4, POSTCHECK, DONE_WHEN
- `include/BasicStrategy.hpp` lines 1-62 (whole, 3.5 KB) — the published surface; where the one declaration goes; `getRecommendedAction`'s plain + rules-aware overloads
- `src/BasicStrategy.cpp` lines 1-271 (whole, 10 KB) — `HARD` (:9-33), `SOFT` (:35-55; `A7` = soft 18 is `{'D','D','D','D','D','S','S','H','H','H'}`, `A8` = soft 19 doubles only vs 6), `PAIRS` (:58-82), `SURRENDER` (:84-89), and `getRecommendedAction`'s soft/pair/surrender/hard blocks with the `'Y'→'H'`, `'M'→'S'|'P'`, `'N'` conventions. Note the **plain overload delegates with `GameRules{}` → surrender Late ON**, which is what the existing max-split branch at `src/Game.cpp:2474` already uses
- `src/Game.cpp` lines 2440-2505 — `npcTakeTurn()` end to end: the advice line `:2465` (tournament layer over basic strategy), the max-split branch `:2467-2475` (the answer the `P` fallback must equal, byte for byte), the switch `:2477-2500` with the three blind `hit()` fall-throughs and the two comments that must die
- `src/Game.cpp` lines 1847-1995 — `doubleDown()`, `split()`, `surrender()`: exactly WHY a play is refused (finished / split-ace / DAS off / `canDouble()` = 2 cards / `gameRules_.maxSplitHands` cap / `canSplit()` / re-split-tens / bankroll). The fallback must never re-attempt a play these refused
- `src/Game.cpp` lines 2100-2120 — `giveBasicStrategyAdvice()`: the input shape the call site already has (`isPair` is `size()==2`)
- `src/Game.cpp` lines 1630-1660 — `syncBookAdvisor()`: the Book hint is `std::string(1, giveBasicStrategyAdvice(...))` — CHECKED, not changed (E0b-4)
- `src/Game.cpp` lines 1-20 — the include block: `BasicStrategy.hpp` is already included; add no include
- `src/RoundEngine.cpp` lines 155-195 (READ-ONLY, DO_NOT_TOUCH) — how a seat is driven: `activePlayerIndex > 0 || GameTiming::isAutoPlaying(gameSpeed)` → `npcActionTimer` countdown → `game.npcTakeTurn()`, ONE action per tick, active seat runs to the end before the next seat draws. This is the shape your test drives
- `src/Tournament.cpp` lines 45-70 (READ-ONLY, DO_NOT_TOUCH) — `aiAdvice`: "split tens" and "double any hard 8" answer BEFORE the book; E0b-3 is satisfied at the shared fall-through sites, not by editing this file
- `src/DrillScorer.cpp` lines 260-300 (READ-ONLY, DO_NOT_TOUCH) — the drill's seat model copies `npcTakeTurn`'s OLD degrade-to-hit. Record the asymmetry in the report; its *grading* uses `getRecommendedAction` only, so the drill's verdicts do not move
- `include/Game.hpp` lines 160-270 (READ-ONLY) — the accessors your test needs: `setDeck`, `startTestRound(seats)`, `testHand(p,h)`, `testPlayer(i)`, `testDealer()`, `roundStateForTest()`, `setGameSpeedForTest` (`:266`), `setGameRulesForTest`, `hudStateForTest()`
- `include/Hand.hpp` lines 10-70 (READ-ONLY) — `isSoft()`, `isSplitAce()`, `canSplit()`, `canDouble()`, `size()`, `isDoubledDown()`
- `include/GameRules.hpp` lines 28-45 (READ-ONLY, do not widen) — `maxSplitHands`, `doublesAfterSplitAllowed`, `surrenderType`/`surrenderEnabled()`
- `include/Constants.hpp` lines 205-220 (READ-ONLY) — `MAX_SPLIT_HANDS = 4`, `MAX_SPLIT_HANDS_UNLIMITED = -1` (the branch at `:2469` uses the CONSTANT, not `gameRules_`)
- `tests/test_support.hpp` lines 60-200 — `make_card`, `seed_deck`, `start_round(game, {…}, seats)`, `tickFrame`, `settleRound`, and `IsolatedHome`
- `tests/test_dealer_soft_total.cpp` lines 1-135 — E0a's shipped shape for this exact family: defect-stating header comment, pure-value cases + `Game(true)` cases, filler cards drawn ONLY if the play is wrong
- `tests/test_analytics.cpp` lines 318-368 — a 2-seat NPC round and the assertions that can move if NPC play changes (regression watch)
- `tests/test_max_split_hand_rules.cpp` lines 118-164 — the proven split-cap fixture (`rules.maxSplitHands = 2` + `game.split()` + `testPlayer(0).hands.size()`)
- `tests/test_tournament_mode.cpp` lines 90-122 — the tournament aggression cases that must stay green
- `tests/test_game.cpp` lines 165-195 — shipped `getRecommendedAction` value cases: proof the two-card answers do not move
- `CMakeLists.txt` lines 340-395 — the tail of the explicit source list (last entry `tests/test_dealer_soft_total.cpp` at `:354`, closing `)` `:355`, `catch_discover_tests(Blackjack2Tests)` `:391`)
- `.summaries/0.8/RESULT_E0a.md` lines 1-25 — the report shape: contract line at column 0 on line 1, then the changed-file table
- Budget: ~76 KB (~19,000 tok) of ranged reading, ~120 file opens MAX, then WRITE. NEVER open `src/GameRenderer.cpp`, `src/InputHandler.cpp`, `tests/test_practice_drill.cpp`, `tests/test_tournament_mode.cpp` (82 KB) outside the cited range, `include/nlohmann/json.hpp`, `.summaries/0.4/CONTEXT.md`, any `METRICS.jsonl`. `src/Game.cpp` is 30.8k tok WHOLE — BY RANGE ONLY.
- Context on the last attempt (already verified, do not re-derive): the halted leg at `/home/william-ament/.cache/hetero_phase/halted/E0b-20261208-113532` shipped ONLY the header declaration + a `return 'H';` stub in `src/BasicStrategy.cpp`, touched `openscad_mcp.log`, and wrote no test, no CMakeLists entry, no `src/Game.cpp` change, no report → `scope_respected`, `scope_complete`, `read_budget` all FAIL. The tree here does NOT contain that patch (`grep -n actionWhenUnavailable include/BasicStrategy.hpp src/BasicStrategy.cpp` → empty); do not `git apply` it — write your own stub.

## Do exactly
1. **Write the failing test FIRST and confirm it is red.** Create `tests/test_npc_soft_fallthrough.cpp`; register it in `CMakeLists.txt` (insert after `tests/test_dealer_soft_total.cpp` at `:354`, before the closing `)`); and add to `include/BasicStrategy.hpp` exactly ONE declaration, the token on the declaration line ONLY — never in a comment there (POSTCHECK 1 greps that header):
   `char actionWhenUnavailable(char wanted, int playerValue, bool hasAce, int dealerUpValue);`
   In `src/BasicStrategy.cpp` add a stub whose body is today's behaviour verbatim so the TU compiles and the red transcript is literally "the NPC hits the soft 18": `{ return 'H'; }` (params unnamed to dodge `-Wunused`). Every case name begins with `Npc:soft:`.
   **The named first-red case is `Npc:soft: an NPC on its third card with soft 18 vs 3 stands (operator's tournament hand)`.** ONE seat driven by AutoPlay (so `npcTakeTurn` runs for seat 0 — `RoundEngine.cpp:167`): `test_support::IsolatedHome guard{"npc_soft_18"};` → `Game game(true);` → shoe `{A♠, 3♥, 5♦, 4♣, 2♠, 10♣, 10♠, 10♦, 10♣}` in deal order `p0c1, dealerUp, p0c2, dealerHole, p0c3, …` → `test_support::start_round(game, shoe);` → `game.setGameSpeedForTest(GameSpeed::AutoPlay);` → `test_support::settleRound(game);`. Deal: p0 `A,5` = soft 16 vs 3 → the book says HIT → draws `2♠` = **soft 18 on three cards, double illegal**; today the advice `D` is refused and the seat blind-hits `10♣`. Assert `testHand(0,0).size() == 3`, `getValue() == 18`, `isSoft()`, `!isDoubledDown()`, and `testDealer().size() == 2` (the `10♣` filler must go undrawn). **Quote this red transcript in the report with the card count before and after the turn.**
   Same file, per the manifest: **(b)** shoe `{A♠, 3♥, 7♦, 4♣, 10♠, …}` — `A,7` soft 18 vs 3 on TWO cards → the double IS taken: `isDoubledDown()`, `size() == 3` (label it a guard: green at baseline, the book play is unchanged). **(c)(d)(e) pure value cases** over every doubled cell: `actionWhenUnavailable('D',18,true,d) == 'S'` for d in 2..6; `('D',19,true,6) == 'S'`; `('D',13,true,4)/('D',14,true,5)/('D',15,true,4)/('D',16,true,5)/('D',17,true,3)/('D',17,true,5) == 'H'`; `('D',9,false,5)/('D',10,false,5)/('D',11,false,6) == 'H'` — proof the fallback is not a blanket stand. **(f) the pair**: `actionWhenUnavailable('P',16,false,7) == 'H'` (the hard-16 answer for 8s vs 7 — the book's own hit, not a refusal artifact) and, for d in 2..11, `actionWhenUnavailable('P',v,soft,d) == getRecommendedAction(v,d,soft,false,0)` for v in {12,14,16,18,20} plus the softs — byte-equality with what the max-split branch computes today (under default rules that equality yields `'R'` for 15/16 in the surrender columns; assert the equality, not a literal letter, there). Engine case: pair of 9s vs dealer 5, 1 seat, shoe `{9♠, 5♥, 9♦, 4♣, 10♠, 10♣, …}`, `GameRules r; r.maxSplitHands = 1; game.setGameRulesForTest(r);` after the deal → `split()` refuses → the seat **stands on 18**: `hands.size() == 1`, `testHand(0,0).size() == 2`, `getValue() == 18`. Today it blind-hits the `10♠` and busts — that pair is the red half of (f).
   **Guards, labelled as guards (green at baseline, NOT the first red):** the operator's E0b-3 negatives in regular play — a pair of 10s vs 6 stands with `hands.size() == 1`, and `5,3` (hard 8) vs 6 hits with `!isDoubledDown()`; and the book-parity guard `getRecommendedAction(18,3,true,false,0) == 'D'` next to `actionWhenUnavailable('D',18,true,3) == 'S'` — pinning that the book letter (and therefore the Book hint, which prints it) did not move.
   Build and run: `cmake --build build -j4 && ctest --test-dir build -R "Npc:soft:" -E "Bench|Slow" --output-on-failure` (if the group matches ZERO tests, re-configure once: `cmake -B build -S .` — `catch_discover_tests` at `CMakeLists.txt:391` must see the new TU; if `build/` is absent, that same command creates it). It **must NOT** print "100% tests passed".
2. **Write the fallback** in `src/BasicStrategy.cpp`, replacing the stub body, adding NOTHING to the tables:
   ```cpp
   char actionWhenUnavailable(char wanted, int playerValue, bool hasAce, int dealerUpValue)
   {
       if (wanted != 'D' && wanted != 'P' && wanted != 'R')
           return wanted;                       // nothing fell through: keep the play
       const char answer = getRecommendedAction(playerValue, dealerUpValue, hasAce, false, 0);
       if (answer == wanted)                    // the answer offers the play that is gone
           return (hasAce && playerValue >= 18) ? 'S' : 'H';
       return answer;
   }
   ```
   Why this shape: ONE book ask for the hand **as it now stands** (its total, never a pair) — the operator's "encode the proper behavior rather than calling twice" (E0b-1). The plain overload is deliberate: it is byte-identical to the max-split branch's existing ask (`src/Game.cpp:2474`), so `actionWhenUnavailable('P', v, s, d) ≡ getRecommendedAction(v, d, s, false, 0)` for every input, including the `'R'` it yields for 15/16 under default Late surrender. `isPair=false` also means the function can never return `'P'`. Because the tables answer `'D'` for soft 18 vs 2-6 and soft 19 vs 6, the `'D'`-is-gone resolution is **STAND at soft 18/19, HIT at soft 13-17 and at every hard total** — the published no-double chart, and the operator's rule verbatim.
3. **Rewire `npcTakeTurn()` — the only `src/Game.cpp` change.** Keep `:2465` and the branch condition at `:2469` verbatim; replace the branch body with one call reusing its values: `action = BasicStrategy::actionWhenUnavailable('P', hand.getValue(), hand.isSoft(), dealer.getDealerUpCard().getBlackjackValue());`. Define ONE lambda immediately above the `switch` (it lives inside `npcTakeTurn`, so **no `include/Game.hpp` edit** — `[&]` captures `this`, so the member calls compile):
   ```cpp
   auto playAfterRefusal = [&](char refused)
   {
       for (int pass = 0; pass < 3; ++pass)   // each pass clears exactly one refused letter
       {
           const char legal = BasicStrategy::actionWhenUnavailable(
               refused, hand.getValue(), hand.isSoft(), dealer.getDealerUpCard().getBlackjackValue());
           switch (legal)
           {
           case 'D': if (doubleDown()) return; refused = 'D'; continue;
           case 'R': if (surrender())  return; refused = 'R'; continue;
           case 'S': stand(); return;
           default:  hit();   return;         // 'H' is the book's own hit for this total
           }
       }
       stand();                               // every play refused: the safest legal action
   };
   ```
   Then `case 'D': if (!doubleDown()) playAfterRefusal('D'); break;`, `case 'P': if (!split()) playAfterRefusal('P'); break;`, `case 'R': if (!surrender()) playAfterRefusal('R'); break;`. `case 'H'` and `case 'S'` keep their bytes. **Delete both comments `// Can't double, hit instead` and `// Can't split, hit instead`** (POSTCHECK 4 greps for the first; write no variant of either string anywhere in `src/Game.cpp`). Rewrite the two comment sentences at `:2467-2468` to describe the rule, and do NOT put the token `actionWhenUnavailable` in any `src/Game.cpp` comment.
4. **Prove the book is untouched (milestone 2):** `git diff -U0 -- src/BasicStrategy.cpp` shows ONLY added lines (zero removed from `HARD`/`SOFT`/`PAIRS`/`SURRENDER`). `git diff --stat -- src/Tournament.cpp src/DrillScorer.cpp src/RoundEngine.cpp src/HUD.cpp tests/test_strategy_trainer.cpp tests/test_practice_drill.cpp tests/test_drill_scorer.cpp` prints nothing.
5. **Prove every new check non-vacuous:** break the fallback once (`return 'H';` unconditionally), watch `Npc:soft:` case (a) go red, restore, watch it go green. Record both transcripts.
6. **Re-run the full suite:** `cmake --build build -j4 && ctest --test-dir build --output-on-failure`, then `ctest --test-dir build -N | grep -c "Test *#"` (baseline 876; floor 867 — the floor is the harness's, never a number you write). The count must RISE. Any red outside your group: name it file-by-file with before/after card counts; only a change explainable as "an NPC now stands on a soft 18/19 it used to blind-hit" is in scope — and it is NOT: no test file outside your own is writable, so if a seeded fixture flips, STOP and record it in the report, do not tune it away.
7. **Write `.summaries/0.8/RESULT_E0b.md`.** Its **first content line, at column 0**, is exactly `NPC-SOFT-FALLTHROUGH: ` + the contract in one line (a refused `D`/`P`/`R` plays the book's answer for the hand as it stands: soft 18/19 STAND, soft 13-17 and every hard total HIT, an un-splittable pair plays its total — never a blind hit). The harness folds the fragment into root `RESULT.md` before the postchecks; the `^NPC-SOFT-FALLTHROUGH:` grep needs column 0 on the fragment's first line (E0a's report is the working shape). Then carry: the changed-file table (`file:line` + what, naming functions not bare lines); the fallback table (soft 13-19 + hard 9/10/11 + 8s-vs-7 + 8s-vs-10 + 9s-vs-5); the **(a) red transcript** with the card count before/after the turn; the non-vacuity break; the suite count before/after; and the three open decisions **answered, not decided silently** — **E0b-1**: (a) encoded once, quote the shape; **E0b-2**: a split that cannot be re-split plays its **total** (byte-equal to the max-split branch's existing answer, `'R'` included under default Late surrender), and the shake+sound is FEEDBACK work owned by `PHASE_E0d.md` — **this round ships NO shake and NO sound**; **E0b-3**: `Tournament::aiAdvice` is untouched and the fall-through sites are shared, so "split tens"/"double any hard 8" fall back through the same rule (a tournament hard 8 whose double is refused answers `HARD[8]` = HIT, no scoreboard surprise), and the regular-play negatives ship as guard cases; **E0b-4 recorded as DEFERRED**: `src/Game.cpp:1648` still prints the raw book letter, so a 3-card soft 18 vs 3 shows `D` — the operator asked for an availability-aware hint, which needs the HUD surface (`src/HUD.cpp` is DO_NOT_TOUCH here) and a reason string, so name it as its own item and state what the parity guard pins today. Also state: the **drill asymmetry** (`src/DrillScorer.cpp:271-282` copies the OLD degrade-to-hit for its seat simulation; grading uses `getRecommendedAction` only, so the drill's correctness verdict is unmoved), the **affordable-bet edge** (`doubleDown()` sets `setDoubledDown(true)` before the `placeBet` failure it returns false on, so an unaffordable double now STANDS where it used to blind-hit), and the **repair of the prior attempt** (stub-only diff, `openscad_mcp.log` touched, no test/TU/Game.cpp/report → the three acceptance FAILs).
8. Leave the tree containing ONLY the six scope files plus the harness's own pre-dirty files (`.summaries/0.8/LEDGER.md`, `METRICS.jsonl`, `PHASE_LEDGER.md`, `TASK.md`, `openscad_mcp.log`). Commit message: `fix(E0b): a failed double plays the book's fallback -- soft 18 stands, never a blind hit`.

## Acceptance
- The `Npc:soft:` cases went **red first** (transcript quoted) and are **green**, run as a group: `ctest --test-dir build -R "Npc:soft:" -E "Bench|Slow"` prints `100% tests passed`.
- `grep -q "actionWhenUnavailable" include/BasicStrategy.hpp` — the fallback play is a named pure function.
- `grep -q "Npc:soft:" tests/test_npc_soft_fallthrough.cpp` — the cases are tagged and named.
- `! grep -q "Can.t double, hit instead" src/Game.cpp` — the blind hit is gone from `npcTakeTurn`.
- `grep -q "^NPC-SOFT-FALLTHROUGH:" RESULT.md` (via the harness's fold-in of `.summaries/0.8/RESULT_E0b.md`) — the fallback contract is on the record.
- An NPC with a **3-card soft 18 vs 2-6 STANDS** and draws nothing; a **2-card** soft 18 vs 2-6 still doubles; soft 13-17 and hard 9/10/11 with the double gone HIT; a pair it cannot split plays its **total** (9s vs 5 → stands on 18), byte-equal to the old max-split branch's answer.
- `SOFT`, `HARD`, `PAIRS`, `SURRENDER` byte-identical (`git diff -U0 -- src/BasicStrategy.cpp` shows only additions); the Basic Strategy drill and trainer tests green AND unedited; `src/Tournament.cpp`/`src/RoundEngine.cpp`/`src/HUD.cpp`/`src/DrillScorer.cpp` show 0 bytes of diff.
- Full suite green at `-j4`, count at or above the 876 you started from (floor 867). Report file written at `.summaries/0.8/RESULT_E0b.md`, contract line at column 0.

## Guardrails
- **One item.** No Part A/Part B work, no "while I'm here". Nothing is written outside the six scope files.
- **DO NOT EDIT THE BOOK.** `HARD`, `SOFT`, `PAIRS` (`src/BasicStrategy.cpp:9-82`) and `SURRENDER` keep every byte; the new logic is the FALLBACK, a new pure function — not a value moved inside a table. The drill grades against the same book, so no two-card answer may move.
- `giveBasicStrategyAdvice`'s and `Tournament::aiAdvice`'s signatures keep their bytes; the human hint (`hudState.basicStrategyHint`) is checked, not changed.
- Gates RUN their cases; never count tests as the feature gate. The suite floor is the harness's number.
- Headless only: `Game(true)`, `test_support::start_round`/`seed_deck` (a seeded shoe, no new RNG), `test_support::IsolatedHome` around every `Game` case, no display, no audio, no filesystem outside the temp `$HOME`, and **no new per-test HOME guard**.
- A test TU that is not registered in `CMakeLists.txt` is not built — register it.
- ASCII only in every string literal; append, never insert, in every enum; no new enum value is needed here.
- A POSTCHECK greps a file for a token → do not write that token in a comment in that file (`actionWhenUnavailable` in the header, `Npc:soft:` in the test, the `Can't double` string in `src/Game.cpp`).
- Read discipline: ~120 file opens, ≤25,000 tok of ranged reading, then WRITE. `src/Game.cpp` by range only.
- A gate you weakened certifies nothing: keep every POSTCHECK and every DO_NOT_TOUCH entry as declared.

## Do NOT touch
- `src/Tournament.cpp`
- `src/DrillScorer.cpp`
- `src/RoundEngine.cpp`
- `src/HUD.cpp`
- `include/nlohmann/json.hpp`
- `.summaries/0.4/CONTEXT.md`
- `RESULT.md` (root; the harness appends your fragment — never rewrite it)
- `any METRICS.jsonl`
- `build/`
- `openscad_mcp.log` (the prior round's `scope_respected` FAIL: it is a stray tool log, already dirty at round start — do not write it, stage it, revert it or commit it)
- `tests/test_strategy_trainer.cpp`, `tests/test_practice_drill.cpp`, `tests/test_drill_scorer.cpp`, `tests/test_max_split_hand_rules.cpp`, `tests/test_dealer_soft_total.cpp`, `tests/test_tournament_mode.cpp`, `tests/test_analytics.cpp` (read-only exemplars: green and unedited)
- `include/Game.hpp`, `include/Hand.hpp`, `include/GameRules.hpp`, `include/Constants.hpp` (read-only: no new member, no widened rule)

## Carry over
- E0b-4 (the availability-aware Book hint at `src/Game.cpp:1648`, with a reason string) is DEFERRED, not built — it needs `src/HUD.cpp` and a surface item of its own.
- The split-refusal feedback (shake 0.5 s + sound, at max hands and for DAS-off) belongs to `PHASE_E0d.md`; this round ships play only.
- `src/DrillScorer.cpp:271-282` still simulates the OLD degrade-to-hit for its seats — the drill will keep "hitting" a refused double. If the operator wants the drill and the NPC to agree, that is a `src/DrillScorer.cpp` item (its grading must not move).
- `npcTakeTurn`'s max-split branch tests `Constants::MAX_SPLIT_HANDS` while `split()` enforces `gameRules_.maxSplitHands`; the branch is now redundant (the `P` fall-through computes the same answer) and can be deleted by the round that unifies the cap.
- `doubleDown()` leaves `setDoubledDown(true)` set when `placeBet` fails; the NPC now stands on that hand instead of blind-hitting.
- Suite count at round start: 876 (`ctest --test-dir build -N | grep -c "Test *#"`); floor 867.
- If any seeded NPC assertion outside `tests/test_npc_soft_fallthrough.cpp` flips, it means an NPC stands where it used to hit: record the file, the before/after card counts, and stop — no other test file is writable this round.
