# IDEAS — Blackjack2 (feature backlog, **not committed**)

**Status: a menu, and — since 2026-11-13 — a scheduled one.** The ideas marked in the **0.5 slate** column are
sequenced (see **Build order**); the rest are propositions, not committed, and are not part of any defect plan. This
is still the **source of truth** for the feature ideas under consideration. Read `CONTEXT.md` for the state of the
code these would build on, and `NEXT_STEPS.md` for what is actually scheduled, phase by phase.

**Citations.** The Verified reference table below was re-audited row by row at HEAD `19a32c5` (suite 461), applied by A8b — see `.summaries/0.5/EVIDENCE.md` §A8a/§A8b; naming the function beats naming the line. The audit point was `7fd9e4b`. A
citation in these documents has a **half-life of one feature** — prefer naming the function over the line, and
re-verify before building on any of them. §Verified reference table is where that drift shows up.

**Built already, and one entry shelved.** **#4** ships **both** halves that are buildable — the **shoe code**
(codec, import, surface) and the **Daily's one-and-done screens** (the gate, the summary, the copy buttons, the
past-dailies list, the replay from it, and the shoe-record share). **#6 is SHELVED (2026-11-13)** — the whole entry,
**including the Progress tab that shipped with it**, on the user's read that the charts do not convey anything:
see #6 in place for the evidence and what it leaves behind.

**Round scope, set 2026-11-13 (the 0.5 slate), re-sequenced the same day.**

- **#4 is BUILT (2026-11-13, all four milestones, plus milestone 4a).** **#6 is SHELVED**, so the slate's next item
  is **#3 Leak Report**. The chart hit-test layer that was "second up" is shelved with the entry.
- **#1, #2 and #3 are approved**, and are **one at a time** — each is large enough to be its own round, with its own
  `NEXT_STEPS.md` section, its own commits and its own verification. Two of them in one pass is not "efficient", it is
  an untestable merge.
- **#7 and #8 are re-scoped** (see their entries): #7 becomes **Achievements *and* Challenges** — the existing twelve
  achievements stay exactly as they are, and challenges are the *other* kind of thing; #8 becomes the **Practice
  Tool**, a rename of the strategy trainer plus a "what do you want to practise" chooser.
