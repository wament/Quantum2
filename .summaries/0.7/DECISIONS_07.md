# 0.7 OPERATOR DECISION SHEET -- every OPEN_DECISIONS, organized, with the context each needs

38 decisions across 16 manifests. Answer inline on the `YOUR CALL:` line, or reply with the IDs.
Each answer gets written into that manifest's `OPEN_DECISIONS` block as
`OPERATOR DECISION (2026-11-28): ...` before launch, so the coder RECORDS your call in
`RESULT_D<x>.md` instead of inventing one. Every citation below was re-checked against the tree on
2026-11-28. `Rec:` is my recommendation, not a decision -- every line is yours.

## THE KEY MAP (measured from `src/InputHandler.cpp`, 2026-11-28)

Bound anywhere in the file: `Backspace C D Down Enter Escape G H I Left N P PageDown PageUp R
Right S Space Tab Up V W X Y Z`.
**Never bound (free in every mode): `A B E F J K L M O Q T U`.**
Per handler:
- **Simulation Lab** (`:306-362`, its own `case AppMode::Simulation:` at `:339`): Up Down W S
  Left Right Enter Space Escape. Everything else is free on the Lab's screens.
- **Trainer / drill** (`:717-840`): Up Down Space Enter Escape, plus the five plays
  **H S D P Y R** (`:823-829`).
- **Replay modes** (`:845-960`): Left Right Up Down S Escape (`:921-946`); **H and R are the
  fork-branch keys in the adjacent `ReplayFork` mode** (`:862-866`), so binding H/R in replay gives
  those letters two meanings across two modes you reach from the same menu.
- The Lab's results footer says the promise in words today:
  `"Enter: re-run same seed   Esc: main menu   results are not saved"` (`src/GameRenderer.cpp:2333`).
  Any key change here MUST rewrite that string.

---

## GROUP 1 -- KEYS AND SEEDS (5)

### D2a-1 · Which key re-runs the seed printed on screen?
Context: Enter/Space on the Lab's results screen re-runs the SAME seed (`src/InputHandler.cpp:331-342`,
whose comment records C2a's choice), seeded by `simlabSeedFor(hands, decks, bankroll, policy)`
(`src/Game.cpp:614-622`). D2a flips Enter to a NEW seed, so "repeat this exact seed" needs its own
key, and the footer at `src/GameRenderer.cpp:2333` must be rewritten.
Options: (a) `T` -- free in every mode; (b) `R` -- mnemonic, free in the Lab, but R is a fork-branch
key (`:866`) and D7b wants R = "round"; (c) `Shift+Enter` -- no new letter, easy to miss.
Rec: (a). Footer becomes `Enter: new seed   T: repeat this seed   Esc: main menu`.
YOUR CALL:
re-running the same shoe never gives us a different result, so I don't know why it exists to begin with. Lets remove that functionality and then bind the open R key to running the sim with the same settings, but a new shuffle seed. The new shuffle seed is how we can get a variety of data. We also will need to record the stats of each simulation run. We do not need to save the action tree.


### D2a-2 · How is a NEW seed minted?
Context: the seed is a pure function of the setup today, so the same setup always deals the same
shoe (`src/SimLabSurface.cpp:254` `shuffleWithSeed(seed)`, multi-shoe `seed + 1u + shoes` at `:309`).
Options: (a) a run counter over the same setup -- `seed + runIndex`, so a session's runs are
reproducible as a series (run 3 is always the same shoe); (b) a monotonic draw from the session RNG
-- never reproducible; (c) a counter, and print `seed #N` on screen.
Rec: (a)+(c) -- "run it five times and average" is the Lab's purpose, and a series you can replay
is the difference between an experiment and a slot machine.
YOUR CALL:
i like the idea of a + c

