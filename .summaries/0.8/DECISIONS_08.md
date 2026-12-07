# 0.8 OPERATOR DECISION SHEET -- every OPEN_DECISIONS, organized, with the context each needs

**STATUS (2026-12-07): FULLY ANSWERED.** GROUPS 1-5: 63 of 64 have a `YOUR CALL:` (64 `### E`
headings); the one open by design is **E5b-3** (the top-right redraw), and round-2 **Q21 confirms**
the plan -- the leg prints the frame-by-frame evidence and the operator chooses keep / throttle /
gate behind the harness from that report. **GROUP 6: 21 of 21 ANSWERED.** Every answer is copied
into its manifest as an `OPERATOR DECISION (2026-12-07[, ROUND 2])` block. Three answers carry
real scope, recorded in `ANSWERS_08.md`:
**Q7** -- "You Lose. Restart?" is the **regular table only**; the **Daily ends immediately** on a
bust (through `Game::finishDailyShoe`, `src/Game.cpp:420` -> `AppMode::DailySummary`); E1c's
TIMEOUT went 4,200 -> 4,800.
**Q11** -- the side bet gets **no typed field**: the typed wager is main-bet only (E3c shrank).
**Q12** -- the coarse step is **Shift = ±100, no Ctrl** (1 -> 500 in 5 presses).
Your answers created **five new features**, which are night C's items (`PHASE_E0d/E1c/E1d/E3c/E6a`,
`ORDER` 17-21); their open calls were **GROUP 6**, now closed. The context for
the two questions you asked me is in **`ANSWERS_08.md`** (the two simulator engines, and the
"1 to 500 without 10+ seconds" arithmetic).


Original count: 64 open decisions across 16 manifests (`grep -c '^### E' DECISIONS_08.md` = 64).
Answer inline on the `YOUR CALL:` line, or reply with the
IDs. Each answer gets written into that manifest's `OPEN_DECISIONS` block as
`OPERATOR DECISION (2026-12-07): ...` before the leg runs, so the coder RECORDS your call in
`RESULT_E<x>.md` instead of inventing one. Every citation below was read off the tree at
`3441873` (2026-12-07). `Rec:` is my recommendation, not a decision -- every line is yours.

Two of these were BLOCKERS: **E4c-1** (what "the gameplay speed has no effect" means,
critiques.md:26) is ANSWERED -- the speed is the pause time between actions, and you asked for a
5-second pause after the initial deal. **E5b-3** (the top-right redraw, critiques.md:16) is the
one that stays open. **E4d-1** got better than an answer: you gave the repro (enter the counting
tool first, then the basic-strategy tool, then the clicks die), which turned E4d from a guess into
a state-leak test.


## THE FACTS MOST OF THESE DEPEND ON (measured 2026-12-07)

- **The dealer's soft rule** lives in one predicate (the S17/H17 branch in `src/HandEvaluator.cpp`);
  the S17 branch over-hits a soft 18+ (critiques.md:14). E0a.
- **A failed double falls through to a hit** for NPCs: the strategy answers `D`, the double is
  refused (3+ cards, no bankroll, no split left), the code continues into `hit()` (critiques.md:35).
  E0b.
- **A split hand at 21 stays hittable** -- no forced stand on 21 (critiques.md:9). E0c.
- **A wager over the stack is refused, not clamped**, and a seat at 0 chips can double and split
  (critiques.md:11, :12). `Game::availableToBet()` (stack minus chips on the table) and
  `Player::getBankroll()` (the raw stack) are DIFFERENT numbers once a bet is down. E1a.
- **The Simulation Lab prices hands with a two-card stub ladder** (`src/SimLabSurface.cpp`,
  `dealerCard == 11 || dealerCard >= 9`), not with `Shoe::draw()`; ruin is refunded mid-run
  (`bankroll = summary.startingBankroll`); the curve plots NET under an axis labelled "Bankroll";
  a 1,000-chip run books +1,225 (critiques.md:33). E1b.
- **The seat's rows are two literals at two call sites**: name+bankroll at
  `src/GameRenderer.cpp:699-700` (`+ 160.f`), the end-of-round summary at `:1250-1252`
  (`CARD_HEIGHT + 120.f`) -- the summary lands BELOW the name, the inversion reported at :3. E2a.
- **The hand-total pill is symmetric** (`totalPillRect`, `kPadX 8` / `kPadY 4`,
  `include/PresentationLayout.hpp:503-510`) and the total draws ABOVE the card fan (`:786`); the
  dealer's total (`:579`) is right-aligned. E2b.
- **The Daily banner is drawn in window pixels** at rows `34/54/74` from the top
  (`src/GameRenderer.cpp:1131-1160`), while the controls block lives at `controlsY-30 / -14 / -46`
  (`:1061-1075`). E2c, and E3a's paytable wants the same band.
- **The side-bet wager steps by 10** with no minimum and no 100 cap (`src/InputHandler.cpp:2134-
  2149`), while the authored value-control table (`src/ValueControl.cpp:157-256`, 4 Specs, clamps
  and never wraps) is NOT used here. E3b.
- **The count box's rows ride a CLIP**: the drill panel draws at most `L.visibleLines` rows and
  clips the rest (`src/StrategyTrainer.cpp:528-531`), so a row can exist in the model and be
  invisible -- which is why `C` "doesn't show the count" (:25) and the typed value never appears
  (:21). E4a, E4b.
