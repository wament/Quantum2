# 0.8 OPERATOR DECISION SHEET -- every OPEN_DECISIONS, organized, with the context each needs

64 open decisions across 16 manifests (`grep -c '^### E' DECISIONS_08.md` = 64, 2026-12-07). Answer
inline on the `YOUR CALL:` line, or reply with the
IDs. Each answer gets written into that manifest's `OPEN_DECISIONS` block as
`OPERATOR DECISION (2026-12-07): ...` before the leg runs, so the coder RECORDS your call in
`RESULT_E<x>.md` instead of inventing one. Every citation below was read off the tree at
`3441873` (2026-12-07). `Rec:` is my recommendation, not a decision -- every line is yours.

Two of these are BLOCKERS, flagged inline: **E4c-1** (what "the gameplay speed has no effect"
means, critiques.md:26) and **E5b-3** (the top-right redraw, critiques.md:16). Both are measurement
questions: the code the report implies already exists (`GameTiming::npcActionDelay`, the review
screen's click path), so a leg that guesses will "fix" something that is not the defect.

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
YOUR CALL:

### E0a-2 · Name the stand predicate by equality or by range?
Context: `total == 17 && isSoft` reads as the rule; `total <= 17` reads as a range, and a range that
reaches 16 changes a HARD answer.
Rec: equality on the soft side, an explicit bound on the hard side.
YOUR CALL:

### E0a-3 · Can a soft total above 17 ever be in a position to draw?
Context: under S17 and H17 a soft 18+ cannot legally draw. The report should say so in one line.
Rec: state it and assert it with a case.
YOUR CALL:

### E0b-1 · When the book says DOUBLE and the double is refused, what does the NPC play?
Context: the fall-through to `hit()` is the defect (critiques.md:35: soft 18 vs dealer 3 after an
initial hit). Soft 18 vs 2-6 is DOUBLE, and if you cannot double the answer is STAND.
Options: (a) re-ask the book for the NO-DOUBLE answer (soft 18 vs 2-6 → stand); (b) keep the play
and log; (c) stand whenever a double fails.
Rec: (a) -- one function (`basicStrategyNoDouble`) used by the fall-through.
YOUR CALL:

### E0b-2 · Does a SPLIT that cannot be re-split fall back the same way?
Context: the max-splits branch already answers with the non-pair play; the double branch does not.
Your words cover the double only.
Rec: route both through the new function, so "the answer after the action failed" is one rule.
YOUR CALL:

### E0b-3 · Do the tournament aggressions fall back too?
Context: "split tens" and "double any hard 8" answer before the book; under (a) a failed double on
a hard 8 vs 10 answers STAND, which is tournament-visible.
Rec: yes. A tournament that tells an NPC to double and then lets it hit is the same bug with a
scoreboard.
YOUR CALL:

### E0b-4 · Does the human advisor's hint name the fallback play?
Context: `hudState.basicStrategyHint` prints the book's answer; today it can name a play you cannot
make (the double is unavailable).
Rec: yes -- the hint says what to do NOW, with the reason.
YOUR CALL:

YOUR CALL:

### E0c-1 · Force the stand at exactly 21, or at 21 and above?
Context: critiques.md:9. `hit()` already refuses past 21 (the bust path).
Rec: `>= 21` for the gate (one rule, no gap), with the 21 case carrying the tests.
YOUR CALL:

### E0c-2 · After a split hand reaches 21, does the round advance by itself?
Context: "instead of forcing me to stand, and moving onto the next hand, I was able to hit"
(critiques.md:9) reads as auto-advance. A seat with a second hand still has to play it.
Options: (a) auto-advance that hand and move on; (b) mark it stood and wait for input on the OTHER
hand only.
Rec: (b) -- auto-advance the finished hand, never skip a live hand's input.
YOUR CALL:

### E0c-3 · Does the same rule close DOUBLE?
Context: "you cannot hit or double, and it is not a natural blackjack so it doesn't pay 3:2"
(critiques.md:9). A two-card 21 from a SPLIT is not a natural; a two-card 21 from the deal is.
Rec: yes for the split hand; a dealt natural keeps 3:2 and its rule-set's double.
YOUR CALL:

### E0c-4 · What does the felt say when a hand is auto-stood?
Context: your complaint is silent permission. `drawStatusLabel` exists for exactly this.
Rec: one status word ("STAND"), no modal.
YOUR CALL:

### E1a-1 · What is "all in"?
Context: `Game::availableToBet()` (stack minus chips on the table) vs `Player::getBankroll()` (the
raw stack). Once a bet is down these differ, and the gate must name one.
Rec: all-in = the clamp fired (the wager was cut to what the seat could cover); the label lives
while that is true.
YOUR CALL:

### E1a-2 · A wager over the stack: clamp, or refuse?
Context: "it should automatically clamp to their bankroll (all in)" (critiques.md:11). Today the key
clamps and the commit gate refuses, so the bet lands at a number you did not ask for, or not at all.
Rec: clamp and place, and show the new number.
YOUR CALL:

### E1a-3 · A stack BELOW the table minimum: clamp and accept, refuse and say so, or fold forward?
Context: a 15-chip stack at a 25 minimum. Clamping breaks the minimum; refusing strands the seat.
Rec: allow the below-minimum all-in for that hand -- the minimum bounds the game, it should not lock
a player out of it.
YOUR CALL:

### E1a-4 · Who gets the red ALL IN label, and for how long?
Context: "add the 'all in' text in red by their bankroll" (critiques.md:11). The seat label is built
in one place (`src/GameRenderer.cpp:699`, which E2a moves).
Rec: every seat that is all-in, from the first frame of the round to its end; NPC seats included.
YOUR CALL:

### E1a-5 · Is a seat at 0 chips barred from DOUBLE and SPLIT absolutely?
Context: "If a player is all in on a hand, (bankroll == 0), they cannot double or split"
(critiques.md:12). A SPLIT needs a second stake; a DOUBLE needs an equal one.
Rec: yes, gated in the ENGINE (the action is unavailable, not merely unbound), and the UI says why.
YOUR CALL:

YOUR CALL:

### E1b-1 · What window does the Lab's edge get asserted inside?
Context: "+- ~2%" is your words for blackjack (critiques.md:33). A 10,000-hand seeded run's realised
edge has real variance, so a tight window makes a flaky test.
Rec: name the hand count AND the window together (e.g. 100,000 hands, |edge| <= 2.5%) and pin the
seed.
YOUR CALL:

### E1b-2 · What does ruin do in a simulation run?
Context: today the run refills the bankroll mid-run (`bankroll = summary.startingBankroll`) -- the
silent reset that makes the numbers meaningless.
Options: (a) stop the run and report the hand it died on; (b) keep running with the seat dead and
report the peak; (c) count busts across the run's seeds and report the bust rate.
Rec: (a) + (c).
YOUR CALL:

### E1b-3 · Is the plotted series bankroll or net?
Context: the axis says "Bankroll", the data is net profit (0.7's D8b rubric scored this plot against
the LABEL).
Rec: plot net and label it "Net (chips)"; keep a bankroll line only if the axis says so.
YOUR CALL:

### E1b-4 · Does the 0.5 simulator's progress UI come with the engine swap?
Context: the simulator has percentile and time-to-double reporting the Lab lacks. Doing both in one
round is a big scope; leaving it silent means two engines forever.
Rec: swap the engine now; name the progress UI as a follow-up item.
YOUR CALL:

---

## GROUP 2 -- THE FELT'S TEXT STACK (11)

### E2a-1 · "~20 pixels" in which unit?
Context: the seat label's offset is a literal `+ 160.f` at `src/GameRenderer.cpp:700` in the felt's
world units, while the summary's is `CARD_HEIGHT + 120.f` mixing a card constant with world units.
Your words say pixels; the felt scales (the view is a design-world rect, `kDesignWorldHeight`).
Rec: 20 WORLD units at the design height, i.e. `20 * world.y / kDesignWorldHeight` -- it reads as
20 px at 900 and shrinks with the felt, which is what "move it down" looks like at every size.
YOUR CALL:

### E2a-2 · Summary above the name: one row per seat, or one band above the table?
Context: six seats each need a summary row above their name. At 1024x640 the seat lanes are close
and the summary text is long ("You 19 vs Dealer 20 -- LOSE").
Rec: keep it per seat, and let the row SHRINK to a short form ("LOSE -25") at the small sizes, with
the long form at 1600x900. The alternative (one band) hides which seat lost.
YOUR CALL:

### E2a-3 · Does the "YOUR TURN" marker move with the name?
Context: it is anchored to the same seat at `src/GameRenderer.cpp:708`. If the name moves down 20
and the marker stays, the marker sits in the gap.
Rec: yes -- one row table (E2a's whole point).
YOUR CALL:

### E2a-4 · Confirm the summary's fade timer is untouched (5 s Normal, 2 s Fast, 0.3 s Hyper).
Context: `GameTiming::SUMMARY_*`. You asked for the row to MOVE, not to live longer.
Rec: untouched; the report states the numbers.
YOUR CALL:

### E2b-1 · Where do a SPLIT seat's totals go?
Context: a seat with 2+ hands has one total per hand, drawn over each fan today. Your words: "below
their player name", singular, for a single-hand seat.
Options: (a) one total per hand, in a row under the name (they line up, and a two-hand seat gets two
rows); (b) one total per hand under that hand (the current anchor, moved below the fan); (c) one
total per seat, summed.
Rec: (a) for the seat's rows, with the pill's extra bottom pad doing the clearance work.
YOUR CALL:

### E2b-2 · How much extra length on the pill's bottom, and in which unit?
Context: `totalPillRect` pads 4 top / 4 bottom today; the card that reaches up behind the number is
the crowding you saw.
Rec: bottom pad 8 (double the top), in the same scaled unit E2a picks, with the top pad unchanged.
YOUR CALL:

### E2b-3 · Does the status word move with the total?
Context: "BUSTED"/"BLACKJACK!"/"YOUR TURN" are anchored to the hand today
(`drawStatusLabel`, `src/GameRenderer.cpp:703-712`).
Rec: yes -- the seat's rows are one table; the status sits beside the name row, not on top of the
total.
YOUR CALL:

### E2b-4 · Does the dealer get the same taller pill?
Context: your words are "for the players". The dealer's total is right-aligned flush left of the
cards (`:579`), a different convention.
Rec: the same bottom pad (the crowding is the same shape), the same position (no move).
YOUR CALL:

### E2c-1 · "Just above the controls text" -- above which row?
Context: the bottom band's residents are the main hints at `controlsY-30`, the side-bet hint at
`controlsY-14`, and the paytable at `controlsY-46` (`src/GameRenderer.cpp:1061-1075`). The banner is
three rows tall (22/16/16 pt).
Options: (a) above the whole block (needs ~3 rows of room); (b) above the first hint row only
(~16 units of room at 1024x640 -- tight).
Rec: (a), and E3a's paytable moves to the bottom-RIGHT in the same sprint, which frees the left
column. Measure the squeeze at 1024x640.
YOUR CALL:

### E2c-2 · Where does the COMPLETE variant's "Press R for the main menu" go?
Context: today it is the banner's third row; the daily summary screen
(`AppMode::DailySummary`) is the other place it can live.
Rec: keep it in the band (one place to look), and keep the summary screen's own row.
YOUR CALL:

### E2c-3 · Centre the banner on the felt's centre line, or the window's?
Context: it uses `window.getSize().x / 2` today; the arc's centre is the felt's centre, and at the
HUD insets those are not the same x.
Rec: the felt's centre -- the banner belongs to the table, not the frame.
YOUR CALL:


---

## GROUP 3 -- THE SIDE BET (8)

### E3a-1 · Which side gets the Name/Bet/Result block?
Context: you asked for the paytable in the bottom-RIGHT corner and the side-bet text "to the side,
left aligned, 3 rows". Two blocks cannot share one corner.
Rec: paytable bottom-right (your words), the 3-row block on the LEFT column (where the controls
hints already live, and where E2c's banner will not reach).
YOUR CALL:

### E3a-2 · The paytable list: all tiers, or the tiers that fit the corner?
Context: 21+3 pays 7 tiers, PerfectPairs fewer; the corner at 1024x640 has room for roughly 4-5 rows
at 12 pt.
Options: (a) all tiers, smaller type; (b) the tiers that fit, with "more" on hover/Enter; (c) two
columns of tiers.
Rec: (a) with the row pitch computed from the corner's height (the tree's own cure: derive the pitch
and clip, never shrink the type past the legibility floor).
YOUR CALL:

### E3a-3 · One side-bet block for a split seat, or one per hand?
Context: `Hand` carries a per-hand side bet; `hudState` carries the aggregate.
Rec: one block, aggregate, labelled with the count when a seat has two hands -- two blocks in one
corner is the overlap the guard will punish.
YOUR CALL:

### E3a-4 · What does the Result row say for a push and for an unresolved bet?
Context: the rows come from one helper (`sidebet::rowsFor`); "not resolved yet" is a real state
(the bet is placed, the hand is not over).
Rec: `Result: --` while unresolved, `PUSH` on a tie, and the payout (`+15 (5:1)`) on a win.
YOUR CALL:

### E3b-1 · How fast does a held key repeat, and at what top speed?
Context: "If you hold it, it will increase quickly" (critiques.md:7). The tree's only rate cap is the
wheel's 0.15 s (`src/InputHandler.cpp:1896`); the X/V cases today run at the OS auto-repeat rate
with no cap.
Rec: the same 0.15 s cap, i.e. ~6 steps/s, so 1 → 100 takes ~16.5 s of holding. State it in the
hint's wording ("X/V raise/lower by 1 (hold to repeat)").
YOUR CALL:

### E3b-2 · Does the MAIN wager's step change to 1 too?
Context: `bettingControlsHint()` advertises the same X/V idiom for the main bet, which steps by 10
today. Your line 7 says "For the side bet wager".
Options: (a) side bet only, main stays 10; (b) both to 1; (c) both to 1 with a 10-step on Shift.
Rec: (a) for this item, and a named follow-up for the main bet -- 1 is slow at a 500-chip stack,
which is why the main bet is 10.
YOUR CALL:

### E3b-3 · The maximum: 100 absolute, or `min(100, table max, stack)`?
Context: you said "The maximum is 100. The minimum is 1." The commit gate (`Game::placeSideBet`)
already refuses more than the stack covers.
Rec: `min(100, stack)` -- the spec cap and the seat cap coexist, lowest wins, and the felt shows the
number you landed on.
YOUR CALL:

### E3b-4 · Does a click on the side-bet block step the wager?
Context: E3a's block is a label today; the tree's authored Spec shape gives a control a rect and a
click meaning (`valuecontrol::clickAction`).
Rec: yes, +/- on the left/right half, one step (1) per click -- the same numbers as the keys.
YOUR CALL:

YOUR CALL:

---

## GROUP 4 -- THE DRILLS (16)

### E4a-1 · With the "border: asking" word gone, is colour alone the verdict?
Context: the box's third row is the developer shorthand `"border: red" / "border: green" /
"border: asking"` (`src/StrategyTrainer.cpp:1130-1134`); the border's COLOUR already carries it
(`:601-621`). You asked for the word removed.
Rec: remove the row, and keep the Wrong-stage sentence that names the true count (already in the
prompt) so the verdict is not colour-only.
YOUR CALL:

### E4a-2 · Which keys bind the sign, and does the numpad keep working?
Context: the map binds `Key::Add` → '+' and `Key::Subtract` → '-'
(`src/InputHandler.cpp:1150-1170`). SFML documents `Key::Subtract` as "The - key (minus, **usually
from numpad**)" and `Key::Hyphen` as "The - key (hyphen)" (the main row)
(`/home/william-ament/SFML/include/SFML/Window/Keyboard.hpp:110,122`); `Key::Equal` is "The = key"
(:109) and Shift+Equal is '+' on a US layout. That is why your '-' is dead.
Rec: bind `Hyphen` AND `Subtract` for '-', and `Equal` (the shift-pair) AND `Add` for '+'. The numpad
keeps working; the main row starts working.
YOUR CALL:

### E4a-3 · Is the typed number echoed live while typing, or after Enter?
Context: the box has a typed-buffer row ("You typed: ...", `:1126`) that the panel's CLIP can hide
(`:528-531`). You asked to see what you entered.
Rec: live echo (you can fix a typo before Enter), asserted as a DRAWN row.
YOUR CALL:

### E4a-4 · "Controls and explanation below the asking box" -- move the panel footer, or draw them inside the box?
Context: the controls line is the LAST line of the panel's stack today
(`src/StrategyTrainer.cpp:873`), the bottom of a top-anchored stack, not under the box.
Rec: one named band under the box's own rect, fed by the same row source, so the box and its controls
cannot separate at any size.
YOUR CALL:

### E4b-1 · With the prompt OFF the strategy buttons vanish -- what does the operator see on each branch?
Context: you asked for the buttons hidden when the NPC prompt is off. The authored switch is
`drill_npc_prompt` + the `M` key; the drill's keyboard answers (H/D/S/P/R) stay bound.
Rec: hide the buttons and show one line "Answers: H/D/S/P/R", so the affordance moves to text.
YOUR CALL:

### E4b-2 · Does the prompt box grow by padding, or by wrapping the text?
Context: the box's rect comes from a table and the text from a row list; nothing measures one against
the other (your "it doesn't cover the full text"). A box that grows past the panel's clip re-creates
E4a's invisible-row defect.
Rec: pad from the measured text, WRAP at the panel width, derive the height -- never a hand-tuned
width.
YOUR CALL:

### E4b-3 · Does `C` reveal the count for the rest of the shoe, or while held?
Context: `toggleCountRevealed()` flips a flag (`src/StrategyTrainer.cpp:963-970`) and the row is
emitted only under it. Your complaint is that pressing C shows nothing.
Rec: a toggle for the rest of the shoe (press again to hide), which is what the footer's "C:
show/hide the count" already promises.
YOUR CALL:

### E4b-4 · Does the reveal also unmask the end-of-shoe summary line?
Context: 0.7's D6b-2 left that line blank while the count is hidden; you asked for the count.
Rec: yes -- one rule: hidden means hidden everywhere, revealed means revealed everywhere.
YOUR CALL:

YOUR CALL:

### E4c-1 · BLOCKER: which beat are you missing -- seat-to-seat, per-card, or both?
Context: the NPC action delay EXISTS and is keyed to speed (Slow 2.0 s, Normal 1.0, Fast 0.3,
AutoPlay 0.15, Hyper 0.05 -- `include/Constants.hpp:14-50`, `src/RoundEngine.cpp:167-196`). What
does NOT exist is a beat for the INITIAL DEAL: `src/Game.cpp:2200-2230` deals every seat's opening
cards inside one engine step, and the reveal tween is skipped entirely at Hyper/Gamer
(`GameTiming::animationScale` returns 0.0). "The players hit instantaneously" is most likely that.
Rec: both -- measure the seat-to-seat beat first (it exists), then add the initial-deal beat (it
does not).
YOUR CALL:

### E4c-2 · How many seconds per seat at Normal, so you can count?
Context: a 5-seat table at Normal 1.0 s/seat is 5 s per round; at Slow 2.0 s it is 10 s. You want to
track the running count, so the number is a human's reading speed, not a frame budget.
Rec: Normal 1.0 s/seat (unchanged) with the deal beat added, and Slow as the counting tier. The
report prints the measured before/after round time.
YOUR CALL:

### E4c-3 · Does the speed setting also scale the DEAL animation?
Context: 0.7's rule keys the deal animation's scale to `gameSpeed` (`animationScale`), and
Hyper/Gamer deliver no animation at all.
Rec: keep that contract; add the ENGINE beat, leave the animation scale alone.
YOUR CALL:

### E4c-4 · A fourth "for counting" speed, or is Slow the counting tier?
Context: the drill has its own Steady/Brisk/Rapid trio on `F`; the table has
Slow/Normal/Fast/AutoPlay/Hyper/Gamer.
Rec: no new tier -- Slow is the counting tier, and the footer says so in words.
YOUR CALL:

### E4d-1 · If the measurement shows the buttons DO hit-test at 1600x900, what else broke?
Context: the click path feeds window pixels into world-unit geometry, so it only matches where
pixels == world (the design size). You said "I was PREVIOUSLY able to click", so something moved.
Candidates: windowed/resized play, 0.7 D8c's scaled panel stack, the prompt gate at
`src/InputHandler.cpp:1061` (an open prompt owns the click).
Rec: the report names the mechanism with the measurement table, and fixes THAT.
YOUR CALL:

### E4d-2 · Should an open prompt keep swallowing the click?
Context: while the count box is open the click IS the fifth play by design (D6c), so the button click
is suspended there. If you had the box open, your click went to the box.
Rec: keep the rule, and make it visible -- the box shows that it owns the input.
YOUR CALL:

### E4d-3 · Is "no question is live" said on the panel, as a toast, or both?
Context: `submitAction` is documented as a no-op while no question is live, which is why a key press
is silent.
Rec: one line on the drill's own panel (it is the drill's state), not a toast.
YOUR CALL:

### E4d-4 · Do the response buttons get a hover / pressed state?
Context: a click that lands is invisible today, which is why the break was hard to see.
Rec: yes -- hover and pressed, under the tree's U1 rule (hover must not look like selection).
YOUR CALL:

YOUR CALL:

---

## GROUP 5 -- THE PANEL AND THE REVIEW SCREEN (9)

### E5a-1 · Does a held arrow repeat at all, and at what rate?
Context: "the up/down keys move too quickly. It jumps to the first or last item in the list, instead
of cycling one by one" (critiques.md:30). The panel's Up/Down are POLLED every frame
(`src/Game.cpp:1472-1499`) at uncapped fps; Left/Right are already edge-triggered (the B6 cure) and
the wheel is capped at 0.15 s (`src/InputHandler.cpp:1896`).
Rec: one tap = one row; a held key repeats at the wheel's 0.15 s cap.
YOUR CALL:

### E5a-2 · Is 0.15 s the project-wide key-repeat policy?
Context: E3b-1 asks the same question for the side-bet wager's X/V. Two answers in two manifests is
the duplication class.
Rec: yes -- one named rate cap, used by the wheel, the arrows and the wager keys.
YOUR CALL:

### E5a-3 · Does the list wrap at the ends?
Context: your words are "cycling one by one". The chooser's rows do NOT wrap (`moveChooserRow`), and a
rules list that teleports from row 1 to the last row is disorienting.
Rec: no wrap; Up at the top stays at the top, asserted.
YOUR CALL:

### E5a-4 · Does the panel get the wheel's hover-select parity now that the keys are honest?
Context: the wheel already selects the row under the cursor (`applyMenuRowSelection` on MouseMoved,
`src/InputHandler.cpp:1902`); the arrows now step one row.
Rec: yes, in the same item -- five lines, and the tests exist for the shape.
YOUR CALL:

### E5b-1 · What should a click on a review row DO, per row kind?
Context: "I'm unable to click on a shoe and view the history" (critiques.md:16). Today a `Replay` row
opens the replay and every other row STARTS PRACTICE -- a state-changing action from a screen you
call a review screen.
Options: (a) click views the shoe's history, Enter starts practice/replay; (b) keep today's meanings
and fix the hit test; (c) click selects, Enter activates.
Rec: (c) with a visible selection, and "view" for a Replay row. A list you browse should not silently
start a session.
YOUR CALL:

### E5b-2 · Click activates, or click selects and Enter activates?
Context: the tree's U1 rule is that hover is an affordance and the keyboard selection activates (the
main menu's precedent, `src/InputHandler.cpp:1955-1975`).
Rec: click selects, double-click or Enter activates.
YOUR CALL:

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
YOUR CALL:

### E5b-5 · Is a click in the gap between rows allowed to do nothing?
Context: with bands measured to the drawn rows there are no gaps; with today's fixed 22-unit bands
there are, and a miss is silent.
Rec: no gaps (the band IS the row), and a miss changes nothing -- asserted both ways.
YOUR CALL:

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