### D6b-1 · Which key reveals the hidden count in the counting drill?
Context: the drill prints the count from the first card -- `live.countLabel() + ": " + trueCount +
" (running " + runningCount + ")"` at `src/StrategyTrainer.cpp:525-526`, drawn at `:314-330`. The
drill's handler owns H S D P Y R (the plays), Space/Enter/Escape/Up/Down (`:762-834`), so the reveal
key must not collide with a play.
Options: (a) `C` -- mnemonic; bound in other modes (`:1240`, `:1778`) but NOT in the drill's
handler, so it is free here; (b) `T` -- free globally, one reveal key app-wide; (c) `Tab` -- free in
the drill (Tab is the dashboard's tab key at `:1394`).
Rec: (a) `C` in the drill, named in the footer. Pick (b) if you want one key that means "reveal"
everywhere.
YOUR CALL: i like option a, using the "C" key.

### D7b-1 · "H" walks player by player -- what does it do at a round's very end?
Context: the operator specified the mid-shoe sequence; the boundaries are open. In `ReplayPlaying`
the handler binds Left/Right/Up/Down/S/Escape (`:921-946`); H and R are free there, and are the
fork-branch keys in `ReplayFork` (`:862-866`).
Options: (a) advance to the next round's first ACTION point (skips the deal); (b) advance to the
next round's START (you see the deal); (c) advance to the next round's dealer up-card.
Rec: (b) -- the deal is where the count moves; skipping it loses the thing you are replaying for.
YOUR CALL: b

### D7b-2 · What does "R" do at the shoe's end?
Options: (a) stop and say so; (b) wrap to the shoe's start; (c) do nothing.
Rec: (a) -- a replay is a record, not a loop, and silence at the end reads as a bug.
YOUR CALL: a

---

## GROUP 2 -- BEHAVIOUR AND MEANING (14)

### D3a-1 · Must a leak row whose action is a split NAME the pair?
Context: the ledger rebuilds rows from the FINISHED hand, so a split hand's printed total is the
post-split pair (`src/StatsDashboard.cpp:571-576`), and `appendSituationLabel` (`:640-649`) prints a
bare total when `wasPair` is false -- the mechanism behind "15 vs 2, you split". D3a fixes the
reconstruction; this is the wording on top of the fix.
Options: (a) `pair 7,7 vs 2`; (b) the total only, `15 vs 2`, once 15 is a real pair; (c) both,
`pair 7,7 (15) vs 2`.
Rec: (c) -- the strategy chart is keyed on the TOTAL, so hiding it makes the row unverifiable against
the chart the row is grading you with.
YOUR CALL: I think I agree with C but I Want to clarify. Splitting 7,7 against 2 is the right decision, if the first hand got an 8 (15 total) against a 2, and then stands. That is the correct action. The leak row should not be incorrectly classifying these as mistakes. Also when splitting aces, if they both get 10s, the "soft 21" is forced to stand. There is not reason it should be recorded as a leak.
FINDINGS (2026-11-28, measured -- these turn the clarification into two new items):
1. The row's exact wording is `src/StatsDashboard.cpp:679-682`:
   `"<situation>   you <actionTaken>, <correctAction> was right   <dollars> at $ <stake>"`, plus
   `" N plays"` when `leak.plays > 1`. So the operator's example renders as
   `15 vs 2   you split, stood was right   -$50 at $100` -- two action words in one clause, reading
   as an accusation, over a situation that is the POST-SPLIT pair. D3a fixes the situation; the
   wording is a separate seam.
2. `DeviationRecord` (`include/GameRecord.hpp:14-24`) carries 9 fields -- `playerValue`,
   `dealerUpValue`, `wasSoft`, `wasPair`, `pairValue`, `actionTaken`, `correctAction`, `bet`, `won`.
   There is **no split flag and no forced-action flag**, so the ledger CANNOT express "this stand was
   forced" or "this hand is a split hand". The signals exist elsewhere: `Hand::isSplitAce()` and
   `Hand::splitAceNeedsMoreCards()` (`include/Hand.hpp:22,24`, `splitAce` at `:72`), and the replay
   record already carries `isSplit` (`include/Replay.hpp:72`). Per D3a-2 = (a), the schema field is
   its OWN item -- so the split-ace exclusion is a new item, not a widening of D3a.
3. Standing on 15 vs 2 is correct basic strategy, and the row's own text says "stood was right" --
   so the row is not flagging a mistake, it is rendering a correct sequence as one. That is a
   wording-and-grouping defect, distinct from the reconstruction defect D3a fixes.

### D3a-2 · If the audit finds the SCHEMA at fault, is the schema fix its own item?
Context: `DeviationRecord` carries 9 fields (`include/GameRecord.hpp`); the manifest forbids widening
D3a, and a schema change touches every serialized shoe.
Options: (a) yes, own item (as written); (b) let D3a add fields.
Rec: (a) -- a schema change is a migration, and a migration hidden inside a bugfix is how profiles get lost.
YOUR CALL:
I agree with part A.

### D3b-1 · Which sessions should be allowed to write leak rows?
Context: leaks are Regular-only BY STRUCTURE today -- `leakDeviationsFromShoes` skips `mode != Regular`
(`:533`), continuations (`:535`), `playerIndex != 0` (`:551`) -- while the Progress tab's source
picker offers Career / Daily / Tournament (`shoesForSource`, `:79-91`). The audit names every writer:
the drill (`src/StrategyTrainer.cpp:229-260`), the Decision Fork, a shoe-code guest, a replay, a Lab
run. That asymmetry is the question.
Options: (a) Regular career only (today, made provable); (b) Regular + Daily; (c) every source the
picker offers.
Rec: (a) -- a leak is "you deviated from the chart in real play". A drill deviation is a lesson.
YOUR CALL: a

### D4a-2 · Does "easier" mean lower targets, or new kinds?
Context: the 4 shipped defs are "Tight Shoe" target 8 (`src/Challenge.cpp:36,42`), "Give Up The Free
Hand" 3 (`:53,58`), "Clean Shoe, Kept" 3 (`:68,73`), "Double Split" 1 (`:84,89`) -- two need a
surrender and a rare shoe. `Challenge::completable()` (`include/Challenge.hpp:161`) rejects a
predicate unreachable under its own constraints; every new def must pass it.
Options: (a) lower targets on the same kinds; (b) new kinds needing no surrender and no rare shoe;
(c) both.
Rec: (c), every new target <= 2 in its unit (the manifest asserts that floor).
YOUR CALL: c

### D5a-1 · Under AutoPlay, does the next tournament stage start by itself, or need a key?
Context: C4b landed `Game::startNextTournamentStage()` (`src/Game.cpp:2274`), called from
`finishTournamentShoe` (`:2267`) and bound to a key at `src/InputHandler.cpp:900` -- and you still
cannot advance. Under AutoPlay the human seat is driven by `npcTakeTurn`: the manual gate at
`src/Game.cpp:2148-2153` requires `activePlayerIndex == 0 && !GameTiming::isAutoPlaying(gameSpeed)`,
and `src/InputHandler.cpp:1610-1611` blocks player actions in AutoPlay. So the key may be
unreachable exactly when you are watching rather than playing.
Options: (a) auto-advance at the shoe end under autoplay, key still works; (b) key only, and make
the key reachable in autoplay; (c) auto-advance always, drop the key.
Rec: (a) -- AutoPlay means "I am not touching the keyboard"; a stage gate that needs a key there is
the defect you reported.
YOUR CALL: a

### D5a-2 · Should AutoPlay be refused on tournament entry?
Options: (a) allow it and fix the seam; (b) refuse, or step down to Normal on entry; (c) allow, but
pause at each stage boundary for a decision.
Rec: (a), paired with D5a-1 = (a). Refusing a speed the player chose is a policy surprise; the seam
is the bug, not the speed.
YOUR CALL: A for now. I like autoplay for testing but in the real tournament I would not want someone autoplaying. We will disable autoplay in tournaments in a future task. The tournament-specific speed variable is for when the player cannot autoplay, but also doesn't want to wait for npcs to take a long turn. On the otherhand the player might like to autoplay the regular game frequently. The tournament-specific speed should be easily modified on the hud by clicking or pressing a key. You choose a key to bind the speed toggle to.

### D6a-1 · In the drill's live table, do you play a 4th seat, or watch 3 NPCs?
Context: the drill is text-only today (`src/StrategyTrainer.cpp:508-545`, drawn at `:314-330`) -- no
shoe, no seats, no cards. The game already has a table, NPC seats and a basic-strategy driver
(`npcTakeTurn`, reached when a seat is not human, `src/Game.cpp:2074`), which D6a must reuse.
Options: (a) watch-only: 3 NPCs, you track; (b) you play a 4th seat and the drill grades you;
(c) watch, with a key that asks "what should seat N have done?".
Rec: (a) for 0.7 -- tracking a count needs your whole attention, and a seat of your own splits it.
(b) is a clean follow-up item.
YOUR CALL: I Want to do C, where I just count only. But at the end of every round, the drills asks the user what the count is via a input box that takes the users input. You get instant feedback if the count you entered is correct or not. If its not correct, the input box border is highlighted red, and the actual count is revealed (running count). If the running count is correct, then ask the true count. IF they get this right, all green. If not, reveal the actual true count. If they are practicing a counting method that does not have separate running count and a true counts (like reko), just ask for the running count and highlight the box green if they're correct. 

This modifier should be optional. It adds a level of distraction to the drill. Randomly throughout the shoe, at random times during the hand, potentially multiple times a hand, the npcs will ask the user "what should i do". The user must click a box that corresponds with the correct basic strategy action, at whatever step the npc is at during their hand. If they're wrong, turn the box they clicked red, and highlight the correct basic strategy action green. If they clicked the correct box, turn the box green. 

### D6a-2 · What ends a drill shoe?
Options: (a) the cut card, like real play; (b) a fixed number of rounds; (c) you press Escape.
Rec: (a) -- the cut card is part of what a counter learns, and it is what a real shoe does.
YOUR CALL: a, with a summary at the end.

### D6a-3 · How does the drill's shoe relate to the chooser's deck count?
Context: CORRECTED after the operator answered -- the chooser does NOT set a deck count.
`include/PracticeChooser.hpp:54-58` is `chooserRows()` returning `{ Counting, BasicStrategy }`:
branch rows only. The counting drill's deck count is a **hard-coded literal 6** at the two production
call sites, `src/InputHandler.cpp:744` (click path) and `:784` (Enter path), both passing
`beginDrill(DrillType::BetToEdge, 6, 0xB5B5ULL, scale)` to `DrillScorer::beginDrill`
(`src/DrillScorer.cpp:41-49`). The trainer's own deck (`deck.create(deckCount)`,
`src/StrategyTrainer.cpp:124`) is a SEPARATE deck used by the Basic Strategy branch, defaulted to 6
by `startSession(int deckCount = 6, ...)` (`include/StrategyTrainer.hpp:77-79`).
Options: (a) the drill uses the chooser's value as-is; (b) the drill pins 6 decks (casino standard);
(c) the drill exposes its own deck count.
Rec: (a) -- one knob, already on screen. A second deck control is a second truth to disagree with.
YOUR CALL: c. I want the option to be exclusive to the counting drill. IT should be easy to change,
just like the tournament-specific speed.
FINDING (2026-11-28, from the same two lines): the drill's SEED is also a literal -- `0xB5B5ULL` at
`src/InputHandler.cpp:744` and `:784`, consumed by `shoe_.shuffleWithSeed(seed)`
(`src/DrillScorer.cpp:47`). So **every counting-drill session deals the identical 6-deck shoe**.
For a tool whose purpose is tracking a count, that means practising the same shoe forever. The seam
is clean: `beginDrill` already TAKES a seed, so the fix is at the two call sites, not the scorer --
and the tests keep the literal (`tests/test_practice_drill.cpp:150,264,296,362`,
`test_practice_chooser.cpp:424`, `test_drill_scorer.cpp:307`) so determinism is preserved.

### D7a-1 · On a step that reveals NO card (a round boundary, a settlement), what animates?
Context: `ReplayAnim::animAge` (`include/Replay.hpp:130-136`) computes `behind = cardsShown - 1 -
dealOrdinal`, consumed at `src/ReplayView.cpp:216` and `:259`. D7a's rule is "exactly one card
animates per step" -- a step with no new card has no "one", so the rule needs a stated edge case.
Options: (a) nothing animates, every card stays finished; (b) chips/stack movement animates, no card
does; (c) the dealer's settlement motion animates.
Rec: (a) for cards, with (b) allowed for chips. The rule is about cards -- say so in the test.
YOUR CALL: your reccomendation 

### D7a-2 · After a jump/skip lands mid-hand, what animates?
Options: (a) only the LAST card the jump revealed; (b) nothing -- a jump is not a step; (c) every
card the jump revealed, staggered.
Rec: (a) -- one card, so the rule holds at every jump distance. (c) is the defect you reported,
dressed as a feature.
YOUR CALL: a

### D6b-2 · Does the count auto-reveal at the shoe's end?
Options: (a) no, reveal is manual only; (b) yes, at the shoe end; (c) yes, at the shoe end and after
each round.
Rec: (a) -- the shoe end is where you check your running total in your head; auto-reveal pre-empts
the exact moment the drill exists to train.
YOUR CALL: (answer 7) "no the count should stay hidden until the player manually reveals it." -> (a).
NOTE: this answer is the general rule, and it now has ONE named exception from answer 8: the quiz box
(D6c) reveals the running count when the user gets it WRONG, and the true count when they get the
true count wrong. That is not a contradiction -- the count stays hidden until the USER acts, and the
quiz reveal is the feedback for a wrong answer. D6b's manifest must state both, and D6c's manifest
must own the exception.

### D1a-2 · Do the per-round profit bars scroll with the curve, or stay whole-shoe?
Context: the bars are `(w * 0.76f) / perRoundProfit.size()` wide (`src/StatsDashboard.cpp:1251`) --
under one pixel each at 600 rounds, the likeliest cause of "segments where the line disappears". The
curve is scaled to the whole series (`:1218-1220`).
Options: (a) bars scroll with the window (one x axis, one truth); (b) bars stay whole-shoe as a
separate strip under the curve; (c) drop the bars when the window is narrower than the bar count.
Rec: (a) -- two x axes in one pane is how a graph starts lying about where a bar sits.
YOUR CALL: a but the y axis resizes to scale the graph