- **The drill's click path feeds WINDOW PIXELS into world-unit geometry**
  (`src/InputHandler.cpp:1104-1109`) while its neighbour block converts with `mapPixelToCoords`
  (`:1084-1101`). E4d.
- **The rules panel polls Up/Down every frame** (`src/Game.cpp:1472-1499`) with no edge detection,
  while the SAME block edge-triggers Left/Right (the B6 cure) and the wheel is rate-capped at
  0.15 s (`src/InputHandler.cpp:1896`). E5a.
- **The review screen's row bands are fixed** `22.f` half-height / `300.f` half-width
  (`src/GameRenderer.cpp:1564`) over a pitch that SCALES, `(0.30 + 0.055*i) * worldH`
  (`include/GameRenderer.hpp:176`) -- 5.5-unit dead gaps at worldH 900, overlapping bands at 640.
  A miss returns -1 and the handler returns silently. E5b.
- **No draw site in `src/` anchors text to the right** (`grep -rn "Anchor::Right\|TopRight"
  src/*.cpp` is EMPTY) and nothing calls `sf::Window::setTitle`, so the "text in the top right is
  rapidly being redrawn" (critiques.md:16) is NOT a felt row. E5b-3.
  E5b-3.

---

## GROUP 1 -- RULES AND MONEY (20)

