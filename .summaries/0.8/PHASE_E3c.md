# PHASE E3c -- wager entry: type the number, the MAIN bet steps by 1, held keys repeat 2x fast (operator DECISION 2026-12-07, answers E3b-1, E3b-2, E5a-2; critiques.md:7, :30)

PHASE: E3c. GOAL: the player can TYPE a wager (e.g. 185) instead of stepping to it; the main bet
steps by 1 instead of 10; every held stepper key repeats at 2x the tree's rate cap. DEPENDS_ON:
E3b (the side-bet step/min/max and the same keys) and E5a (the project-wide key-repeat policy --
E5a names the cap, this item consumes it). Exemplar: `.summaries/0.7/PHASE_D7a.md` (an input
screen with a text field).

THE GROUND TRUTH (measured at `3441873`): the operator's answers: "make it 2x as fast" (E3b-1),
"the main bet should step by [1] instead of 10, and it should also step twice as fast. Are we able
to add the ability for the player to directly type a bet size, like 185, instead of using the
arrow keys?" (E3b-2), and "yes, in some instances we might want to move faster. I'm open to ideas
on how to move from 1 to 500 without taking 10+ seconds of input" (E5a-2). Measured: (a) the side
bet steps by TEN -- `src/InputHandler.cpp:2134-2149`, `int nextWager = p.hands[0].getSideBetWager()
+ 10;` clamped to `p.getBankroll()`, and `- 10` floored at 0, no minimum, no cap; (b) the MAIN bet
steps by FIVE -- the key table rows at `src/InputHandler.cpp:110-118` (`g.players[0].adjustHandBet(5)`
and `(-5)` at `RoundState::PlaceBets`), and the comment at `:106-109` records X/V as the main
bet's bankroll-clamp path, which is NOT in the table; (c) there is NO rate cap on any of these
keys -- the file's only cap is the wheel's 0.15 s at `src/InputHandler.cpp:1896`, whose cooldown
decays once per frame in `processEvents()` (the comment at `:1905-1906`); (d) a text field is a
solved problem in this tree: `src/InputHandler.cpp:1465-1500` (U7 name entry --
`event.getIf<sf::Event::TextEntered>()`, printable ASCII, Enter/Space commit + save) and
`:1502-1580` (the shoe-code field), with the modes declared at `include/Game.hpp:21-23`; (e) the
numbers a typed bet must respect: `Game::placeSideBet(kind, wager)` refuses more than the stack,
`Game::availableToBet()` is stack-minus-table, and the commit gate is `Game::confirmBet()`. Prove
it: `grep -n "+ 10" src/InputHandler.cpp`, `grep -n adjustHandBet src/InputHandler.cpp`.