### D8a-1 · The audit's follow-up items: what ordering rule?
Context: D8a must name follow-ups with the file each needs. The audit produces the list, so the items
cannot be pre-answered -- what you can set is the ranking rule.
Options: (a) by severity (overlap on a primary screen first); (b) by screen, most-used first
(Profits, Progress, Replay, Lab); (c) by cheapest fix first.
Rec: (b) -- fix the collisions you walk into every day before the ones in a corner.
YOUR CALL: b


---

## GROUP 3 -- GEOMETRY AND NUMBERS (13)

### D0a-1 · Default tick count when a caller asks for "auto"?
Context: `include/ChartPrimitives.hpp` publishes `frame`, `range`, `scaleX/scaleY`, `polyline`,
`drawdownBands`, `movingAverage` -- geometry only. `grep -cE 'axisTicks|axisLabels|legendRows'` on it
is **0**: no tick spacing exists anywhere in the tree. Every chart hand-places one caption
(`src/StatsDashboard.cpp:1236`, `:1264`, `:1351`, `:1427`). D8b consumes this answer.
Options: (a) fixed 4 y / 5 x; (b) fixed 5 / 5; (c) density-driven -- one y tick per ~60 world units,
clamped 3-7.
Rec: (c) with a clamp. A fixed count is unreadable at 1024x640 and wasteful at 1920x1080.
YOUR CALL: c

### D0a-2 · Legend inside the frame, or beside it?
Context: the rubric (`critiques.md:28-32`) demands a key when more than one series is drawn. The
Profits pane draws two (curve + bars) into `profitsPlotRect` (`include/StatsDashboard.hpp:307`), and
the Lab's plot is a thin band (D2b).
Options: (a) inside, top-right, over the plot; (b) beside, in the frame's right gutter; (c) below the
frame.
Rec: (b) -- inside occludes data on a thin plot, which is exactly the Lab's shape; below costs the
vertical space the Lab's 12 rows are already fighting for.
YOUR CALL: Lets do B, but you do not need to create a legend for the graphs on the hud panel in the regular gameplay screen.

### D1a-1 · Wheel direction and page size on the Profits tab?
Context: there is no scroll at all today (`grep -niE 'scroll|wheel|viewport' src/StatsDashboard.cpp`
is empty), so both halves are greenfield. The pane is `profitsPlotRect` (`include/StatsDashboard.hpp:307`),
which the smoothing toggle's click hit-tests -- that coupling must survive.
Options: (a) wheel up = older, one screen per notch; (b) wheel up = newer, one screen per notch;
(c) wheel up = newer, fixed 50-sample step.
Rec: (b), plus Home/End to jump. "Up = newer" matches every chart tool; a fixed sample step makes
the page size depend on the series length.
YOUR CALL:
b

### D1a-3 · The bold title's height, in world units?
Context: the only text on the pane today is a plain 15 px caption (`src/StatsDashboard.cpp:1236`,
`:1264`). Layout is in world units, never window pixels.
Options: (a) 20; (b) 24; (c) 28.
Rec: (b) 24 world units, bold -- legible at 1024x640 without out-shouting the tab headers.
YOUR CALL:b

### D2b-1 · The Lab plot's minimum height, as a fraction of world height?
Context: the plot is the row block's LEFTOVER -- `simlab::plotFrame()` (`src/SimLabSurface.cpp:218-231`)
over `PresentationLayout::simLabResultsLayout` (`include/PresentationLayout.hpp:751`), whose comment
says the stack is solved from the footer upward and "the plot frame gets the leftover space". 12 rows
x `kSimLabRowMinPitch = 22.f` (`:702`) eats ~264 units, leaving a band the operator measures at
~1:20 against its width.
Options: (a) 0.22; (b) 0.30; (c) 0.38.
Rec: (b) 0.30 -- fits at 1024x640 once D2b-2 caps the row block, and gives a plot you can read a
trend in.
YOUR CALL: b

### D2b-2 · When 12 rows + a real plot cannot both fit at 1024x640?
Context: the Lab emits 12 result rows (`src/SimLabSurface.cpp:165-167`); the row table is append-only,
so its keys and order are fixed. `visibleRows` and `fits` already exist in the layout.
Options: (a) scroll the rows; (b) shrink the row font; (c) drop the least important rows; (d) two
columns of rows.
Rec: (d) -- no scroll state to own, no font shrink, nothing dropped. A column split is layout, not
data, so the append-only rule is untouched.
YOUR CALL: d

### D2b-3 · The plot's minimum height:width ratio?
Options: (a) 1:6; (b) 1:4; (c) 1:3.
Rec: (a) 1:6 as the floor -- the 0.30 height fraction of D2b-1 does the real work at normal window
sizes, and a hard 1:3 will fail on a wide Lab pane at 1920x1080.
YOUR CALL: a

### D6b-3 · The 3 drill speed names and their pacing?
Context: the app has ONE speed, `GameSpeed { Fast, Normal, Slow, AutoPlay, Hyper, Gamer }`
(`include/Constants.hpp`), cycled by `cycleGameSpeed()` (`src/InputHandler.cpp:506-560`). D6b must
NOT add a `GameSpeed` value -- the drill keeps its own, in both directions.
Options: (a) Slow / Normal / Fast = 1.6 / 0.9 / 0.45 s per step; (b) Tracker / Standard / Blitz =
2.0 / 1.0 / 0.5 s; (c) 1x / 2x / 4x multipliers on the drill's current pacing.
Rec: (c) -- a multiplier cannot drift from the base pacing, and it reads as speed rather than as a
mood. Name them 1x / 2x / 4x on screen.
YOUR CALL: c

### D7c-1 · The Analysis panel's width -- grow it for the widest string?
Context: `src/ReplayView.cpp:297` fixes the panel at `sf::Vector2f(260.f, g.panelH)` at
`x = g.panelX`, while the strings are not fixed -- "Cards Remaining: 313" is the widest. The panel's
X and height already come from `ReplayLayout::geometryFor` in world units.
Options: (a) keep 260 and truncate/wrap; (b) a named measured width in `geometryFor` (e.g. 300);
(c) width = widest measured string + padding, computed per step.
Rec: (b) -- a per-string width makes the panel jitter between steps, which is a new animation defect
wearing a layout fix.
YOUR CALL: b

### D7c-3 · When the panel's content exceeds its height at 1024x640?
Context: the stack is `float y = 45.f` with `const float lineHeight = 22.f` (`src/ReplayView.cpp:292-293`)
-- a 14 pt line in a 22-unit pitch, which is the overlap seam. The panel's height is `g.panelH` from
`ReplayLayout::geometryFor`.
Options: (a) shrink the font; (b) drop the least important line, in a named priority order; (c) grow
the panel; (d) scroll.
Rec: (b), with the dropped line reported in the layout dump. Silent truncation is exactly the defect
class D8a is auditing.
YOUR CALL: d

### D8a-2 · The guard's box-height rule for a proportional font?
Context: the guard is new (`include/TextOverlapGuard.hpp` does not exist). Overlap is asserted only
piecemeal today: `tests/test_hud_layout.cpp` (HUD), `tests/test_layout_dump.cpp` (dumped rows), and
each visual check re-derives its own geometry.
Options: (a) ascent + descent from the font metrics; (b) a fixed 1.35 x point size; (c) the glyph
bounds of the actual string.
Rec: (a) -- it is what the renderer lays out with. (c) is tighter but changes per string, so the
guard flaps as text changes and gets ignored.
YOUR CALL: a

### D8a-3 · Does the overlap guard run on every build, or as a named test group?
Context: `--print-layout` (`main.cpp:39-46`, `include/LayoutDump.hpp`) already emits TSV
`section index key y_in_world_units` for mainMenu / pauseMenu / gameRules / achievements /
dailySummary / the Lab's rows, and `tools/visual_check/harness.py:150 layout()` reads it -- the
machinery exists and is not used globally.
Options: (a) every build, as a normal ctest test; (b) a named group, run nightly; (c) both, strict
nightly and lenient per-build.
Rec: (a) -- a guard that runs nightly catches a collision a day late, which is a day of code built
on top of it.
YOUR CALL: a, but I don't want it if the guard will take a long time to process through. For example I do not want you to use vision and reason. It must be done programatically.

### D8b-3 · Tick count at 1024x640?
Context: D8b scores every graph against the rubric's "evenly spaced intervals" at the small size, not
the demo size.
Options: (a) 3 y / 4 x; (b) 4 y / 5 x; (c) inherit D0a-1's rule.
Rec: (c) -- one rule for every graph, asserted at 1024x640. If you pick a fixed count in D0a-1, then
(a) here.
YOUR CALL:
c

---