### E0a-1 · Does the fix touch the soft-17 policy?
Context: the S17 branch over-hits a soft 18+; critiques.md:14 says the dealer "should stay" on a
soft 20. Changing WHICH soft totals the S17 rule hits is a rules feature.
Options: (a) fix only the over-hit (a soft total above the rule's hit target never draws); (b) also
restate soft 17 (S17 hits soft 17 -- the shipped rule).
Rec: (a). The suite pins "S17 hits soft 17"; (b) is a rule change nobody asked for.
YOUR CALL: a. I want to make a note on language though. H17 stands for "dealer Hits on soft 17", and S17 is "dealer stands on any 17". 

### E0a-2 · Name the stand predicate by equality or by range?
Context: `total == 17 && isSoft` reads as the rule; `total <= 17` reads as a range, and a range that
reaches 16 changes a HARD answer.
Rec: equality on the soft side, an explicit bound on the hard side.
YOUR CALL: correct, with one change. On the hard side, we do not want to hit if total==17, if(total == 17 && isSoft || total < 17) hit()

### E0a-3 · Can a soft total above 17 ever be in a position to draw?
Context: under S17 and H17 a soft 18+ cannot legally draw. The report should say so in one line.
Rec: state it and assert it with a case.
YOUR CALL: yes 


### E0b-1 · When the book says DOUBLE and the double is refused, what does the NPC play?
Context: the fall-through to `hit()` is the defect (critiques.md:35: soft 18 vs dealer 3 after an
initial hit). Soft 18 vs 2-6 is DOUBLE, and if you cannot double the answer is STAND.
Options: (a) re-ask the book for the NO-DOUBLE answer (soft 18 vs 2-6 → stand); (b) keep the play
and log; (c) stand whenever a double fails.
Rec: (a) -- one function (`basicStrategyNoDouble`) used by the fall-through.
YOUR CALL: a, but we should encode the proper behavior rather than calling twice. 

### E0b-2 · Does a SPLIT that cannot be re-split fall back the same way?
Context: the max-splits branch already answers with the non-pair play; the double branch does not.
Your words cover the double only.
Rec: route both through the new function, so "the answer after the action failed" is one rule.
YOUR CALL: if a player tries to split, but is already at the max number of hands, make that hand shake back and forth for 0.5s, and play a sound to indicate the action is not allowed. If a player tries to split, but double after split is not allowed, also shake the hand and play a sound.

### E0b-3 · Do the tournament aggressions fall back too?
Context: "split tens" and "double any hard 8" answer before the book; under (a) a failed double on
a hard 8 vs 10 answers STAND, which is tournament-visible.
Rec: yes. A tournament that tells an NPC to double and then lets it hit is the same bug with a
scoreboard.
YOUR CALL: yes, the tournament npc should use the general basic strategy, but then override that choice for the tournament gamemode only. In regular play and practice tool, they should not be splitting 10s or doubling 8.

### E0b-4 · Does the human advisor's hint name the fallback play?
Context: `hudState.basicStrategyHint` prints the book's answer; today it can name a play you cannot
make (the double is unavailable).
Rec: yes -- the hint says what to do NOW, with the reason.
YOUR CALL: no, the hint should be aware of the players ability to double or not.


### E0c-1 · Force the stand at exactly 21, or at 21 and above?
Context: critiques.md:9. `hit()` already refuses past 21 (the bust path).
Rec: `>= 21` for the gate (one rule, no gap), with the 21 case carrying the tests.
YOUR CALL: yes. In addition, I want to add this as a custom rule. Players can enable/disable hitting soft 21s.

### E0c-2 · After a split hand reaches 21, does the round advance by itself?
Context: "instead of forcing me to stand, and moving onto the next hand, I was able to hit"
(critiques.md:9) reads as auto-advance. A seat with a second hand still has to play it.
Options: (a) auto-advance that hand and move on; (b) mark it stood and wait for input on the OTHER
hand only.
Rec: (b) -- auto-advance the finished hand, never skip a live hand's input.
YOUR CALL: b

### E0c-3 · Does the same rule close DOUBLE?
Context: "you cannot hit or double, and it is not a natural blackjack so it doesn't pay 3:2"
(critiques.md:9). A two-card 21 from a SPLIT is not a natural; a two-card 21 from the deal is.
Rec: yes for the split hand; a dealt natural keeps 3:2 and its rule-set's double.
YOUR CALL: yes. 

### E0c-4 · What does the felt say when a hand is auto-stood?
Context: your complaint is silent permission. `drawStatusLabel` exists for exactly this.
Rec: one status word ("STAND"), no modal.
YOUR CALL: yes


### E1a-1 · What is "all in"?
Context: `Game::availableToBet()` (stack minus chips on the table) vs `Player::getBankroll()` (the
raw stack). Once a bet is down these differ, and the gate must name one.
Rec: all-in = the clamp fired (the wager was cut to what the seat could cover); the label lives
while that is true.
YOUR CALL: yes 

### E1a-2 · A wager over the stack: clamp, or refuse?
Context: "it should automatically clamp to their bankroll (all in)" (critiques.md:11). Today the key
clamps and the commit gate refuses, so the bet lands at a number you did not ask for, or not at all.
Rec: clamp and place, and show the new number.
YOUR CALL: yes

### E1a-3 · A stack BELOW the table minimum: clamp and accept, refuse and say so, or fold forward?
Context: a 15-chip stack at a 25 minimum. Clamping breaks the minimum; refusing strands the seat.
Rec: allow the below-minimum all-in for that hand -- the minimum bounds the game, it should not lock
a player out of it.
YOUR CALL: the player doesn't have enough money to bet. Display a message "You Lose. Restart?". The player can "restart", which returns them to the main menu, and resets their bankroll to the default value. This stat should be tracked "numRestarts".

### E1a-4 · Who gets the red ALL IN label, and for how long?
Context: "add the 'all in' text in red by their bankroll" (critiques.md:11). The seat label is built
in one place (`src/GameRenderer.cpp:699`, which E2a moves).
Rec: every seat that is all-in, from the first frame of the round to its end; NPC seats included.
YOUR CALL: yes, and also on the hud panel for the player

### E1a-5 · Is a seat at 0 chips barred from DOUBLE and SPLIT absolutely?
Context: "If a player is all in on a hand, (bankroll == 0), they cannot double or split"
(critiques.md:12). A SPLIT needs a second stake; a DOUBLE needs an equal one.
Rec: yes, gated in the ENGINE (the action is unavailable, not merely unbound), and the UI says why.
YOUR CALL: I was able to double during my testing. Investigate further.


### E1b-1 · What window does the Lab's edge get asserted inside?
Context: "+- ~2%" is your words for blackjack (critiques.md:33). A 10,000-hand seeded run's realised
edge has real variance, so a tight window makes a flaky test.
Rec: name the hand count AND the window together (e.g. 100,000 hands, |edge| <= 2.5%) and pin the
seed.
YOUR CALL: yes

### E1b-2 · What does ruin do in a simulation run?
Context: today the run refills the bankroll mid-run (`bankroll = summary.startingBankroll`) -- the
silent reset that makes the numbers meaningless.
Options: (a) stop the run and report the hand it died on; (b) keep running with the seat dead and
report the peak; (c) count busts across the run's seeds and report the bust rate.
Rec: (a) + (c).
YOUR CALL: a + c and reset the bankroll, showing a sharp spike on the graph

### E1b-3 · Is the plotted series bankroll or net?
Context: the axis says "Bankroll", the data is net profit (0.7's D8b rubric scored this plot against
the LABEL).
Rec: plot net and label it "Net (chips)"; keep a bankroll line only if the axis says so.
YOUR CALL: yes

### E1b-4 · Does the 0.5 simulator's progress UI come with the engine swap?
Context: the simulator has percentile and time-to-double reporting the Lab lacks. Doing both in one
round is a big scope; leaving it silent means two engines forever.
Rec: swap the engine now; name the progress UI as a follow-up item.
YOUR CALL: give me more context on the two simulator engines. We should consolidate them.

---

## GROUP 2 -- THE FELT'S TEXT STACK (11)

### E2a-1 · "~20 pixels" in which unit?
Context: the seat label's offset is a literal `+ 160.f` at `src/GameRenderer.cpp:700` in the felt's
world units, while the summary's is `CARD_HEIGHT + 120.f` mixing a card constant with world units.
Your words say pixels; the felt scales (the view is a design-world rect, `kDesignWorldHeight`).
Rec: 20 WORLD units at the design height, i.e. `20 * world.y / kDesignWorldHeight` -- it reads as
20 px at 900 and shrinks with the felt, which is what "move it down" looks like at every size.
YOUR CALL: It doesn't need to be exactly 20. I'm not sure what units to use. Just move the text down the screen, in the y-axis, by approximately the size of the text itself. 

### E2a-2 · Summary above the name: one row per seat, or one band above the table?
Context: six seats each need a summary row above their name. At 1024x640 the seat lanes are close
and the summary text is long ("You 19 vs Dealer 20 -- LOSE").
Rec: keep it per seat, and let the row SHRINK to a short form ("LOSE -25") at the small sizes, with
the long form at 1600x900. The alternative (one band) hides which seat lost.
YOUR CALL: yes

### E2a-3 · Does the "YOUR TURN" marker move with the name?
Context: it is anchored to the same seat at `src/GameRenderer.cpp:708`. If the name moves down 20
and the marker stays, the marker sits in the gap.
Rec: yes -- one row table (E2a's whole point).
YOUR CALL: yes

### E2a-4 · Confirm the summary's fade timer is untouched (5 s Normal, 2 s Fast, 0.3 s Hyper).
Context: `GameTiming::SUMMARY_*`. You asked for the row to MOVE, not to live longer.
Rec: untouched; the report states the numbers.
YOUR CALL: yes

### E2b-1 · Where do a SPLIT seat's totals go?
Context: a seat with 2+ hands has one total per hand, drawn over each fan today. Your words: "below
their player name", singular, for a single-hand seat.
Options: (a) one total per hand, in a row under the name (they line up, and a two-hand seat gets two
rows); (b) one total per hand under that hand (the current anchor, moved below the fan); (c) one
total per seat, summed.
Rec: (a) for the seat's rows, with the pill's extra bottom pad doing the clearance work.
YOUR CALL: b, with the label under each offset hand

### E2b-2 · How much extra length on the pill's bottom, and in which unit?
Context: `totalPillRect` pads 4 top / 4 bottom today; the card that reaches up behind the number is
the crowding you saw.
Rec: bottom pad 8 (double the top), in the same scaled unit E2a picks, with the top pad unchanged.
YOUR CALL: yes 

### E2b-3 · Does the status word move with the total?
Context: "BUSTED"/"BLACKJACK!"/"YOUR TURN" are anchored to the hand today
(`drawStatusLabel`, `src/GameRenderer.cpp:703-712`).
Rec: yes -- the seat's rows are one table; the status sits beside the name row, not on top of the
total.
YOUR CALL: yes 

### E2b-4 · Does the dealer get the same taller pill?
Context: your words are "for the players". The dealer's total is right-aligned flush left of the
cards (`:579`), a different convention.
Rec: the same bottom pad (the crowding is the same shape), the same position (no move).
YOUR CALL: yes 

### E2c-1 · "Just above the controls text" -- above which row?
Context: the bottom band's residents are the main hints at `controlsY-30`, the side-bet hint at
`controlsY-14`, and the paytable at `controlsY-46` (`src/GameRenderer.cpp:1061-1075`). The banner is
three rows tall (22/16/16 pt).
Options: (a) above the whole block (needs ~3 rows of room); (b) above the first hint row only
(~16 units of room at 1024x640 -- tight).
Rec: (a), and E3a's paytable moves to the bottom-RIGHT in the same sprint, which frees the left
column. Measure the squeeze at 1024x640.
YOUR CALL: yes 

### E2c-2 · Where does the COMPLETE variant's "Press R for the main menu" go?
Context: today it is the banner's third row; the daily summary screen
(`AppMode::DailySummary`) is the other place it can live.
Rec: keep it in the band (one place to look), and keep the summary screen's own row.
YOUR CALL: yes

### E2c-3 · Centre the banner on the felt's centre line, or the window's?
Context: it uses `window.getSize().x / 2` today; the arc's centre is the felt's centre, and at the
HUD insets those are not the same x.
Rec: the felt's centre -- the banner belongs to the table, not the frame.
YOUR CALL: yes 


---

## GROUP 3 -- THE SIDE BET (8)

### E3a-1 · Which side gets the Name/Bet/Result block?
Context: you asked for the paytable in the bottom-RIGHT corner and the side-bet text "to the side,
left aligned, 3 rows". Two blocks cannot share one corner.
Rec: paytable bottom-right (your words), the 3-row block on the LEFT column (where the controls
hints already live, and where E2c's banner will not reach).
YOUR CALL: to the left of the players hand, it can be lowered to avoid collision with the neighboring players

### E3a-2 · The paytable list: all tiers, or the tiers that fit the corner?
Context: 21+3 pays 7 tiers, PerfectPairs fewer; the corner at 1024x640 has room for roughly 4-5 rows
at 12 pt.
Options: (a) all tiers, smaller type; (b) the tiers that fit, with "more" on hover/Enter; (c) two
columns of tiers.
Rec: (a) with the row pitch computed from the corner's height (the tree's own cure: derive the pitch
and clip, never shrink the type past the legibility floor).
YOUR CALL: a 

### E3a-3 · One side-bet block for a split seat, or one per hand?
Context: `Hand` carries a per-hand side bet; `hudState` carries the aggregate.
Rec: one block, aggregate, labelled with the count when a seat has two hands -- two blocks in one
corner is the overlap the guard will punish.
YOUR CALL: one block, the side bet only counts for the inital hand, and the side bets are paid out or collected before any player has a chance to split.

### E3a-4 · What does the Result row say for a push and for an unresolved bet?
Context: the rows come from one helper (`sidebet::rowsFor`); "not resolved yet" is a real state
(the bet is placed, the hand is not over).
Rec: `Result: --` while unresolved, `PUSH` on a tie, and the payout (`+15 (5:1)`) on a win.
YOUR CALL: yes

### E3b-1 · How fast does a held key repeat, and at what top speed?
Context: "If you hold it, it will increase quickly" (critiques.md:7). The tree's only rate cap is the
wheel's 0.15 s (`src/InputHandler.cpp:1896`); the X/V cases today run at the OS auto-repeat rate
with no cap.
Rec: the same 0.15 s cap, i.e. ~6 steps/s, so 1 → 100 takes ~16.5 s of holding. State it in the
hint's wording ("X/V raise/lower by 1 (hold to repeat)").
YOUR CALL: make it 2x as fast.

### E3b-2 · Does the MAIN wager's step change to 1 too?
Context: `bettingControlsHint()` advertises the same X/V idiom for the main bet, which steps by 10
today. Your line 7 says "For the side bet wager".
Options: (a) side bet only, main stays 10; (b) both to 1; (c) both to 1 with a 10-step on Shift.
Rec: (a) for this item, and a named follow-up for the main bet -- 1 is slow at a 500-chip stack,
which is why the main bet is 10.
YOUR CALL: the main bet should step by instead of 10, and it should also step twice as fast. Are we able to add the ability for the player to directly type a bet size, like 185, instead of using the arrow keys?

### E3b-3 · The maximum: 100 absolute, or `min(100, table max, stack)`?
Context: you said "The maximum is 100. The minimum is 1." The commit gate (`Game::placeSideBet`)
already refuses more than the stack covers.
Rec: `min(100, stack)` -- the spec cap and the seat cap coexist, lowest wins, and the felt shows the
number you landed on.
YOUR CALL: yes 

### E3b-4 · Does a click on the side-bet block step the wager?
Context: E3a's block is a label today; the tree's authored Spec shape gives a control a rect and a
click meaning (`valuecontrol::clickAction`).
Rec: yes, +/- on the left/right half, one step (1) per click -- the same numbers as the keys.
YOUR CALL: yes


---

## GROUP 4 -- THE DRILLS (16)

### E4a-1 · With the "border: asking" word gone, is colour alone the verdict?
Context: the box's third row is the developer shorthand `"border: red" / "border: green" /
"border: asking"` (`src/StrategyTrainer.cpp:1130-1134`); the border's COLOUR already carries it
(`:601-621`). You asked for the word removed.
Rec: remove the row, and keep the Wrong-stage sentence that names the true count (already in the
prompt) so the verdict is not colour-only.
YOUR CALL: yes 

### E4a-2 · Which keys bind the sign, and does the numpad keep working?
Context: the map binds `Key::Add` → '+' and `Key::Subtract` → '-'
(`src/InputHandler.cpp:1150-1170`). SFML documents `Key::Subtract` as "The - key (minus, **usually
from numpad**)" and `Key::Hyphen` as "The - key (hyphen)" (the main row)
(`/home/william-ament/SFML/include/SFML/Window/Keyboard.hpp:110,122`); `Key::Equal` is "The = key"
(:109) and Shift+Equal is '+' on a US layout. That is why your '-' is dead.
Rec: bind `Hyphen` AND `Subtract` for '-', and `Equal` (the shift-pair) AND `Add` for '+'. The numpad
keeps working; the main row starts working.
YOUR CALL: yes 

### E4a-3 · Is the typed number echoed live while typing, or after Enter?
Context: the box has a typed-buffer row ("You typed: ...", `:1126`) that the panel's CLIP can hide
(`:528-531`). You asked to see what you entered.
Rec: live echo (you can fix a typo before Enter), asserted as a DRAWN row.
YOUR CALL: yes 

### E4a-4 · "Controls and explanation below the asking box" -- move the panel footer, or draw them inside the box?
Context: the controls line is the LAST line of the panel's stack today
(`src/StrategyTrainer.cpp:873`), the bottom of a top-anchored stack, not under the box.
Rec: one named band under the box's own rect, fed by the same row source, so the box and its controls
cannot separate at any size.
YOUR CALL: yes. Leave some empty space in the middle to separate the upper text from the card + action area.

### E4b-1 · With the prompt OFF the strategy buttons vanish -- what does the operator see on each branch?
Context: you asked for the buttons hidden when the NPC prompt is off. The authored switch is
`drill_npc_prompt` + the `M` key; the drill's keyboard answers (H/D/S/P/R) stay bound.
Rec: hide the buttons and show one line "Answers: H/D/S/P/R", so the affordance moves to text.
YOUR CALL: if the npc prompt is off, we don't need to show anything. When the npc prompt is on, show the buttons and let the user answer if there is a basic strategy question. 

### E4b-2 · Does the prompt box grow by padding, or by wrapping the text?
Context: the box's rect comes from a table and the text from a row list; nothing measures one against
the other (your "it doesn't cover the full text"). A box that grows past the panel's clip re-creates
E4a's invisible-row defect.
Rec: pad from the measured text, WRAP at the panel width, derive the height -- never a hand-tuned
width.
YOUR CALL: yes 

### E4b-3 · Does `C` reveal the count for the rest of the shoe, or while held?
Context: `toggleCountRevealed()` flips a flag (`src/StrategyTrainer.cpp:963-970`) and the row is
emitted only under it. Your complaint is that pressing C shows nothing.
Rec: a toggle for the rest of the shoe (press again to hide), which is what the footer's "C:
show/hide the count" already promises.
YOUR CALL: yes

### E4b-4 · Does the reveal also unmask the end-of-shoe summary line?
Context: 0.7's D6b-2 left that line blank while the count is hidden; you asked for the count.
Rec: yes -- one rule: hidden means hidden everywhere, revealed means revealed everywhere.
YOUR CALL: yes


### E4c-1 · BLOCKER: which beat are you missing -- seat-to-seat, per-card, or both?
Context: the NPC action delay EXISTS and is keyed to speed (Slow 2.0 s, Normal 1.0, Fast 0.3,
AutoPlay 0.15, Hyper 0.05 -- `include/Constants.hpp:14-50`, `src/RoundEngine.cpp:167-196`). What
does NOT exist is a beat for the INITIAL DEAL: `src/Game.cpp:2200-2230` deals every seat's opening
cards inside one engine step, and the reveal tween is skipped entirely at Hyper/Gamer
(`GameTiming::animationScale` returns 0.0). "The players hit instantaneously" is most likely that.
Rec: both -- measure the seat-to-seat beat first (it exists), then add the initial-deal beat (it
does not).
YOUR CALL: yes 

### E4c-2 · How many seconds per seat at Normal, so you can count?
Context: a 5-seat table at Normal 1.0 s/seat is 5 s per round; at Slow 2.0 s it is 10 s. You want to
track the running count, so the number is a human's reading speed, not a frame budget.
Rec: Normal 1.0 s/seat (unchanged) with the deal beat added, and Slow as the counting tier. The
report prints the measured before/after round time.
YOUR CALL: yes

### E4c-3 · Does the speed setting also scale the DEAL animation?
Context: 0.7's rule keys the deal animation's scale to `gameSpeed` (`animationScale`), and
Hyper/Gamer deliver no animation at all.
Rec: keep that contract; add the ENGINE beat, leave the animation scale alone.
YOUR CALL: no, it is just the pause time in between actions. we should also give a 5 second pause after the inital deal.

### E4c-4 · A fourth "for counting" speed, or is Slow the counting tier?
Context: the drill has its own Steady/Brisk/Rapid trio on `F`; the table has
Slow/Normal/Fast/AutoPlay/Hyper/Gamer.
Rec: no new tier -- Slow is the counting tier, and the footer says so in words.
YOUR CALL: yes 

### E4d-1 · If the measurement shows the buttons DO hit-test at 1600x900, what else broke?
Context: the click path feeds window pixels into world-unit geometry, so it only matches where
pixels == world (the design size). You said "I was PREVIOUSLY able to click", so something moved.
Candidates: windowed/resized play, 0.7 D8c's scaled panel stack, the prompt gate at
`src/InputHandler.cpp:1061` (an open prompt owns the click).
Rec: the report names the mechanism with the measurement table, and fixes THAT.
YOUR CALL: it works if i enter the basic strategy tool first, but if i go into the counting tool first, and then leave and enter the basic strategy tool, the button clicks don't register. 

### E4d-2 · Should an open prompt keep swallowing the click?
Context: while the count box is open the click IS the fifth play by design (D6c), so the button click
is suspended there. If you had the box open, your click went to the box.
Rec: keep the rule, and make it visible -- the box shows that it owns the input.
YOUR CALL: yes

### E4d-3 · Is "no question is live" said on the panel, as a toast, or both?
Context: `submitAction` is documented as a no-op while no question is live, which is why a key press
is silent.
Rec: one line on the drill's own panel (it is the drill's state), not a toast.
YOUR CALL: yes

### E4d-4 · Do the response buttons get a hover / pressed state?
Context: a click that lands is invisible today, which is why the break was hard to see.
Rec: yes -- hover and pressed, under the tree's U1 rule (hover must not look like selection).
YOUR CALL: yes


---

## GROUP 5 -- THE PANEL AND THE REVIEW SCREEN (9)

### E5a-1 · Does a held arrow repeat at all, and at what rate?
Context: "the up/down keys move too quickly. It jumps to the first or last item in the list, instead
of cycling one by one" (critiques.md:30). The panel's Up/Down are POLLED every frame
(`src/Game.cpp:1472-1499`) at uncapped fps; Left/Right are already edge-triggered (the B6 cure) and
the wheel is capped at 0.15 s (`src/InputHandler.cpp:1896`).
Rec: one tap = one row; a held key repeats at the wheel's 0.15 s cap.
YOUR CALL: yes

### E5a-2 · Is 0.15 s the project-wide key-repeat policy?
Context: E3b-1 asks the same question for the side-bet wager's X/V. Two answers in two manifests is
the duplication class.
Rec: yes -- one named rate cap, used by the wheel, the arrows and the wager keys.
YOUR CALL: yes, in some instances we might want to move faster. I'm open to ideas on how to move from 1 to 500 without taking 10+ seconds of input. 

### E5a-3 · Does the list wrap at the ends?
Context: your words are "cycling one by one". The chooser's rows do NOT wrap (`moveChooserRow`), and a
rules list that teleports from row 1 to the last row is disorienting.
Rec: no wrap; Up at the top stays at the top, asserted.
YOUR CALL: correct

### E5a-4 · Does the panel get the wheel's hover-select parity now that the keys are honest?
Context: the wheel already selects the row under the cursor (`applyMenuRowSelection` on MouseMoved,
`src/InputHandler.cpp:1902`); the arrows now step one row.
Rec: yes, in the same item -- five lines, and the tests exist for the shape.
YOUR CALL: yes

### E5b-1 · What should a click on a review row DO, per row kind?
Context: "I'm unable to click on a shoe and view the history" (critiques.md:16). Today a `Replay` row
opens the replay and every other row STARTS PRACTICE -- a state-changing action from a screen you
call a review screen.
Options: (a) click views the shoe's history, Enter starts practice/replay; (b) keep today's meanings
and fix the hit test; (c) click selects, Enter activates.
Rec: (c) with a visible selection, and "view" for a Replay row. A list you browse should not silently
start a session.
YOUR CALL: c

### E5b-2 · Click activates, or click selects and Enter activates?
Context: the tree's U1 rule is that hover is an affordance and the keyboard selection activates (the
main menu's precedent, `src/InputHandler.cpp:1955-1975`).
Rec: click selects, double-click or Enter activates.
YOUR CALL: yes

### E5b-3 · BLOCKER: what is the top-right text, and is it a feature?
Context: no draw site in `src/` anchors text to the right (`grep -rn "Anchor::Right\|TopRight"
src/*.cpp` is EMPTY) and nothing calls `sf::Window::setTitle`, so the churn is not a felt row.
Candidates: the console/Logger's live status line (it sits at the top of the screen when you run
windowed), the achievement toast (`game.hudState.pendingAchievementName`, cleared only by
`RoundEngine::tick`, which does not run in `AppMode::DailyHistory`), and the harness layout dump's
per-frame rows (`include/LayoutDump.hpp`).
Rec: the coder names it with frame-by-frame evidence; then you choose keep / throttle / gate behind
the harness. Answer this AFTER the leg's first report section exists.
YOUR CALL:

### E5b-4 · Does the review list get a scrollbar affordance at the small sizes?
Context: the bands OVERLAP at worldH 640 (pitch 35.2 vs a 44-tall band) and leave 5.5-unit dead gaps
at 900; the only scroll hint is a centred "rows 1-10 of 24 (PageUp / PageDown)" line.
Rec: a visible page indicator plus the measured bands; no scrollbar widget in this item.
YOUR CALL: yes 

### E5b-5 · Is a click in the gap between rows allowed to do nothing?
Context: with bands measured to the drawn rows there are no gaps; with today's fixed 22-unit bands
there are, and a miss is silent.
Rec: no gaps (the band IS the row), and a miss changes nothing -- asserted both ways.
YOUR CALL: yes 

---

## HOW YOUR ANSWERS GET APPLIED

1. Write the answer on the `YOUR CALL:` line, or reply with the IDs and answers.
2. Before the night, each answer is copied into its manifest's `OPEN_DECISIONS` block as
   `OPERATOR DECISION (2026-12-07): ...`, so the coder records YOUR call in `RESULT_E<x>.md` and the
   postchecks can assert it.
3. An unanswered line is not a free pass: the manifest rule is "record the question and the state of
   play, do not invent a rule", so an unanswered item lands with the question in its report and the
   behaviour unpinned -- which is how 0.7's layout items had to be re-opened.
4. `E4c-1` and `E5b-3` are measurement blockers: if you cannot answer them now, answer them from the
   leg's first report section and the second pass closes them.


---

## GROUP 6 -- NIGHT C (21): the calls your own answers created -- **ANSWERED 21/21 (2026-12-07)**

These were new: your answers asked for five features that had no manifest, so they now have
manifests (`PHASE_E0d/E1c/E1d/E3c/E6a`) and open calls of their own. Context for Q12-Q17 is
`ANSWERS_08.md` sections 2-3. **All 21 are answered** and each answer is written into its manifest
as an `OPERATOR DECISION (2026-12-07, ROUND 2)` block; the three that changed a phase's shape
(Q7, Q11, Q12) are narrated in `ANSWERS_08.md` section 5. Night C has **no open call** blocking a
launch.

### Q1 (E0d) · Does the shake fire for an NPC's refused action, or only the human's?
Context: the refusals all funnel through `Game::logInvalidAction` (`src/Game.cpp:1853, 1861, 1867,
1873, 1883`, `Game::split()` at `:1922`), so arming it there catches both. An NPC refusal is not
the player's action.
Rec: human seat only.
YOUR CALL: only human

### Q2 (E0d) · The deny sound: a new asset, or reuse one that exists?
Context: `assets/sounds/` is win / card / lose / bet / blackjack / chip; `SoundManager::playSound`
(`src/SoundManager.cpp:110-140`) silently ignores an UNregistered event name, so a new cue needs a
name in `Constants::Sound` (`include/Constants.hpp:310-315`) + a file. `tools/` has no audio
generator, so a new .wav means a checked-in stdlib-only script writes it.
Rec: a new `deny.wav` (short low blip) -- `lose.wav` already means "the round was lost".
YOUR CALL: yes

### Q3 (E0d) · The shake's shape?
Context: it is a draw-time x-offset on the seat's fan; the felt is in scaled world units, so
pixels do not survive resizing. E2a/E2b/E3a assert the layout, so the offset must return to 0.
Rec: ±4 world units, 3 cycles in 0.5 s, decaying, horizontal ("back and forth").
YOUR CALL: yes

### Q4 (E0d) · Which refusals shake -- the two you named, or every refused human action?
Context: you named a split at max hands and double-after-split off. The choke point also carries:
hit on a finished hand, double on a split ace, double with < 2 cards, "cannot afford the bet".
Rec: every refused human action at the choke point -- one rule, no exceptions to remember.
YOUR CALL: yes 

### Q5 (E0d) · Is 0.5 s fixed at every speed (Slow .. Hyper/Gamer)?
Rec: fixed -- feedback, not pacing. (Your E4c-3 answer made speed = pause time between actions.)
YOUR CALL: yes 

### Q6 (E0d) · Does a mouse click on a disabled control shake too, or only the key path?
Context: the drill's response buttons are E4b/E4d's surface; the felt's buttons are the pause/rules
rows.
Rec: both -- the cue is about the refusal, not the device.
YOUR CALL: yes

### Q7 (E1c) · Which modes show "You Lose. Restart?"
Context: the Daily runs a FIXED stack and ignores custom rules (`include/DailyChallenge.hpp:99`);
the tournament ends with a leaderboard (`src/GameRenderer.cpp:1163`); the drills reseed their own
practice stack (`include/DrillScorer.hpp:136`).
Rec: the regular table and the Daily. Not the tournament, not practice, not the drills.
YOUR CALL: not the daily either. only on the regular table. if a player cannot bet anymore during the daily challenge, the challenge imediately ends.

### Q8 (E1c) · Does the restart reset the STACK only, keeping career stats / shoe history /
achievements?
Context: `PlayerStats` (`include/GameRecord.hpp:37-71`) is the career record written to the profile;
the stack is `Player::getBankroll()`; the default is `Constants::GameConfig::STARTING_BANKROLL =
10000` (`include/Constants.hpp:329`).
Rec: stack only.
YOUR CALL: yes

### Q9 (E1c) · Is `numRestarts` career (saved), session, or both?
Rec: career int in `PlayerStats`, printed on the stats dashboard (`include/StatsDashboard.hpp`,
`include/ModeStatsLabels.hpp`).
YOUR CALL: career

### Q10 (E1c) · The prompt's rows: one "Restart", or "Yes"/"No"?
Context: your Escape rule (critiques.md:38) says Escape closes a pop-up, so a two-row dialog has a
consistent key story.
Rec: Yes / No, default on No, Enter activates, Escape closes.
YOUR CALL: okay

### Q11 (E3c) · How does typing start, and does the side bet get a field?
Context: the tree's text fields are `sf::Event::TextEntered` at `src/InputHandler.cpp:1465-1500`
(name entry) and `:1502-1580` (shoe code); both are their own screens.
Rec: type digits straight at the betting state for the main bet; `T` opens a field for the side bet.
YOUR CALL: the side bet doesn't need that functionality, the limits are low enough that we don't need a digit entry field.

### Q12 (E3c) · The main bet's coarse step sizes and their keys?
Context: your "1 to 500 without 10+ seconds" (E5a-2). A 1-chip step at 0.075 s is 37 s for 499
steps; Shift/Ctrl presses are 20 and 5.
Rec: Shift = +25, Ctrl = +100, plus typed entry.
YOUR CALL: shift +100, no ctrl, plus typed entry. 

### Q13 (E6a) · The pause screen's rows inside each activity?
Context: the felt's pause rows are `pauseMenuItems()` (`src/GameRenderer.cpp:1316-1322`); the
trainer, tournament, stats, achievements, rules, sim setup and history screens have no pause today
-- their Escape goes to `returnToMainMenu` (`src/InputHandler.cpp:176-201`).
Rec: Resume / Restart / Quit to menu, with the middle row named per activity.
YOUR CALL: yes 

### Q14 (E6a) · Does pausing freeze the tournament clock and a drill's question timer?
Rec: yes, both. A timed tournament that keeps running behind a pause menu is a fairness bug.
YOUR CALL: yes 

### Q15 (E6a) · Which screens are "submenus" that go back a step, and where does back land?
Context: your words (critiques.md:37) are "on the main menu, or in a sub menu, escape should close
the menu and go back a step".
Rec: back to the screen it opened from, not always the main menu.
YOUR CALL: yes

### Q16 (E6a) · Does the window's X button show "Quit Game?", or save-then-quit as today?
Context: every exit route already saves via `Game::persistOnExit()` (the B7 choke point,
`Game.cpp:269-271`).
Rec: X saves and quits; the dialog is your word for the Escape key.
YOUR CALL: yes

### Q17 (E5a / E3b) · Confirm the ONE repeat policy with TWO rates.
Context: the wheel's cap is 0.15 s (`src/InputHandler.cpp:1896`); your E3b-1 answer is "2x as
fast" for steppers. Two numbers in one named policy, one header.
Rec: LIST rate 0.15 s (row arrows, the wheel), FINE rate 0.075 s (wager steppers).
YOUR CALL: yes

### Q18 (E0c) · The "hit on soft 21" custom rule: default, and its behaviour in the Daily?
Context: the Daily ignores the player's custom rules (`include/DailyChallenge.hpp:99`,
`include/SessionLifecycle.hpp:78`); a pre-existing profile must still load, so the json field is
additive.
Rec: default OFF (today's shipped behaviour); inert in the Daily.
YOUR CALL: yes 

### Q19 (E1d) · The Lab's run: chunked with progress, or synchronous?
Context: `Simulator` offers both (`include/Simulator.hpp:161-182`); the 0.5 screen uses the chunked
path and prints percentiles / time-to-double.
Rec: chunked, with the progress lines -- a 100,000-hand synchronous run freezes the window.
YOUR CALL: yes

### Q20 (E1d) · Delete the stub pricing ladder, or keep `demoSummary()` as a fixture?
Context: `tests/test_sim_lab_surface.cpp` builds `RunSummary` rows today; the ladder is
`src/SimLabSurface.cpp:533`.
Rec: delete the pricing path; keep a fixture only if a named test needs it.
YOUR CALL: yes

### Q21 (E5b-3) · The top-right text -- keep it, throttle it, or gate it behind the harness?
Context: this is the one open blocker. The leg instruments the region for ~30 frames (harness dump
ON and OFF) and prints each draw site with its rect and per-frame delta, then stops here. Plan:
`ANSWERS_08.md` section 6.
Rec: answer from the leg's first report section -- the second pass closes it.
YOUR CALL: yes

