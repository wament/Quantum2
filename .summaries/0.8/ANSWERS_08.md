# ANSWERS_08 -- the reassessment after your decision sheet (2026-12-07)

You answered 63 of 64 in the first round. One is genuinely open (**E5b-3**, the top-right text --
a measurement question, handled below) and seven were stray `YOUR CALL:` separators I had left in
the sheet; they are deleted. Round 2 (section 5) added 21 more calls for night C, and **all 21 are
now answered**, written into their manifests as
`OPERATOR DECISION (2026-12-07, ROUND 2)` blocks, so the coder records your call
instead of inventing one, and the postchecks can assert it.

Four of your answers were questions back to me. They are answered here with measurements, in
section 2. Section 3 is the list of answers that changed the shape of a phase. Section 4 is the
night plan you chose (A / B / **C**). Section 5 is round 2: 21 short questions your answers
raised, each with a recommendation.

## 1. WHAT CHANGED IN THE SUITE

16 items became **21**: your answers created five features that had no manifest. They are night C
(`ORDER` 17-21): `PHASE_E0d.md` (the 0.5 s shake + deny sound), `PHASE_E1c.md` ("You Lose.
Restart?" + `numRestarts`), `PHASE_E1d.md` (one simulation engine), `PHASE_E3c.md` (typed wager +
1-chip main-bet step + 2x repeat), `PHASE_E6a.md` (the Escape / pause / "Quit Game?" stack, from
the two lines you added to `critiques.md:37-38`). Each new manifest carries a measured GROUND
TRUTH block (file:line), a per-file READ_BUDGET, Rule-0 POSTCHECKs that are red today, and its own
OPEN_DECISIONS -- the same shape as night A and B's.

## 2. YOUR TWO QUESTIONS, ANSWERED

### E1b-4 -- "give me more context on the two simulator engines. We should consolidate them."

There are two engines, and **the Lab is wired to the fake one.** Measured at `3441873`:

| | `Simulator` (the real one) | `SimLabSurface` (the Lab's) |
|---|---|---|
| files | `include/Simulator.hpp:161-182`, `src/Simulator.cpp` | `include/SimLabSurface.hpp:51-146`, `src/SimLabSurface.cpp` |
| how it prices a hand | a headless `Game` per shoe, seeded `Deck::shuffleWithSeed`, real draws | a **two-card stub ladder**: `src/SimLabSurface.cpp:533` `else if (dealerCard == 11 \|\| dealerCard >= 9)` -- no shoe, no draws |
| the numbers it reports | `SimResult` (`include/Simulator.hpp:83-110`): seed, decks, hands, shoes, games, `StopReason`, `ruinCount`, net, wagered, peak, maxDrawdown, finalBankroll, realisedEdge, riskOfRuin | `RunSummary` (`include/SimLabSurface.hpp:51-96`): the SAME headline fields, plus `convergence[]`, `band[]`, `realTimeEstimateSeconds` |
| percentiles / time-to-double | yes -- `percentileFan` at `src/Simulator.cpp:299`, filled at `:531` | no |
| progress UI | yes -- `start()/step()/pollProgress()/join()`, chunked, `liveGamesForTest()` | none |
| ruin | `ruinCount` + `StopReason` | refills the bankroll mid-run (critiques.md:33) |
| who runs it | the 0.5 simulator screen, and `test_simulator.cpp` | the Lab screen, `test_sim_lab_surface.cpp` |
| its own admission | -- | `src/SimLabSurface.cpp:8` claims "no Simulator.hpp / SimResult" in the tree (**stale** -- it is there), `:620-625` `simlab::fromResult(const SimResult&)` is a **declaration-only stub** ("the one seam left for B4b"), and `:126` labels the on-screen data demo: "When B4b lands, fromResult() sets demo = false and this line loses the label." |

So the Lab's "+1,225 on a 1,000-chip run" is not a model, it is demo arithmetic, and the
consolidation seam was left in the code and never wired. **Consolidation = implement
`fromResult()`, call `Simulator`, delete the ladder.** That is `PHASE_E1d.md` (night C,
`ORDER` 21), and it inherits E1b's gate (100,000 hands, |edge| <= 2.5%, pinned seed) as the number
that proves the engine is real. E1b (night A) keeps the Lab running and fixes the ruin/plot/label
semantics; E1d replaces the source. Neither deletes the other's work.

### E5a-2 -- "how to move from 1 to 500 without taking 10+ seconds of input?"

The arithmetic first, because it says the repeat rate is not the lever:

| step | repeat cap | steps/s | time, 1 -> 500 |
|---|---|---|---|
| 10 (today's side bet) | OS auto-repeat, uncapped | ~15-30 | **~7 s -- this is the "10+ seconds" you felt** |
| 1 (your answer for the main bet) | 0.15 s | 6.7 | **74.6 s** |
| 1 at your 2x | 0.075 s | 13.3 | **37.3 s** |
| 1, accelerating ramp (halve every 10 steps) | 0.15 -> 0.01875 | rising | ~20 s, unpredictable landing |
| Shift = +25 | one press | -- | **20 presses** |
| Ctrl = +100 | one press | -- | **5 presses** |
| typed "185" | 3 keystrokes | -- | **3 keystrokes** |

A 1-chip stepper is inherently slow, so my recommendation is a policy with THREE parts, and the
first is the one you asked for: **(1) type the number** (the plumbing is proven in this tree:
`src/InputHandler.cpp:1465-1500` name entry and `:1502-1580` the shoe-code field, both
`sf::Event::TextEntered`); **(2) coarse modifier steps** (Shift = +25, Ctrl = +100) for the mouse-
and-hold case; **(3) one named repeat policy with two rates** -- `LIST` 0.15 s for row arrows
(the wheel's proven number, `src/InputHandler.cpp:1896`) and `FINE` 0.075 s for value steppers
(your 2x). I recommend AGAINST the accelerating ramp: the value under a held key becomes
unpredictable, which is the bug you reported on the rules panel (critiques.md:30). All of it is in
`PHASE_E3c.md` (night C) and the rates are named by `PHASE_E5a.md` (night B).

## 3. YOUR ANSWERS THAT CHANGED A PHASE'S SHAPE

| your answer | what it did to the plan |
|---|---|
| E0a-2 your predicate | the fix is quoted VERBATIM in E0a: `if (total == 17 && isSoft \|\| total < 17) hit();` -- hit only soft 17 or total < 17, so a HARD 17 never hits. Measured cause: `src/Game.cpp:2763-2770` applies the soft-17 rule to EVERY soft total >= 17 (`Hand::isSoft()` is true for soft 18/19/20/21), so under the shipped H17 default the dealer draws on a soft 21. |
| E0a-1 your language note | the rules panel's strings move to your words (H17 = "dealer Hits on soft 17", S17 = "dealer stands on ANY 17") at `src/GameRules.cpp:38`, toggle at `:79` -- a step added to E0a's rubric. |
| E0b-1 "encode the proper behavior rather than calling twice" | E0b's target is the LEGAL action from one ask, at three sites: the D, P and R fall-throughs at `src/Game.cpp:2483-2493` (`if (!doubleDown()) hit();` etc.). |
| E0b-2 the shake + sound | **new item E0d.** Nothing in the tree shakes (the only `shake\|wobble\|jitter` hits are seat-lane "nudge" comments), and there is no deny asset -- `assets/sounds/` is win/card/lose/bet/blackjack/chip. E0b keeps the RULE, E0d owns the FEEDBACK. |
| E0b-3 tournament override | the aggressions are already mode-gated (`src/Game.cpp:2463`: `tournamentActive_ ? tournament->aiAdvice(...) : giveBasicStrategyAdvice(...)`), so E0b makes the tournament advice a LAYER over basic strategy and ADDS the negative tests you asked for: regular play and the practice tool never split tens, never double a hard 8. |
| E0c-1 "add this as a custom rule" | E0c gains a `GameRules` field (the struct at `include/GameRules.hpp:28-41`), ADDITIVE json (a pre-existing profile must load), a settings row (the toggle precedent at `src/GameRules.cpp:79`) and the engine gate. The Daily IGNORES custom rules (`include/DailyChallenge.hpp:99`) -- E0c says what the Daily uses. |
| E1a-3 "You Lose. Restart?" + `numRestarts` | **new item E1c**, and E1a is told NOT to implement a below-minimum clamp. Home for the stat: `PlayerStats` (`include/GameRecord.hpp:37-71`, plain ints, additive json, written on the B7 save choke point `Game::persistOnExit()`). Reset target: `Constants::GameConfig::STARTING_BANKROLL = 10000` (`include/Constants.hpp:329`). |
| E1a-4 ALL IN on the HUD panel too | E1a gains a second label home (the player's HUD panel), not just the six seats. |
| E1a-5 "I was able to double... investigate further" | E1a gains an investigation with the mechanism pre-named: `Hand::canDouble()` (`src/Hand.cpp:72`) has NO bankroll term; the money gate is `p.placeBet()` INSIDE `Game::doubleDown()` (`src/Game.cpp:1881-1885`, logs "cannot afford the bet"); the NPC caller then hits() (`:2483-2485`). The leg must say WHICH path let you double. |
| E1b-2 ruin "a + c and reset... sharp spike" | E1b's plot must show the reset, not smooth it away: stop, report the hand it died on, count busts, reset the plotted line. |
| E1b-4 consolidate the engines | **new item E1d** (section 2 above). |


| E2a-1 "approximately the size of the text itself" | the offset is the text's MEASURED height in scaled world units; the literals `+ 160.f` (`src/GameRenderer.cpp:700`) and `CARD_HEIGHT + 120.f` (`:1250-1252`) are deleted. No magic 20. |
| E2b-1 "b, with the label under each offset hand" | NOT one row under the name for every seat: split seats get one pill under each hand. The split case is now the hard case and carries the tests. |
| E3a-1 "to the left of the players hand... can be lowered" | the 3-row block is NOT in the left column; it sits left of the player's fan and may drop. Bigger collision set: the pill (E2b), the fan, the ALL IN label (E1a-4), the banner (E2c), the neighbour lanes. |
| E3a-3 "paid out before any player can split" | good news: **already true**, and E3a became a PROOF item. `RoundDealer::resolveSideBets()` prices from `getCard(0)`/`getCard(1)` and moves the chips at `src/RoundDealer.cpp:84`, INSIDE `deal()` -- `src/Game.cpp:2297` records "BEFORE any main-hand settlement". E3a asserts the order and labels the bet as the initial hand's; it does not move the settlement. |
| E3b-1 "2x as fast" + E3b-2 "step by [1]... type a bet size" | the FINE rate is 0.075 s (named once, shared with E5a), the side bet steps by 1 with min 1 / max `min(100, stack)`, and the main bet's step + typed entry are **new item E3c**. |
| E4b-1 "we don't need to show anything" | my "Answers: H/D/S/P/R" fallback is REJECTED. Prompt off = no buttons and no replacement line; prompt on = buttons + answer the question. |
| E4c-3 "no, it is just the pause time... give a 5 second pause after the inital deal" | the animation-scale step is REMOVED from E4c (it becomes a "prove it is untouched" check) and the 5 s deal pause is the headline. E4c must print how 5 s scales on the other tiers by the `npcActionDelay` factor (Slow 10 s, Fast 1.5 s, AutoPlay 0.75 s, Hyper 0.25 s) and flag it if 10 s at Slow is unacceptable. |
| E4d-1 counting-tool-first | the BLOCKER is answered with a recipe, and E4d's FIRST_RED_TEST is now that exact sequence: counting tool -> leave -> basic strategy -> click a response button = dead. That is a STATE LEAK between drill modes, not raw geometry. |
| E5a-2 "one policy, but faster in some instances" | one named policy, TWO rates: LIST 0.15 s (rows), FINE 0.075 s (steppers) -- and the "1 to 500" answer is typing + coarse steps (E3c). |
| E5b-1 (c) + E5b-2 | click SELECTS with a visible selection; Enter/double-click activates. Today every non-Replay row STARTS PRACTICE, which is the red state. |
| `critiques.md:37-38` (Escape) | **new item E6a.** The felt is already right (`src/InputHandler.cpp:91-97` Escape -> `AppMode::Paused` + Resume row); the five activities are not -- they route Escape to `returnToMainMenu` (`:176-201`). No quit dialog exists. |

## 4. THE NIGHT PLAN (your pick: three nights)

| night | items | leg TIMEOUT sum | worst 2-pass at ITEM_TIMEOUT 13,500 |
|---|---|---|---|
| A | E0a E0b E0c E1a E1b E2a E2b E2c E3a E3b (`ORDER` 1-10) | 42,000 s = 11.7 h | 10 x 2 x 13,500 = **75.0 h** |
| B | E4a E4b E4c E4d E5a E5b (`ORDER` 11-16) | 24,600 s = 6.8 h | 6 x 2 x 13,500 = **45.0 h** |
| C | E0d E1c E3c E6a E1d (`ORDER` 17-21) | 21,000 s = 5.8 h | 5 x 2 x 13,500 = **37.5 h** |

All three are inside the 80 h/night cap. The whole slate is 87,600 s = 24.33 h of legs, 48.67 h
over two passes (measured from each manifest's `^TIMEOUT:` line, not by hand). The launcher now
slices A/B/C by NAME, not by glob, because `E0d`, `E1c`, `E1d` and `E3c` sort alphabetically INSIDE
night A's range -- a `PHASE_E*.md` glob slice would silently put night C's work in night A.

Night C runs last because four of its items depend on nights A/B: E1d consumes E1b's plot/label
work; E1c and E6a share one two-row modal helper (the first to land names it, the second reuses
it -- the duplication class); E3c consumes E5a's named repeat rates; E0d hooks E0b's refusal
sites. Those notes are in the manifests.

## 5. ROUND 2 -- the questions your answers raised -- **ANSWERED 21/21 (2026-12-07)**

You answered every one. Eighteen took the `Rec` as written (Q1-Q6, Q8-Q10, Q13-Q21); three carried
their own content and changed a phase:

- **Q7 (E1c)** -- "not the daily either. only on the regular table. if a player cannot bet anymore
  during the daily challenge, the challenge imediately ends." E1c is now a TWO-exit item: the
  "You Lose. Restart?" modal (Yes/No, default No) in `AppMode::Playing`, and in the **Daily** NO
  modal at all -- a bust ends the challenge through the door the tree already owns,
  `Game::finishDailyShoe` (`src/Game.cpp:420` → `commitDailyResult` → `dailyComplete_ = true` `:440`
  → `AppMode::DailySummary` `:446` → "No further shoe." `:449-450`). Measured gap that makes the
  item precise: the tree ALREADY names this state for NPCs -- `src/Game.cpp:2203-2208`,
  `getBankroll() < activeMinBet()` → "<name> is out of chips and sits out this round" -- while the
  HUMAN path just returns silently from `Game::confirmBet()` (`:2158`, `:2164-2167`). E1c's
  TIMEOUT went 4,200 → 4,800 and it gained a postcheck for the Daily exit.
- **Q11 (E3c)** -- the side bet gets NO typed field ("the limits are low enough"). E3c shrank:
  typed entry is main-bet only; no `T` key, no side-bet field, no typed-value-vs-100-cap case.
- **Q12 (E3c)** -- "shift +100, no ctrl, plus typed entry." One coarse tier: Shift = ±100.
  1 → 500 is 5 Shift presses, or 3 keystrokes typed.

Q17 is confirmed for `E5a`/`E3b`/`E3c` (LIST 0.15 s rows, FINE 0.075 s steppers, one header), and
Q18 is confirmed for `E0c` (soft-21 custom rule defaults OFF, inert in the Daily).


- **Q1 (E0d)** does the shake fire for an NPC's refused action, or only the human's? Rec: human
  only -- an NPC refusal is not your action.
- **Q2 (E0d)** the deny sound: generate a new `assets/sounds/deny.wav` (a checked-in stdlib-only
  script writes a short low blip; `tools/` has no audio generator today), or reuse `chip.wav` /
  `lose.wav`? Rec: new `deny.wav` -- `lose.wav` already means "you lost the round", and reusing it
  gives one cue two meanings.
- **Q3 (E0d)** the shake's shape: Rec ±4 world units, 3 cycles in 0.5 s, decaying, horizontal.
- **Q4 (E0d)** scope: only the two refusals you named (split at max hands, double-after-split off),
  or EVERY refused human action (hit on a finished hand, surrender when off, double at 0 chips)?
  Rec: every refusal at the `logInvalidAction` choke point, so the rule is one rule.
- **Q5 (E0d)** is 0.5 s fixed at every speed, including Hyper/Gamer? Rec: fixed -- it is feedback,
  not pacing.
- **Q6 (E0d)** does a mouse click on a disabled control shake too, or only the key path? Rec: both.
- **Q7 (E1c)** which modes show "You Lose. Restart?" -- the regular table, the Daily (a fixed
  stack), the tournament (its own leaderboard end), practice, the drills (their stack reseeds
  itself, `include/DrillScorer.hpp:136`)? Rec: the table and the Daily only.
- **Q8 (E1c)** does the restart reset the STACK only, keeping career stats, shoe history and
  achievements? Rec: stack only.
- **Q9 (E1c)** is `numRestarts` a career (saved profile) int, a session int, or both? Rec: career,
  in `PlayerStats`, printed on the stats dashboard.
- **Q10 (E1c)** the prompt's rows: one "Restart" row, or "Yes"/"No" (default on No, so a stray key
  cannot reset you), Enter activates, Escape closes (your Escape rule)? Rec: Yes/No, default No.
- **Q11 (E3c)** typing: type digits straight at the betting state, or press a key first? And does
  the side bet get its own typed field? Rec: digits direct for the main bet; `T` opens it for the
  side bet.
- **Q12 (E3c)** the main bet's coarse step: +25 (Shift) and +100 (Ctrl)? Rec: both.

- **Q13 (E6a)** the pause screen's rows INSIDE an activity: the felt offers Resume/quit; a drill, a
  tournament and the sim setup each need a named set. Rec: Resume / Restart / Quit to menu.
- **Q14 (E6a)** while paused, do the tournament's clock and a drill's question timer FREEZE?
  Rec: yes, both -- a timed tournament that keeps running behind the pause menu is a fairness bug.
- **Q15 (E6a)** which screens are "submenus" that go back a step, and where does back land -- the
  screen it opened from, or always the main menu? Rec: back to where it opened from.
- **Q16 (E6a)** does the window's X button show "Quit Game?" too, or save-then-quit (today's B7
  behaviour)? Rec: X saves and quits; the dialog is your word for the KEY.
- **Q17 (E5a/E3b)** confirm the two named rates in one header used by the wheel, the arrows and the
  wager keys: LIST 0.15 s for row arrows, FINE 0.075 s for value steppers?
- **Q18 (E0c)** the soft-21 custom rule: default OFF (today's shipped behaviour), and inert in the
  Daily because the Daily uses its own fixed rules? Rec: default OFF.
- **Q19 (E1d)** the Lab's run mode: chunked with the progress lines the 0.5 screen prints
  (percentiles, time-to-double, hands/s), or the simple synchronous run that freezes the window on
  a long run? Rec: chunked.
- **Q20 (E1d)** delete the stub ladder entirely, or keep `demoSummary()` as a test fixture (the
  Lab's test file builds `RunSummary` rows with it today)? Rec: delete the pricing path; keep the
  fixture only if a test needs it, named in the report.
- **Q21 (E5b-3)** the top-right text -- see section 6.

## 6. E5b-3, the one blocker, and how it gets closed

You left it blank, which is the right answer: nobody can name that text without watching frames.
Measured so far: no draw site in `src/` anchors text to the right (`grep -rn "Anchor::Right\|TopRight"
src/*.cpp` is EMPTY) and nothing calls `sf::Window::setTitle`, so it is not a felt row. The
candidates are the Logger/console's live status line, the achievement toast
(`game.hudState.pendingAchievementName`, cleared only by `RoundEngine::tick`, which does not run in
`AppMode::DailyHistory`), and the harness layout dump's per-frame rows (`include/LayoutDump.hpp`).

`PHASE_E5b.md` is written so the leg (1) ships the row hit-test and click-meaning fixes you
approved (E5b-1/2/4/5), (2) instruments the top-right region for ~30 frames with the harness dump
ON and OFF and prints each draw site with its rect and its per-frame delta, then (3) STOPS at
keep / throttle / gate-behind-the-harness and puts the evidence in `RESULT_E5b.md` for you. It is
forbidden from "fixing" the churn by deleting a feature it cannot name. When that report lands I
will relay the evidence and you pick.

## 7. WHAT IS SAFE TO LAUNCH RIGHT NOW

Nights A and B need no further answers -- every answer you gave is in their manifests, and the two
items whose answers created night C work (E1a's bust branch, E3b's main-bet step) are told to hand
that work off, not to guess at it. Night C's manifests carry their own OPEN_DECISIONS with the
same rule: record the question, do not invent the rule. So `--check A` / `--go A` is good to go
tonight; the round-2 answers sharpen night C, which runs third.