## GROUP 4 -- CONTENT AND WORDING (6)

### D1b-1 · The gain encoding, and the two colours?
Context: the Progress tab shades LOSSES and strokes GAINS -- `chart::drawdownBands(career, topFrame,
sf::Color(120, 40, 40, 120))` at `src/StatsDashboard.cpp:1388` against a 1-px gold polyline
`sf::Color(255, 215, 0)` at `:1393`, plus gold/amber bucket strokes at `:1399-1400` and a cyan
live-shoe curve at `:1446`. There is no positive-area fill and no legend naming which stroke is
which. That asymmetry is the complaint.
Encoding options: (a) fill under the curve, one colour above the start bankroll and one below;
(b) two-tone by start bankroll only, no drawdown change; (c) a separate gain band under the drawdown
band.
Colour options: (i) green `(46,160,67,90)` + the existing red `(120,40,40,120)` -- reads instantly,
and is the pair deuteranopes cannot separate; (ii) blue `(33,102,172,90)` + orange `(217,119,6,120)`
-- the Okabe-Ito colour-blind-safe pair, and it keeps the drawdown red as the only red on screen.
Rec: (a) + (ii). The drawdown red is already load-bearing; adding a second red as "the good news" is
how a chart stops being readable by half the audience.
YOUR CALL: a + ii

### D4a-1 · The exact new challenges and their targets?
Context: 4 defs today (`src/Challenge.cpp:36-89`); ids are saved progress, so new ids APPEND and
never renumber. The manifest asserts >= 7 defs, unique appended ids, every new def passes
`completable()`, books COMPLETE on a satisfying seeded shoe, and every new target <= 2 in its unit.
Candidate list -- pick, edit, replace:
- "First Blood" -- win 1 hand (unit: hands)
- "Two In A Row" -- win 2 hands
- "Patience" -- stand on 16 vs 10, twice
- "No Free Money" -- take 0 surrenders in a shoe (target 0)
- "Clean Hands" -- finish a shoe with 0 leaks
- "Double Down Once" -- 1 double in a shoe
YOUR CALL: The challenges your proposed could be good additions to the achievments tab, but are two simple for a challenge. The challenges should be something unique, and somewhat difficult to pull off. Not necessarily winning a lot, but doing something special.

### D4a-3 · The exact menu label string?
Context: the label literal is `label = "Achievements"` at `src/GameRenderer.cpp:1898`. The harness key
stays "Achievements" and must NOT change (`menuOptionName`, `include/LayoutDump.hpp:47` -- a harness
key is never built from rendered text). The in-screen section labels are already "Achievements" /
"Challenges" (`include/PresentationLayout.hpp:308`). The row is a fixed height, so a longer string is
a fit problem at 1024x640, and `&` must render through the ASCII path into sf::Text.
Options: (a) `Achievements & Challenges` (25 chars); (b) `Achievements and Challenges` (27);
(c) `Trophies & Challenges` (21).
Rec: (a) -- it is the words you used. The round must prove it fits at 1024x640 and that the ampersand
renders, not assume it.
YOUR CALL: try the ampersand, and if it doesn't appear we will change it.

### D7c-2 · Is the Basic Strategy block its own section with a header gap?
Context: the panel stacks "Running Count", "True Count", "Cards Remaining", then the "Basic Strategy:"
block, all at the same hard 22-unit pitch (`src/ReplayView.cpp:292-293`) -- so the section boundary is
invisible and the block reads as one run-on list.
Options: (a) yes, own header plus a one-line gap; (b) no, keep one flat list; (c) yes, plus a divider
line.
Rec: (a) -- a gap is layout; a divider is a new element to collide with, which hands work to D8a.
YOUR CALL: a 

### D8b-1 · Each axis's unit string?
Context: the rubric's example units are "seconds, dollars, or percentage" (`critiques.md:29`), but this
app's currency is chips -- the profile's `bankroll` is an int, and the Lab's rows print chips. Say
which, and say it once.
Proposed: Profits y `Net (chips)`, x `Round` · Progress y `Bankroll (chips)`, x `Round` · Lab y
`Net (chips)`, x `Hands`.
Options: (a) as proposed; (b) same with "dollars" to match the rubric's wording; (c) your strings.
Rec: (a) -- "dollars" would be a label the data cannot honour.
YOUR CALL: a

### D8b-2 · Are the Hands and Overview tabs graphs at all?
Context: Overview is `src/StatsDashboard.cpp:1571` and Hands is `:1638` -- today both are tables of
rows, not plots. The rubric (title, axes+units, intervals, plotted data, legend) is a graph rubric, so
scoring a table against it produces a wall of fake failures.
Options: (a) full axis set on both; (b) declare them "not a graph" and exclude each with a stated
reason; (c) add a real graph to each.
Rec: (b) for 0.7 -- the audit's job is to say which screens ARE graphs. (c) is a follow-up item, and
D8a-1's ranking rule decides where it sits.
YOUR CALL: b 

---

## HOW YOUR ANSWERS GET APPLIED

1. Each answer is written into its manifest's `OPEN_DECISIONS` block as
   `OPERATOR DECISION (2026-11-28): <the call>`, keeping the sentence that tells the coder to record
   it in `RESULT_D<x>.md` -- so the verdict line in the report is your call, cited, not the coder's.
2. Where an answer sets a NUMBER that a POSTCHECK greps for (D2b-1's plot minimum, D8a-2's guard
   rule), the manifest's named token stays and the number goes in the goal text, so the gate stays
   red-today-honest.
3. Where an answer creates work outside an item's SCOPE (D6a-1 = (b), D8b-2 = (c), D3a-2's schema
   fix), it becomes a NEW manifest -- it does not widen the item.
4. After the answers land I re-run the slate checker, the audit, and
   `hetero/bin/hetero_launch07.sh --check`, and commit. Nothing launches until you say so.


---

# NEW SCOPE CREATED BY THE GROUP 1 / GROUP 2 ANSWERS

Nine new items and three redefines. **ALL NINE ARE NOW MANIFESTED** (2026-11-28): `PHASE_D0b.md`
`PHASE_D2c.md` `PHASE_D3c.md` `PHASE_D3d.md` `PHASE_D5b.md` `PHASE_D5c.md` `PHASE_D6c.md`
`PHASE_D6d.md` `PHASE_D6e.md`, and D2a / D6a are REDEFINED in place. The slate is 25 items,
ORDER 1..25, and the launcher runs it as three nights: `--go A` (1-9), `--go B` (10-17),
`--go C` (18-25). Every **Q** below is now an OPEN_DECISIONS line in its manifest -- the coder
must record it, not choose it.

## Redefines (edit the existing manifest, no new item)

- **D2a** -- DELETE the same-seed re-run (`src/InputHandler.cpp:331-342`); **Enter** = same settings,
  NEW seed (answer 1); mint it as `seed + runIndex` and print `seed #N` (D2a-2 = a+c). Rewrite the
  footer at `src/GameRenderer.cpp:2333`. The repeat-this-seed path is gone, so D2a's red test (b)
  ("the repeat path reproduces the exact seed") is replaced by "the counter reproduces run #3
  exactly".
  ANSWER 1 (2026-11-28): "Enter will re-run the simulation with a new seed, using the same simulation
  settings. The user can change the simulation settings later."
  CONSEQUENCE: the `R` binding proposed in D2a-1 is **not needed** -- with the same-seed path deleted
  there is nothing left for `R` to do in the Lab, so `R` stays unbound there and D5b keeps `T`. The
  settings stay editable where they are today, on the Lab's Setup phase
  (`simlab::Phase::Setup`, `include/SimLabSurface.hpp:31`); Enter from Results does NOT return to
  Setup.
- **D6a** -- watch-only 3 NPC seats (D6a-1 = c), shoe ends at the **cut card** with an **end-of-shoe
  summary** (D6a-2). The quiz (D6c), the NPC prompt (D6d) and the deck control (D6e) are NOT folded
  in -- D6a is already the largest item on the slate.
- **D1a** -- "the y axis resizes to scale the graph" is already the manifest's assertion (b); no
  change, recorded as confirmed.