THE ARITHMETIC (so the operator's "1 to 500" question has numbers): a step of 1 at the wheel's
0.15 s cap = 6.7 steps/s, so 1 -> 500 is 74.6 s of holding; at the 2x cap (0.075 s) it is 37.3 s.
Neither answers the request. The options the report must price: (i) a coarse step on a modifier
(Shift = +25, Ctrl = +100) -- 1 -> 500 in 5 presses; (ii) an accelerating repeat (the interval
halves every N steps) -- 1 -> 500 in ~20 s, but the landing is unpredictable; (iii) typing (the
operator's ask) -- 1 -> 500 in 3 keystrokes; (iv) PageUp/PageDown = 25. Rec: (iii) primary + (i)
secondary, no accelerating ramp. Record what you shipped with the measured keystroke count.

HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Read discipline (measured 2026-12-07 from 70 recorded rounds): the strongest single
  driver of a long round is how many files the round keeps opening -- files_opened
  correlates +0.80 with the round-time residual (median 146 opens per round, p90 260;
  coder input median 7.0M tokens, p90 13.4M). Cap yourself near 120 opens, then WRITE:
  reading is not progress, and the round that reads 260 files is the round that times out.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" -E "Bench|Slow" 2>&1 | tail -4 |
  grep -q "100% tests passed"`. Never count tests as the gate.
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable).
- APPEND, never INSERT: `RoundState`, `AppMode`, `MenuOption` keep their bytes (prefer a `Game`
  flag over a new `AppMode` for the typed field if one is needed); the key table at
  `src/InputHandler.cpp:86-172` grows by rows, and the multi-statement bodies stay code (the
  table's own rule, `:78-84`).
- ONE STEP SOURCE: the step, the repeat cap and the coarse (modifier) step are named constants
  read by BOTH the main bet and the side bet. A second literal 10/5 in the file after this item
  is the duplication class.
- The typed value passes the SAME gates as a stepped value (the stack clamp, the minimum, the
  side-bet 100 cap). Typing is an input method, not a rule (assert a typed over-stack value
  clamps exactly like a stepped one -- E1a-2's clamp).
- ONE ENGINE, ONE RNG: headless `Game(true)` + `IsolatedHome`; the typed string is fed as events,
  not by poking a field.
- ASCII only into `sf::Text`; digits only into the buffer.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `-ge 867` (measured at `3441873`). FLOOR, not the feature gate.

```step0
ORDER: 19
ITEM: E3c
TITLE: typed wagers + a 1-chip main-bet step + a 2x repeat cap, one step source for both wagers
GOAL: one named stepper policy (step, repeat cap, coarse modifier step) used by the main bet and
  the side bet; the main bet's Up/Down step becomes 1 (from 5) and X/V's step becomes 1 (from 10)
  at a 0.075 s repeat cap; and a typed-entered wager (digits + Backspace + Enter to place, Escape
  to cancel) that goes through the SAME clamp/minimum gates as a stepped wager.
SCOPE:
  - src/InputHandler.cpp
  - include/InputHandler.hpp
  - include/Constants.hpp
  - src/Game.cpp
  - src/GameRenderer.cpp
  - tests/test_bet_entry.cpp
  - CMakeLists.txt
  - .summaries/0.8/RESULT_E3c.md
DO_NOT_TOUCH:
  - include/nlohmann/json.hpp
  - include/PresentationLayout.hpp
  - src/StrategyTrainer.cpp
  - src/Simulator.cpp
  - src/SimLabSurface.cpp
  - .summaries/0.4/CONTEXT.md
  - RESULT.md
  - any METRICS.jsonl
  - build/
TIMEOUT: 9000  # model leg-p90 x1.25 (70 recorded rounds; was 3600) -- small-medium: a stepper table swap, a named cap, one digit buffer, one field draw
READ_BUDGET: src/InputHandler.cpp BY RANGE ONLY (27,820 tok -- NEVER open whole): lines 78-130
  (~2,600 B ~650 tok, the key table + its rule comment), lines 1890-1990 (~4,000 B ~1,000 tok,
  the wheel cap + menu rows), lines 1460-1600 (~5,600 B ~1,400 tok, the TextEntered precedents),
  lines 2100-2160 (~2,400 B ~600 tok, the Z/X/V side-bet cases). include/InputHandler.hpp BY
  RANGE (re-measure with wc -c first; read the declarations you touch). include/Constants.hpp BY
  RANGE (4,181): lines 300-340. src/Game.cpp BY RANGE ONLY (30,866): lines 1740-1840
  (placeBet/adjustHandBet/availableToBet/confirmBet region -- locate with grep -n, then read the
  ~120 lines that hold them). src/GameRenderer.cpp BY RANGE ONLY (29,725): lines 1050-1090 (the
  controls hint + `bettingControlsHint()` band). tests/test_betting_handler.cpp WHOLE (993) --
  the key-event style to copy. tests/test_support.hpp WHOLE (3,050). CMakeLists.txt BY RANGE:
  lines 220-285. Estimated read 12,300 tok. NEVER open include/Game.hpp (18,845),
  include/nlohmann/json.hpp (~230,000), src/StrategyTrainer.cpp (20,040),
  .summaries/0.4/CONTEXT.md, any METRICS.jsonl.
FIRST_RED_TEST: tests/test_bet_entry.cpp, red first, tagged `Bet:entry:`. Assert with headless
  key events: (a) one Up at `PlaceBets` moves the main bet by EXACTLY 1 (it moves 5 today); (b)
  one X moves the side bet by EXACTLY 1 (it moves 10 today); (c) a held key steps at the named cap
  -- feed N frames of "key still down" separated by the cap and assert the count, and assert a
  single tap = ONE step (no double-fire); (d) typing 1-8-5 then Enter places 185 (the operator's
  example), and the same typed value at a stack of 120 CLAMPS to what the seat can cover, exactly
  like the stepped path; (e) Backspace edits, Escape cancels with the wager UNCHANGED, and
  non-digits never enter the buffer; (f) the coarse modifier (if shipped) steps by its named
  size; (g) the side bet's 100 cap and minimum (E3b) still bind a typed value. Print the measured
  step counts before/after and the "1 to 500" keystroke count you shipped.
MILESTONES:
  - 1. The `Bet:entry:` cases went RED first (the tag matches zero tests today) and are GREEN
    after, with the red transcript quoted.
  - 2. The step/cap/coarse numbers are NAMED constants in `include/Constants.hpp` and the file
    has NO remaining literal `+ 10` / `- 10` side-bet step and no literal `adjustHandBet(5)`;
    the report prints `grep -n "adjustHandBet\|+ 10" src/InputHandler.cpp` after the change.
  - 3. The typed field draws and is legible at 1280x720 AND 1024x640, and the controls hint text
    says what the keys now do (step 1, hold to repeat, type the number).
  - 4. E5a/E3b coordination: E5a names the project-wide repeat cap. If E5a has not run, define
    the cap in `include/Constants.hpp` with the name E5a's manifest names it by and say so in the
    report; do NOT invent a second cap.
  - 5. POSTCHECK 1/2 grep `include/Constants.hpp` and `src/InputHandler.cpp` for tokens: do not
    write those tokens in comments there.
OPEN_DECISIONS: Record, do not invent. (D1) the fast-increment answer he asked for -- which
  mechanism ships (typed entry / Shift coarse / Ctrl coarse / PageUp-PageDown / accelerating
  ramp), with the measured keystroke count 1 -> 500; (D2) the key that starts typing (typing a
POSTCHECK:
  # RED TODAY: the main bet steps by 5, not 1
  - bash -c 'grep -q "adjustHandBet(1)" src/InputHandler.cpp && echo "the main bet steps by 1"'
  # RED TODAY: no named stepper policy exists
  - bash -c 'grep -q "BET_STEP" include/Constants.hpp && echo "the step size is a named constant"'
  # RED TODAY: no named repeat cap for steppers
  - bash -c 'grep -q "KEY_REPEAT" include/Constants.hpp && echo "the repeat cap is a named constant"'
  # RED TODAY: nothing takes typed digits for a wager
  - bash -c 'grep -q "betEntryBuffer" src/InputHandler.cpp && echo "a typed wager buffer exists"'
  # RED TODAY: the tagged group does not exist
  - bash -c 'ctest --test-dir build -R "Bet:entry:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the bet-entry cases are GREEN, not merely registered"'
  # RED TODAY: RESULT.md carries no BET-ENTRY: line
  - bash -c 'grep -q "^BET-ENTRY:" RESULT.md && echo "the wager-entry contract is on the record"'
  # FLOOR, NOT THE FEATURE GATE
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 867 at 3441873)"; test "$n" -ge 867'
DONE_WHEN: Up/Down move the main bet by 1, X/V move the side bet by 1, a held key repeats at the
  named 2x cap with one tap = one step, and a typed 185 places 185 (clamped by the same gates as
  a stepped wager, cancellable with Escape); the step/cap/coarse numbers are named constants and
  no literal step remains; the hint text says so; suite >= floor. Write
  `.summaries/0.8/RESULT_E3c.md`; do NOT rewrite root RESULT.md.
COMMIT: feat(E3c): wagers step by 1, repeat at 2x, and can be typed directly
DRIVER: verify
```

  digit directly at `PlaceBets`, or a named key first) and whether the side bet gets its own typed
  field; (D3) the repeat cap value: 0.075 s = 2x the wheel's 0.15 s for the steppers, and does
  the wheel keep 0.15 s; (D4) the main bet's coarse step size (25? 50? 100?) and its modifier key;
  (D5) an over-stack typed value: clamp (E1a-2) and show it, or refuse with a message; a
  below-minimum typed value: E1c's bust prompt?; (D6) the max digits accepted and the behaviour of
  a typed 0 / empty Enter; (D7) does typing exist in the drills' wager-less screens at all (keep
  the field out of those modes).


---

OPERATOR DECISION (2026-12-07, ROUND 2) -- GROUP 6 is ANSWERED; the calls above are CLOSED.
- **Q11 (this one REMOVES scope): "the side bet doesn't need that functionality, the limits are
  low enough that we don't need a digit entry field."** Typed entry is **MAIN BET ONLY**. Drop the
  side-bet typed field, the `T` key, and the "a typed value respects the side bet's 100 cap" case.
  The side bet keeps only what E3b owns: step 1, min 1, max `min(100, stack)`, the FINE repeat,
  and the click +/- 1 on the block.
- **Q12: "shift +100, no ctrl, plus typed entry."** ONE coarse step: **Shift = ±100** on the main
  bet's stepper. NO Ctrl tier, NO PageUp/PageDown tier.
- **Q17: yes** -- one named repeat policy, two rates: **LIST 0.15 s** (row arrows, the wheel's
  proven number at `src/InputHandler.cpp:1896`) and **FINE 0.075 s** (the wager steppers, your
  "2x as fast"). E5a names it; this item consumes FINE.
ARITHMETIC, restated for the report (measured from the tree's numbers, not invented): main bet
1 -> 500 = **5 Shift presses**, or **3 keystrokes** typed; the 1-chip step at 0.075 s stays for
fine control (37.3 s end to end, which is why it is not the fast path).
SCOPE CHANGE: E3c is SMALLER than authored -- no side-bet field, no Ctrl tier. The typed field's
gates stay: an over-stack typed value clamps to `players[0].getAvailableBankroll()` (the E1a-2
clamp, `src/Game.cpp:2164`), and a below-minimum result routes to E1c's condition -- the modal at
the regular table, the immediate Daily end in the Daily (Q7). Enter commits, Backspace edits,
Escape cancels with the wager unchanged, non-digits never enter the buffer, cap 6 digits.