- **#5, #9 and #10 are postponed** — kept on the list with their design intact, not scheduled, and **nothing may be
  built "for" them** (no `BetPolicy` extraction ahead of #2, no shared-shoe plumbing ahead of #9, no tutorial hooks
  ahead of #10). **And #9's live half is dead, not postponed (2026-11-13):** no ghost seat and no race strip beside
  the felt during play — a shoe is a function of the actions taken on it, so two diverging lines are two different
  shoes. Comparison is **post-hoc: two replays side by side** (see #4's comparison half and decision #13).

---

## The one-paragraph version

Blackjack2 is unusually well positioned for a certain kind of feature: it already records **everything** (a shoe's
exact order in sixteen bytes, per-round count and edge, every strategy deviation) and it already has a **headless
engine**. Most of the ideas below are therefore not new engines — they are new *questions the player can ask* of data
the app is already writing down. The cheapest high-value ones (3, 4, 8) are mostly presentation plus one or two pure
functions. The expensive ones (2, 5) point the headless engine at a question, which is what it is already built for.

| # | Feature | Effort | 0.5 slate | New engine? | Depends on |
|---|---|---|---|---|---|
| 1 | Decision Fork — "what would have happened" | L | **Built — B2c (the strip + markers + study label) · 2026-11-21** | No — reuses the headless engine | nothing hard; the reconstruction it needs exists and is tested |
| 2 | The Simulation Lab (Monte Carlo) | L | **Built — B4c · 2026-11-21** | Thin wrapper on `Game(true)` — the Lab points the existing headless engine at the question | extracting `BetPolicy` out of `BettingHandler` (**shipped as B4a**) |
| 3 | Leak Report — EV-priced mistakes | M | **approved · 3rd** | No — one EV table | nothing |
| 4 | Shoe Codes + Daily Challenge | **S** remaining | **first up** | No — needs no new engine | nothing. **The Daily ships**; the code and comparison halves remain |
| 5 | Bet Spread Designer | L | **postponed 2026-11-13** | No — needs #2 | #2 |
| 6 | Bankroll Chart tab | — | **SHELVED 2026-11-13 — the whole entry, incl. the shipped Progress tab** | — | — (the tab is on screen today; see #6 in place for what removing it would take) |
| 7 | Achievements **and** Challenges | M | **re-scoped 2026-11-13 · 8th** | No — a second table beside the first | nothing |
| 8 | **Practice Tool** — counting *or* basic strategy | **S** | **Built — B5a (rename + chooser) · 2026-11-20** | No — a HUD filter + a chooser; the HUD filter is B5b | B5b (the mask, `DrillScorer`, the practice bankroll, `drillBest`, the byte-identical-profile test) — the Counting branch is a labelled stub in B5a |
| 9 | Ghost Rival | M | **postponed 2026-11-13** | No — replays a recorded shoe | #4's codes, #2's policies, ~~#6's primitives~~ (built, **no consumer since #6 was shelved the same day**) |
| 10 | Onboarding Campaign | L | **postponed 2026-11-13** | No — a scripted mode | nothing |

Runners-up are at the end, along with what was deliberately left out and why.

---

## The rules every idea inherits

These are properties of the current tree, not preferences. Every idea that touches a shoe, a history, or the profile
inherits them, so they are stated once here rather than rediscovered per feature.

**1. A shoe is its seed, not a copy of itself.** A `ShoeRecord` stores `shoeDecks` + `shuffleSeed` + `shoeCardCount`
(`GameRecord.hpp:202-217`), and `Deck::create(shoeDecks)` followed by `shuffleWithSeed(shuffleSeed)` rebuilds that
shoe card for card, cut card included — proven by the `[Golden]` shuffle cases. Anything that needs a past shoe's
exact order (forks, codes, ghosts, re-deals) is a data-formatting task, not a feature.

**2. A seed describes a *fresh* shoe. A continuation shoe is a different object.** For `isContinuation == true`,
`create + shuffleWithSeed` rebuilds a shoe that was **never dealt** — the suite asserts the reconstructed order
differs from the real one. Consequences, stated once:

- **Replay** is correct: it takes its card count from `shoeCardCount`, not from the reconstruction.
- **#1 forks** must refuse to fork past a reshuffle. Not tidiness — necessity.
- **#4 codes** must refuse to encode continuation shoes in v1.
- **#9 ghosts** must not race on a continuation shoe.
- The full fix, when a feature genuinely needs exact order past a reshuffle: add
  `reshuffleWithRemainingWithSeed(played, seed)`, mirroring the `shuffle` / `shuffleWithSeed` seam. The dealt set is
  derivable from the record's own rounds, so a continuation shoe *is* faithfully reconstructible — it needs that one
  seam. Do not build it speculatively; build it with the first feature that needs it.

**3. A seed means the same shoe on every machine.** The shuffle is program-defined (`shuffleShoe`, `Deck.cpp:30`)
rather than `std::shuffle`, whose output is implementation-defined, and a fixed seed reproduces a hard-coded card
order under test. A shoe code is therefore shareable. Any new RNG-dependent feature must go through the same seam —
`Deck::shuffleWithSeed` — and never introduce a parallel engine, or the feature measures a shoe the game cannot
produce.

**4. Any surface that reads shoe history must say which mode it is reading.** Career `longHistory` is Regular-only;
Daily and tournament shoes live in their own capped vectors (`PlayerProfile.hpp:74-80`), tagged by `ShoeRecord::mode`
and routed by `PlayerProfile::addShoeRecord()`. A view over `getLongHistory()` alone silently omits Daily and
tournament play. Do not invent a second source model: `include/HistoryBrowser.hpp` is the pure, tested source-switch
(Career / Daily / Tournament, empty-skipping, labelled) and both `Replay` and the Progress tab consume it — reuse it
(and a chart and the browser cannot drift apart). **2026-11-13: with #6 shelved, `Replay` is the live consumer; the
rule and the module stand.** The caps (30 Daily / 20 tournament / 20 multiplayer shoes,
`Constants.hpp`) mean a measure taken "over history" is a measure over a **window**: evaluate at the moment the shoe
is booked, and keep any aggregate incremental so a peak survives eviction.

**5. A session that must not touch the career profile says so with one predicate.** `Game::persistsProgress()`
(`Game.hpp:297-298`) gates the write path, the history path and the achievement path together, and
`tests/test_persists_progress.cpp` locks it. #1, #2, #4, #8 and #10 all run on the live `Game`, so all five inherit
it. The test every one of them carries is the same: **a run leaves the saved profile byte-identical.** Two sibling
mechanisms exist and neither is a substitute: `setPersistable(false)` is a blanket write-off for a seat that builds
its own table (the Daily, the tournament, every NPC), and the narrow commit (`commitDailyResult()` /
`commitTournamentShoe()`) records exactly one thing by read-modify-write of the career file. Note the trap the Daily
taught: the profile's own `currentHistory` is the *career's* in-progress shoe, so a non-career session must never let
it into its records — which is why `addModeShoe` takes the caller's rounds verbatim while `addCareerShoe` overwrites
them.

**6. Schema policy for new profile fields.** Write the field unconditionally, read it with `j.value(key, default)`.
That is a partial-write guard, not legacy support. A *reader for a field that is no longer written* is banned. When a
field's **meaning** changes rather than a field being added, bump a schema version and wipe-and-rebuild rather than
carrying a translation branch. Consequence: the load path recovers from a throw by moving the damaged file aside and
starting fresh, so a **required** key that goes missing loses the whole profile, not one field — which is why nested
`from_json` readers must be as guarded as the top-level ones, and why a hand-authored profile for a test must write
every nested required key.

**7. Anything that draws a new string, chart, or layout goes through a pure helper.** Extract the string, the table,
or the geometry into a function with no window and no `Game&`, and test that. Every feature that skips this step
becomes untestable, which is the root cause of the whole 0.4 defect list. `ChartPrimitives.hpp` and
`HistoryBrowser.hpp` are the pattern to copy. Layout is part of this: a screen laid out in absolute pixels, or in
window pixels while drawing into the fixed 1600×900 world view, fits exactly one window size. Derive every position
from the view size (`StatsDashboard::worldDrawSize`) and verify on screen with `tools/visual_check/`.

**8. The app can reconstruct any past shoe exactly, and a fork reveals the dealer's hole card.** That is a
**cheating lens**, and it applies to #1, #4, #9 and the seed-derived ideas at the end. Anything that ships on that
lens should be labelled as study, and none of it should be usable inside a Daily — the app can rebuild today's shoe
from its date, so a Daily is a solved puzzle to anyone who knows that.

---

## 1. Decision Fork — "what would have happened"

**Effort L · flagship teaching feature · highest value-per-line in this document**

**Status: approved for 0.5, 4th in the slate, and its own round.** Not to be started before #4, #6 and #3 have had
theirs — it is the largest of the three approved features and the one that benefits most from the smaller ones
existing first (its "play the shoe that got away" tail is #4's code).

### Pitch
Pause a Replay at any decision point, choose the action you *didn't* take, and watch the hand play out from that
branch. Two lines, one divergence point. "You hit 16 vs a 10. Standing pushes. Here it is."

### Why this app, why now
The app can rebuild any past shoe exactly: `ShoeRecord` carries `shoeDecks` + `shuffleSeed`, and
`Deck::create(shoeDecks)` + `shuffleWithSeed(shuffleSeed)` reproduces the order card for card, cut card included,
with the reconstruction proven by tests. `Deck::setCards()` installs an exact order directly. The round engine is a
tick-driven state machine that a headless `Game` runs without a window. Every part of a fork — restore a deck state,
apply a different action, run the engine, compare — already exists as a separate part, and the riskiest third (exact
reconstruction) is built and tested. Nobody has screwed them together yet.

This is what turns the app from *a game you can review* into *a game you can learn from*. The advisor and the trainer
can only ever tell you what was right in the abstract; a fork shows you the consequence.

### The experience
1. Finish a shoe, open it from the history list as today.
2. Step through with the existing slider. At any point where **you** had a decision, a fork marker appears on the
   timeline. Use ASCII (`>>`), never a typographic glyph: a string reaching `sf::Text` is decoded as ANSI, so a
   multi-byte marker renders as tofu.
3. Press **F**. The replay freezes; the legal actions for that moment light up, with the one you took marked, and the
   advisor's recommendation marked too.
4. Pick a different one. Your hand resolves, the dealer plays out, the round settles. The original line stays visible
   as a ghost; the fork line is drawn in a contrasting colour.
5. A one-line verdict under the table: **stood → push (+$0) · hit → bust (−$50)**.
6. Optionally "run the whole shoe from here" to watch the divergence compound — with the honesty caveat printed on
   screen (see gotchas).

### Design detail
- **Fork scope:** *this round* (default — exact and defensible) or *rest of shoe* (dramatic, drifts). Ship
  round-only first; the shoe-length mode is v2.
- **Forks are never authoritative.** They never touch `PlayerStats`, never write `longHistory`, never unlock an
  achievement, never move the bankroll. Run a fork on a throwaway headless `Game` with `setPersistsProgress(false)`
  — the shared predicate, not a fork-specific conditional — and lock it with the byte-identical test, because it is
  the one rule that, if broken, silently corrupts saved progress.
- **Fork budget:** unlimited per view, but cap stored concurrent forks per shoe (say 8) so replay data can't grow
  without bound.
- **Legal fork points:** player decisions only — hit / stand / double / split / surrender / insurance. Betting is a
  different species of what-if and belongs to #5.
- **Label it study.** A fork shows the dealer's hole card, so it is a cheating lens (rule 8). Say so in the UI, and
  keep it out of the Daily and out of any race.

### Implementation sketch
- **New** `include/DecisionFork.hpp` / `src/DecisionFork.cpp` — owns a headless `Game`, a restored `Deck`, and the
  resulting `RoundRecord`. Pure logic; no SFML beyond types.
- **New pure helper** `deckStateAtDeal(shoe, cardsDealtSoFar)` — reconstruct the shoe from its seed, then drop the
  first *n* dealt cards **from the back**. The back is right because `Deck::draw()` pops `cards.back()`.
- **Changed** `Replay` / `ReplayView` — fork markers on the step list, an action picker, a two-line comparison strip.
  `AppMode` gains `ReplayFork` with its own tick/draw/input path, per the rule that a mode owns its state machine.
- **Data** forks live in memory only, keyed by `(shoeIndex, roundIndex, handIndex)`. To pin one to the profile later,
  add a `forks` array to `ShoeRecord` under the schema policy (rule 6).

### Headless test surface
Unusually easy to test, which is a good sign for the feature:
- Restore a recorded shoe to just before a known decision, apply each legal action, assert the resulting
  `RoundRecord` matches a hand-written expectation — the deck order is fixed, so outcomes are exact.
- Assert a fork leaves the saved profile **byte-identical**. That is the "never authoritative" rule as a test.
- Assert the fork-marker set for a recorded shoe equals exactly the set of rounds where the human had a choice.

### Edge cases & gotchas
- **The cut card consumes two cards.** When `Deck::draw()` turns the cut card it immediately pops a second card
  (`Deck.cpp:174-182`). A reconstruction that replays one card per deal lands one card out and prints a confidently
  wrong verdict. Nothing looks wrong on screen, which is why this is the bug that bites hardest.
- **Mid-shoe reshuffle.** After `reshuffleWithRemaining()` the remaining cards are re-ordered from a fresh OS seed, so
  a fork past that point is not derivable from the recorded seed. Detect it (`ShoeRecord::isContinuation`) and
  **refuse to fork past a reshuffle** rather than inventing an answer (rule 2).
- **Card drift on long forks.** A different action consumes a different number of cards, so from the next round on
  everyone gets different cards. That is realistic, not a bug — but it must be stated on screen or players will read
  the second line as fate.
- **Surrender and insurance** change the card count in ways the reconstruction must model explicitly.

### Dependencies
Nothing hard. The reconstruction helper, the headless engine, the seed seam and the non-persisting predicate all
exist; a fork is the act of wiring them together.

### Open questions
- Should forks earn achievements ("found the winning line 10 times")? Tempting, and it would cheapen them. Probably
  no — but forks earning *trainer* credit is more defensible.
- A fork has to reveal the dealer's hole card to be legible. Fine in a study tool; the label has to be unmissable.

### Where it grows
Fork-on-bet (compare bet sizes on the same shoe) merges into #5. Fork-and-share — export a fork as a puzzle, "what's
the right play here?" — merges into #4's code format and is a genuinely good social hook that needs no networking.

**Built — B2c (2026-11-21).** The Decision Fork's presentation half is shipped: `include/ForkStrip.hpp` (the pure
marker/label/row layer — `kForkMarker` is the ASCII literal `>>`, `STUDY_LABEL` is the byte-identical string B2b already
ships at `src/Game.cpp:155`/`:1177`, `kDriftCaveat` is authored here and read by both draw sites), the `>>` round markers
drawn from `fork::forkMarkers()` by delegation (never a second walk), the two-line strip — study label first at 20 pt
`sf::Color(255,60,60)`, the card-drift caveat under it at 14 pt `sf::Color(200,200,210)`, then the taken line and the
what-if line at 14 pt and cyan — in both `GameRenderer::forkStripRowsForTest()` and `ReplayView::drawForkStrip()`, and
`ReplayLayout`'s world-unit strip band (`stripTop = worldH - 280`, pitch 24, `stripLeft = 60`, `stripRight = panelX - 20`),
identical at 1600x900 / 1280x800 / 900x560. `tests/test_fork_render.cpp` went red first (`ForkStrip.hpp: No such file
or directory`) and is green — six `[ForkRender]` cases, 553 → 559. `tools/visual_check/check_fork.py` proves F1-F7 on
:97 at all three sizes and is non-vacuous (stubbed marker loop → F2 red at all three; stubbed `kDriftCaveat` → F3 red).

**Deliberately not built:** rest-of-shoe forks (v2), pinning forks to the profile (that is the `forks` array on `ShoeRecord`
under the schema policy — no schema change was made), betting what-ifs (postponed #5), `reshuffleWithRemainingWithSeed(played, seed)`
(forks refuse continuation shoes by name), and the human-facing key binding into `AppMode::ReplayFork` (`src/InputHandler.cpp`
was off-limits; the on-screen route is `main.cpp`'s `--fork-fixture` seam — named as the follow-up in NEXT_STEPS.md).

**What this makes cheap:** A2/#4b reuses the divergence machinery (`ReplayForkEntry` + `fork::forkMarkers()`) and the strip
band in `ReplayLayout::Geometry` — a second lens onto the same shoe is a new row set, not a new layout.

---

## 2. The Simulation Lab (Monte Carlo)

**Effort L · the strategic bet · Feature 11 aimed at a question instead of at auto-play**

**Status: approved for 0.5, 6th in the slate, and its own round.** It opens with the `BetPolicy` extraction, which is
a refactor of `BettingHandler` and should land as its own commit before any simulation code exists. Do not do that
extraction early "to be useful" — it is postponed-#5/#9 plumbing until #2 is the round being built.

**Status: Built — milestone B4c, the Lab as a mode (2026-11-20).** The simulation of the Lab is now in front of the
player: `AppMode::Simulation` **appended** (15 -> 16) and the `Simulation Lab` main-menu row **appended** (11 -> 12),
a setup screen (hand count from a fixed list, bet policy from `BetPolicyId`, bankroll), a progress poll in `update()`
that returns before RoundEngine, and a results screen whose rows, seed line, real-time line and convergence plot come
from the pure `simlab::` surface helper (`include/SimLabSurface.hpp` / `src/SimLabSurface.cpp`) — one source of truth
for the screen and `tests/test_sim_lab_surface.cpp` (rule 7), with the plot shaded through `ChartPrimitives`
(`frame`/`range`/`isFlat`/`scaleX`/`scaleY`/`polyline`/`drawdownBands`/`bucketExtremes`, `runningPeak` for the band)
on the world-units basis. The seed is printed WITH the result, and the results header says
`SIMULATION LAB - DEMO (run engine B4b pending)` because **B4b's run engine is NOT in this tree** — the Lab runs on
`simlab::demoSummary`, pure and seeded through `Deck::create` + `Deck::shuffleWithSeed` (rule 3, no second RNG).
**Deliberately not built**: the parallel version, "save this run" (no `simulations` array — results are ephemeral,
`setPersistsProgress(false)` is the whole gate), and the #5 bet-spread designer. **What it made cheap**: asking a
question about a strategy without playing it, and arguing about a run by its seed.

### Pitch
"Run 50,000 hands with *these* rules and *this* bet spread — what actually happens?" Convergence plot, realised
house edge, risk of ruin, expected time to double, and the variance band you should expect to live inside.

### Why this app, why now
`Game(bool headless)` is already a display-free engine and the whole test suite is built on driving it. Feature 11's
per-instance concurrency spec is already written in the 0.3 notes. The Simulation Lab is that machinery pointed at
the one question the entire app is really about: **does counting plus Kelly actually work, and what does it feel like
over 10,000 hands when you can't sit through 10,000 hands?**

It is also the only feature here that answers a question the player currently *cannot* answer at all. Everything else
in the app is about the past; this is the only one about the future.

### The experience
1. Main menu → **Simulation Lab**.
2. Configure: rules (reuse the existing rules panel verbatim), counting style, bet policy (flat / Kelly at fraction
   *f* / Reko ramp / your own spread from #5), bankroll, stop condition (hands, shoes, or ruin).
3. **Run.** A progress bar and a live convergence plot; the app stays responsive because it runs on a worker thread.
4. Results: realised edge vs theoretical, win rate, max drawdown distribution, risk of ruin over N shoes, a
   bankroll-percentile fan chart, and — the persuasive one — **the same run with flat betting**, side by side.

### Design detail
- **Policies, not scripts.** A `BetPolicy` interface with `betFor(trueCount, bankroll, min, max)`; ship `Flat`,
  `Kelly(fraction)`, `RekoRamp`, `BasicStrategyNoCount`. These already exist as scattered logic in `BettingHandler` /
  `BasicStrategy::calculateKellyBet` / `calculateRekoBet` — the work is extracting them behind one seam, not writing
  them. That extraction is the shared piece #2, #5 and #9 all want.
- **Strategy policy** separately: `BasicOnly` vs `CountAwareDeviations`, so you can measure the cost of playing basic
  strategy while betting like a counter.
- **Determinism is mandatory, through the app's own seam.** Every run takes a seed and prints it, so a result can be
  re-run or argued about. Seed the Lab with `Deck::shuffleWithSeed` — do not introduce a second RNG, or the Lab
  measures a shoe the game cannot produce.
- **Never touches disk.** No profile writes, no achievements, no history. Structural, not a conditional at each call
  site: run every simulated `Game` with `setPersistsProgress(false)`, which gates all three paths at once.

### Implementation sketch
- **New** `include/Simulator.hpp` / `src/Simulator.cpp` — owns N headless `Game`s, a policy, and an aggregate result
  struct. No SFML types at all, so it links into the test binary trivially.
- **New** `SimResult` — hands, shoes, net, edge realised, peak, max drawdown, ruin count, percentile array, and the
  convergence series sampled every *k* hands.
- **Threading** start simple: one worker thread, N games sequentially, chunked so the UI can poll progress. The 0.3
  per-instance concurrency spec describes the parallel version; do not start there. Sequential is already fast enough
  for 50k hands and removes every shared-state question.
- **Changed** `StatsDashboard` gains a fifth tab for the results. `Tab` is an appended enum (Overview / Hands /
  Profits / Progress) — append, never insert, because its numeric order drives the tab cycle and the label table.
  The history-browser source switch is a **different enum** — `enum class Source` in `include/HistoryBrowser.hpp`,
  cycled by the `Tab` *key* (`sf::Keyboard::Key::Tab`) in `src/Replay.cpp`, labelled by the string `"Tab: switch history"`
  in `src/ReplayView.cpp`. A new `Tab` binding must check **which of the two it means**.
- **Data** results are ephemeral by default. "Save this run" would be a `simulations` array on the profile, under
  rule 6 — and honestly probably unnecessary.

### Headless test surface
The best in this document — the feature *is* headless:
- A fixed seed reproduces a `SimResult` exactly, bit for bit.
- Flat betting over a very large run converges to the theoretical edge within a stated tolerance (a statistical
  assertion with a generous band; keep the seed fixed so it is deterministic, not flaky).
- Ruin detection, stop conditions, and policy boundaries (never below `MINIMUM_BET`, never above `MAXIMUM_BET`, never
  above bankroll).
- A simulated run leaves the saved profile **byte-identical**.

### Edge cases & gotchas
- **Per-round disk writes will stall this.** The round-end autosave is gated to `AUTO_SAVE_EVERY_HANDS = 5`
  (`Constants.hpp:217`, enforced in `HandEvaluator.cpp`), so a 50,000-hand run writes the profile 10,000 times. That
  is a stall, not a crash, and the structural answer is `setPersistsProgress(false)` — not a tighter cadence.
- **Achievements and stats must be inert** in sim mode, or a run silently rewrites career history. The predicate
  covers the write, history and achievement paths together; a per-path conditional is how this goes wrong.
- **A long headless soak is precisely how you fall off the end of a shoe.** `Deck::draw()` guards both empty cases
  (the empty-shoe draw and the cut-card-with-nothing-behind-it case), so the soak ends the shoe instead of crashing —
  verify the sim treats a shoe end as a stop condition, not as an error.
- **Speed vs realism.** A sim that never pauses plays faster than a human. Report hands *and* an estimated real-time
  equivalent (hands/hour × shoe count) or the numbers mislead about how long this takes to live through.

### Dependencies
The `BetPolicy` extraction out of `BettingHandler`. Nothing else — the empty-shoe guard, the logging, the seed seam
and the non-persisting predicate are all in place.

### Open questions
- Is a sim a mode (`AppMode::Simulation`) or a panel inside the dashboard? A mode is cleaner and matches the
  project's rule; a panel is cheaper. Leaning mode.
- Should the Lab be reachable from the main menu at all, or tucked behind the dashboard as "advanced"? It is the most
  powerful thing in the app and the least game-like.

### Where it grows
#5 is the direct child. Beyond that: **"play your own career under flat betting"** — the counterfactual. Per recorded
shoe it needs exactly `(shoeDecks, shuffleSeed, shoeCardCount, isContinuation)`, sixteen bytes that are already
stored, so it is a data-formatting task rather than a feature. It is the most persuasive screen available to this app:
what flat betting would have done to *your* bankroll.

---

## 3. Leak Report — pricing your mistakes in dollars

**Effort M · best value-to-effort on the list**

**Status: approved for 0.5, 3rd in the slate, and its own round.** No prerequisite, and it is the feature that makes
the deviation data the app already writes mean something.

### Pitch
The app already knows every place you deviated from basic strategy. It does not know what that *cost* you. Price each
one against an action-EV table and hand back a ranked list: "you lost an expected **$12.40** this shoe, and **$8.10**
of it was standing on 16 vs a 10."

### Why this app, why now
`DeviationRecord` already captures `playerValue`, `dealerUpValue`, `wasSoft`, `wasPair`, `pairValue`, `actionTaken`,
`correctAction`, `bet` and `won`. The advisor already computes `correctAction` via
`BasicStrategy::getRecommendedAction(rules, ...)`. Every input to a leak report is already in memory. The only thing
missing is a table of expected values — and that table has the same shape as the strategy tables the project already
maintains.

This is also the feature that makes the existing deviation tracking *legible*. Right now "3 deviations" is a number
with no consequences; "you donated $8" is a reason to care.

### The experience
- A **Leaks** section on the shoe-end summary and a per-shoe card in the dashboard.
- Ranked list, biggest leak first: the situation rendered as actual cards, your action, the right action, the EV delta
  in dollars at the bet you actually made.
- A career rollup: "your top 3 leaks this career", which is the single most actionable screen in the app.
- Optional: a **Drill these** button that feeds exactly those situations into the Strategy Trainer.

### Design detail
- **EV table shape:** `expectedValue(total, dealerUp, isSoft, isPair, pairValue, action, rules)` → float, from a
  `constexpr` table of per-action EVs indexed like the existing strategy tables. Values are per-unit-staked, so the
  dollar figure is `evDelta × bet`.
- **Honesty labels.** These are infinite-deck EVs; with removal effects and a non-neutral count they are
  approximations. Print "approximate, count ignored" once, in the panel, not in a tooltip nobody reads.
- **Only price decisions you could actually make.** Insurance and surrender have rule-dependent EVs; if
  `gameRules_.surrenderType == Off`, don't show a surrender delta.
- **The Drill-these loop** is the whole point: `StrategyTrainer::startSession(deckCount, secondsPerSession)` exists,
  so add a mode that draws questions from the deviations instead of uniformly.
- **Say which mode you are pricing.** A career leak ledger spans shoes, and shoes now live in per-mode vectors
  (rule 4). A career number that silently covers Regular play only has to say so.

### Implementation sketch
- **New** `include/ActionEV.hpp` / `src/ActionEV.cpp` — the table plus
  `float actionEV(const HandSituation&, char action, const GameRules&)` and
  `float leakDollars(const DeviationRecord&, const GameRules&)`. Pure, header-light, no SFML.
- **New** `leakReportFor(const std::vector<DeviationRecord>&, const GameRules&)` → ranked `std::vector<Leak>`, sorted
  by dollars, with a stable tie-break so the UI doesn't jitter.
- **Changed** the shoe-end summary and `StatsDashboard` (a `Tab::Leaks`, appended, or fold into `Hands`).
- **Data** nothing new persisted. For a career leak ledger, derive it from the recorded shoes at read time rather than
  adding a field, consistent with the "record is the source of truth" design.

### Headless test surface
- Every cell of the EV table against a published reference set — this is a data table, so test it exhaustively, not by
  sampling.
- A hand-built `DeviationRecord` prices to an exact dollar figure.
- A deviation where you got *lucky* still shows a negative EV. This is the pedagogically important case and the one
  most likely to be "fixed" wrongly later, so pin it with a named test.
- `surrenderType == Off` produces no surrender delta.

### Edge cases & gotchas
- **`recentDeviations` holds the last ten and is cleared at a shoe boundary.** The cap is enforced by erasing the
  front (`Game.cpp:1193-1195`) and `HandEvaluator.cpp:194` clears the list at the boundary — so the last-ten list is
  not even stable across shoes. A career leak ledger cannot be built from it: derive it from the recorded shoes.
  Decide this before writing code.
- **Deviations are recorded per *play*, not per *hand*.** A split hand can contain several. Summing naively
  double-counts; group by hand first.
- **Doubling changes the stake.** The EV delta must be priced at the total wagered, not the original bet.
- **Don't show a leak for a decision the advisor itself would take twice.** Where two actions are EV-equivalent (soft
  18 vs 2 is the classic), the delta is ~0 and showing it as a "leak" teaches the wrong lesson. Suppress below a
  threshold.

### Dependencies
None hard. Use the pure-helper pattern (rule 7) so the formatting is covered too.

### Open questions
- Do leaks count against achievements, or is that punishing honesty?
- Dollars or percentage of the wager? Dollars are visceral; percentages compare across bet sizes. Probably dollars with
  the percentage in parentheses.

### Where it grows
Feed #10's onboarding ("here's the one mistake most players make"). Feed the **reference line**: a perfect-basic-
strategy run over your own seed *is* a walking leak report — **as its own replay, side by side with yours** (the
live ghost beside the felt is dead, 2026-11-13: divergence puts the two lines in two different shoes). And with #2
available, leaks can be priced exactly rather than from a table — run both lines 10,000 times and report the
measured difference.

**Built — milestone B1b, the leak panel (2026-11-19).** The ranked list is now in front of the player, and the
panel's rows are the module's data, not a second copy of the maths.

* **What shipped**: `Tab::Leaks` **appended** to `StatsDashboard::Tab` (a fifth tab inside the existing Statistics
  screen, reached from the main menu's `Statistics` row and cycled by Left/Right — no new `AppMode`, no new
  `MenuOption`, no new key binding), `StatsDashboard::setLeakData()` / `setLeakShoes()` / `leakRows()` /
  `formatLeakRows()` / `leakTotal()` / `leakHonestyLabel()` / `leakModeLabel()` / `drawLeaksTab()`, and the
  pure from-shoes reader `statsdashboard::leakDeviationsFromShoes()` in `src/StatsDashboard.cpp`, fed once at
  entry from `SessionLifecycle::startStatsSession()`. `tests/test_leak_report.cpp` (**#516–#521**, 6 cases) went
  **red first** — the compiler named the missing members (`'leakRowsForTest' is not a member of 'StatsDashboard'`,
  `'Leaks' is not a member of 'StatsDashboard::Tab'`) — and is green; the suite moved 515 → **521**.
* **One source of truth, asserted as bytes**: `leakRows()` is `formatLeakRows()` over
  `ActionEV::leakReportFor()`, and `drawLeaksTab()` draws exactly what `leakRows()` returns — no second sort,
  no second dollar figure, no re-derived total. The test asserts the panel's rows are **byte-identical** to the
  module's ranked list mapped through that same function, and that the headline total equals the sum of the rows.
* **The honesty label is in the panel's own data**, drawn as a row: `leakHonestyLabel()` carries the exact
  literal `approximate, count ignored` — the table is infinite-deck S17-with-DAS while the app defaults to H17
  and 6 decks, so every figure is an approximation and the approximation says so. `leakModeLabel()` names the
  mode it prices (**career = Regular shoes only**, rule 4), and every new string passes
  `PresentationLayout::isSfmlSafeAscii` (U13).
* **The ledger is derived from recorded shoes, not from `recentDeviations`** — that list is capped at ten
  (`src/Game.cpp:1351-1353`) and cleared at the shoe boundary (`src/HandEvaluator.cpp:194`), and `DeviationRecord`
  is not serialized (`src/PlayerProfile.cpp:206`), so either would price the last ten decisions of the last shoe
  and call that a career. The reader walks `ShoeRecord.rounds → playerHands`, rebuilds each situation with `Hand`
  (the object the game scored, not a re-implementation), takes the last recorded action, and asks
  `BasicStrategy::getRecommendedAction(rules, …)` — the advisor's own call, so the panel and the advisor cannot
  name two different correct plays. It **skips** any shoe whose `mode != Regular` and any `isContinuation` shoe
  (rule 2: a continuation's cards span a reshuffle no seed describes). Nothing new is persisted; `DeviationRecord`
  stays exactly 9 fields.
* **Deliberately NOT built here**: the **Drill these** button — the seam that feeds #8's Practice Tool, which is
  B5, later in the slate (the string is absent from `src`/`include`/`tools`, and the postcheck asserts it); the
  **shoe-end summary screen** (the idea's "Leaks section on the summary") — this round's surface is the dashboard
  tab, not the summary; and the **continuation-shoe reconstruction** (`reshuffleWithRemainingWithSeed`) —
  continuation shoes are refused, not reconstructed.
* **A correction the tests earned**: the idea doc's "soft 18 vs 2" example is **not** an EV-equivalent pair — it
  prices to 0.058837 per unit ($0.59 at the $10 minimum, a real leak). The genuine near-zero pair is **16 vs 10,
  stand vs hit: 0.000604/unit ($0.006 at the minimum)**. The panel never repeats the doc's example, and the
  suppression floor `kLeakEpsilonDollars = 0.01f` is what keeps the doc's "suppress near-zero" intent honest.
* **What this made cheap next**: B2 (#1 Decision Fork) can price a *branch* with the same `actionEV()` call this
  feature made a *deviation* cost — the table, the per-unit-to-dollar scaling and the "say which mode" label are
  already in place, so a fork's "here is what you gave up" line is a formatting task, not a new model. The
  from-shoes reader is the same walk #1's fork and #9's ghost need.

---

## 4. Shoe Codes + Daily Challenge

**Effort: BUILT — nothing buildable remains (the one open half is S, and it is blocked on the postponed #9) ·
the cheapest thing here with the longest tail · the real foundation for the postponed #9 (and, further out, #10)**

**Status: BUILT (2026-11-13) — milestones 1, 2a, 2b and 3 all landed; the 0.5 slate item is DONE, and the two
blocking decisions are ANSWERED.** What remains is the **comparison half** only, and **it is no longer blocked on
the postponed #9** (2026-11-13): the design is **two replays side by side**, not a ghost during play — see
*Not built* below for the divergence argument and for the transfer constraint that *is* the real blocker.

- **Codes leave the app, and they are copy-pasted.** A friend types or pastes the code and plays the same shoe. That
  makes the seed's portability (rule 3) a **support promise**: `shuffleShoe` is program-defined, so the same seed must
  keep producing the same order on every machine and every version. **The shuffle algorithm is frozen** — changing it
  breaks every code in the wild, so any change is a version bump with a stated migration, never a silent edit.
- **A code is a distilled, self-describing payload — not a seed dump.** It carries the shoe identity (deck count,
  shuffle seed, shoe card count) **plus everything needed to initialize the same game elsewhere**: the rule set
  (deck count, soft-17, DAS, resplit aces/tens, surrender type, max split hands), the **mode** the shoe was played in,
  the seat count, the counting style, and the starting bankroll. The seed is **mixed into** that payload (fixed field
  order + a fixed digit permutation + a checksum), so the code is not the seed in hex and the seed is not a contiguous
  run of characters inside it.
- **The format is a public API the moment it leaves the machine**: a **version** prefix, fixed width, an unambiguous
  uppercase alphabet, a checksum, and a decoder that **rejects** — never best-effort decodes — an unknown version, a
  wrong length, a bad character, a checksum mismatch, or any field outside the app's own ranges. A code is untrusted
  input from another machine; the decoder validating every field is the whole safety story (the B8 / B24 / B26 history
  is what an unvalidated field does to a profile).
- **What a code refuses.** A **continuation shoe** refuses to encode (rule 2). A **Daily shoe** refuses to encode: the
  date *is* the seed, so a Daily code is a solved puzzle (rule 8) and it would let anyone hand out the day's shoe.
- **What an import never does.** An imported shoe runs as a **non-career session** — `persistsProgress()` false
  (rule 5), with the byte-identical-profile test — and it is **never bookable as a Daily attempt**. The code's mode
  field describes how the shoe was *played*; it does not decide where the import *lands*.
- **Excluded on purpose:** the player's name (privacy, not a game variable), game speed (a preference, not a rule),
  and any bet spread (that is the postponed #5).

**Built — milestone 1 of 2, the codec (2026-11-13).** `include/ShoeCode.hpp` + `src/ShoeCode.cpp` +
`tests/test_shoe_code.cpp` (**#425–#435**, 11 cases / 5,176 assertions, 10-run soak 10 clean). Format **v1**: one
unbroken **26-character** token — 23 payload digits + 3 checksum digits — in a Crockford base-32 alphabet (no `I`,
`L`, `O`, `U`), so double-click selects it and a hand-read code cannot collide. Payload bits, MSB-first, fixed:
`version 4 | mode 3 | decks 4 | shoeCardCount 9 | rules 8 | players 3 | countingStyle 2 | bankroll 18 | seed 64` =
**115 bits = exactly 23 digits, no padding bits**, then a multiplicative digit scramble (stride 7 mod 23) and an
FNV-1a checksum. `describe()` renders one ASCII line naming what the code carries, for the entry screen.
**Two lessons the tests earned, both recorded in the source:**
* **No padding bits.** The first layout was 113 bits padded to 115, and the mutation test went red at 803/806: the
  two padding bits are bits a single-character mutation flips **invisibly**, so three mutations decoded "cleanly".
  Widening the bankroll field to 18 bits made the payload digit-exact and every mutation visible.
* **A reversal is not a scramble.** The seed is 64 bits ending at the last payload bit, so it is *digit-aligned at
  the end of the stream* — reversing the payload digits left the whole seed readable **backwards** at the front of
  the code, and the "not the seed" test caught it. The stride-7 scramble scatters it; the test now asserts that no
  8-digit window of the seed's plain base-32 rendering appears anywhere in the code, forwards or reversed.

**Built — milestone 2a, the import layer (2026-11-13).** `include/ShoeImport.hpp` + `src/ShoeImport.cpp` +
`tests/test_shoe_import.cpp` (**#436–#440**, 5 cases / 669 assertions, 10-run soak 10 clean, suite 435 → **440**).
`prepare(text)` decodes, maps and guards: it returns a `Setup` carrying the sender's decks, seed, shoe card count,
full rule set, seat count, counting style and starting bankroll, plus the two invariants **as data** —
`recordMode = ShoeMode::Imported` and `persistsProgress = false`. `codeFor(deck, shoeCardCount, mode, …)` encodes the
shoe the player is standing in (the shoe's *original* card count is passed in, because `Deck::size()` shrinks as
cards are dealt — **a code describes the shoe, not the state**: a friend who loads it plays the same order from the
start). Guards: a corrupted code, an empty/whitespace code, a continuation shoe, a Daily, and **a code whose mode is
`Imported`** — a guest shoe is not a source, so a chain of re-imports cannot launder a shoe's provenance.

**The guest-shoe invariant is structural, not a convention.** `ShoeMode::Imported` is a new appended enum value
(persisted values never shift) and `PlayerProfile::addShoeRecord()` gives it its own `case` that **routes to
nothing** — an imported record cannot reach career, Daily, tournament or multiplayer history, which is also what makes
it *structurally* un-bookable as a Daily attempt. **Non-vacuity proven:** turning that case into a fall-through to
`addCareerShoe` turns #439 red on three assertions (the career list grows, the saved bytes change, the control check
fails); restoring it goes green. The test also asserts the saved profile file is **byte-identical** across an import,
and that a `Regular` record from the same profile *does* append — so the assertions measure a router, not a profile
that never writes.

**Built — milestone 2b, the surface (2026-11-13).** The feature is now in front of the player, and the
byte-identical-profile invariant has been measured **on screen**, not just headlessly.

* **The row**: `MenuOption::LoadShoeCode` (appended) + a `mainMenuItems()` row at world y 620 + a
  `menuOptionName()` key, so `--print-layout` prints `main 10 LoadShoeCode 620.00` and the harness
  resolves it **by name**. Navigation needed no change — it is index-driven off the table, which is the
  design that made adding a row a one-line edit.
* **The screen**: `AppMode::ShoeCodeEntry` + `drawShoeCodeEntry` (the NameEntry shape: prompt, text with
  cursor, hint line) + a clamped buffer (`Constants::MAX_SHOE_CODE_INPUT = 64`, deliberately **above**
  the 26-character token, because a paste arrives with the spaces and newlines a chat client adds and
  `shoecode::normalize()` strips them). Typing appends printable ASCII; **Ctrl+V** appends the clipboard
  (`sf::Clipboard::getString()`); Enter decodes; **a refused code keeps its text and prints the reason
  in red** — the decoder never repairs, so the reason *is* the interface; Escape clears and leaves.
* **The guest session**: `Game::startImportedShoe(setup)` → `SessionLifecycle::startImportedSession`,
  the Daily's shape with the Daily's bookkeeping removed — the sender's rules/seats/counting style/stack,
  an ephemeral seat (`setPersistable(false)`), `persistsProgress(false)`, a record tagged
  `ShoeMode::Imported`, and **no commit path at all**. `beginExclusiveSession()` now clears the guest
  flags **and restores `persistsProgress_`**, so the flag cannot outlive its session — the B25 failure
  shape, one field over, and the reason the next ordinary game keeps saving.
* **The code's display + copy**: the pause panel draws it at world (40, 40) (world units, so it lands on
  screen at every window size) and **`C`** copies it (`sf::Clipboard::setString` — SFML 3's name;
  `setText` does not exist). A guest shoe shows the code it was **loaded** from; copying that re-shares
  the original token, which is not the same act as encoding a guest shoe (refused: a guest is not a
  source). A continuation shoe has no code, and then the clipboard is left exactly as it was — losing
  what the player copied is worse than a key that does nothing.
* **Two tooling seams** (both exit before any window, neither reads nor writes a profile):
  `--print-shoe-code=6x1234` prints a real token, so the harness never re-implements the codec in
  Python; `--load-shoe-code=TOKEN` starts the guest shoe, which is the only way to drive the import
  path under Xvfb — SFML cannot create an X input context there, so `TextEntered` carries no unicode and
  the entry screen's typing cannot be driven synthetically (the limit `harness.seed_profile()` records
  for the name entry). The typing path is locked headlessly instead.
* **Tests**: `tests/test_shoe_import.cpp` grows to **9 cases / 709 assertions** (#436–#444): the wiring
  test drives a whole imported run across the autosave cadence, a shoe boundary and the B7 exit choke
  point and asserts the saved file is **byte-identical** and the guest seat's write counter never moves;
  phase 3 asserts the flag dies with the session; the Daily-gate test asserts the one-attempt fields and
  the file bytes are unchanged; the entry test asserts the clamp and that a wrapped paste decodes to the
  canonical token; and the pause-panel test asserts the shoe in play encodes, is stable, and that a
  Daily's shoe has no code. `tests/test_menu_navigation.cpp` and `tests/test_layout_dump.cpp` both went
  red on the new row **before being updated** — the guards that catch a half-wired menu row did their
  job. Suite 440 → **444**.
* **On screen**: `tools/visual_check/check_shoe_code.py`, **11/11 checks**, no row pixel in the file —
  the dump resolves `LoadShoeCode`; clicking it opens the entry screen (row-slot AE 1483, with a
  no-input re-capture at AE 0 as the stability control) and Escape returns (AE 8539); a real token
  starts a guest shoe on the felt (band mean rgb 0.063/0.297/0.196, green dominates); the pause panel's
  code line measures band luma **0.1806** for the guest against the **Daily's 0.1278** (AE 4998) — the
  Daily is the drift control, so a probe that reports ink on every screen cannot pass; the saved profile
  is byte-identical across the guest run (1873 → 1873 bytes); a corrupted code exits 2 with the
  decoder's reason and opens no window.

**Built — milestone 3, the Daily's one-and-done screens (2026-11-13).** A player reported *"after the first shoe is
done, it starts playing another"*, and the report was two defects wearing one coat: the gate routed a scored day into
**yesterday's** shoe as practice, and the run had **no end-of-run screen at all**.

* **The gate.** `Daily::gateFor()` answers a new **`ShowSummary`** for a scored day (appended to `GateAction`, never
  inserted — the values are asserted by number), and a scored day deals **nothing**. It also refuses a date key it
  cannot parse **outright**, before the start path: the start path seeds a shoe from the key, so the gate's contract
  is that it never produces a session from a key it cannot read.
* **Practice moved, it did not die.** The escape hatch that stops a loss being punitive now lives on the **list of
  past dailies**, where the player chooses **which** day — being handed yesterday with no way to see what you just
  played was never the hatch, it was the defect.
* **The summary.** `Daily::SummaryData` + `summaryFor()` + `summaryText()` are pure, so the screen is a rendering of
  the data and the clipboard text a **function** of it — neither a second source of truth, both assertable without a
  window; three ASCII lines (rule / U13). The numbers come from the **career file**, not the seat (the Daily seat is
  ephemeral; B23 is the defect of a consumer reading a value nothing syncs). `finishDailyShoe()` ends the run **on**
  `AppMode::DailySummary`; **`C`** and the Copy row put the share text on the clipboard; a scored day entered from the
  menu opens the same screen.
* **The pairing.** **`ShoeRecord::dateKey`** — a run's result and its recorded shoe join **by date**, because
  `dailyHistory` and `dailyShoes` are capped **independently** and index correspondence dies the moment one list
  drops an entry. A run whose shoe rolled off the cap gets **no** Replay row. Additive JSON (rule 6), locked by a test
  that **deletes the key from the saved file**.
* **The list.** `include/DailyHistoryRows.hpp` — the past-runs list as a pure row model (no `Game`, no window, no
  clock). Two rows per run: the run (Enter = play that day as practice) and its **Replay** row (Enter = open the
  recorded shoe in the replay at the Daily's fixed stack). Two rows, not a button inside a row, because a **row** is
  what the row machinery can hover, click, keyboard-navigate and print in `--print-layout` — and geometry is what went
  stale in U15.
* **The surface.** `AppMode::DailySummary` / `AppMode::DailyHistory`, each with its own state machine;
  `dailySummaryRows()` (Copy / History / Menu) is **one table** for draw, hover, click and the dump, and
  `dailyHistoryRowYAt()` is called by the renderer, the hit-test and the dump alike. The list draws a **window** of
  the newest rows (30 runs × 2 rows) with PageUp/PageDown.
* **Tests**: `tests/test_daily_summary.cpp`, **8 cases / 258 assertions, #270–#277**; suite 444 → **452**. Red first
  demonstrated by building the file against HEAD (no `ShowSummary`, no `SummaryData`, no `ShoeRecord::dateKey`, no
  `dailyhistory::rowsFor`).
* **On screen**: `tools/visual_check/check_daily_summary.py`, **18/18**, no row pixel in the file — the scored day
  opens the summary (date-line luma **0.1186** against an empty-band control of **0.0813**) and the felt band reads
  **not green** (rgb 0.078/0.078/0.118), which is the defect's own signature; the hover pill lands in the History
  row's own slot (0.1113 → 0.1606); the list opens (slot0 0.0813 → 0.1167, AE 1612) with its rows at the dump's y and
  **slot9 empty at 0.0813** as the control; the Replay row opens the recorded shoe (felt rgb 0.059/0.196/0.118); the
  copy key fires; the visit books **nothing**; slot1 lands at 900×560 through the letterbox (0.1486). **Non-vacuity
  proven by breaking the code:** restoring the old defect turns **9 of 18** red (felt rgb 0.063/0.297/0.196), and
  stubbing the replay turns **C8 alone** red.
* **The defect the feature surfaced: B28.** The new screens copied the whole career profile **twice a frame** —
  measured **4.0 ms per copy → 481 ms of CPU per second at 60 fps** on a full Daily history — fixed by caching at the
  screens' entry points (4.1 ms per entry, 0.000005 ms per frame), locked by the staleness test **#276**. See CONTEXT
  §11.

**Not built — the comparison half, now fully specified and unblocked (decided 2026-11-13).** The docs said for a
day that this half "needs the postponed #9's ghost". **It does not, and the live-ghost design it pointed at cannot
work.** A blackjack shoe is a *function of the actions taken on it*: every hit, double and split consumes cards, so
the moment the ghost's line and the player's line differ, **the two are no longer playing the same shoe** — the
ghost's cards stop corresponding to the game on screen, and a second seat playing them reads as a player. That is
confusion, not a race. **The design is post-hoc: two replays side by side** — my shoe and the other line, each a
`ShoeRecord` the app can already replay, divergence points marked, each opening that round in Replay. Comparison
happens **after** both lines are complete, where neither can contaminate a decision.

**The transfer is the record, not a new format (decision #13, 2026-11-13).** A friend shares the **code** to hand
over the *shoe*, and the **`ShoeRecord`** to hand over their *result* — the record already carries the action
sequence, and `Replay::loadShoe()` builds its steps from the record's **own cards**, so a shared record replays with
**no seed and no code**. `to_json` / `from_json` for `ShoeRecord` already exist: copy is `dump()`, import is
`parse()`. Measured size: **23,928 compact JSON bytes** for a 54-round Daily shoe — fine for a clipboard and a file,
awkward in a chat message. The distilled action stream this entry proposed is **rejected**; the 1,700× gap it
worried about is moot, because the cards ride in the record.

**Milestone 4a — BUILT 2026-11-13: the two Copy-shoe buttons and the guarded guest import.** What shipped:
- **`include/ShoeShare.hpp` / `src/ShoeShare.cpp`** — `textFor(record)` (compact JSON, one line) and
  `parse(text)`, which **never calls `get<ShoeRecord>()` and never throws**: it walks the JSON itself and
  refuses the first thing it cannot vouch for, because the save path's nested readers use `j.at()` for
  every field and `PlayerProfile::load()`'s recovery from a throw is to **relocate the whole profile**.
  It validates card ranges (value 2..14, suit 0..3) because `from_json(Card&)` casts the suit with **no
  range check** and `Graphics::makeCardSprite` indexes the sheet by `(value-1, suit)` — an unchecked suit
  samples outside the sheet. **It stamps `mode = Imported` and clears `dateKey`**, never reading the
  paste's own mode, because `addShoeRecord()` routes on it.
- **Copy shoe (X)** on the **Daily summary** — a 4th row in `dailySummaryRows()`, resolved by name.
- **Copy shoe (C)** and **paste shoe (V)** on the **Replay history list**, with a status line under the
  instructions that states the outcome, including the refusal reason.
- A **fourth history source, `Shared`** (`HistoryBrowser::Source::Shared`, `kCount` 3 → 4), holding shared
  shoes **for the session only**, capped at 20, oldest out. It is deliberately not one of the three
  recorded histories: a guest is never written to a profile and feeds no stat.
Measured: **7662 bytes for a 12-round shoe** (the real Daily), on screen. Tests `#453–#457`
(`tests/test_shoe_share.cpp`): round-trip, the stamp, the **truncated paste**, a battery of hostile
fields, and the byte-identical-profile test. On screen: `check_shoe_share.py` **7/7**, and
`check_daily_summary.py` **18 → 20** (C12 the row is drawn, C13 the key fires with a byte count).
Mutations: dropping the stamp kills 2 tests; the throwing parse kills 3; widening the card ranges kills
1; a dead `X` binding kills C13 and nothing else (so C12 measures the row and C13 measures the key).
**Not measured, stated:** the paste's SUCCESS path cannot be driven from outside — no `xclip`/`xsel` on
this machine means nothing can put a shoe on the clipboard. It is locked headlessly (parse + the
`addShoeRecord` router) and on screen by the refusal, which proves the binding, the parse call, the
status line and the message.
**Milestone 4b — the side-by-side screen, after #1 Decision Fork** (decision #14), which builds the divergence
machinery it reuses. The replay fills the window today, so the honest shape is **two synchronized timeline panels**
(hand, cards, count, net, bankroll line) on a shared scrubber with divergence markers, and a button opening
**either** side in the full replay — not two felt tables side by side.

**Status: the Daily ships.** `include/DailyChallenge.hpp` / `src/DailyChallenge.cpp` give one seeded shoe per
calendar day: an FNV-1a 64-bit hash of a fixed salt plus `YYYY-MM-DD` (not `std::hash`, which is implementation-
defined), a fixed rule set so results are comparable, a one-attempt gate keyed on the day the shoe **started**, a
streak, a clearly-labelled practice replay of yesterday's shoe, and a main-menu row that carries the streak in its
label. The seat is ephemeral (`setPersistable(false)`) and its only durable write is the narrow `commitDailyResult()`
read-modify-write, so a Daily run cannot touch the career profile. Daily shoes are recorded mode-tagged in
`dailyShoes` with their full rounds and the date-derived seed, browsable in Replay, with `ModeStats` aggregates
(`shoesPlayed`, `bestBankroll`, `mostHandsWon`) maintained incrementally. **What remains is the shoe code and the
comparison half, both of which are now cheaper.**

### Pitch (the remaining half)
Every shoe becomes addressable. "Code `7QK4-2F`" replays exactly that shoe order — yours or someone else's. Two
players, the same shoe, no networking.

### Why this app, why now
The seed is usable and portable: `Deck::shuffleWithSeed` reproduces a shoe from a seed, production records the seed
it used, the record round-trips it, and the shuffle is program-defined so a seed means the same shoe on every machine
(rule 3). A code is therefore **deck count + a 64-bit seed + a checksum** — roughly 12–14 characters in base32, not a
few hundred bytes of packed card order. Encoding the order itself is the fallback, not the plan.

### The experience
- Shoe end: the code is printed on the shoe summary; **C** copies it.
- Main menu → **Enter code** → play that exact shoe from scratch, and compare your result with the recorded one.
- **Daily** on the main menu: one fixed shoe, one attempt per day, a streak, and your own history. No server, no
  leaderboard, no accounts.

### Design detail
- **A Daily needs no code at all: the date *is* the seed.** Codes are for sharing an arbitrary shoe.
- **A code names its mode.** `mode` is part of a shoe's identity — a Daily shoe and an ordinary shoe can share a
  seed, so a code that claims to describe a shoe should say which mode produced it (rule 4).
- **Codes are read-only imports**: an imported shoe never merges into your career stats. It produces a comparison,
  not progress. Same rule as forks in #1, enforced with the same predicate.
- **Refuse continuation shoes** in v1 (`isContinuation`): a shoe that continued mid-deck is not one order (rule 2).
- **Forks and deck-preview must be disabled inside a Daily.** The app can reconstruct any shoe from a seed, so a Daily
  is a solved puzzle to anyone who knows that. Label the Daily's tooling as study (rule 8).

### Implementation sketch
- **New** `include/ShoeCode.hpp` / `src/ShoeCode.cpp` — `encode(const ShoeRecord&)` / `decode(std::string_view)` with
  a checksum. Pure, trivially testable, no SFML.
- **Changed** `SessionLifecycle` — a `startImportedShoe(const ShoeRecord&)` entry point alongside the existing
  `startNewGame` / `startTournamentSession` / `startDailySession` / `startTrainerSession` / `startStatsSession`.
- **Data** nothing new for codes. A "recently imported" list would be a profile array under rule 6.

### Headless test surface
- `encode` → `decode` round-trips a shoe to the identical card order, including a 1-deck and an 8-deck shoe, and
  preserves deck count and mode.
- A malformed or truncated code is **rejected**, not silently accepted as a different shoe. The checksum earns its
  keep here; test it deliberately.
- An imported shoe leaves career stats unchanged — the byte-identical test again.
- A continuation shoe produces **no** code.

### Edge cases & gotchas
- **Deck size changes the code length.** Encode the deck count in the header so a code can't be misread as another
  shoe size.
- **The cut card position** is part of the shoe order and must round-trip, or the imported shoe ends at a different
  point than the original and the comparison is a lie.
- **Time zones.** "Today's" Daily depends on the local clock; a player crossing a midnight boundary mid-shoe finishes
  the shoe they started, which is why the gate keys on the stored start date.
- **The comparison half has no server, and no ghost can replace one.** "Your result vs the original result" was
  written as "a ghost (#9) racing the same shoe" — **dead 2026-11-13**: once the two lines diverge they consume
  different cards, so they are not the same shoe any more, and a seat playing the other line during play is
  confusion. The design is **two replays side by side** (see *Not built* above). The fixture exists — today's Daily
  is recorded in `dailyShoes` — but the cap is 30 shoes, so a fixture must be captured, not assumed to still be on
  disk a year later.

### Dependencies
None. The seed seam, the mode router, the ephemeral seat and the narrow commit are all in place.

### Open questions
- Is the comparison worth building without a leaderboard? A streak is its own hook, and the recorded Daily shoe makes
  a self-comparison possible. ~~racing a ghost is the stronger version and needs #9~~ — **corrected 2026-11-13:** the
  stronger version is **two replays side by side**, it needs **no ghost**, and the local-records version needs
  nothing new at all. The open question is now **#13** (does a friend's *line* get a transfer format?).
- Should codes be shareable outside the app at all (a text string), or only via the app's own import? A text string is
  the whole point of the feature, and it is the first thing in this app that leaves the machine.

### Where it grows
The cheapest possible on-ramp to Feature 10 (Multiplayer): two players, same code, compare results, no networking. It
gives #9 its shared shoe and #1 its shareable puzzle.

---

## 5. Bet Spread Designer

**Effort L · the capstone of everything the project is about · requires #2**

**Status: POSTPONED 2026-11-13 — not in the 0.5 slate.** Kept on the list with the design below intact. It stands on
#2's `BetPolicy`, so it cannot precede it, and nothing in the slate needs it: do not extract a spread editor, a
`BetPolicy` consumer, or a "designer" hook ahead of it. Revisit when #2 has shipped and the counterfactual screen
exists to compare a spread against.

### Pitch
Draw your own betting ramp — true count in, wager out — then race it against flat betting and against Kelly over
50,000 hands. The app's entire thesis is that counting and bet sizing are the game; this is the screen where a player
can *test the thesis themselves*.

### Why this app, why now
`BasicStrategy::calculateRekoBet(trueCount, baseBet, minBet, maxBet)` and
`calculateKellyBet(trueCount, kellyFraction, bankroll, minBet, maxBet)` are two hand-designed spreads that already
ship, and `estimateEdgePercent(trueCount)` plus `Constants::EDGE_PERCENT_PER_TRUE_COUNT` already convert count to
edge. The app has opinions about bet sizing; it has never let a player disagree with them. Once #2 exists, the
Designer is just a third `BetPolicy` plus an editor.

### The experience
1. Dashboard → **Spreads** → New.
2. A graph: true count on x (−4 … +8), bet on y. Click to add a point, drag to move it, right-click to delete.
   Presets load the existing Reko and Kelly curves so you can start from something sane.
3. Live readouts while you edit: average bet, max bet, and — the one that teaches — **how many hands you'd be playing
   at max bet**.
4. **Run it** → #2 runs your spread, flat, and Kelly on identical seeds. Three convergence lines, three sets of
   numbers, ruin risk for each.
5. Save named spreads to the profile; pick one as your live betting policy in a normal game.

### Design detail
- **Monotonic by construction.** Force the curve non-decreasing — a spread that bets *less* on a richer count is
  almost certainly a mistake, and letting players draw one makes the results confusing rather than interesting.
- **Clamp to the table.** Every point is bounded by `MINIMUM_BET` / `MAXIMUM_BET` and by affordability.
- **The honest warning.** A spread tuned on a simulation is overfitted to that simulation. Print the out-of-sample
  result too: run the tuning on one seed range and report performance on a different one. This is the difference
  between a teaching tool and a slot machine with a graph.
- **Using your own spread in a real game** is the feature that makes it matter.

### Implementation sketch
- **New** `struct BetSpread { std::vector<std::pair<int,int>> points; int betFor(int trueCount) const; }` with
  piecewise-linear interpolation, plus `flattenToTable()` producing the same `min..max` lookup the existing Reko path
  uses — so a spread drops into `BettingHandler` with no special-casing.
- **New** `CustomSpreadPolicy : BetPolicy` for #2.
- **Changed** `BettingHandler` to take a `BetPolicy` instead of branching on `CountingStyle` inline. That refactor is
  what makes #2, #5 and any future style cheap, and it is most of the real work here.
- **Data** a `betSpreads` profile array under rule 6.
- **UI** the graph editor is the expensive part: hit-testing, dragging, and it must reflow at every window size, in
  world units. Verify it on screen with `tools/visual_check/` before calling it done.

### Headless test surface
- `betFor` at exact points, between points, below the first point, above the last.
- Monotonicity enforced by the editor *and* by a validator, so a hand-edited profile can't smuggle in a decreasing
  curve.
- A spread equal to the Reko preset reproduces `calculateRekoBet` exactly — the regression test proving the refactor
  didn't change existing behaviour.

### Edge cases & gotchas
- **The count you edit against must match the count you play.** Reko's true count is not Hi-Lo's, and the running
  count is surfaced as the true count under Reko. A spread designed on one scale and played on the other is silently
  wrong. Label the axis with the counting style and re-label when it changes.
- **Negative true counts** need a defined bet (the table minimum), not an interpolated value below it.
- **Bankroll-dependent spreads** (Kelly) can't be expressed as pure TC→bet. Keep Kelly a separate policy rather than
  bending the spread model to accommodate it.

### Dependencies
#2 (hard) — specifically the `BetPolicy` extraction. The count scale and the bet model are settled, so the axis can
be labelled honestly today.

### Open questions
- Does a custom spread disable the advisor's bet hint, or does the advisor start quoting *your* spread?
- Is "optimal" measured in dollars or dollars-per-unit-risk? Kelly exists precisely because those disagree; the
  results screen has to pick one and say which.

### Where it grows
The natural home for insurance as a toggleable policy and for count-playing deviations in #2. Together that is a full
"build your own player" lab — quietly the most interesting version of this application.

---

## 6. Bankroll Chart tab — **SHELVED 2026-11-13: the whole entry, including the Progress tab that shipped**

**The decision, in the user's words:** *"The graphs in the progress tabs don't work properly to begin with. I
can't tell what they're trying to convey because there are no axis labels or anything to indicate what the graph
represents. The bottom chart is also a poor choice because it relies on a live shoe in play that must be abandoned
to go into the stats dashboard view. I think we should shelve the entire part 6, including the current progress
tab."*

**The report was checked against the screen, not argued with, and it is right.** A driver photographed the tab with
a real 12-shoe career in it (`tools/visual_check/evidence/shelved_2_progress_tab.png`). What is on it: a title
("Bankroll at shoe end - Career"), a jagged shape, and a 13px gray caption reading
`x: shoes (oldest left)  y: bankroll 4780 to 6690`. That is the whole of the labelling. **There are no y-axis
values on an axis, no x ticks (no shoe numbers, no dates), no gridlines, no base line, no units, and no legend.**
The shape that dominates the chart is the **drawdown shading**, and nothing on screen says so — a reader sees a red
blob. The two strokes over it are the **max and min of each downsampling bucket**, a rendering device, and they read
as two unexplained data series. So the claim this entry used to make — "both charts are labelled with the axis they
show, and the x-axes are named" — was **true of the source and false in practice**: a range statement in a caption
is not an axis, and a chart you cannot read a value off is not a chart. **That is a ledger error being corrected
here, in the direction of what the screen shows.**

**The second defect is structural, not cosmetic, and it is the one that kills the bottom chart.** Its series is
`game.shoe_.bankrollSeries` / `game.session_.bankrollSeries` — the shoe/session **currently in play**. Reaching the
dashboard means leaving the table, so by the time the curve is on screen the shoe it describes has been abandoned,
and the honest state of that chart on a fresh launch is `Nothing played in this window yet.` (visible in the
photograph). A chart of the thing you had to stop doing in order to look at it is not a polish problem.

**What this closes.**
- **The chart hit-test layer is shelved with the entry** — hover a point → that round's cards, click → Replay, the
  `edgeSeries` overlay. All three were consumers of a chart worth reading; none is worth building on this one.
- **Decision #11 ("what does a chart click do?") is MOOT, not answered.** It is recorded below with the finding
  that made it moot, because the finding is the useful part: **the two charts' points are not the same kind of
  thing.** A top-chart point is a recorded `ShoeRecord` the dashboard holds, so a Replay deep-link was fully
  available and rule 4's "land on the right mode" was satisfied by construction (the tab's source switch *is*
  `HistoryBrowser::Source`). A bottom-chart point is a round of the shoe **in play** — its rounds exist in
  `game.currentShoeRecord`, so it is recordable, but opening it means leaving the table mid-shoe. Any future chart
  that wants a click should start from that asymmetry.

**What is left behind, stated exactly.** `include/ChartPrimitives.hpp` / `src/ChartPrimitives.cpp` is used by
**`StatsDashboard.cpp` and nothing else**, and **every one of its 10 call sites is inside `drawProgressTab()`**.
So if the tab is taken out, the module becomes **dead production code — compiled, tested
(`tests/test_chart_primitives.cpp`), consumed by nothing.** This entry used to call it "the shared win" that #2's
convergence, #5's race and the two-replay comparison screen would inherit; **with #6 shelved it has no consumer**,
and that is the honest description. It is small, pure, headless-tested and harmless; deleting it is not required
by the shelving, and re-inheriting it is only sensible for a feature that first solves the axis problem.

**The tab stays, DECIDED 2026-11-13.** Asked what to do with the shipped UI — **leave it** / **hide the tab**
(drop `Tab::Progress` from `advanceTab()`'s cycle and the label table; the enum stays, so the existing tabs keep
their indices) / **remove it** (which strands `ChartPrimitives` as dead code) — the user chose **leave it exactly
as it is**: shelved on the roadmap, tab stays visible, **nothing touched**. Zero code change. **This is closed —
do not re-open it, and do not read the shelving as licence to delete shipped UI.** The tab is reachable and
unreadable on purpose; the day a chart is rebuilt is the day that changes.

**The trap to keep documenting.** `bankrollAtShoeEnd` reads 0 for a shoe whose value was never recorded, and 0 means
*unknown*, not *broke*. Every shoe written by the current schema carries a real value, so this is not a live hazard —
it is a forward one for any future profile-import feature, which must be able to say "no value here" without drawing
a crash to zero. (Milestone 4a's guarded `shoeshare::parse` is exactly the shape that would have to answer it.)

**As built (kept as the record of what shipped, and corrected where it overclaimed).** The dashboard has a fourth
tab, `Tab::Progress` (appended, so the existing tabs keep their indices), drawing:

- **Top chart** — bankroll at shoe end across shoes, for the selected history, with the drawdown shaded below the
  **running peak**, the same base as `ComputedStats::maxDrawdown`, so the chart and the Overview number cannot
  disagree on screen.
- **Bottom chart** — the live per-round curve of the current shoe or session. **This is the chart the shelving
  kills on principle**: its data is the shoe/session in play, and the dashboard is only reachable by leaving it.
- ~~Both charts are **labelled with the axis they show**, and the x-axes are named (shoes vs rounds), because an
  unlabelled pair reads as one continuous story.~~ **CORRECTED 2026-11-13: each chart has a title and a 13px gray
  caption stating its x-axis name and its y RANGE. There are no axis values, no ticks, no gridlines, no base line,
  no units and no legend, so no value can be read off either chart.** The sentence above is what the ledger used to
  say, and it is the reason this entry needs re-reading before anyone trusts its self-description.
- **Downsampling** to a fixed 240-point pixel budget using per-bucket maxima *and* minima, so spikes survive and a
  long career cannot slow the tab. **The cost nobody wrote down:** drawing the per-bucket max AND min as two
  polylines makes a rendering device look like two data series, and at 12 shoes the buckets are 1 shoe wide, so the
  two lines are the same line — visible in the photograph as a shape with no legend.
- **Pure geometry** in `include/ChartPrimitives.hpp` / `src/ChartPrimitives.cpp`: `frame`, `range`, `scaleY`,
  `polyline`, `runningPeak`, `drawdowns`, `drawdownBands`, `bucketExtremes`, `careerSeries`. No window type, no
  `Game&`, so scaling, downsampling and layout bounds are headless-testable — including the flat-range case (a
  constant series draws level at the frame's centre rather than dividing by zero) and the disjointness of the two
  chart bands at 1600×900, 1280×720 and 900×560. **The tests are green and the screen is unreadable, which is the
  exact gap this project's rule 7 exists to close: geometry tests prove the rectangles do not overlap, not that the
  chart says anything.**

**The two axes, and why they are separate controls.** **Source** (Career / Daily / Tournament — a recorded history,
`Up`/`Down`) and **Scope** (Shoe / Session — one open play window, `S`) are on independent keys, and the tab bar
never offers them as siblings: a recorded history and an open play window are incommensurable things. Each chart's
title strip names its own axis, and the hint line prints both keys — a control that is not printed is a control that
is never found. The source switch reuses `HistoryBrowser`'s source model, so the chart and the Replay browser cannot
disagree about what "Daily" means. **This part survives the shelving**: the vocabulary decision (CONTEXT §5) and the
reuse of `HistoryBrowser` are right, and any future chart inherits them. What did not survive is the claim that the
resulting charts communicate.

**What remains — SHELVED with the entry.** Hover a point → that round's cards; click a point → jump into that
round's Replay; the `edgeSeries` overlay on the live chart, so a player can see the moment the count turned and what
they did about it. All three need a chart hit-test layer, and the hit-test layer is shelved. **Log-vs-linear y-axis
stays unexplored** (drawdown reads better on log, linear shows "you lost half your roll" honestly) — and it is one
of several questions a rebuilt chart has to answer alongside the axis labelling, not ahead of it.

**Where it grows — VOID as written.** This entry used to say every later feature here (#2's convergence, #5's
three-way race, the two-replay comparison screen) inherits `ChartPrimitives` for free. **With #6 shelved, the module
has no consumer** — its only caller is `drawProgressTab()`. Inheriting it is on the table again only for a feature
that first solves what a chart here has to say and how a reader reads a value off it. ~~#9's race strip~~ is
**dead 2026-11-13**: a race strip beside the felt compares two lines that stopped being the same shoe the moment
they diverged.

---

## 7. Achievements **and** Challenges

**Effort M · a second table beside the first · the existing twelve achievements are not touched**

**Status: Built — B6a (the module: streak / tag / schema) · B6b (the queue, the screen, the exact Daily phrase) · 2026-11-21.**
What shipped in B6a: the pure `include/Challenge.hpp` module (the `ChallengeDef` table, the `Constraint` as a
`GameRules` **value** plus a `FieldMask` over the seven overlayable fields, the predicate + `margin()` + `predicateUnit()`
over the feed and the booked record), `ChallengeManager` **beside** `AchievementManager` (`arm`/`disarm`/`active`,
`rulesForShoe()` returning a COPY with only the flagged fields overlaid, `recordHand()`, `onShoeBooked()` as the ONE
place a streak moves, `met`/`currentStreak`/`bestStreak`), the un-completable-pair validator (`completable()` +
`requiredAffordance()`), the record tag (`underConstraint`/`constraintId`) and the profile's challenge keys.
What shipped in B6b: `include/ToastQueue.hpp` + `src/ToastQueue.cpp` — queue + timer + push order + per-entry
lifetime in one change, a queued toast not expiring while queued and `GameTiming::ACHIEVEMENT_TOAST_SECONDS` being
the ONE lifetime (ticked at `src/RoundEngine.cpp`, the only tick site); `AchievementFeeder::recordHandAchievements`
building ONE `HandEvent` and feeding **both** evaluators from it, the win count tallied in the same seat-0 loop that
sets `wonAny` (no new round-path plumbing); `Game::syncToastToHud()` as the ONE mirror to the legacy `HUDState` pair,
so `tests/test_achievements.cpp` stayed green **untouched**; `SessionLifecycle::beginExclusiveSession()` disarming on
every exclusive entry (B25); `Game::armChallenge()` refusing while a Daily runs; and the Achievements screen's
`CHALLENGES` section — armed marker, name, description, `streak N / best M` read from the manager's own accessors,
the tag rule as the section's note line, and the exact locked phrase `Challenges never run inside the Daily` in gold
at world x 40 on the footer line, all in world units inside the band the same `ListLayout` derives, with the
`rowCount` argument to `achievementListLayout` deliberately unchanged so the `ach` pitch stays 12 rows.
**Deliberately NOT built:** payouts (challenges are cosmetic-only for v1 — the economy stays out of scope, A9 #7);
challenges inside the Daily (rule 4, and it is said in the UI in the locked words rather than silently refused);
any picker screen or multi-arm set (A9 #9: **ONE** active challenge, chosen by arming an id from the existing screen —
the identifiers `ChallengePicker`/`chooseChallenge`/`selectChallenge` do not exist in `src` or `include`); and the
Progress-tab / `ModeStats` tag **readout** (`src/StatsDashboard.cpp` is guarded this round — the record tag already
ships from B6a, so the aggregate display is the next cheap step, recorded in `NEXT_STEPS.md`).
**What this makes cheap next:** the tag is already on the record and the streak already survives save/reload, so the
Progress-tab readout is a display change over data that exists; and the screen's section band is derived from the
shared `ListLayout`, so any later list screen reuses the same band helper.

The earlier framing — "achievements *become* a challenge framework" — is dropped. The achievements stay **exactly as
they are**: twelve one-shot unlocks, fed by cumulative career and per-shoe counters, persisted as
`unlockedAchievementIds`. Challenges are added **beside** them, and they are a different kind of thing, not a
harder rung of the same ladder.

**The line between the two, stated once (this is the whole design):**

| | **Achievement** (exists, unchanged) | **Challenge** (new) |
|---|---|---|
| What it is | a thing that **happened** to you while you played | a **constraint you play under**, chosen before the shoe |
| Shape | cumulative counters (career + per-shoe) crossing a threshold, unlocked **once** | **all-or-nothing**: the shoe (or the run of shoes) is met, or it is not |
| Progress bar | yes — "4 of 5 pairs split" is the honest readout | **no** — a challenge in progress is not progress, it is a live attempt that can die on the next hand |
| Why it's hard | it takes a lot of play (that is fine — it is *long*, not *hard*) | it is **difficult** (a hard predicate under modified rules) **or** it is a **long streak that one bad hand ends** |
| Player agency | never chosen; fires in ordinary play | **opt-in**, always; it changes the rules of the shoe it is played under |

So the two are not "easy" and "hard". An achievement can be a grind; a challenge can be a single shoe. The
difference is **kind**: an achievement is a record of what you did, a challenge is a rule you agreed to play by and
either kept or broke.

### Why this app, why now

`AchievementManager` is already almost the evaluator a challenge needs: a static table built once in the constructor,
a `HandEvent` struct fed per hand (`isBlackjack`, `followedStrategy`, `busted`, `splitHand`, `wonAny`, `kellyFull`,
`positiveTrueCount`), an `onNewShoe()` hook for the conditions that only resolve at a shoe boundary, per-shoe
accumulators, and `resetPerShoe()`. **That is the feed a challenge consumes.** What the manager is *not* is a rule
setter — it answers yes/no about ordinary play, and a challenge has to change the game being played. So the design is
**two evaluators over one feed**, not one framework: leave `AchievementManager` answering its twelve questions, and
add a challenge evaluator beside it that takes the same `HandEvent` stream **plus the constraint the shoe is being
played under**. Nothing new is plumbed into the round path, and the achievements cannot regress because their code
path is not the one being edited.

The constraint itself needs no new engine: every modifier worth using is already a `GameRules` field (double only on
9–11, surrender off, dealer hits soft 17, split restrictions, max split hands, forced flat betting, one hand only),
and the app already plays a fixed rule set for the Daily — so "a shoe played under a rule set that is not the
career's" is a solved problem in this tree, twice.

**The raw material for the long-running kind already exists and is persisted.** Per-mode `ModeStats`
(`shoesPlayed`, `bestBankroll`, `mostHandsWon`, `bestFinish`), `tournamentsCompleted`, and
`handsWonInShoe(shoe)` as a record-derived per-shoe measure (`GameRecord.hpp:260`) are all written and read. That is
"win N hands in one shoe", "finish a tournament", "reach stage N", "play N Daily shoes" — and **`dailyStreak` is a
working streak implementation** (a counter keyed on a day, with a break rule) to model a multi-shoe challenge's
streak on, including the thing streaks always get wrong: what exactly breaks one, and when the break is evaluated.

### The experience

- The Achievements screen keeps its list **exactly as it reads today**, and gains a second list: **Challenges**. Two
  lists on one screen, because they answer two different questions — *what have I done* and *what will I agree to
  play under*. Never merged into one ranked ladder.
- A challenge is **chosen at the shoe boundary** (or from the challenge list, which arms it for the next shoe). The
  shoe that starts under it says so: a banner names the constraint, and the shoe summary repeats it, so a result can
  never be read later as ordinary play.
- **No progress bars on challenges.** A live attempt is shown as *armed → active → MET / MISSED*, and for a
  multi-shoe challenge as a **streak with its break rule printed** ("5 shoes in a row; a single bust ends it").
  A bar would imply that a broken attempt keeps its partial value, which is the whole difference from an achievement.
- At shoe end the summary says **MET**, or **MISSED and by how much** ("finished +$40, needed +$100"; "bust on hand
  3 of shoe 4"). The near-miss is the teaching half of the feature.
- Achievements fire in ordinary play and are never chosen. A challenge is never forced: ordinary play stays ordinary,
  and a player can go years without touching a challenge and lose nothing.
- A completed challenge is **recorded permanently** (it is a fact about a run of shoes), with the rule set it was met
  under, so the list is a history and not a scoreboard that can be re-earned by forgetting the constraint.

### Design detail

- **Challenge = constraint + all-or-nothing predicate + scope.** Scope is *one shoe* or *N shoes in a row*. The
  predicate is expressed over the existing `HandEvent` and the per-shoe accumulators, so nothing new is plumbed into
  the round path.
- **Every challenge names which kind of hard it is.** *Difficult in one shoe* (a hard predicate under a constraint),
  or *a streak one bad hand ends*. A challenge whose only difficulty is "do it 20 times" is an achievement wearing a
  costume — that is the design smell to reject at review, not at playtest.
- **No per-challenge progress state.** What persists is: the **met set**, the **current/best streak**, and what is
  **armed**. Achievements keep their counters — cumulative counters are their shape; a challenge's live attempt is
  not a resource and must not look like one.
- **The constraint is a `GameRules` value, not a new config type.** Do not widen `GameRules` (the standing project
  constraint, and `IDEAS.md`'s "Deliberately not proposed"): every modifier worth using is an existing field, and the
  Daily already proves a seat can play a rule set that is not the career's.
- **Never re-order the existing 12.** Their ids are persisted through `Achievement::toInt/fromInt`; new ids append.
  Renumbering silently rewrites everyone's unlocks — a data bug with no visible symptom. This is the single most
  dangerous rule in this feature precisely because it has no symptom: a persisted field that disagrees with its
  consumers behaves as silently wrong data, discovered late.
- **A challenge must never be un-completable by accident.** If a constraint disables surrender, a challenge that
  requires surrender must not be selectable alongside it. Validate the pair at construction, or generate challenges
  from the active rule set.
- **A challenge never runs inside the Daily.** The Daily's fixed rule set is what makes its results comparable and
  its streak mean anything; letting a constraint in would silently change what the streak counts. This is a rule, not
  a v1 shortcut — say it in the UI ("Challenges are not available in the Daily").
- **A shoe played under a constraint is tagged in its record** (rule 6: write unconditionally, read with a default).
  A modified shoe's result is **not comparable** to an ordinary one: it must not enter the Daily streak, and any
  chart, `ModeStats` aggregate or Progress-tab series that mixes it has to say so. Decide deliberately whether
  challenge shoes feed the career aggregates at all — the answer is currently *yes, tagged*, because hiding them
  would make the career history a lie about what was played.
- **Evaluate at booking time, not by scanning later.** The per-mode history vectors are capped (30 / 20 / 20), so a
  streak must be settled when the shoe is booked; the aggregates are incremental precisely so a peak survives
  eviction.
- **The streak break is evaluated in exactly one place, at the shoe boundary** — beside `onNewShoe()` /
  `resetPerShoe()`. A continuation shoe (`isContinuation`) is **not** a new shoe: it does not advance a streak, and
  the per-shoe accumulators follow `resetPerShoe()` as they already do. Do not redefine it here.
- **A toast with a real lifetime is required the moment two things can complete together** — an achievement and a
  challenge completing on the same hand is the normal case, not the edge case. Design the queue and the timer in one
  change.

### Implementation sketch

- **New** `include/Challenge.hpp` — a **pure** module (no window, no `Game&`, rule 7): `struct ChallengeDef { int id;
  const char* name; const char* description; Constraint constraint; Scope scope; int target; Kind kind; }`, the static
  table, and the predicate over `HandEvent` + accumulators. This is the half that is testable; the screen is not.
- **New** `ChallengeManager` **beside** `AchievementManager` (not merged into it): `arm(id)` / `disarm()`,
  `rulesForShoe(baseRules) -> GameRules` (the constraint applied to a copy — the seat plays under it exactly as the
  Daily seat plays the Daily's fixed set), `recordHand(const HandEvent&)`, `onShoeBooked(const ShoeRecord&)` returning
  `MET` / `MISSED(byHowMuch)` and advancing or breaking a streak, `active()`, `met()`, `currentStreak(id)`,
  `bestStreak(id)`.
- **Unchanged** `AchievementManager`'s twelve definitions, ids, feed and persistence. If a change to it is needed to
  share code, that change is a separate commit with its own tests, and the achievement tests must stay green
  untouched.
- **Changed** `AchievementFeeder` — it already owns the game→manager seam and the toast; it feeds **both** evaluators
  and a toast **queue** (queue + timer in one change).
- **Data** `unlockedAchievementIds` stays exactly as-is. Add `challengesMet` (ids) and `challengeStreaks`
  (id → current/best) under rule 6, and a **tag on the shoe record** marking a shoe played under a constraint.
- **UI** the Achievements screen draws a second list; the shoe-boundary chooser is a small list built with the
  existing `PresentationLayout` row helpers, in **world units**. Prefer **no new menu row**: the row geometry is the
  `mainMenuItems()` table in `include/GameRenderer.hpp`, and adding a row reflows the whole menu (that is U3's
  reflow, and it is now measurable — `--print-layout` prints the row table, so the harness follows it).

### Headless test surface

- **The achievements do not move.** A profile with only `unlockedAchievementIds` loads and shows all 12 in the right
  state; the existing achievement tests stay green with no edits.
- A challenge completes **exactly once**; a **failed** attempt leaves the met set untouched and the streak at 0.
- A streak: N met shoes in a row → MET; one miss → streak 0, and the returned reason names the shoe and the hand.
- **The constraint reaches the table.** Play a shoe under a constraint and assert the game *refuses the disallowed
  action* (surrender off → surrender is not offered; max-split 1 → a second split is rejected). A constraint that is
  only a label is the failure mode this feature is most likely to ship.
- No un-completable (constraint, predicate) pair is constructible.
- A constraint shoe carries its tag; the tag keeps it out of the Daily streak and marks it on the aggregate path.
- A streak survives a save/reload mid-run, and survives the 30/20/20 eviction, because it was settled at booking.
- The Daily cannot be played under a constraint (the Daily's rule set is not overridable).
- The near-miss numbers come from the **record**, not from a live counter — assert the summary is correct when drawn
  after the shoe boundary, i.e. after `resetPerShoe()` has run.

### Edge cases & gotchas

- **Toast queueing.** Two completions in one hand is the natural successor to a single-shot toast — design the queue
  and the timer together, in one change, or the timer gets fixed and the bug reappears as a different symptom.
- **Modifiers change the house edge**, so a modified shoe's result must not be comparable to a normal one in any chart
  or streak. Tag it in the record, and keep it out of the Daily streak.
- **Shoe-scoped challenges and mid-shoe reshuffles** (`isContinuation`) — a continuation is not a new shoe, so it
  does not advance a streak. `resetPerShoe()` is called from `onNewShoe()`; treat a continuation consistently with
  that, don't redefine it here.
- **The near-miss summary is drawn after the boundary.** The live accumulators are reset by `resetPerShoe()`; a
  summary that reads them after the reset prints zeros. Compute the summary from the **record**, and order the calls
  deliberately — this is the B26 shape (a consumer placed after the thing it consumes is reset), and it fails
  silently with plausible numbers.
- **A streak is farmable.** "20 shoes in a row under a constraint you cannot fail" is 20 clicks. If the scope is a
  streak, the constraint has to be the hard part, and the screen has to print both.
- **Per-mode aggregates are the honest denominator.** "Best bankroll" over the Daily is not best bankroll over the
  career; the three vectors and the three `ModeStats` exist so the two can be reported separately. Say which one a
  challenge is measuring.
- **The achievements screen is a screen that already reflows.** Adding a second list to it is a layout change to a
  screen U3 and U11 are locked on: derive every position from the view size, and verify on screen at 1600×900,
  1280×800 and 900×560 with a `tools/visual_check/check_challenges.py` that resolves the **Achievements** row by
  name from `--print-layout` (never a pixel literal) and asserts the window is alive before trusting any diff.

### Dependencies

None hard. The toast timer, the feeder seam, the per-mode aggregates, the schema policy, and the Daily's precedent
for "a seat plays a rule set that is not the career's" are all in place.

### Open questions

- Do challenges pay out chips? Paying out means the economy matters, which drags in a currency decision. Recommend
  cosmetic-only for v1.
- How many active at once — one, or a choice of three? A choice is more fun and much more UI.
- Do constraint shoes feed the career aggregates and the Progress tab? (Current answer: **yes, tagged** — the tag is
  what keeps the charts honest. The alternative, hiding them, makes the career history incomplete in a way the
  player cannot see.)
- How many challenges at v1? A small set of hard ones beats a long list of grinds — and a long list of grinds is
  what the achievement table is already for.
- Where is one chosen: at the shoe boundary, on the challenge list, or both?

### Where it grows

Modifier presets as a "gauntlet" mode; #3's Leak Report naming which challenge a given leak would have cost; the
natural home for a tutorial's objectives under the postponed **#10**. Daily challenges only if the Daily's
comparability rule is deliberately revisited — that is a decision, not a feature.

---

## 8. **Practice Tool** — counting *or* basic strategy

**Effort S · the smallest real feature here · a rename, a chooser, and a HUD filter — not a mode rewrite**

**Status: Built — B5a (rename + chooser) · B5b (Counting branch: mask + drill + practice bankroll) · 2026-11-21.**
What shipped in B5a: the one label string (`"Practice Basic Strategy"` → `"Practice Tool"` in `src/GameRenderer.cpp`'s
menu-label switch), the pure chooser module `include/PracticeChooser.hpp`, and the chooser as a **state inside
`StrategyTrainer`'s existing machine** — `openChooser()` / `chooseBranch()` / `moveChooserRow()`, the two rows drawn
from `chooserRowRects`/`chooserIndexAt`, the in-tool title `"PRACTICE TOOL"` with the chosen branch named under it.
The session is gated behind the choice: `case MenuOption::StrategyTrainer:` opens the chooser instead of calling
`startTrainerSession()`, and `processTrainerEvents()` consumes the choosing event and returns (U1's shape).
What shipped in B5b: the `HUDState` `visibleFields` mask authored as **coherent groups** (Money, Count, Cards,
Advisor, Analytics, Streak, Overlays — the group is the smallest addressable unit, no per-field bit), consumed only
in `src/HUD.cpp` with no new render path; the pure `DrillScorer` module (its own shoe through `Deck::create` +
`Deck::shuffleWithSeed`, its own fresh practice stack seeded from `GameConfig::STARTING_BANKROLL`, never `Game::confirmBet`,
the (true count, wager) grade with `correlationDefined` false for a flat series), `practice::CountScale` + `countScaleLabel`
naming which count is on screen, `drillBest` per drill type kept out of the career aggregates, and the
byte-identical-profile test for **both** branches. **Deliberately NOT built:** `drillBest` *persistence* (the round
that persists it owes the schema round-trip test), the three counting sub-drills as three features (they ship as one
bet-to-edge drill with the general mask), the **Drill these** button (needs B1's leak-report seam), and the drill
screen's named `Layout overlap` case (needs the geometry accessors, i.e. the round that widens `include/StrategyTrainer.hpp`).
`AppMode` stays at 15 enumerators for the whole of B5 — the counting branch is a state, not a mode.
See `.summaries/0.5/RESULT.md` for the measurements.

**Re-scoped 2026-11-13 · 7th in the 0.5 slate.** The count-only drill is no longer a separate menu
destination. It **lives with the strategy trainer**, and the trainer's name changes to describe what it already is:
a place to *practise*. The two are the same activity — deliberate repetition of a skill with immediate feedback —
and one menu row that offers both is more honest than two rows that each offer half of it.

**The flow, in one line:** main menu → **Practice Tool** → *choose what to practise: **Counting** or **Basic
Strategy*** → the chosen screen.

**The pitch for the counting half, unchanged:** hide the bankroll, hide the totals, hide the strategy hint. Show
only the running count and the true count. Bet the count and get graded on how closely your wager tracked the edge.
It is the one skill a blackjack student actually has to build, and nothing in the app isolates it today.

### Why this app, why now

`HUDState` already carries every displayed number as a separate field — `bankroll`, `currentBet`, `runningCount`,
`trueCount`, `edgePercent`, `basicStrategyHint`, `cardsRemaining`, `countingStyleName`. A counting drill is therefore
a **mask over `HUDState`**, not a new render path: build the state with a `visibleFields` bitmask and let the existing
renderer draw what it's told. That's a day, not a week.

**The rename is one string, and knowing that is the whole point of scoping it this way.** The menu row's label is
`"Practice Basic Strategy"`, set in the menu-label switch in `src/GameRenderer.cpp` (`case MenuOption::StrategyTrainer:`).
Change that string and the row reads **Practice Tool**. Everything keyed off the row is an **enum**, not a label, and
deliberately so:

- `MenuOption::StrategyTrainer` (the row identity, the `mainMenuItems()` geometry table's index, the hover hit-test)
  — **unchanged**, so the row stays where it is and the menu does not reflow.
- `AppMode::StrategyTrainer` (the state machine) — **unchanged**.
- The `--print-layout` row key `StrategyTrainer` (`include/LayoutDump.hpp`) — **unchanged**, because dump keys are
  enum names and never rendered text: labels carry state (`"Players: 5"`, the Daily streak), so a harness key built
  from a label would drift. **The visual-check scripts therefore keep working across this rename.**
- Nothing in the profile stores a label, so no schema is touched.

**The trainer already declines to touch the career profile** — `include/StrategyTrainer.hpp` says so in its header
comment, and it dispatches through `AppMode::StrategyTrainer` rather than ad-hoc booleans. The counting half inherits
that discipline; it does not invent its own.

### The experience

1. Main menu → **Practice Tool**.
2. A chooser screen: **Counting** · **Basic Strategy**. Each line says in one clause what you will see and what you
   will be graded on, because "practice" is not a thing to practise.
3. **Basic Strategy** is today's trainer, unchanged: a hand, your decision, the correct decision, the deviation
   count.
4. **Counting** is the drill: cards deal dimmed, the count box the only bright thing on screen; you bet; on confirm
   the screen shows the ideal bet for that count beside yours, with a signed error. Sub-choices inside it: running
   count / true count / bet-to-edge.
5. End of shoe (Counting): a scatter of your bets against true count and your correlation. One number that says
   *how well you bet the count*, independent of whether you won.
6. Both branches are **clearly not career play** — the screen says so, the way the Daily's practice replay says so.
   Nothing a player does here can move their bankroll, their stats, their achievements, or a streak.

### Design detail

- **The chooser is a state, not a new `AppMode`.** The standing rule is that `AppMode` grows only by adding a value
  with its own state machine; a two-option chooser is a state **inside** the Practice Tool's machine, and it keeps the
  row's identity (`MenuOption::StrategyTrainer`, its geometry, its dump key) exactly where it is. A new `AppMode` for
  the counting branch is the alternative and is recorded under *Open questions* — it is the bigger change, and nothing
  in the flow needs it.
- **The chooser must not start a session.** Today the menu row calls `startSession(deckCount, secondsPerSession)`
  immediately; the chooser inserts a screen *before* that call, so a shoe is dealt only once a branch is chosen. The
  deck-count and timer choices move onto the chooser (or default). Watch the input path: one click must not both
  choose a branch and act inside the new screen — that is U1's shape (one event mutating two states).
- **Three counting drills, one mechanism.** Running count (does the count match the cards?), true count
  (penetration awareness), bet-to-edge (sizing discipline). Same mask, different reveals.
- **Score on correlation, not profit.** Profit over 20 hands is noise; how tightly your bets track the edge is
  measurable in 20 hands and is the actual skill.
- **Reveal on demand** (hold a key) so it teaches rather than tests — and count the peeks, because "peeked 14 times"
  is honest feedback.
- **Practice never touches career stats.** Use `Game::persistsProgress()` (rule 5) — the predicate that gates the
  save, history and achievement paths together — and carry the byte-identical-profile test for **both** branches.
  `setPersistable(false)` is the sibling mechanism for a seat that builds its own table; it is not this predicate.
- **The label is one string; the names are not.** Change the label in the menu-label switch and nothing else. Keep
  `MenuOption::StrategyTrainer` / `AppMode::StrategyTrainer` / the `--print-layout` key. New on-screen strings
  ("Practice Tool", "Counting", "Basic Strategy", the drill labels) must be **ASCII** (the U13 rule) and, like
  `ModeStatsLabels` / `HistoryBrowser`'s labels, live in a pure header so they are testable and ASCII-guarded.
- **The chooser is a list, so it is layout.** Build it from the `PresentationLayout` row helpers in **world units**,
  and verify on screen at 1600×900, 1280×800 and 900×560.
- **Spelling: "Practice Tool".** The word is *practice* (the request's "Pratice" is a typo, recorded here so nobody
  "restores" it). The app's own voice for the branch labels is plain: **Counting**, **Basic Strategy**.

### Implementation sketch

- **Changed** the menu label string in `src/GameRenderer.cpp`'s menu-label switch: `"Practice Basic Strategy"` →
  `"Practice Tool"`. One line.
  **B5a: done — one string, at `src/GameRenderer.cpp:1673` after the edit; `grep -rn "Practice Basic Strategy" src include tools` prints 0 lines.**
- **New** a small **pure** chooser module (no window, no `Game&`): the branch enum (`None` / `Counting` /
  `BasicStrategy`), the transition function, and the label strings — the same reason `ModeStatsLabels.hpp` and
  `HistoryBrowser.hpp` exist, and the same ASCII guard.
  **B5a: done — `include/PracticeChooser.hpp`, header-only inline, namespace `practice`; `StrategyTrainer::Branch` is a `using` of that one enum, so the screen, the input path and the test cannot name two enums. Asserted by `tests/test_practice_chooser.cpp` through `PresentationLayout::isSfmlSafeAscii`.**
- **New** `struct HudMask { uint32_t visible; }`, applied where `HUDState` is populated rather than inside the
  renderer — keep the renderer dumb and the decision testable.
  **B5b, deliberately not built in B5a.**
- **New** `DrillScorer` — takes `(trueCount, wager)` pairs, returns mean absolute error and correlation. Pure.
  **B5b, deliberately not built in B5a.**
- **Changed** `SessionLifecycle` gains `startCountingSession()` beside the existing entry points; `AppMode`
  unchanged (the chooser is a state).
  **B5a: not taken — `startCountingSession()` would be a second session entry point for a branch that starts no session. The chooser is a state inside `StrategyTrainer`, and the Counting branch deals no shoe in B5a, so there is nothing to start. `AppMode` unchanged (15 enumerators) is the part that shipped.**
- **Data** a `drillBest` per drill type, under rule 6 — a **practice** stat, kept out of the career aggregates,
  because a number earned with the bankroll hidden is not comparable to one earned in play.

### Headless test surface

- **The chooser is a state machine, so test it as one.** It lands on the chooser; it advances to exactly one branch;
  it cannot be skipped; Escape returns to the menu; **no shoe is dealt while the chooser is up**.
- With a given mask, `HUDState` has exactly the expected fields populated and the rest at defaults.
- `DrillScorer` on a synthetic series returns hand-computed error and correlation, including the all-bets-identical
  case (correlation is undefined — decide what you return, and test it).
- **A practice run leaves the profile byte-identical — for both branches.** This is the feature's one non-negotiable
  test (rule 5), and the counting branch is the one that has to earn it, because it drives the real betting path.
- The new strings are ASCII (`isSfmlSafeAscii`, the #326 pattern).
- **The row did not move:** `--print-layout` still prints `main 5 StrategyTrainer` at the same world Y, with the
  label now reading "Practice Tool" — the dump key is the enum, never the label (the #417–#424 pattern).

### Edge cases & gotchas

- **Faces hidden but totals visible defeats the drill** — and vice versa. Author the mask as coherent *groups*, not
  per-field, or someone toggles one field and produces a drill that teaches nothing.
- **The count must stay correct while other things are hidden.** Don't let "hide" become "don't compute".
- **Reko and Hi-Lo scales differ** (see the postponed #5). Label which count is on screen or the drill teaches a
  number that won't match the player's normal game.
- **The counting branch bets with something.** If it reuses the betting path, the bankroll it wagers from is a
  **practice** bankroll, seeded fresh — never the career's. The mask hides the number; it must not silently reuse the
  money.
- **A rename makes comments lie.** `tools/visual_check/` names rows by label in its comments (`check_menu.py`
  comments a hover at `y=460` as "Achievements"; the binary's own table says that row is **Tournament** — see §11
  **U15**). Update every comment that names a renamed row in the same commit, and never take a coordinate from a
  comment: take it from `--print-layout`.
- **Two screens, one input event.** The click that chooses a branch must not also act inside the branch's screen.

### Dependencies

None.

### Open questions

- Is the counting branch a **state** inside the Practice Tool (the design above), or a new `AppMode`? A state is
  smaller and keeps the row identity stable; a mode is what the project's rule prefers for a thing with its own
  machine. Decide before the first commit, not during it.
  **ANSWERED (A9 #10, STATE): a state inside the tool.** B5a built it that way: `AppMode` stays at 15 enumerators,
  `MenuOption::StrategyTrainer` / its geometry / its `--print-layout` key are untouched, and the chooser is
  `StrategyTrainer`'s own state (`chooserActive` / `chooserRow` / `branch`). Reason: the standing rule is that
  `AppMode` grows only with a value that owns its own state machine, and a two-row list is not one — the row's
  identity must stay stable for the rename to be one string, and a new `AppMode` would move it. B5b extends the
  same machine for the counting drill; if the drill ever grows its own machine, that is when an `AppMode` would be
  justified, and it is not today.
- Do the three counting drills stay as **sub-choices**, so the flow is 2 rows then 3? A second menu level is real UI;
  one drill at v1 (bet-to-edge is the valuable one) with the mask built general is the cheaper honest start.
  **ANSWERED (planner): ship ONE counting drill at v1 — bet-to-edge — with the mask built GENERAL** (coherent
  field groups, not per-field). Reason: a second menu level is real UI; the mask is B5b's subject so generality
  costs nothing extra; and running-count / true-count are the same mask with different reveals, i.e. a data change,
  not a new mechanism. B5a builds neither the mask nor a drill — the Counting branch is a labelled stub.
- Do the deck-count and timer choices move onto the chooser screen, or stay defaulted?
  **ANSWERED: stay defaulted.** The chooser offers two rows, not a settings panel; `startTrainerSession()`'s
  existing defaults (6 decks, untimed) are unchanged by B5a.
- Is a `drillBest` stored per drill, and is it shown on the chooser (a number on a chooser invites grinding it)?
  **ANSWERED: not in B5a — `drillBest` is B5b's, and it is never shown on the chooser.** A number on a chooser
  invites grinding a screen that is meant to be a choice, and a `drillBest` earned with the bankroll hidden is not
  comparable to one earned in play, so it stays outside the career aggregates (rule 5's discipline).

### Where it grows

#3's Leak Report feeds it ("practise the decision you leaked on"); the Daily can offer "today's drill"; the
runner-up **insurance as its own drill** slots in as a third branch with no new machinery; and the postponed **#10**
uses it as the tutorial's practice step — show a newcomer their count is right before letting them bet on it.

---

## 9. Ghost Rival

**Effort M · makes the NPC seats mean something · needs a shared shoe**

**Status: POSTPONED 2026-11-13 — not in the 0.5 slate. Its LIVE half is DEAD by decision (2026-11-13, the user).**
Nothing was built, and the design below is now half-dead, so read this before reviving it. The idea was *"a second,
dimmed seat plays the same shoe from the ghost's recorded actions"* plus *"a thin two-line race strip above the
table"* — **during play**. That cannot work: **a shoe is a function of the actions taken on it**, so the first
divergence makes the two lines consume different cards and the ghost's cards stop corresponding to the game on
screen; a seat playing them reads as a player. The entry's own gotcha (below) already stated the mechanics and then
prescribed the parallel line — the user's objection kills the prescription, not the mechanics.
**What survives:** a ghost as a **recorded action stream** (never a live player), **divergence detection** (the set
difference of two action streams), and the **end-of-shoe comparison with divergence points that open that round in
Replay**. Those are exactly what a **post-hoc two-replay comparison screen** needs, and that screen is now **#4's
comparison half** — so #9 no longer owns the Daily comparison, and #4 is no longer blocked on #9.
**What is dead:** the ghost seat, the race strip, and anything drawn beside the felt during play. Do not build a
"ghost" type, a shared/importable shoe, or a replay-delta model ahead of the post-hoc screen that needs them.

### Pitch
Race a ghost — your own best recorded shoe, or a bot that plays perfect basic strategy and flat-bets — over the same
shoe order. Two bankroll lines, one finish. The NPC seats at your table currently do nothing for you; this is the
cheapest way to make them matter.

### Why this app, why now
A `ShoeRecord` is a complete, replayable game: its seed rebuilds the shoe exactly, and its rounds carry every action.
`HUDState::playerBankrolls` already exists because the table already renders multiple seats. A ghost is a second
bankroll line driven by a recorded or scripted policy instead of a live player — the rendering plumbing is there and
unused.

The teaching value is specific: a perfect-basic-strategy ghost on the *same shoe* shows, concretely and without
lecturing, exactly where you and the bot diverged and what each divergence cost. That is #3's leak report experienced
as a race instead of a table.

**The Daily supplies a ready-made fixture.** Today's Daily is recorded in `dailyShoes` — mode-tagged, with its full
rounds and the date-derived seed — so "race the recorded result of today's Daily" has stored data behind it. That is
the comparison the Daily currently lacks. The cap is 30 shoes, so a fixture must be captured, not assumed to still be
on disk a year later.

### The experience
1. Before a shoe: **Race** → choose a ghost (past self / basic-strategy bot / a friend's imported score from #4).
2. ~~A second, dimmed seat plays the same shoe from the ghost's recorded actions.~~ **DEAD 2026-11-13** — after the
   first divergence the ghost is playing a different shoe, and a seat playing it reads as a player.
3. ~~A thin two-line race strip above the table; the ghost's card flips face-up only after you've acted, so it never
   contaminates your decision.~~ **DEAD 2026-11-13** — the flip-timing rule concedes the point: a line drawn beside
   the felt during play is a temptation and a confusion, not a measurement.
4. End of shoe: your line vs the ghost's with divergence points marked. Clicking one opens that round in Replay —
   which is #1, for free. **This half survives, and it is now #4's comparison half: a post-hoc screen with two
   replays side by side**, not an overlay on the live table.

### Design detail
- **A ghost is a recorded action stream, not a live player.** Store `(roundIndex, handIndex, action)` and replay it.
  Deterministic, cheap, and structurally unable to cheat.
- **Bot ghosts are generated once and stored identically** — run a headless game with a basic-strategy policy over the
  shoe, record its actions, replay them. That keeps any second AI out of the live path and makes every ghost the same
  kind of object.
- **Ghosts never affect your outcome** — no card consumption, no penetration change. Say so on screen, because a ghost
  drawn in a seat will read as a player.
- **Same shoe or nothing.** A race across different shoes is meaningless; require #4's code.
- **No continuation shoes** (rule 2): a shoe that reshuffled mid-deck has no reconstructible order to race on.

### Implementation sketch
- **New** `struct GhostRun { std::vector<GhostAction> actions; int finalNet; std::vector<int> bankrollPerRound; }`
  plus `recordGhost(const ShoeRecord&, BetPolicy&, PlayPolicy&)` — headless, reusing #2's policies. **Survives**
  (renaming it is fine — the surviving concept is a *recorded reference line*, not a ghost at the table).
- ~~**Changed** `GameRenderer` — a race strip and a dimmed ghost seat, reusing the `playerBankrolls` layout math,
  laid out in world units.~~ **DEAD 2026-11-13 — do not build this.** Nothing about a second line is drawn beside
  the felt during play. The rendering that replaces it is a **comparison screen with two replay panels in world
  units**, built from the row/panel helpers `PresentationLayout` already provides, and its rows go into
  `LayoutDump` so the harness resolves them **by name**.
- **Changed** `Replay` — divergence markers, which are just the set difference of two action streams. **Survives,
  and it is the heart of the post-hoc screen.**
- **Data** a `ghosts` array on `ShoeRecord` under rule 6, capped (same reasoning as #1's fork budget). **Survives
  for locally generated reference lines.** A friend's line is **not** a ghost field — it arrives as a shared
  **`ShoeRecord`** (decision #13, answered: the record is the artifact), lands as a **guest** with `mode` stamped to
  `Imported`, and must be parsed in a path that cannot reach the profile loader.

### Headless test surface
- A ghost replayed against its own shoe reproduces its recorded `finalNet` exactly.
- Divergence detection returns exactly the rounds where actions differ, on a hand-built pair of streams.
- A ghost changes no live state — profile and shoe record byte-identical with and without.

### Edge cases & gotchas
- **Divergent card counts — the gotcha that became the decision (2026-11-13).** If the ghost took a different action
  it consumed different cards, so from that point the shoe state genuinely differs. Re-executing its later actions
  inside *your* game will eventually ask for an illegal move. The entry's answer was "a ghost is computed on its own
  headless run and drawn as a parallel line — never re-executed inside the live game", and the parallel line is what
  the user rejected: a line drawn beside the felt during play is **confusing**, because the two shoes stopped being
  the same shoe. **The surviving answer is the first half of that sentence with the second half taken seriously:
  computed on its own headless run, and shown as its own REPLAY, side by side with mine, after the fact.**
- **Illegal stored actions** (hand-edited profile, or a ghost from another rule set) must be skipped with a log, not
  crash the race.
- **Rule-set mismatch makes the comparison unfair.** Store the rules alongside the ghost and refuse to race across
  different rule sets.
- **A shared ghost inherits the portability question.** A ghost shipped as a code is only as portable as the seed
  (rule 3), which is exactly why the shuffle is program-defined.

### Dependencies
#4's codes (the shared shoe), #2's policy abstraction (to generate bot ghosts). ~~#6's chart primitives are built and
ready for the race strip~~ — the race strip is **dead 2026-11-13**. **And as of the same day, #6 is shelved**:
`ChartPrimitives` is built, tested, and has **no consumer** (its only caller is `drawProgressTab()`), so the
**two bankroll lines of the post-hoc comparison screen** inherit it only if that feature first solves the axis
labelling #6's charts never had.

### Open questions
~~Is it a race (competitive) or a comparison (study)?~~ — **closed 2026-11-13 by the death of the live ghost.** A
race needs two players inside one shoe; divergence puts them in two different shoes, so only the **study** shape is
mechanically available. The open questions are now `IDEAS.md` **#13** (answered 2026-11-13: the friend's line arrives
as a shared **`ShoeRecord`** on the clipboard) and **#14** (answered: the comparison screen is **#4's milestone 4b,
after #1**).

### Where it grows
~~Friend ghosts via #4's codes are the first genuinely social thing in the app and need no networking.~~ **Reframed
2026-11-13:** the first genuinely social thing is **two replays side by side**, and it needs no networking — what it
needs is a way to get a friend's **line** here, which is decision **#13 — answered 2026-11-13: the `ShoeRecord`
itself, copied to the clipboard** (the record carries the cards, so it replays with no seed; ~24 KB, not a
115-bit code). A "house ghost" playing the dealer's side would make #2's variance lessons visceral —
and by the same rule that killed the ghost seat, it must be **its own recorded line, shown as a replay**, never a
second table drawn beside the felt during play.

---

## 10. Onboarding Campaign

**Effort L · the only feature here that is about retention rather than capability**

**Status: POSTPONED 2026-11-13 — not in the 0.5 slate.** Kept on the list with the design below intact. It is the
largest single piece of *writing* in the app and it reads best once the features it teaches exist, so postponing it
costs nothing and buys sequencing. Do not add a scripted-step machine, a tutorial objective type, or campaign hooks
to the achievements/challenge tables ahead of it.

**Status: the name-entry half is done.** The player types a name on first run, it persists, and it is what the table
and the dashboard display — the seat's display name is adopted from the profile, and the construction sites carry a
default rather than a hard-coded identity. What remains is the scripted campaign, which is the actual feature.

### Pitch
A six-hand guided first run: deal → count → edge → bet the edge → win or lose on purpose → here's what the dashboard
means.

### Why this app, why now
This application is unusually demanding for a first-time user: it opens a table with a running count seeded to
**−20**, a "True Count" that is actually the running count under Reko, an Edge % readout, a Kelly fraction, and a
strategy hint — and it explains none of them. A "True Count −20.0 looks broken" complaint is not a UI bug; it is an
onboarding gap wearing a UI costume, and no amount of relabelling fully fixes it.

The mechanics for a scripted run already exist: `StrategyTrainer` is a question-driven session with its own timer,
streaks and accuracy (`startSession(deckCount, secondsPerSession)`, plus a deterministic variant for tests), and
`Deck::setCards()` installs an exact card order. A tutorial is those two things with a fixed script — the deck is
stacked so the lesson lands on the beat where it's supposed to.

### The experience
1. First launch only (a `tutorialCompleted` flag on the profile). Skippable in one keystroke, always.
2. Six scripted hands, each with one line of copy and one required action:
   - **H1** hit/stand, no numbers shown at all.
   - **H2** the count appears; you say what it should be before you act.
   - **H3** the count turns positive; the edge readout lights up and explains itself once.
   - **H4** you bet — and the screen shows why the Kelly number is what it is.
   - **H5** a hand where the right play loses. Deliberately. The lesson is that correct ≠ profitable.
   - **H6** a hand where the wrong play wins, and the Leak Report tells you so.
3. The dashboard, briefly narrated.
4. Total time under four minutes.

### Design detail
- **Stacked decks, not luck.** Every scripted hand uses `setCards()` with a hand-authored order. If a lesson can fail
  to trigger, it will, on the first run, for the person you most need it to work for.
- **Teach the number the player will actually see.** Under Reko the "True Count" box shows the running count, so the
  tutorial must explain *that* box.
- **H5 is the most important screen in the app** and it costs nothing. Almost every blackjack teaching tool stops at
  "here's the right play"; the reason players quit is that the right play loses often, and nobody tells them.
- **Skip must be genuinely one keystroke** and must never re-ask. A tutorial that traps a returning player is worse
  than no tutorial.

### Implementation sketch
- **New** `include/Tutorial.hpp` / `src/Tutorial.cpp` — a scripted step list: `{deckOrder, prompt, requiredAction,
  onAdvance}`. Data-driven so lessons can be reordered without touching the engine.
- **Changed** `AppMode` gains `Tutorial` with its own tick/draw/input path; `SessionLifecycle` gains
  `startTutorial()`.
- **Changed** the main menu — a "Replay tutorial" entry so it's discoverable later.
- **Data** `tutorialCompleted`, plus a `tutorialStep` so a quit mid-tutorial resumes rather than restarts. Under
  rule 6.

### Headless test surface
- Each scripted step's deck order produces the exact cards and count the copy claims — this is a data assertion, and
  it is the test that keeps the copy honest as the game changes.
- Completing step *n* advances to *n+1*; the required action is enforced; skipping sets the flag and never re-triggers.
- Quitting mid-tutorial resumes at the same step.
- A tutorial run leaves the saved profile **byte-identical**.

### Edge cases & gotchas
- **The tutorial must not pollute career stats or achievements** — "First Deal" firing during a scripted hand is
  technically correct and emotionally wrong. `setPersistsProgress(false)` on the tutorial seat is the mechanism, the
  same one forks, sims, drills and imported shoes use.
- **Copy rots.** The tutorial describes the UI. Every future UI change can make a line wrong, and nobody will notice.
  Keep the copy in one table next to the step definitions, and let the deck-order test reference the same constants
  the copy prints.
- **A stacked deck is not a random deck.** Don't let a tutorial shoe leak into `longHistory` or into #4's codes.

### Dependencies
None. The count-box semantics, the count labels and the name entry are settled, so the tutorial teaches numbers that
exist.

### Open questions
- Six hands or twelve? Six is a feature; twelve is a campaign, and campaigns need art and writing you don't have yet.
  Start at six.
- Should the tutorial be reachable from the main menu forever, or only on first run? Forever — it's the best demo of
  what the app does.

### Where it grows
Objectives from #7's challenges, a "count check" moment from #8's scoring, and a first-run Simulation Lab teaser from
#2 that finally answers "so does this actually work?" in the player's own time rather than yours.

---

## Ideas the seed makes possible

These follow from a shoe being sixteen bytes and exactly reconstructible. They are not in the numbered list above;
they are the cheapest things the app can now do.

1. **Every shoe is addressable in ~16 bytes.** A shoe code is deck count + seed + checksum. "Send a friend the shoe
   you just played" is a data-formatting task, not a feature.
2. **"Play the shoe that got away."** Pick any recorded shoe and play it again with a different strategy or bet size.
   The app can re-deal its own history on demand. This is #1's teaching value applied to a whole shoe, and much cheaper
   than #1.
3. **Career counterfactual under flat betting** (see #2) — the single most persuasive screen available, and it needs
   only fields that are already stored.
4. **A determinism harness for the whole suite.** One trainer session is already pinned by a deterministic seed
   variant; the seed seam generalises it, so any test that needs a known shoe can pin it without an OS-RNG flake.
   Given the suite's history of shuffle-related flakes, this is worth doing as infrastructure, not inside a feature.
5. **The honesty requirement, stated once:** the app can reproduce any past shoe exactly, and a fork reveals the
   dealer's hole card. That is a **cheating lens** across #1, #4, #9 and the items above. Anything that ships on it
   should be labelled as study, and none of it usable in the Daily.

## Runners-up

Not developed, but worth keeping on the list:

- **Hand-history search.** "Show me every hand where I split 8s." The records already have everything; it's a filter
  plus a list, and every hit deep-links into Replay. It must say which mode's history it searched (rule 4) — a search
  over career shoes alone silently omits Daily and tournament play. S.
- **Theme / accessibility pass.** Card skins, colourblind-safe suits, font scaling, high-contrast felt. Unlike most of
  this list it's the one thing that broadens who can use the app at all. M, and it must reflow in world units at every
  window size, verified on screen.
- **Reactive ambience.** `SoundManager` already has independent sound/music volume and mute; a bed that tightens on a
  losing streak or opens up on a hot shoe is a few hours of work and disproportionately atmospheric. S.
- **Insurance as its own drill.** The most commonly misplayed decision in the game, and the engine already models it
  end to end. S, and it slots straight into #8.
- **A "count check" habit builder.** Prompt the player to state the count at random intervals and track accuracy over
  a shoe — the real-world skill that separates people who know how to count from people who can count while playing.
  S–M, and it is really just #8 with a timer.

## Deliberately not proposed

- **Additional counting systems** (KO, Wong Halves, Omega II). Feature 6 is frozen in the 0.3 notes and the reason
  still holds: the app's identity is Reko + Kelly, and a fourth counting style multiplies the surface of every
  count-dependent readout — the count box, the bet hints, the Kelly math, the drill, the spread editor.
- **Real-time multiplayer networking.** Feature 10 stays Planned. #4 gets most of the social value at a fraction of the
  cost, and doing it in that order means that if networking ever happens, it has a proven thing to network.
- **Anything that widens `GameRules`.** The 0.3 constraint on narrow `const GameRules&` threading is good, and the
  ideas above deliberately reuse existing fields as challenge modifiers rather than adding new ones.
- **A second currency, shops, or cosmetics.** It would make #7's payouts meaningful, and it would move the app from "a
  tool that teaches" to "a game that retains". That's a legitimate choice, but it should be a *choice*, made on
  purpose, not an accident of a feature list.

## Build order

**One feature per round.** The order below is a sequence, not a menu: each item gets its own `NEXT_STEPS.md`
section, its own commits, its own verification, and its own on-screen check if it draws anything. Two of them in one
pass is how 0.4 got its defect list.

| Order | Item | Size | Why here |
|---|---|---|---|
| 1 | **#4 Shoe Codes** (the code half only) — **BUILT 2026-11-13** (`1629c0e` codec · `d37a47f` import · `40bcc9b` surface · `66dbd4d`+`b8663a6`+`e0dbffd` the Daily's one-and-done screens) | **S** | Encode / decode + checksum, and nothing else. A Daily needs no code — the date *is* the seed. Cheapest thing with the longest tail, and it is the postponed #9's shared shoe. **Done; the slate moves to 2** |
| 2 | ~~**#6's remainder — the chart hit-test layer**~~ | — | **SHELVED 2026-11-13 with the whole of #6, including the Progress tab that shipped.** The user's read: the charts convey nothing (no axis values, ticks, gridlines, units or legend — checked against the screen, see #6 in place), and the bottom chart plots the shoe in play, which must be abandoned to view the dashboard. The hit-test, the hover-to-inspect and the `edgeSeries` overlay are shelved with it |
| 3 | **#3 Leak Report** | M | **NOW FIRST UP.** Self-contained, no prerequisite, and it makes tracking the app already does legible. Best value-to-effort on the list |
| 4 | **#1 Decision Fork** | L | The reconstruction it depends on is built and tested; what is left is the wiring, the cut-card replay, and the UI. The flagship, and the largest of the approved three — hence fourth, once the cheap ones have paid for the seams |
| 5 | **The determinism harness** (idea 4 in *Ideas the seed makes possible*) | S | Infrastructure, not a feature: it retires the shuffle-related flake class for the whole suite, and it is cheap while the seam is fresh |
| 6 | **#2 Simulation Lab** | L | Needs the `BetPolicy` extraction, which is also what the postponed #5 and #9 want. The counterfactual screen lives here |
| 7 | **#8 Practice Tool** | S | The rename plus a chooser plus the count mask. The best live test of the non-persisting predicate, and it gives the app a second teaching surface at the cost of one string and one screen |
| 8 | **#7 Achievements and Challenges** | M | Second, not first: it wants the per-mode aggregates (built), the toast queue, and a settled answer on what a challenge is. The distinction is written; the table is not |
| — | **#5, #9, #10** | | **Postponed 2026-11-13.** Not scheduled, and nothing in the slate needs them. Their dependencies are listed in their entries; do not build the plumbing ahead of them. **#9's live half is DEAD (2026-11-13)** — no ghost seat, no race strip, nothing drawn beside the felt during play; its surviving half (the recorded action stream, divergence detection, the post-hoc comparison) is now **#4's comparison half**, and that screen is no longer blocked on #9 |

## If you only build three

**#4 → #3 → #1** (was *#4 → #6's remainder → #3*; **#6 is SHELVED 2026-11-13**, so its chart hit-test drops out).
A shoe code is a day and opens the social door; #3 makes the deviation tracking you already have finally mean
something; #1 is the feature nobody else in this genre has. All three leave a seam the rest of the list uses.
~~The chart hit-test is a day and makes the tab you already have answer questions~~ — **it makes the tab you already
have answer questions only if the tab is readable, and it is not** (see #6 in place).

## The pattern worth noticing

Five of these ten (#1, #2, #4, #8, #10) need the same thing: **a game that runs without writing to the profile.**
That is `Game::persistsProgress()` — one predicate consulted by the save path, the history path and the achievement
path, with a byte-identical-profile test per feature. Build one of those five without it and you write that
conditional by hand, and the next feature writes it again, and one of them is wrong.

Three shared seams carry the rest of the list: **chart primitives** (`ChartPrimitives`, built — **and since
2026-11-13 shelved with #6: its only caller is `drawProgressTab()`, so it has no consumer and is not the reuse
story this paragraph used to tell**), and **the extract-the-helper-then-test-it pattern** (rule 7, needed by
#3, #5, #7, #10). The third is **the mode rule** (rule 4): every surface that reads shoe history reuses
`HistoryBrowser`'s source model, so the browser, any chart and any future report agree about what they are showing.
**That one survives the shelving** — `Replay` and the Replay browser are live consumers of it.
All three are cheap. All three get cheaper the earlier they exist, and all three are the difference between these
features being testable and them becoming the next defect list.

**With #5, #9 and #10 postponed (2026-11-13), and #6 shelved the same day, the slate's shared seams are four, and
three already exist:** `persistsProgress()` (needed by #1, #2, #4, #8 — built), **the extract-the-helper pattern**
(rule 7, needed by #3, #7, #8), **the mode rule** (rule 4, needed by #3, #7 — `HistoryBrowser` built, and `Replay`
live on it), and **the row-geometry seam** — `--print-layout` prints the table the renderer draws, so a new screen's
on-screen check resolves its targets from the binary instead of from a screenshot's memory. **The fifth entry this
list used to carry — "chart primitives plus the hit-test layer #6's remainder adds" — is shelved with #6.**

## Verified reference table

Re-audited row by row at HEAD `19a32c5` (suite 461), applied by A8b — see `.summaries/0.5/EVIDENCE.md` §A8a/§A8b;
naming the function beats naming the line. The audit point was `7fd9e4b`; the table's earlier `8a1ae19`/416 header
is kept only as the audit point. Re-verify before building on any of these.

| Thing | Where it lives |
|---|---|
| Shoe identity | `ShoeRecord`: `shuffleSeed` / `shoeDecks` / `shoeCardCount` (the B21 identity block in `struct ShoeRecord`, `include/GameRecord.hpp`), plus `mode`, `isContinuation`, `completed` and `bankrollAtShoeEnd` — the shoe-status fields in the same struct |
| Shoe-mode router | `enum class ShoeMode` (`include/GameRecord.hpp`); `PlayerProfile::addShoeRecord()` (`src/PlayerProfile.cpp`) dispatches to `PlayerProfile::addCareerShoe()` or `PlayerProfile::addModeShoe()` — both in the same file |
| Per-mode history + aggregates | `PlayerProfile.hpp` (the `dailyShoes` / `tournamentShoes` / `multiplayerShoes` vectors, `dailyStats` / `tournamentStats`, `tournamentsCompleted`); `ModeStats` and `handsWonInShoe()` (`include/GameRecord.hpp`); the namespace-qualified per-mode `MAX_HISTORY_SHOES` caps (30 / 20 / 20) and `MAX_LONG_HISTORY_SHOES = 100` (`include/Constants.hpp`) — **name the qualified constant, never the line** |
| Source-switch model | `include/HistoryBrowser.hpp` — `enum class Source`, empty-skipping, labelled. Consumed by `Replay` and by the Progress tab |
| Seed seam | `Deck::shuffleWithSeed`, the shared shoe builder it delegates to, the program-defined `shuffleShoe`, the `lastShuffleSeed` stamp inside that builder, and the `Deck::shuffleSeed()` accessor in `include/Deck.hpp` — every cited symbol lands on its definition |
| Continuation reshuffle | `Deck::reshuffleWithRemaining` (`src/Deck.cpp`) reseeds from `std::random_device` — a continuation shoe's order is **not** described by the recorded seed; the same fact is documented in the `ShoeRecord` comment block |
| Cut card consumes two cards | `Deck::draw()` (`src/Deck.cpp`) — the cut-card branch consumes the cut card as its own draw, behind the B8 empty-shoe guards (see the `B8 guard` comments inside the same function) |
| Shoe-creation sites (each stamps seed + deck count + card count + mode) | the sites that stamp `currentShoeRecord` (`shuffleSeed` + `shoeDecks` + `shoeCardCount` + `mode`): the ordinary-shoe and continuation-shoe stamps in `src/Game.cpp`; the tournament, new-game, Daily and Imported-guest stamps in `src/SessionLifecycle.cpp`. Grep `currentShoeRecord.shoeDecks` to enumerate them — do not trust a fixed list: a guest-shoe site appeared since this row was written |
| Autosave cadence | `Constants::AUTO_SAVE_EVERY_HANDS = 5` (`include/Constants.hpp`), enforced where the constant is read in `src/HandEvaluator.cpp` |
| Non-persisting predicate | `Game::persistsProgress()` / `setPersistsProgress()` and the `persistsProgress_` field (`include/Game.hpp`); consulted at every seat-save site in `src/Game.cpp` and in `src/HandEvaluator.cpp` — **grep `persistsProgress` to enumerate the call sites**; locked by `tests/test_persists_progress.cpp` |
| Narrow commits | `commitDailyResult()` and `commitTournamentShoe()` in `src/SessionLifecycle.cpp` |
| Daily | `include/DailyChallenge.hpp` / `src/DailyChallenge.cpp` — FNV-1a date seed, `makeDateKey`, fixed rule set, streak, one-attempt gate |
| Deviations | `PlayerStats::recentDeviations` = last 10 (`GameRecord.hpp`); the cap enforced in `src/Game.cpp` (grep `recentDeviations`); **cleared** at the shoe boundary in `src/HandEvaluator.cpp` |
| Chart series | the `m_bankrollSeries` / `m_edgeSeries` members and the scoped `activeBankrollSeries()` / `activeEdgeSeries()` accessors in `include/HUD.hpp` |
| Chart geometry | `include/ChartPrimitives.hpp` — `frame`, `range`, `scaleY`, `polyline`, **`runningPeak`**, `drawdownBands`, `bucketExtremes` (the drawdown helper is documented as `runningPeak[i] - values[i]`) |
| Dashboard tabs | `StatsDashboard::Tab` = Overview / Hands / Profits / Progress (`include/StatsDashboard.hpp`), appended not inserted. **The history-browser source switch is a different enum — `enum class Source` in `include/HistoryBrowser.hpp`, cycled by the `Tab` *key* in `src/Replay.cpp`. A new `Tab` binding must check which of the two it means.** |
| Coordinate basis | `StatsDashboard::worldDrawSize()` (`src/StatsDashboard.cpp`) uses the view size, not window pixels; `GameRenderer::worldSizeOf()` is the same rule for the renderer. Window pixels and world units coincide only at 1600×900 |
| Bet math | `calculateKellyBet`, `calculateRekoBet`, `estimateEdgePercent` in `include/BasicStrategy.hpp` |
| Trainer | `StrategyTrainer::startSession` in `include/StrategyTrainer.hpp`, with the deterministic test variant beside it |
| Player name | `Constants::DEFAULT_PLAYER_NAME` (`include/Constants.hpp`) at the construction sites; the loading constructor adopts the persisted name; `Player::savePath()` (`include/Player.hpp`) is the single `$HOME` resolver |
| Save schema | `include/Serialization.hpp` — one copy, no `src/` twin; shoe-record fields in its shoe block, per-mode keys in the profile block |
| On-screen verification | `tools/visual_check/` — root-window screenshots under Xvfb, driven by python-xlib. **Run one script at a time**: each captures the whole display |
| Achievements (keep as-is) | `include/Achievement.hpp` — `Achievement::Id` **0..11, persisted, append-only** (`toInt`/`fromInt`); `AchievementManager::recordHand(HandEvent)` + `onNewShoe()`; `CareerProgress` / `ShoeProgress` + `resetPerShoe()`; unlocked set persisted as `unlockedAchievementIds` (`include/Serialization.hpp`, read with `jsonOrArray<int>`); fed by `include/AchievementFeeder.hpp` (which also owns the toast); drawn by `AppMode::Achievements` |
| Menu row **label** | the menu-label switch in `src/GameRenderer.cpp` (`case MenuOption::StrategyTrainer: label = "Practice Basic Strategy";` — the string a rename changes, and the only place it lives) |
| Menu row **geometry** | `mainMenuItems()` + `mainMenuRowYAt(index, worldH)` in `include/GameRenderer.hpp` — design-height-900 positions scaled by `worldH/900`, read by both the drawing and the hover hit-test (one source of truth; U3/U11) |
| Menu row **key** for the harness | `layoutdump::menuOptionName()` / `pauseOptionName()` in `include/LayoutDump.hpp` — enum names, never labels; dumped as `main <index> <key> <world-y>` by `--print-layout`, locked by `tests/test_layout_dump.cpp` |
| Streak precedent (for a challenge) | `dailyStreak` in the profile + the Daily's day-keyed one-attempt gate (`include/DailyChallenge.hpp`) — a counter with an explicit break rule, evaluated at a boundary |
| A seat playing a rule set that is not the career's | the Daily's fixed rule set (`include/DailyChallenge.hpp`) and the tournament's — the precedent a challenge constraint builds on; `GameRules` is **not** widened for it |

## Open decisions

These need an answer before the relevant feature starts; none of them blocks reading this document. Statuses are as
of 2026-11-13.

1. **Which feature is the flagship?** — **ANSWERED, re-sequenced 2026-11-13.** The slate is
   **#4 → #3 → #1 → the determinism harness → #2 → #8 → #7**, with **#5, #9, #10 postponed** and **#6 SHELVED**
   (the whole entry, including the Progress tab that shipped — see #6 in place). #1 is still the flagship by
   ambition (the feature nobody else in this genre has); it is third by sequence because it is the largest of the
   approved three and it inherits seams the cheap ones build.
   **Harness note (2026-11-13):** U15's five hard-coded-pixel visual-check scripts were **retired** by the user, so
   no on-screen script is a prerequisite for any round below — and every new on-screen check (each of these rounds
   draws one) resolves rows **by name** from `--print-layout` and asserts, per
   `tools/visual_check/retired/README.md`. Rewriting the five is a **post-slate** suite-revamp task, not a 0.5 round.
2. **Do shoe codes leave the app?** — **ANSWERED 2026-11-13: yes, by copy-paste.** A friend pastes a code and plays
   the same shoe. This is the first thing in the app that leaves the machine, so the seed's portability (rule 3) is a
   **support promise**: the shuffle is program-defined and is now **frozen** — changing `shuffleShoe` breaks every
   code in the wild, so it is a version bump with a stated migration, never a silent edit.
3. **What is the code's format?** — **ANSWERED 2026-11-13: a distilled self-describing payload, not a seed dump.**
   Shoe identity (decks, seed, shoe card count) **+ the rule set + the mode + seat count + counting style + starting
   bankroll**, with the seed **mixed into** the payload (fixed field order, a fixed digit permutation, a checksum) so
   the code is not the seed in hex and the seed is not a contiguous run inside it. Fixed width, unambiguous uppercase
   alphabet, version prefix, and a decoder that **rejects** anything it cannot fully validate. Excluded: player name,
   game speed, bet spread. Refused: continuation shoes (rule 2) and Daily shoes (rule 8 — the date *is* the seed).
4. **Does the Daily get a comparison half?** — **ANSWERED 2026-11-13: YES, as two replays side by side, and it is
   NOT blocked on #9.** The user rejected the live ghost outright: *"once they diverge from the actions I take, our
   gameplay will be totally different… adding a ghost during gameplay would not work and lead to confusion."* So the
   comparison is **post-hoc** — my recorded shoe and the other line, each replayable, divergence points marked, each
   opening that round in Replay. The fixture (today's recorded Daily shoe) exists, and the two-local-records version
   needs nothing new at all. **What *is* the blocker for the friend case is a transfer format, not a ghost** — see
   the new decision #13.
5. **Is the Simulation Lab a mode or a dashboard panel?** — **OPEN, #2 (6th).** A mode matches the project's rule; a
   panel is cheaper.
6. **Is a ghost a race or a study?** — **SUPERSEDED 2026-11-13; the question is closed by the answer to #4.** The
   race framing died with the live ghost (a race needs two players in one shoe; divergence puts them in two
   different shoes). What survives is the **study** shape by construction: two replays, side by side, after the fact.
   Do not re-open this as a copy question — the mechanics that made it "identical either way" are the ones that were
   removed.
7. **Do challenges pay out?** — **OPEN, #7 (8th).** Cosmetic-only for v1 keeps the economy out of scope.
8. **Do constraint shoes feed the career aggregates and the Progress tab?** — **NEW, OPEN, #7.** Current answer in
   the entry: **yes, tagged**, because hiding them makes the career history silently incomplete. The tag is what keeps
   the charts honest; the alternative needs a filter on every chart.
9. **How many challenges are active at once, and where is one chosen?** — **NEW, OPEN, #7.** One is a rule; a choice
   of three is a screen.
10. **Is the Practice Tool's counting branch a state inside the tool, or a new `AppMode`?** — **NEW, OPEN, #8.** A
    state is smaller and keeps the row's identity stable; a mode is what the project's rule prefers for a thing with
    its own machine. Answer before the first commit, not during it.
11. **What does a chart click do?** — **MOOT, 2026-11-13 — shelved with #6, and NOT recorded as answered.** The
    question was about deep-linking a chart point into that round's Replay, and #6's Progress tab is shelved, so
    there is no chart to click. **The finding that made it moot is the part worth keeping, for the next chart this
    app builds:** the two charts' points were never the same kind of thing. A **top-chart** point is a recorded
    `ShoeRecord` the dashboard already holds, so a Replay deep-link was fully available and rule 4's "land on the
    right mode" was satisfied **by construction** — the tab's source switch *is* `HistoryBrowser::Source`. A
    **bottom-chart** point is a round of the shoe **in play** (`game.shoe_.bankrollSeries`); its rounds do exist in
    `game.currentShoeRecord`, so it is recordable, but opening it means leaving the table mid-shoe — which is the
    defect that killed the chart. **Any future chart with a click starts from that asymmetry, and from the axis
    labelling this one never had.**
12. **Six tutorial hands or twelve?** — **DEFERRED with the postponed #10.** Six is a feature; twelve is a campaign,
    and campaigns need writing.
13. **How does a friend's LINE get here? — ANSWERED 2026-11-13: the `ShoeRecord` itself, copied to the clipboard.
    No new format.** The user's answer: *"The friend can share me just the code so that i can play the shoe. they can
    also share the shoerecord save file which already includes the action sequence. We should enable a user to copy
    just 1 shoe history to their clipboard if they want to share it. they need a button to copy from on the daily
    summary screen, and a button on the list of replays in the replay mode."*
    **The distilled action stream this entry proposed is REJECTED, and the 1,700× gap it worried about is moot:**
    the record already carries everything, and `Replay::loadShoe()` builds its steps from the record's **own cards**
    (`RoundRecord::dealerCards`, `HandOutcome::cards`) — so a shared record is **directly replayable, with no seed
    and no code**. `to_json(ShoeRecord&)` / `from_json(ShoeRecord&)` already exist, so copy is `dump()` and import
    is `parse()`. **Size, measured:** a 54-round Daily shoe is **23,928 compact JSON bytes (~24 KB)** — fine for a
    clipboard and a file, awkward in a chat message. So the **code** stays the way to share a *shoe*, and the
    **record** is the way to share a *result*. **Three hard constraints, read off the tree, not invented:**
    - **The record's own `mode` is untrusted input.** `PlayerProfile::addShoeRecord()` **routes on `record.mode`**,
      so a paste claiming `mode = DailyChallenge` with a `dateKey` would land in `dailyShoes` and pollute the
      Daily's list and streak. **The import must stamp `mode = Imported` on arrival** — and `addShoeRecord()`
      already routes `Imported` to **nothing** (no history list, no stat), which is exactly the landing zone
      milestone 2a built.
    - **Never route a paste through the profile loader.** `from_json(HandOutcome&)` and `from_json(Card&)` use
      `j.at()` for **every** field, and `PlayerProfile::load()` catches the throw and **relocates the whole
      profile** to a dated `.corrupt.<ts>.json` and starts fresh. A truncated or hostile paste must be parsed in
      **its own guarded path that cannot reach that loader** — otherwise one bad paste costs the player their career.
    - **It is a guest** (rule 5): `persistsProgress()` false, ephemeral seat, never bookable as a Daily attempt,
      and the **byte-identical-profile test** ships with it — the same shape as an imported shoe code.
    **The two copy buttons** (the ask): the **Daily summary** — `dailySummaryRows()` is ONE table for draw, hover,
    click and `--print-layout`, so a 4th row is one entry and the harness resolves it **by name** — and the
    **Replay history list** (`ReplayView::drawHistoryList()` over `Replay`'s row machinery). Clipboard **contents**
    are not measurable under Xvfb (no `xclip`/`xsel`), so the copy path's on-screen artifact is its **log line**
    (the `check_daily_summary.py` C7 precedent) and the payload is locked headlessly.
14. **Where does the two-replay comparison land in the slate? — ANSWERED 2026-11-13: after #1 Decision Fork, as
    #4's milestone 4.** The user confirmed the reasoning. The comparison screen and the fork are the same machine:
    reconstruct a shoe, walk its steps, **align two lines and mark where they diverge** — the one piece that does
    **not** exist — then deep-link a divergence into the Replay at that round. #1 builds that machinery, so the
    comparison reuses it instead of paying for it twice. **The slate, re-sequenced the same day**: #3 → #1 → the
    determinism harness → #2 → #8 → #7, with the comparison as **#4 milestone 4, after #1**.
    **One half is not blocked at all:** the **copy-a-shoe-to-the-clipboard + import-it-as-a-guest** work (the two
    buttons above) needs **no divergence machinery** and can ship as **milestone 4a** whenever a round is spare.
    Only the side-by-side screen waits on #1.

---

*The slate is scheduled; the rest of this file is a menu. When an idea is picked up, give it its own section in
`NEXT_STEPS.md` with the same fix/test/done-when structure the defects use, re-verify the citations above against the
tree at that time, and mark the idea **Built** here in place — with what shipped, what was deliberately not built,
and what the feature made cheap next. A postponed idea keeps its design text; only its status changes.*