## D0b -- the shared on-screen editable-value control (foundation)
**Created by:** D5a-2 ("easily modified on the hud by clicking or pressing a key") and D6a-3 ("easy
to change, just like the tournament-specific speed"). Two consumers, one mechanism -- building it
twice is how two controls drift apart.
**Seam:** a small named control in the layout layer -- a value, a click rect, a key, a step, a range,
and a `--print-layout` key so the visual checks resolve it by name (the D0a discipline).
**Consumers:** D5b (tournament speed), D6e (drill deck count). D6c's input box reuses its focus rule.
**Red test:** `Stepper:basic:` -- a value steps within a range, wraps per its rule, and its rect
resolves by name at 1280x720 and 1024x640.

## D2c -- Simulation Lab run history
**Created by:** D2a-1 ("we will need to record the stats of each simulation run. We do not need to
save the action tree").
**Today:** the Lab keeps ONE `simlab::RunSummary` (`include/Game.hpp:638`,
`include/SimLabSurface.hpp:39-81`) and overwrites it every run; the Lab writes nothing
(`persistsProgress(false)`, `src/InputHandler.cpp:337`) and the footer says "results are not saved"
(`src/GameRenderer.cpp:2333`).
**Scope:** a run log of summaries (not the action tree), an aggregate over runs (mean net, spread,
min/max, count), and a surface to read them on.
**Q (blocking):** session-scoped, or durable in the profile? Durable breaks the Lab's write
invariant and needs a schema list like `dailyShoes` / `tournamentShoes`; session-scoped keeps the
invariant and loses the history on Escape.
ANSWER: **durable behind an opt-in toggle ("keep run history"), default OFF** -- the ephemeral Lab
stays the default, and the invariant becomes a named predicate.
ANSWER 2 (surface): "**a separate screen in the simulation lab area.**" -- the history is NOT folded
into the Results rows. Seam: `simlab::Phase` is `{ Setup, Running, Results }`
(`include/SimLabSurface.hpp:29-34`) and is append-only, so the screen is a new appended
`Phase::History` value reached from Results, not a new `AppMode` (the AppMode enum's last value keys
the renderer's dispatch -- appending there is a bigger blast radius for no gain).
ANSWER 3 (flag count): "**just one flag.**" -- ONE toggle, "keep run history". No separate flags for
running/true count, per-run detail, or auto-record. Consequence for D0b: the switch is a 2-value
stepper, so D0b has FOUR consumers (D5b speed, D6e decks, D2c history switch, D6d modifier switch).
CONSEQUENCES (measured 2026-11-28, these shape D2c's manifest):
1. **The Lab's write gate must stay FALSE, always.** Two gates compose and a write happens only when
   BOTH allow it: `Player::isPersistable()` (`include/Player.hpp:106-111`, "The two compose (a write
   happens only when both allow it) and the Daily / tournament own this one, so the seam must never
   mirror it") and `Game::persistsProgress()` (`include/Game.hpp:447-448`, member `persistsProgress_`
   at `:865`, "The shared non-persisting-session predicate ... True by default"). The Lab sets it
   false before anything runs (`src/InputHandler.cpp:337`). So the run-history write **cannot** go
   through `Player::saveProfile()` -- with the gate false, `saveProfile()` returns early
   (`src/Player.cpp:85-98`).
2. **Therefore the history is a SECOND FILE, not a list in the profile.** Measured: the app writes
   exactly ONE file today -- the only `std::ofstream` in `src/*.cpp` is `src/PlayerProfile.cpp:238`,
   inside the atomic tmp-then-rename write (`:233-248`), and `Logger` writes to stdout, not a file
   (no log files exist under `~/.local/share/blackjack/`). A new file needs a new resolver, and the
   app's rule is ONE `$HOME` logic: `getSavePath()` (`src/Player.cpp:14-26`), exposed as
   `Player::savePath()` with the comment "Delegates to the same resolver saveProfile() uses, so there
   is one $HOME logic" (`src/Player.cpp:28-30`). D2c must EXTEND that resolver, not fork it.
3. **The toggle is a third consumer of D0b** (a switch is a 2-value stepper), and its default is OFF.
4. **The named predicate is the testable part.** D2c's gate: with history ON, a Lab run still reports
   `persistsProgress() == false` AND `isPersistable() == false`, the profile's bytes are unchanged,
   and the history file gained exactly one row. With history OFF, the history file is untouched.
   That is the invariant, made provable instead of asserted.
5. **The hand reset grows from one file to two.** `PHASE_LEDGER.md`'s recipe now has to archive and
   clear the Lab history too -- updated.
6. **Cap it.** The profile is already 1,936,532 B; the history needs a stated cap (proposed: last 200
   runs) and the aggregate is computed over the retained runs, with the retained count on screen.

## D3c -- leak rows must not flag forced actions, and must group a split hand honestly
**Created by:** D3a-1's clarification (split aces forced stand; standing on 15 vs 2 is correct).
**Seam:** `leakDeviationsFromShoes` (`src/StatsDashboard.cpp:523-624`) and `formatLeakRows`
(`:672-690`). Depends on D3d for the signal.
ANSWER 4 (2026-11-28): "you're right it doesn't actually read as a violation, but doesn't explain the
split 7,7s prior to the total of 15". So the row's job is **provenance**: it must show the split pair
BEFORE the total it became. Wording rule for D3c: a split hand's row names the pair first, then the
hand's own situation -- `split 7,7 -> hand 1: 15 vs 2, stood` -- and the forced stand on a split ace
that received a ten is `split A,A -> 21, stand (forced)`, never a leak.
CONSEQUENCE: the row is no longer one clause. `formatLeakRows`'s current shape is
`"<situation>   you <actionTaken>, <correctAction> was right   <dollars> at $ <stake>"`
(`src/StatsDashboard.cpp:679-682`) -- a single situation. A split hand has ONE parent event and N
child hands, so D3c needs a parent line plus child lines. That is a formatting change to the leak
rows, which the Progress tab's leak panel and `tools/visual_check/check_leak_legibility.py` both read.
**Red test:** `Leaks:forced:` -- a seeded shoe with split aces each receiving a ten produces ZERO
leak rows for the forced stands; a seeded 7,7 vs 2 split where the first hand stands on 15 produces
no row claiming a mistake.

## D3d -- the schema signal D3c needs
**Created by:** D3a-2 = (a) (schema fix is its own item) plus the D3a-1 finding that
`DeviationRecord` (`include/GameRecord.hpp:14-24`) has no split/forced field. The signals exist at
`include/Hand.hpp:22,24,72` and `include/Replay.hpp:72`.
**Scope:** the fields, the save/load round-trip, and a migration for serialized shoes -- the profile
stays untouched.
**Red test:** `Record:split:` -- a recorded split hand round-trips `isSplit` and `forcedAction`
through save/load.

## D5b -- tournament-only speed, editable on the HUD
**Created by:** D5a-2. "The tournament-specific speed variable is for when the player cannot
autoplay, but also doesn't want to wait for npcs to take a long turn."
**Seam:** a stored value on the tournament run, NOT a new `GameSpeed` value -- the enum is
`{ Fast, Normal, Slow, AutoPlay, Hyper, Gamer }` (`include/Constants.hpp`) and `cycleGameSpeed()` is
`src/InputHandler.cpp:506-560`. HUD click target plus a key. Uses D0b.
ANSWER 5 (2026-11-28): "**shown only during the tournament, never otherwise.**" -- the control's
visibility is tournament-scoped. Consequence: the control must be ABSENT (not greyed, not off-screen)
outside a tournament, and `--print-layout` must show it in the tournament section and NOT in the
main-menu / gameplay sections, so the absence is asserted, not eyeballed.
**Key I propose: `T`** -- free in every mode (never bound in `src/InputHandler.cpp`), mnemonic
"tempo", and it does not collide with the Lab's new `R` or replay's `R`.
**Red test:** `Tournament:speed:` -- T cycles the tournament speed through its own values, the main
game's `gameSpeed` is byte-identical before and after, and the HUD control's rect resolves by name
at 1280x720 and 1024x640.

## D5c -- disable AutoPlay in tournaments
**Created by:** D5a-2 ("We will disable autoplay in tournaments in a future task"). Small, and it
pairs with D5b: once the tournament has its own speed, AutoPlay has no job there.
**Q:** is this 0.7, or parked for 0.8?
ANSWER 6 (2026-11-28): "**lets disable it now in 0.7.**" -- D5c is IN the 0.7 slate.

## D6c -- the count quiz overlay
**Created by:** D6a-1. End of every round: an input box asks the running count. Wrong = red border
plus reveal the running count. Right = ask the true count; right = all green. Reko (no separate true
count) asks once and goes green.
**Seam:** the drill's line accessor (`src/StrategyTrainer.cpp:508-545`), its updater (`:229-260`),
and a new focus rule. Measured: **digits, `Plus` and `Subtract` are entirely unbound in
`src/InputHandler.cpp`**, so numeric entry is free -- but **Enter is bound** to the drill's five
plays (`:829-830`), so while the quiz box has focus Enter must submit the ANSWER and the plays must
be suspended. Negative counts need a minus sign. Uses D0b's focus rule.
**Q (blocking):** does the shoe PAUSE while the box is open, or keep dealing?
ANSWER 8 (2026-11-28): "at the end of the round, the shoe should be paused until the user enters the
running count and/or true count. Then after their submission, and after the box lights up red or
green, **wait 3 seconds**, and then move onto the next hand. When the distraction modifier is turned
on, **pause the shoe until the user makes a decision for the npc**."
CONSEQUENCES (measured):
1. The drill's cadence is a constant, not a wall-clock timer: `DRILL_ROUND_SECONDS = 0.5f`
   (`include/StrategyTrainer.hpp:170`), consumed by `drillClock_ += deltaTime; if (drillClock_ <
   DRILL_ROUND_SECONDS) return;` (`src/StrategyTrainer.cpp:237-240`), and the tick deals TWO rounds
   (`live.dealRound(); live.dealRound();` at `:252-253`). A pause is therefore a GATE on that tick,
   not a timer change: while the quiz box is open the tick must not fire at all.
2. The 3-second reveal hold is a NEW timed state and it must be a named constant, and it must be
   driven by the same `drillClock_` accumulator -- not by wall-clock reads -- so a headless test can
   step it. The drill's own comment is the rule to keep: "the cadence is the machine's and not a
   wall-clock session timer" (`src/StrategyTrainer.cpp:235-236`).
3. This interacts with D6b-3 (1x/2x/4x): the multiplier scales the 0.5 s cadence, and the 3 s hold is
   NOT scaled by it -- the hold is the user reading the answer, not the shoe dealing.
4. With the modifier ON, the shoe also pauses mid-hand for the NPC prompt (D6d), so the drill has TWO
   pause sources. They must be one named pause state, not two booleans that can disagree.

## D6d -- the NPC "what should I do" prompt (optional modifier)
**Created by:** D6a-1's second paragraph. Random prompts, mid-hand, possibly several per hand; the
user clicks the box matching the correct basic-strategy action; clicked-wrong = red on the click and
green on the truth; clicked-right = green.
**Seam:** the trainer already builds action-button rects (`src/StrategyTrainer.cpp:452`) and the
chart is `BasicStrategy::getRecommendedAction` (`include/BasicStrategy.hpp:15,20`), so the click
target and the truth both exist.
**Q (blocking):** where does the modifier's toggle live -- a chooser row
(`include/PracticeChooser.hpp:54-58` is the row table) or a settings row on the drill screen? And is
the prompt scored into a practice stat -- and does that stat persist?
ANSWER 9 (2026-11-28): "the prompt is not scored beyond the red/green light. there is no persistence.
We should place the modifier setting control on the hud of the counting drill window."
CONSEQUENCES:
1. No scoring, no persistence -- so D6d touches NO profile field and NO practice stat. The drill's
   existing practice stack (`live.recordRound/settle`, `src/StrategyTrainer.cpp:249,259`) stays
   exactly as it is; the prompt is feedback only.
2. The toggle is on the drill's HUD, so it is a D0b switch (a 2-value stepper) and it must resolve by
   name from `--print-layout` in the drill's section, at 1280x720 and 1024x640.
3. The drill's HUD is where the count line already prints (`src/StrategyTrainer.cpp:314-330`,
   `:508-545`), and D6b HIDES that count. So the HUD carries: the (hidden) count line, the speed, the
   deck count, and now the modifier switch. Four controls in the space of one text block -- D6a's
   layout assertion must cover all four, not just the seats.

## D6e -- the drill's own deck count, and a per-session drill seed
**Created by:** D6a-3 = (c), plus the finding that the deck count is a literal `6` at
`src/InputHandler.cpp:744` and `:784` and the seed is a literal `0xB5B5ULL` at the same two lines
(consumed by `shoe_.shuffleWithSeed(seed)`, `src/DrillScorer.cpp:47`) -- so **every counting-drill
session deals the identical 6-deck shoe**. Uses D0b.
**Seam:** the two call sites only; `beginDrill(type, decks, seed, scale)` (`src/DrillScorer.cpp:41`)
already takes both. The tests keep the literals
(`tests/test_practice_drill.cpp:150,264,296,362`, `test_practice_chooser.cpp:424`,
`test_drill_scorer.cpp:307`) so determinism is preserved.
**Q (blocking):** the deck range (1-8?), and does changing decks mid-shoe restart the shoe or apply
to the next one?
ANSWER 10 (2026-11-28): "deck range is **2-8**, changing decks **doesn't restart**, but the user can
**manually restart** the drill after changing settings. the per session seed is **counter minted** so
we can reproduce it."
CONSEQUENCES (measured):
1. Range 2-8 is a hard clamp on the stepper, and `beginDrill(type, decks, seed, scale)`
   (`src/DrillScorer.cpp:41`) already takes `decks` -- the clamp lives in the control, not the scorer.
2. "Doesn't restart" means the new deck count applies to the NEXT shoe: the running shoe keeps its
   deck count. So the drill needs a named "decks pending" state (the value the control shows) distinct
   from "decks in play" (the value the shoe uses) -- one field cannot do both, and a control that
   silently re-deals mid-shoe is the defect this answer forbids.
3. "The user can manually restart" means D6e also ships a **restart action** on the drill's HUD, and
   it must re-enter the shoe at the current deck count with a fresh counter-minted seed.
4. Counter-minted per-session seed: the same rule as D2a-2 (a run counter, printed on screen), so a
   drill session's shoes are reproducible as a series. The two literal call sites
   (`src/InputHandler.cpp:744`, `:784`, both `0xB5B5ULL`) become the session's seed source; the tests
   keep their literals (`tests/test_practice_drill.cpp:150,264,296,362`,
   `test_practice_chooser.cpp:424`, `test_drill_scorer.cpp:307`) so determinism is preserved.

## Slate math, MEASURED 2026-11-28 (the 9 items are written)
ANSWER 11 (2026-11-28): "looks good to me." -- the 25-item slate, the three-night split
(`--go A` 1-9, `--go B` 10-17, `--go C` 18-25) and the 13,500 s item wall are APPROVED.
25 items, legs 108,600 s = **30.2 h**; 2 passes = **60.3 h**. Re-scanned with
`hetero_overnight.funding_warnings()` at every wall 11,700-29,700 in 900 s steps: **12,600 is
ZERO-slack on 15 of 25 rows** (5 in A, 4 in B, 6 in C) and **13,500 is slack-clean on all 25**.
Worst 2-pass per night at 13,500: A (9 items) 243,000 s = 67.5 h inside the 72 h cap with 4.5 h
spare; B (8) 216,000 s = 60.0 h; C (8) 216,000 s = 60.0 h. ALL 25 in one night is 675,000 s =
187.5 h, which the cap cuts mid-slate -- so 0.7 is **three nights**. The launcher's clock block
carries these numbers; re-measure before every launch.

---

# GROUP 3 / GROUP 4 FINDINGS (measured 2026-11-28, same method as Groups 1-2)

Every answer was checked against the tree. Four are **already the tree's convention** (nothing to
build), three create **new scope**, and two **collide with something that exists** -- the collisions
are the ones worth reading.

## Group 3 -- geometry and numbers

**D0a-1 = (c) density-driven, clamp 3-7.** Adopted. `chart::range` (`include/ChartPrimitives.hpp`)
gives the min/max a tick step derives from, and the frame is world units, so "one y tick per ~60
world units, clamped 3-7" is computable in the pure layout layer. Asserted at 1024x640; D8b-3
inherits it -- one rule, one assertion site.

**D0a-2 = (b) beside, in the right gutter + "no legend for the graphs on the hud panel in the regular
gameplay screen".** Two findings:
1. **The HUD carve-out is justified by measurement, not taste.** The gameplay HUD draws THREE charts
   on the left panel -- "bankroll-curve, edge-tracking and bet-distribution charts on the empty left
   panel" (`src/HUD.cpp:358`), "the LEFT panel is dedicated to graphs" (`:59`), stacked plot rects
   tiling it (`:375`), `drawLineChart` at `:582`. Each carries ONE series: "One accent colour per
   chart, reused for the series, its fill and its title readout" (`:388`; `kEdgeColor(120,170,255)`
   at `:391`). `grep -n -i legend src/HUD.cpp include/HUD.hpp` is **empty**. The rubric's rule is "a
   key when more than one series is drawn" (`critiques.md:28-32`) -- one series per chart, so the rule
   never fires there. Record the reason, not just the exemption.
