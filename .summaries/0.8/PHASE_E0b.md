# PHASE E0b -- an NPC hits a soft 18: the failed double falls through to `hit()` (critiques.md:35)

PHASE: E0b. GOAL: give the NPC the fallback basic strategy already implies -- when the book says
DOUBLE and doubling is not available, play the play the book prescribes for THAT total (soft 18
STANDS), never a blind `hit()`. DEPENDS_ON: E0a (the dealer's soft rule is the other half of the
operator's report). Exemplar: `.summaries/0.7/PHASE_D0a.md`.

THE GROUND TRUTH (measured at `3441873`): the operator watched a tournament NPC hit a soft 18
against a dealer 3, and guessed the cause: "If the double action failed and fell through to a
hit, that could make sense, but it is still incorrect behavior." The guess is right.
`src/Game.cpp:2483-2485` in `npcTakeTurn()`:
`case 'D': if (!doubleDown()) hit(); // Can't double, hit instead`. The advice itself is CORRECT:
`SOFT[/*A7 = soft 18*/][2 3 4 5 6]` is `{'D','D','D','D','D', 'S','S', 'H','H','H'}`
(`src/BasicStrategy.cpp:35-52`) -- exactly the operator's rule. So on the third card
(`Hand::canDouble()` is `cards.size() == 2 && !doubledDown`, `src/Hand.cpp:72`) the double fails
and the NPC hits a hand the book says to stand on. The same blind fallthrough exists for pairs:
`case 'P': if (!split()) hit();` at `src/Game.cpp:2486-2489`, while the max-split-hands branch
above it (`src/Game.cpp:2462-2469`) re-derives the advice with `isPair = false` -- the SAME
"cannot do the thing" situation, handled two different ways in one function.
`Tournament::aiAdvice` (`src/Tournament.cpp`) layers "split tens" and "double any hard 8" over the
book play, so a tournament seat hits both paths. Prove it:
`grep -n "Can't double, hit instead" src/Game.cpp` -> one hit; `grep -rn "Npc:soft:" tests/` -> EMPTY.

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
- DO NOT EDIT THE BOOK: `HARD`, `SOFT`, `PAIRS` (`src/BasicStrategy.cpp:8-70`) keep every byte --
  the tables are the published play and the drill grades the player against them. The new logic is
  the FALLBACK, added as a new pure function, not a value moved inside a table.
- The drill is the same advice: `src/DrillScorer.cpp` and the trainer's `currentCorrect` come from
  the same book. A change to the advice for a FIRST-TWO-CARD hand changes what the Basic Strategy
  drill calls correct -- that is why the fallback is a function of "the double/split is gone", a
  state the two-card question never reaches.
- `giveBasicStrategyAdvice`'s and `Tournament::aiAdvice`'s signatures keep their bytes; the human
  advisor (`hudState.basicStrategyHint`) shows the play for the hand as it stands, so it is
  checked, not changed.
- ONE ENGINE, ONE RNG: headless `Game(true)`, `Deck::shuffleWithSeed`, `test_support::IsolatedHome`.
  A tournament seat is driven with `Game(true)` + the tournament's own seeded shoe, no display.
- ASCII into sf::Text. Append, never insert, in every enum.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 867` (measured at
  `3441873`, 2026-12-07). The floor is the harness's, NOT a number the coder writes.

```step0
ORDER: 2
ITEM: E0b
TITLE: the failed double/split plays the book's fallback -- soft 18 STANDS, it does not hit
GOAL: Add one pure function, `BasicStrategy::actionWhenUnavailable(char wanted, int playerValue,
  bool hasAce, int dealerUpValue)`, that answers "the book said `D` (or `P`) and that play is
  gone -- what now?" from the SAME tables, and make `Game::npcTakeTurn()`'s `D` and `P`
  fallthroughs ask it. Soft 18 vs 2-6 with the double gone is STAND. A pair that cannot be split
  plays its total as a non-pair hand -- the answer the max-split branch already computes. Every
  two-card answer is byte-identical, so the drill's grading and the advisor hint do not move.
SCOPE:
  - src/BasicStrategy.cpp
  - include/BasicStrategy.hpp
  - src/Game.cpp
  - tests/test_npc_soft_fallthrough.cpp
  - CMakeLists.txt
  - .summaries/0.8/RESULT_E0b.md
  # include/BasicStrategy.hpp is writable for ONE new declaration (milestone 1 publishes
  # `actionWhenUnavailable`); its existing signatures keep their bytes (HARD_RULES), and the
  # book tables live in the .cpp, which is byte-frozen by HARD_RULES. It is not in
  # DO_NOT_TOUCH -- listing both is a contradiction a leg cannot satisfy.
DO_NOT_TOUCH:
  - src/Tournament.cpp
  - src/DrillScorer.cpp
  - src/RoundEngine.cpp
  - src/HUD.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - RESULT.md
  - any METRICS.jsonl
  - build/
TIMEOUT: 6900  # model leg-p90 x1.25 (70 recorded rounds; was 4200) -- medium round: a new pure function, one call-site pair, one new test group
READ_BUDGET: src/BasicStrategy.cpp WHOLE (2,512 tok) -- HARD/SOFT/PAIRS + getRecommendedAction +
  the 'Y'/'M' convention. include/BasicStrategy.hpp WHOLE (3,513) -- the published surface and the
  counting-style enum. src/Game.cpp BY RANGE ONLY (30,866 tok -- NEVER open whole): lines
  2452-2500 (`npcTakeTurn` end to end, ~1,500 B ~ 375 tok) and lines 1630-1655
  (`giveBasicStrategyAdvice` + the advisor hint, ~900 B ~ 225 tok). src/Tournament.cpp WHOLE
  (1,204) -- `aiAdvice`, the two aggressions. src/DrillScorer.cpp WHOLE (5,237) -- proof that the
  drill grades off the same book. tests/test_strategy_trainer.cpp WHOLE (3,480) -- the drill's
  grading cases that must stay green. tests/test_support.hpp WHOLE (3,050). CMakeLists.txt BY
  RANGE: lines 220-285. .summaries/0.7/PHASE_D0a.md WHOLE (~2,100) -- the format.
  Estimated read 18,300 tok. NEVER open src/GameRenderer.cpp (29,725), src/InputHandler.cpp
  (27,820), include/Game.hpp (18,845), tests/test_practice_drill.cpp (29,755),
  include/nlohmann/json.hpp (~230,000), .summaries/0.4/CONTEXT.md, any METRICS.jsonl.
FIRST_RED_TEST: tests/test_npc_soft_fallthrough.cpp, red first, tagged `Npc:soft:`. Assert with a
  headless `Game(true)` and a seeded shoe: (a) an NPC on soft 18 (A+7) vs dealer 3, ON ITS THIRD
  card, STANDS -- it draws NO card (this is the operator's exact tournament case); (b) the same
  seat on its SECOND card DOUBLES (the book play is unchanged); (c) soft 18 vs 9/10/A hits --
  the fallback is not a blanket "always stand"; (d) soft 13-17 with the double gone HITS;
  (e) hard 9/10/11 with the double gone HITS; (f) a pair that cannot be split plays its TOTAL as
  a non-pair hand (two 8s vs a dealer 10 -> the hard-16 answer, not a blind hit), and the answer
  equals what the max-split-hands branch computes today. Quote the (a) red transcript -- the card
  count before and after the turn -- in the report.
MILESTONES:
  - 1. The `Npc:soft:` cases are RED before the fix and GREEN after, with the red transcript in
    the report.
  - 2. `SOFT`, `HARD`, `PAIRS` are byte-identical (`git diff -U0 -- src/BasicStrategy.cpp` shows
    ONLY added lines, none removed from the tables).
  - 3. `npcTakeTurn()`'s `D` and `P` cases both ask the new function; no `hit()` literal survives
    inside those two cases.
  - 4. The Basic Strategy drill's grading is unchanged: `tests/test_strategy_trainer.cpp` and
    `tests/test_practice_drill.cpp` stay green and unedited.
  - 5. POSTCHECK 1 greps include/BasicStrategy.hpp for the new function name: do not write that
    token in a comment in that header.
OPEN_DECISIONS: Record in .summaries/0.8/RESULT_E0b.md (a) the fallback for a SPLIT that cannot be
  re-split: play the total as a non-pair hand (the max-split branch's answer) vs the operator's
  words, which cover only the double; (b) whether the tournament aggressions ("split tens",
  "double any hard 8") also fall back through the new function, which makes a tournament seat's
  hard 8 vs a dealer 10 STAND after a failed double; (c) whether the human advisor hint
  (`hudState.basicStrategyHint`) starts naming the fallback play on 3+ card hands, which is a
  visible behaviour change and the operator has not asked for it. Do not decide silently.
POSTCHECK:
  # RED TODAY: the failed double falls through to a blind hit (Game.cpp:2484) and no fallback
  # function exists in BasicStrategy
  - bash -c 'grep -q "actionWhenUnavailable" include/BasicStrategy.hpp && echo "the fallback play is a named pure function"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Npc:soft:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the NPC fallback cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Npc:soft:" tests/test_npc_soft_fallthrough.cpp && echo "the cases are tagged and named"'
  # RED TODAY: the fallthrough literal is still in npcTakeTurn
  - bash -c '! grep -q "Can.t double, hit instead" src/Game.cpp && echo "the blind hit is gone from npcTakeTurn"'
  # RED TODAY: RESULT.md carries no NPC-SOFT-FALLTHROUGH: line
  - bash -c 'grep -q "^NPC-SOFT-FALLTHROUGH:" RESULT.md && echo "the fallback contract is on the record"'
  # FLOOR, NOT THE FEATURE GATE: it counts tests and is green at baseline by design (trap 32)
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 867 at 3441873)"; test "$n" -ge 867'
DONE_WHEN: The `Npc:soft:` cases went red first and are green; an NPC with a 3-card soft 18 vs
  2-6 STANDS; a pair it cannot split plays its total, not a blind hit; the book tables and the
  drill's grading are untouched; suite >= floor. Write the report at
  `.summaries/0.8/RESULT_E0b.md` -- the harness folds it into root RESULT.md before the
  postchecks. Do NOT rewrite root RESULT.md.
COMMIT: fix(E0b): a failed double plays the book's fallback -- soft 18 stands, never a blind hit
DRIVER: verify
```


---

OPERATOR DECISION (2026-12-07) -- answered in `.summaries/0.8/DECISIONS_08.md`, applied here.
- **E0b-1: (a), "encode the proper behavior rather than calling twice."** The fall-through must
  ask the book ONCE for the answer that is legal in the state it is in -- not "ask for D, fail,
  ask again". So the NPC decision produces a LEGAL action (soft 18 vs 2-6 with the double
  unavailable -> STAND), and the `if (!doubleDown()) hit();` shape at `src/Game.cpp:2483-2485`
  does not decide the play. Same for the `P` and `R` fall-throughs at `:2487-2493`.
- **E0b-2: the SPLIT refusal is a FEEDBACK feature, not a strategy question -- it is its own
  item, `PHASE_E0d.md` (night C):** "make that hand shake back and forth for 0.5s, and play a
  sound to indicate the action is not allowed", for a split at max hands AND for
  double-after-split being off. E0b owns only what the ENGINE and the NPC play after a refusal
  (the legal-action rule above); it must NOT implement the shake/sound, and E0d must not change
  any play.
- **E0b-3: yes, with the scope he named:** "the tournament npc should use the general basic
  strategy, but then override that choice for the tournament gamemode only. In regular play and
  practice tool, they should not be splitting 10s or doubling 8." Measured: the aggressions are
  ALREADY mode-gated -- `src/Game.cpp:2463` `tournamentActive_ ? tournament->aiAdvice(...) :
  giveBasicStrategyAdvice(...)`. So: keep general basic strategy as the base, the tournament's
  advice as an override ON TOP of it (not a parallel brain), and ADD the negative tests: regular
  play and the practice tool never split tens and never double a hard 8.
- **E0b-4: the human hint must be availability-aware** -- "the hint should be aware of the players
  ability to double or not". `hudState.basicStrategyHint` must never name DOUBLE when the double
  is illegal in that state (3+ cards, no bankroll, DAS off); it names the play the player can
  actually make, with the reason.
SCOPE CHANGE: the D/P/R fall-throughs are three sites, not one; the tournament brain is a layer
  over basic strategy, asserted by the regular/practice negative cases.