2. **A legend form already exists, and it is not a gutter.** The dashboard names its ink in **text
   legend lines** built from a per-element spec table: `s.legend = "gold line: bankroll at each shoe
   end, in chips   |   " + ...` (`src/StatsDashboard.cpp:318`), `s.legend = s.title + ": " +
   s.yQuantity + ", in " + s.unit` (`:334`), `"the strokes are a downsampling device, not extra data:
   ..."` (`:361`), `"blue line: " + ... + ", in " + s.unit` (`:376`), and the shading's name lives in
   ONE place (`:452`). The layout **reserves room for them**: `const int legendLines = 2;` →
   `progressPanelLayout(w, h, true, legendLines)` (`:1343-1345`). A right-gutter swatch column is
   therefore a SECOND legend mechanism, and it steals plot width.
   **RECONCILIATION TO CONFIRM (R2-3):** keep the text line as the naming mechanism (named,
   layout-reserved, testable) and add the gutter **swatch column** as the colour key the text cannot
   express -- swatch keyed to the line, in the frame's right gutter. That is (b) without duplicating
   a legend.

**D1a-1 = (b) wheel up = newer, one screen per notch.** Adopted, with a **collision**: the wheel
already means three things, in two directions.
- Replay's shoe list: "Mouse wheel scrolls the shoe list: **up reveals earlier entries**, down
  reveals later ones" (`src/Replay.cpp:913-924`), clamped by `maxHistoryScrollOffset()` (`:921-923`).
- Main menu: "Positive delta scrolls up and **increases the value**" (`src/InputHandler.cpp:1482-1494`,
  `adjustValue(scrolled->delta > 0.f, target)`).
- Game rules: wheel edits the hovered row, **rate-limited** by `scrollCooldown_` -- "land in a frame
  or the wheel spins fast (cooldown decays by real time once per frame in processEvents())"
  (`:1427-1435`).
So the Profits chart's up = newer is the OPPOSITE of the replay list's up = earlier. Both are right
for their content (a list reads top = oldest; a chart reads right = newest). The manifests must say
so: **do not "unify" the direction** -- flipping the replay list breaks a green test -- and the new
chart scroll reuses the cooldown pattern so one notch is one page, not twelve.

**D1a-3 = (b) 24 world units, bold.** Adopted. Bold is `text.setStyle(sf::Text::Bold)` in this tree
(`src/GameRenderer.cpp:733`, `:852`, `:1380`) -- not a second font file. The font is a **variable**
face, `assets/fonts/roboto/RobotoFlex-VariableFont.ttf` (`tests/test_hud_layout.cpp:28-29`), so
"bold" is a style flag on the same asset; the manifest uses the tree's flag, not a bold asset.

**D2b-1 = (b) 0.30 · D2b-3 = (a) 1:6.** Adopted. The POSTCHECK token (`plotMinHeightFrac`) stays; the
numbers go in the goal text, so the gate stays red-today-honest.

**D2b-2 = (d) two columns of rows.** Adopted, with a test consequence: the red test asserts "no
adjacent row band intersects". With two columns **adjacency is per column**, and a second assertion
is needed -- **cross-column non-overlap** (a long value string in column 1 must not run under column
2's label). The row table stays append-only and `slotYAt` keeps resolving the keys; the column index
is layout, not data.

**D6b-3 = (c) 1x / 2x / 4x multipliers.** Adopted, and the base pacing **already exists**:
`DRILL_ROUND_SECONDS = 0.5f` (`include/StrategyTrainer.hpp:170`), consumed by `drillClock_ +=
deltaTime; if (drillClock_ < DRILL_ROUND_SECONDS) return;` (`src/StrategyTrainer.cpp:237-240`). So
1x = 0.5 s, 2x = 0.25 s, 4x = 0.125 s -- the multiplier divides a named constant, so it cannot
drift. Two notes: the tick deals **two** rounds (`live.dealRound(); live.dealRound();` at `:252-253`),
so 4x is 8 rounds/second -- assert the pacing values, not the feel; and per answer 8, **the 3-second
quiz hold is NOT scaled by the multiplier**.

**D7c-1 = (b) a named measured width in `geometryFor`.** Adopted. Today it is the literal
`sf::Vector2f(260.f, g.panelH)` at `src/ReplayView.cpp:297` while `g.panelX`/`g.panelH` come from
`ReplayLayout::geometryFor` -- the width is the one panel dimension that escaped the layout. It must
be **measured** against the widest string with the real font (precedent:
`tests/test_hud_layout.cpp:20-29`, "All of it is measured from the real rendered bounds"), not
guessed at 300.

**D7c-3 = (d) scroll the Analysis panel.** Adopted, and cheap: the replay wheel is consumed **only**
in `Mode::HistoryList` (`src/Replay.cpp:916`), so the play-view wheel is free for the panel. Two
constraints: Up/Down are **bound** in `ReplayPlaying` for stepping (`src/InputHandler.cpp:921-946`),
so the panel must NOT take the arrows -- wheel only; and the offset clamps the way
`maxHistoryScrollOffset()` clamps (`src/Replay.cpp:921-923`). The rec's dropped-line report becomes a
"scrolled past" report in the layout dump, so silent truncation stays impossible.

**D8a-2 = (a) ascent + descent from the font metrics.** Adopted, with a strong precedent:
`tests/test_hud_layout.cpp:20-29` loads the real font and asserts on "the real rendered bounds", and
`:92-93` already knows the exact subtlety -- "Rendered text bounds hug the actual glyphs ('Long Win'
has a descender, 'Count' does not), so gaps measured from them are never uniform even when the layout
is", which is why that test measures **anchors**. A metrics box (ascent+descent) is the renderer's own
basis and does not flap per string. SFML is **3.0** (`CMakeLists.txt:38 find_package(SFML 3.0
REQUIRED)`), and text bounds work headlessly here -- proven by the tests that load fonts today.

**D8a-3 = (a) every build, "not slow, no vision and reason, must be programmatic."** Adopted as a
hard constraint, and the measurement says which path is which:
- The **fast** path is pure: `--print-layout` (`main.cpp:39-46`, `include/LayoutDump.hpp`) emits TSV
  `section index key y_in_world_units`, read by `tools/visual_check/harness.py:150 layout()`, whose
  docstring warns "NEVER hard-code a row pixel in this file" and records the stale-`460` story
  (`:154-158`). Text bounds come from the font, in a ctest, with no window.
- The **slow** path is the screenshot scan: `harness.py:144` captures with ImageMagick `import`
  (`:5-6`: python-xlib / xdotool / scrot are not installed), and the legibility checks scan pixels --
  `img.getpixel((xx, yy))` with predicates at `tools/visual_check/check_leak_legibility.py:224`,
  `:260`, `:286`; PIL in `check_challenges.py:70`, `check_dashboard_hands.py:149,166`,
  `check_fork.py:168`, `check_progress_legibility.py:156`. Those are deterministic predicates (not
  agent vision), but they need a window, Xvfb and a screenshot -- a day-late signal, and slow.
- **So D8a's guard is a ctest over layout + font metrics: no window, no screenshot, no pixel scan, no
  model looking at a picture.** And the runtime is asserted, not promised: the test carries a
  wall-clock budget (proposed **60 s**, R2-4), so a guard that grows into a screenshot suite is RED by
  construction.

## Group 4 -- content and wording

**D1b-1 = (a) fill above/below the start bankroll + (ii) Okabe-Ito blue/orange.** Adopted, and the
measurement makes it cheaper than expected:
1. `chart::drawdownBands(values, f, color)` takes **one** colour (`include/ChartPrimitives.hpp:83`),
   so a two-sided fill is **two calls** -- one band clipped below the start bankroll, one above. No
   new primitive is required, but the caller must split the series at the start bankroll.
2. The red is used in **exactly one place**: `chart::drawdownBands(career, topFrame,
   sf::Color(120, 40, 40, 120))` at `src/StatsDashboard.cpp:1388`. `grep -rn '120, 40, 40'
   src/*.cpp include/*.hpp` returns that one line. So swapping it for orange `(217,119,6,120)` touches
   nothing else -- the "keep red as the only red on screen" property is achievable with a one-line
   change plus a new band.
3. The band is **already a named element**: it is gated by `findSpec("top-drawdown-shading")`
   (`:1385`) and named on the legend line (`:334`, `:452`), with the honest-data guard
   `s.plotsData = hasDrawdown(career)` (`:333`) -- "a rising career must not claim a drawdown it does
   not draw" (`:331-332`). The gain band must get the SAME treatment: its own spec id, its own legend
   line, and its own `plotsData` guard (a falling career must not claim a gain band).
4. Palette interaction to record: the curve is gold `(255,215,0)` (`:1393`), the bucket strokes are
   gold + amber `(255,150,90,150)` (`:1399-1400`), the live-shoe curve is cyan (`:1446`). Orange
   `(217,119,6,120)` sits next to amber `(250,150,90)` and gold on the same panel -- the manifest
   should assert the legend names every stroke, which is the rubric's own cure.

**D4a-1 = "the proposed challenges are two simple for a challenge; challenges should be unique and
somewhat difficult, doing something special. The simple ones could be good additions to the
achievements tab."** This answer is measurable, and it lands on a seam that already exists:
1. **Achievements are a separate, built system.** `include/Achievement.hpp:17-31` is `enum class Id :
   int` with **12** values (0..11); the table is built in `src/Achievement.cpp:19-33`
   (`{Achievement::Id::FirstDeal, {"First Deal", "Play your first hand"}, ...}`); thresholds are named
   constants at `:5-10` (`kTextbookStreak = 50`, `kCountStreak = 10`, `kStreakBjs = 3`,
   `kSplitTotal = 5`, `kComebackThreshold = 500.0`, `kBigBetRatio = 0.10`). Unlocking is
   `AchievementManager::recordHand(HandEvent)` (`include/Achievement.hpp:67`) and `onNewShoe()`
   (`:72`), fed by `AchievementFeeder::recordHandAchievements(const RoundRecord&)`
   (`include/AchievementFeeder.hpp:32`), surfaced by `surfaceNewlyUnlocked()` (`:38`), persisted as
   ints via `toInt/fromInt` (`include/Achievement.hpp:38-41`). Appending = new ids 12+, new named
   thresholds, new counters in `resetPerShoe()` (`src/Achievement.cpp:53-59`).
2. **TWO of my six candidates already exist as achievements.** "Clean Hands -- finish a shoe with 0
   leaks" IS `DeviationFree` -- "Finish a shoe with zero strategy deviations (shoe)"
   (`include/Achievement.hpp:30`, `src/Achievement.cpp:32`). "Patience -- stand on 16 vs 10" overlaps
   `TextbookPlayer` -- "Play 50 consecutive hands per basic strategy" (`:29`, `:31`). So the
   operator's instinct is confirmed by the tree: the simple tier IS the achievements tier, and it is
   partly built.
3. **D4a's manifest assertion is now WRONG and must be rewritten.** D4a asserts "every new target
   <= 2 in its unit". That is the *achievements* bar; applied to challenges it mandates the very
   simplicity this answer rejects. Revision: challenges get a **special** bar (a named, rare,
   one-shoe feat, with a stated reason it is hard), achievements get the <= 2 floor.
4. **New item D4b** carries the achievements tier (ids 12+), so D4a stays a challenges item.

**D4a-3 = "try the ampersand, and if it doesn't appear we will change it."** Adopted, made
programmatic: the red test asserts the glyph renders by measuring the **advance width of "&" in the
real font** (the `tests/test_hud_layout.cpp:20-29` precedent) -- a zero-width glyph is the failure
mode, and it is a number, not a screenshot. The harness key stays "Achievements"
(`include/LayoutDump.hpp:47`).

**D7c-2 = (a) own header + a one-line gap.** Adopted. Layout only; no new element to collide with,
so D8a's guard sees a gap, not a divider.

**D8b-1 = (a) chips.** Adopted -- and it is **already the tree's convention**: the spec table carries
`s.unit = "chips"` (`src/StatsDashboard.cpp:329`) and the legend lines print `", in " + s.unit`
(`:334`, `:376`). Recorded as CONFIRMED, not new: the audit scores the panels against the unit the
spec table already carries.

**D8b-2 = (b) Hands and Overview are declared not-a-graph, excluded with a stated reason.** Adopted,
and the exclusion has a natural home: the dashboard's per-element spec table
(`ProgressChartSpec`: `id`, `title`, `yQuantity`, `unit`, `xRange`, `plotsData`, `legend`,
`src/StatsDashboard.cpp:325-335`) **is** the rubric's surface -- title, y quantity, unit, x range,
plotted data, legend. D8b should score against that table (and the layout dump), and record a
per-panel verdict, instead of scoring tables against a graph rubric.

---

# NEW SCOPE FROM THE GROUP 3 / GROUP 4 ANSWERS

| New / changed | Created by | What it is |
|---|---|---|
| **D4b** (new item) | D4a-1 | The **achievements** tier: append `Achievement::Id` 12+ to the 12 shipped (`include/Achievement.hpp:17-31`, table `src/Achievement.cpp:19-33`), with named thresholds (`:5-10`) and shoe counters (`resetPerShoe()` `:53-59`), fed through `AchievementFeeder::recordHandAchievements` (`include/AchievementFeeder.hpp:32`) / `recordHand` / `onNewShoe` (`include/Achievement.hpp:67,72`). Ids append, never renumber -- the profile stores ints (`:38-41`). |
| **D4a** (redefine) | D4a-1 | Drop the "every new target <= 2" assertion (that is the achievements bar) and replace it with a **special** bar: each new challenge is a named rare one-shoe feat, `completable()`, books COMPLETE on a seeded shoe, and states in one line why it is hard. |
| **D8b** (scope carve-out) | D0a-2 | The three gameplay-HUD charts (`src/HUD.cpp:358`, one series each per `:388`) are **excluded from the legend requirement**, with the measured reason recorded. They stay in the rubric for title / axes / intervals / plotted data. |
| **D8a** (hard constraint) | D8a-3 | The overlap guard is a **ctest over the layout dump + font metrics**: no window, no screenshot, no pixel scan, no model looking at a picture, and it carries an asserted wall-clock budget. |
| **D0a-2** (form reconciliation) | D0a-2 | The legend stays a **named text line** (the tree's form, layout-reserved by `legendLines` at `src/StatsDashboard.cpp:1343-1345`) **plus** a colour-swatch column in the frame's right gutter. Awaiting R2-3. |
| **D6b / D6c** (interaction) | answer 8 + D6b-3 | The 1x/2x/4x multiplier scales the 0.5 s cadence (`include/StrategyTrainer.hpp:170`); the 3-second quiz hold is **not** scaled. One named pause state for both the quiz and the NPC prompt. |

---

# ROUND 2 -- the five things your answers newly opened

**R2-1 · The new CHALLENGES (D4a-1, now the "special" tier).** Pick, edit, replace. Each is a
one-shoe feat, and each states why it is hard. The manifest needs >= 3 of them (4 shipped + 3 = 7).
YOUR CALL: Just add all of them. -> APPLIED: D4a asserts >= 12 defs (4 + 8), all eight named in the manifest.
1. **Four-Handed Shoe** -- split twice in one shoe and win **all four** resulting hands. Hard: two
   splits and four wins in one shoe; the second split usually arrives on a weak hand.
2. **Counter's Comeback** -- be at the shoe's deepest loss, finish the shoe ahead, **with zero
   deviations**. Hard: `ComebackKing` + `DeviationFree` at once (`src/Achievement.cpp:31-32`); the
   tilt is the point.
3. **Full Kelly, No Bust** -- wager full Kelly for an entire shoe, never bust a hand, finish ahead.
   Hard: full Kelly is brutal variance, and a bust is one card.
4. **Negative-Count Hat Trick** -- three blackjacks in one shoe with the true count **negative at
   each**. Hard: blackjacks correlate with a positive count, so this is a genuine long shot.
5. **The Standing Sixteen** -- stand on 16 vs 10 at least 4 times in one shoe and finish the shoe
   ahead. Hard: a 16 vs 10 stand loses roughly two thirds of the time; four of them and a net win is
   the tail.
6. **Surrender Perfect** -- face at least 3 surrender opportunities in one shoe, take every one the
   chart names, zero deviations. Hard: opportunities are rare (16 vs 9/10/A) and the chart is strict.
7. **Clean Shoe At Eight** -- a full shoe at the **maximum deck count**, zero deviations, finish
   ahead. Hard: more decks is more hands is more chances to slip.
8. **Double On The Ten** -- double a hard 10 against a dealer 10 and win, twice in one shoe. Hard:
   the chart rarely authorises it and the dealer 10 is the worst case.

**R2-2 · The new ACHIEVEMENTS (D4b, the simple tier).** Pick, edit, replace. Note the split: some are
detectable **today**, some need a 0.7 feature -- the manifest must not book an achievement whose
signal does not exist yet.
YOUR CALL: Add all of them. -> APPLIED: D4b asserts >= 19 ids (12 + 7), all seven named; the three feature-gated ones DEFERRED to D6c / D2c / D6b.
- Detectable today: **First Win** (win your first hand) · **Two In A Row** (win two hands
  consecutively) · **First Split** (split your first pair) · **First Double** (place your first
  double) · **No Free Money** (finish a shoe with zero surrenders) · **Eight-Deck Debut** (play a
  shoe at max decks) · **Patience Pays** (stand 16 vs 10 once and win).
- Needs a 0.7 feature, so it lands with that item, not with D4b: **Count Checked** (answer the drill
  count correctly -- needs D6c) · **History Keeper** (keep 10 Lab runs -- needs D2c) · **Speed
  Reader** (finish a drill shoe at 4x -- needs D6b).
- Already built, do not duplicate: `DeviationFree` (0-leak shoe) and `TextbookPlayer` (50 perfect
  hands) -- `include/Achievement.hpp:29-30`.

**R2-3 · The legend form (D0a-2).** (a) text line + right-gutter swatch column [my rec: it honours
your (b) and keeps the tree's named, layout-reserved line]; (b) gutter swatch + label, delete the
text lines; (c) text lines only, no swatch.
YOUR CALL: lets do a. -> APPLIED in D0a: named text line stays the naming mechanism, gutter swatch is the colour key.

**R2-4 · The guard's runtime budget (D8a-3).** (a) 60 s [rec]; (b) 30 s; (c) 120 s. The number goes
into the test as an assertion, so a slow guard is red, not slow.
YOUR CALL: we can do 60 seconds, option a. -> APPLIED in D8a: assertion (d) of the red test.

**R2-5 · The wheel-direction collision (D1a-1 vs the replay list).** (a) keep both -- chart up =
newer, replay list up = earlier, recorded in both manifests [rec]; (b) flip the replay list to match
the chart (touches a green test); (c) flip the chart to match the list (against your D1a-1 answer).
YOUR CALL: keep both. -> APPLIED in D1a: chart up = newer, replay list up = earlier, unification FORBIDDEN.

