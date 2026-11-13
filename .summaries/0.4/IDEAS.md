# IDEAS — Blackjack2 (feature backlog, **not committed**)

**Status: propositions only.** Nothing here is scheduled, estimated as commitment, or part of any defect plan. This is
a menu, and it is the **source of truth** for the feature ideas under consideration. Read `CONTEXT.md` for the state of
the code these would build on, and `NEXT_STEPS.md` for what is actually scheduled.

**Effort scale:** S ≈ under a day · M ≈ 1–2 days · L ≈ 3–5 days · XL ≈ a week or more.

**Citations.** Every `file:line` reference below was checked against source at HEAD `8a1ae19`, suite **416/416**. A
citation in these documents has a **half-life of one feature** — prefer naming the function over the line, and
re-verify before building on any of them. §Verified reference table is where that drift shows up.

**Built already.** Two entries are no longer proposals: **#6** ships as the dashboard's **Progress** tab, and the
**Daily Challenge** half of **#4** ships. Both are marked in place, with the work that remains stated as the idea.

---

## The one-paragraph version

Blackjack2 is unusually well positioned for a certain kind of feature: it already records **everything** (a shoe's
exact order in sixteen bytes, per-round count and edge, every strategy deviation) and it already has a **headless
engine**. Most of the ideas below are therefore not new engines — they are new *questions the player can ask* of data
the app is already writing down. The cheapest high-value ones (3, 4, 8) are mostly presentation plus one or two pure
functions. The expensive ones (2, 5) point the headless engine at a question, which is what it is already built for.

| # | Feature | Effort | New engine? | Depends on |
|---|---|---|---|---|
| 1 | Decision Fork — "what would have happened" | L | No — reuses the headless engine | nothing hard; the reconstruction it needs exists and is tested |
| 2 | The Simulation Lab (Monte Carlo) | L | Thin wrapper on `Game(true)` | extracting `BetPolicy` out of `BettingHandler` |
| 3 | Leak Report — EV-priced mistakes | M | No — one EV table | nothing |
| 4 | Shoe Codes + Daily Challenge | **S** remaining | No — needs no new engine | nothing. **The Daily ships**; the code and comparison halves remain |
| 5 | Bet Spread Designer | L | No — needs #2 | #2 |
| 6 | Bankroll Chart tab | — | — | **Built** as the Progress tab; its chart primitives are the shared win |
| 7 | Achievements → Challenges | M | No — generalises a table | nothing |
| 8 | Count-Only Drill Mode | **S** | No — a HUD filter | nothing |
| 9 | Ghost Rival | M | No — replays a recorded shoe | #4's codes, #2's policies, #6's primitives (built) |
| 10 | Onboarding Campaign | L | No — a scripted mode | nothing |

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
and a chart and the browser cannot drift apart. The caps (30 Daily / 20 tournament / 20 multiplayer shoes,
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

---

## 2. The Simulation Lab (Monte Carlo)

**Effort L · the strategic bet · Feature 11 aimed at a question instead of at auto-play**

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
  `Tab` is *also* the history-browser source switch inside `Replay`'s history list, so a new `Tab` binding must check
  both uses.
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
Feed #10's onboarding ("here's the one mistake most players make"). Feed #9's ghost: a ghost that plays perfect basic
strategy *is* a walking leak report. And with #2 available, leaks can be priced exactly rather than from a table — run
both lines 10,000 times and report the measured difference.

---

## 4. Shoe Codes + Daily Challenge

**Effort S remaining · cheapest thing here with the longest tail · the real foundation for Feature 10**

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
- **The comparison half has no server.** "Your result vs the original result" means a ghost (#9) racing the same
  shoe. The fixture exists — today's Daily is recorded in `dailyShoes` — but the cap is 30 shoes, so a fixture must be
  captured, not assumed to still be on disk a year later.

### Dependencies
None. The seed seam, the mode router, the ephemeral seat and the narrow commit are all in place.

### Open questions
- Is the comparison worth building without a leaderboard? A streak is its own hook, and the recorded Daily shoe makes
  a self-comparison possible; racing a ghost is the stronger version and needs #9.
- Should codes be shareable outside the app at all (a text string), or only via the app's own import? A text string is
  the whole point of the feature, and it is the first thing in this app that leaves the machine.

### Where it grows
The cheapest possible on-ramp to Feature 10 (Multiplayer): two players, same code, compare results, no networking. It
gives #9 its shared shoe and #1 its shareable puzzle.

---

## 5. Bet Spread Designer

**Effort L · the capstone of everything the project is about · requires #2**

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

## 6. Bankroll Chart tab — **built: the dashboard's Progress tab**

**Shipped, and the shared win it was meant to be.** The dashboard has a fourth tab, `Tab::Progress` (appended, so the
existing tabs keep their indices), drawing:

- **Top chart** — bankroll at shoe end across shoes, for the selected history, with the drawdown shaded below the
  **running peak**, the same base as `ComputedStats::maxDrawdown`, so the chart and the Overview number cannot
  disagree on screen.
- **Bottom chart** — the live per-round curve of the current shoe or session.
- Both charts are **labelled with the axis they show**, and the x-axes are named (shoes vs rounds), because an
  unlabelled pair reads as one continuous story.
- **Downsampling** to a fixed 240-point pixel budget using per-bucket maxima *and* minima, so spikes survive and a
  long career cannot slow the tab.
- **Pure geometry** in `include/ChartPrimitives.hpp` / `src/ChartPrimitives.cpp`: `frame`, `range`, `scaleY`,
  `polyline`, `runningPeaks`, `drawdownBands`, `bucketExtremes`. No window type, no `Game&`, so scaling,
  downsampling and layout bounds are headless-testable — including the flat-range case (a constant series draws level
  at the frame's centre rather than dividing by zero) and the disjointness of the two chart bands at 1600×900,
  1280×720 and 900×560.

**The two axes, and why they are separate controls.** **Source** (Career / Daily / Tournament — a recorded history,
`Up`/`Down`) and **Scope** (Shoe / Session — one open play window, `S`) are on independent keys, and the tab bar
never offers them as siblings: a recorded history and an open play window are incommensurable things. Each chart's
title strip names its own axis, and the hint line prints both keys — a control that is not printed is a control that
is never found. The source switch reuses `HistoryBrowser`'s source model, so the chart and the Replay browser cannot
disagree about what "Daily" means.

**What remains.** Hover a point → that round's cards; click a point → jump into that round's Replay; the
`edgeSeries` overlay on the live chart, so a player can see the moment the count turned and what they did about it.
All three need a chart hit-test layer, which is the idea that is left. Log-vs-linear y-axis is unexplored: drawdown
reads better on log, linear shows "you lost half your roll" honestly.

**The trap to keep documenting.** `bankrollAtShoeEnd` reads 0 for a shoe whose value was never recorded, and 0 means
*unknown*, not *broke*. Every shoe written by the current schema carries a real value, so this is not a live hazard —
it is a forward one for any future profile-import feature, which must be able to say "no value here" without drawing
a crash to zero.

**Where it grows.** Every later feature here draws a line — #2's convergence, #5's three-way race, #9's race strip —
and all of them inherit `ChartPrimitives` for free.

---

## 7. Achievements → Challenges framework

**Effort M · generalises a table that is already half-generalised**

### Pitch
Twelve fixed achievements become a data-driven challenge system with progress bars, hidden entries, and per-shoe
modifiers that change the rules of the shoe you're playing. "This shoe: surrender is off, and you may only split
aces."

### Why this app, why now
`AchievementManager` is already almost a framework: a static table built once in the constructor, a `HandEvent`
struct fed per hand (`isBlackjack`, `followedStrategy`, `busted`, `splitHand`, `wonAny`, `kellyFull`,
`positiveTrueCount`), an `onNewShoe()` hook, per-shoe accumulators, and `resetPerShoe()`. That *is* a challenge
evaluator — it just only answers yes/no, and only ever once.

Adding progress ("4 of 5 pairs split") needs one field. Adding a modifier needs rules the game already models in
`GameRules`. And a toast with a real lifetime is *required* the moment two challenges can complete together, so the
queue and the timer are one design, not two.

**The raw material already exists.** Per-mode `ModeStats` (`shoesPlayed`, `bestBankroll`, `mostHandsWon`,
`bestFinish`), `tournamentsCompleted`, and `handsWonInShoe(shoe)` as a record-derived per-shoe measure
(`GameRecord.hpp:260`) are all persisted and read. That is "win N hands in one shoe", "finish a tournament", "reach
stage N", "play N Daily shoes" — and `dailyStreak` is a working streak implementation to model the rest on.

### The experience
- The Achievements screen becomes **Challenges**, in three groups: Career (always on), Shoe (one active at a time),
  and Daily.
- Each row shows a progress bar and, where relevant, the reward. Locked-but-visible vs hidden (`???`), so some things
  stay a surprise.
- At shoe start a banner names the active Shoe challenge; at shoe end the summary says whether you made it and by how
  much you missed.
- Modifiers are **opt-in** and tagged on the shoe summary, so a player can always tell whether a recorded result was
  achieved under modified rules.

### Design detail
- **Challenge = predicate + progress + optional modifier.** Express the predicate over the existing `HandEvent` and a
  per-shoe accumulator, so nothing new is plumbed into the round path.
- **Derive progress where you can.** Store only the counter you genuinely can't recompute — same instinct as the
  profile's "record is the source of truth".
- **Modifiers reuse `GameRules`** rather than inventing parallel config: double only on 9–11, no surrender, dealer hits
  soft 17, forced flat betting, one hand only. All already expressible as existing fields.
- **Never re-order the existing 12.** Their ids are persisted through `Achievement::toInt/fromInt`; new ids append.
  Renumbering silently rewrites everyone's unlocks — a data bug with no visible symptom. This is the single most
  dangerous rule in this feature precisely because it has no symptom: a persisted field that disagrees with its
  consumers behaves as silently wrong data, discovered late.
- **A challenge must never be un-completable by accident.** If a modifier disables surrender, a challenge that requires
  surrender must not be selectable alongside it. Validate the pair, or generate challenges from the active rule set.
- **Evaluate at booking time, not by scanning later.** The per-mode history vectors are capped (30 / 20 / 20), so a
  challenge measured over history must be settled when the shoe is booked; the aggregates are incremental precisely so
  a peak survives eviction.

### Implementation sketch
- **New** `struct Challenge { int id; std::string name, description; ProgressKind kind; int target; bool hidden;
  std::optional<GameRules> modifier; }` and a `ChallengeDef` table replacing the hard-coded vector.
- **Changed** `AchievementManager` → evaluate a list of challenges against `HandEvent` + accumulators, returning
  `{newlyCompleted, progressUpdates}` instead of just newly-unlocked ids.
- **Changed** `AchievementFeeder` — it already owns the game→manager seam and the toast; it now feeds a queue.
- **Data** `unlockedAchievementIds` stays as-is; add a `challengeProgress` map for in-progress counters, under rule 6.

### Headless test surface
- A synthetic `HandEvent` stream drives a challenge from 0 → target and completes it exactly once.
- Progress survives a save/reload round-trip mid-challenge.
- A profile with only `unlockedAchievementIds` loads and shows all 12 in the right state.
- Modifier + challenge pairs are validated: no un-completable combination is constructible.

### Edge cases & gotchas
- **Toast queueing.** Two completions in one hand is the natural successor to a single-shot toast — design the queue
  and the timer together, in one change, or the timer gets fixed and the bug reappears as a different symptom.
- **Modifiers change the house edge**, so a modified shoe's result must not be comparable to a normal one in any chart
  or streak. Tag it in the record.
- **Shoe-scoped challenges and mid-shoe reshuffles** (`isContinuation`) — decide whether a continuation resets the
  per-shoe accumulators. `resetPerShoe()` is called from `onNewShoe()`; treat a continuation consistently with that,
  don't redefine it here.
- **Per-mode aggregates are the honest denominator.** "Best bankroll" over the Daily is not best bankroll over the
  career; the three vectors and the three `ModeStats` exist so the two can be reported separately. Say which one a
  challenge is measuring.

### Dependencies
None hard. The toast timer, the feeder seam, the per-mode aggregates and the schema policy are all in place.

### Open questions
- Do challenges pay out chips? Paying out means the economy matters, which drags in a currency decision. Recommend
  cosmetic-only for v1.
- How many Shoe challenges at once — one, or a choice of three? A choice is more fun and much more UI.

### Where it grows
Daily challenges, modifier presets as a "gauntlet" mode, and the natural home for a tutorial's objectives under #10.

---

## 8. Count-Only Drill Mode

**Effort S · the smallest real feature here · a HUD filter, not a mode rewrite**

### Pitch
Hide the bankroll, hide the totals, hide the strategy hint. Show only the running count and the true count. Bet the
count and get graded on how closely your wager tracked the edge. It is the one skill a blackjack student actually has
to build, and nothing in the app isolates it today.

### Why this app, why now
`HUDState` already carries every displayed number as a separate field — `bankroll`, `currentBet`, `runningCount`,
`trueCount`, `edgePercent`, `basicStrategyHint`, `cardsRemaining`, `countingStyleName`. A drill mode is therefore a
*mask* over `HUDState`, not a new render path: build the state with a `visibleFields` bitmask and let the existing
renderer draw what it's told. That's a day, not a week.

### The experience
1. Main menu → **Drill** → choose Running count / True count / Bet-to-edge.
2. Cards deal dimmed; the count box is the only bright thing on screen.
3. You bet. On confirm, the screen shows the ideal bet for that count beside yours, with a signed error.
4. End of shoe: a scatter of your bets against true count and your correlation. One number that says *how well you
   bet the count*, independent of whether you won.

### Design detail
- **Three drills, one mechanism.** Running count (does the count match the cards?), true count (penetration
  awareness), bet-to-edge (sizing discipline). Same mask, different reveals.
- **Score on correlation, not profit.** Profit over 20 hands is noise; how tightly your bets track the edge is
  measurable in 20 hands and is the actual skill.
- **Reveal on demand** (hold a key) so it teaches rather than tests — and count the peeks, because "peeked 14 times"
  is honest feedback.
- **Drills never touch career stats.** Run the drill seat with `setPersistsProgress(false)` — the same predicate
  forks, sims, imported shoes and the tutorial use — and carry the byte-identical test.

### Implementation sketch
- **New** `struct HudMask { uint32_t visible; }`, applied where `HUDState` is populated rather than inside the
  renderer — keep the renderer dumb and the decision testable.
- **New** `DrillScorer` — takes `(trueCount, wager)` pairs, returns mean absolute error and correlation. Pure.
- **Changed** `AppMode` gains `Drill`; `SessionLifecycle` gains `startDrillSession()` beside the existing entry points.
- **Data** a `drillBest` per drill type, under rule 6.

### Headless test surface
- With a given mask, `HUDState` has exactly the expected fields populated and the rest at defaults.
- `DrillScorer` on a synthetic series returns hand-computed error and correlation, including the all-bets-identical
  case (correlation is undefined — decide what you return, and test it).
- A drill leaves the profile unchanged.

### Edge cases & gotchas
- **Faces hidden but totals visible defeats the drill** — and vice versa. Author the mask as coherent *groups*, not
  per-field, or someone toggles one field and produces a drill that teaches nothing.
- **The count must stay correct while other things are hidden.** Don't let "hide" become "don't compute".
- **Reko and Hi-Lo scales differ** (see #5). Label which count is on screen or the drill teaches a number that won't
  match the player's normal game.

### Dependencies
None.

### Open questions
A dedicated mode, or a toggle inside a normal game? A toggle is cheaper and likelier to be used; a mode is more
focused. Ship the toggle, promote it later if it earns it.

### Where it grows
Feed it from #3's leaks and the Daily ("today's drill"), and reuse its scoring in #10 to show a newcomer their count
is right before letting them bet on it.

---

## 9. Ghost Rival

**Effort M · makes the NPC seats mean something · needs a shared shoe**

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
2. A second, dimmed seat plays the same shoe from the ghost's recorded actions.
3. A thin two-line race strip above the table; the ghost's card flips face-up only after you've acted, so it never
   contaminates your decision.
4. End of shoe: your line vs the ghost's with divergence points marked. Clicking one opens that round in Replay —
   which is #1, for free.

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
  plus `recordGhost(const ShoeRecord&, BetPolicy&, PlayPolicy&)` — headless, reusing #2's policies.
- **Changed** `GameRenderer` — a race strip and a dimmed ghost seat, reusing the `playerBankrolls` layout math, laid
  out in world units.
- **Changed** `Replay` — divergence markers, which are just the set difference of two action streams.
- **Data** a `ghosts` array on `ShoeRecord` under rule 6, capped (same reasoning as #1's fork budget).

### Headless test surface
- A ghost replayed against its own shoe reproduces its recorded `finalNet` exactly.
- Divergence detection returns exactly the rounds where actions differ, on a hand-built pair of streams.
- A ghost changes no live state — profile and shoe record byte-identical with and without.

### Edge cases & gotchas
- **Divergent card counts.** If the ghost took a different action it consumed different cards, so from that point the
  shoe state genuinely differs. Re-executing its later actions inside *your* game will eventually ask for an illegal
  move. The clean answer: a ghost is computed on its own headless run and drawn as a parallel line — never re-executed
  inside the live game.
- **Illegal stored actions** (hand-edited profile, or a ghost from another rule set) must be skipped with a log, not
  crash the race.
- **Rule-set mismatch makes the comparison unfair.** Store the rules alongside the ghost and refuse to race across
  different rule sets.
- **A shared ghost inherits the portability question.** A ghost shipped as a code is only as portable as the seed
  (rule 3), which is exactly why the shuffle is program-defined.

### Dependencies
#4's codes (the shared shoe), #2's policy abstraction (to generate bot ghosts). #6's chart primitives are built and
ready for the race strip.

### Open questions
Is it a *race* (competitive) or a *comparison* (study)? Identical mechanics; the copy decides which it is, and the
study framing is more honest about what's being measured.

### Where it grows
Friend ghosts via #4's codes are the first genuinely social thing in the app and need no networking. A "house ghost"
playing the dealer's side would make #2's variance lessons visceral.

---

## 10. Onboarding Campaign

**Effort L · the only feature here that is about retention rather than capability**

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

| Order | Item | Size | Why here |
|---|---|---|---|
| 1 | **#4 Shoe Codes** | **S** | Encode / decode + checksum, and nothing else. A Daily needs no code — the date *is* the seed. Cheapest thing with the longest tail, and it is #9's shared shoe |
| 2 | **#3 Leak Report** | M | Self-contained, no prerequisite, and it makes tracking the app already does legible. Best value-to-effort on the list |
| 3 | **#1 Decision Fork** | L | The reconstruction it depends on is built and tested; what is left is the wiring, the cut-card replay, and the UI |
| 4 | **The determinism harness** (idea 4 in *Ideas the seed makes possible*) | S | Infrastructure, not a feature: it retires the shuffle-related flake class for the whole suite, and it is cheap while the seam is fresh |
| 5 | **#2 Simulation Lab** | L | Needs the `BetPolicy` extraction, which is also what #5 and #9's bot ghosts want. The counterfactual screen lives here |
| 6 | **#8 → #7 → #5 → #9 → #10** | | **#8** is the cheapest remaining S and the best live test of the non-persisting predicate. **#7** has new raw material in the per-mode aggregates. **#5** and **#9** both stand on #2. **#10** is the largest single piece of writing in the app and benefits from everything above existing |

## If you only build three

**#4 → #3 → #1.** A shoe code is a day and opens the social door. #3 makes the deviation tracking you already have
finally mean something. #1 is the feature nobody else in this genre has, and the app is already storing every byte it
needs.

## The pattern worth noticing

Five of these ten (#1, #2, #4, #8, #10) need the same thing: **a game that runs without writing to the profile.**
That is `Game::persistsProgress()` — one predicate consulted by the save path, the history path and the achievement
path, with a byte-identical-profile test per feature. Build one of those five without it and you write that
conditional by hand, and the next feature writes it again, and one of them is wrong.

Three shared seams carry the rest of the list, and two of them already exist: **chart primitives**
(`ChartPrimitives`, built, reused by #2/#5/#9) and **the extract-the-helper-then-test-it pattern** (rule 7, needed by
#3, #5, #7, #10). The third is **the mode rule** (rule 4): every surface that reads shoe history reuses
`HistoryBrowser`'s source model, so the browser, the chart and any future report agree about what they are showing.
All three are cheap. All three get cheaper the earlier they exist, and all three are the difference between these
features being testable and them becoming the next defect list.

## Verified reference table

Checked against source at HEAD `8a1ae19`, suite **416/416**. Naming the function beats naming the line; re-verify
before building on any of these.

| Thing | Where it lives |
|---|---|
| Shoe identity | `ShoeRecord`: `shuffleSeed` / `shoeDecks` / `shoeCardCount` (`GameRecord.hpp:202-217`), `mode` (`:197`), `isContinuation` (`:191`), `completed` (`:199`), `bankrollAtShoeEnd` (`:200`) |
| Shoe-mode router | `enum class ShoeMode` (`GameRecord.hpp:179`); `PlayerProfile::addShoeRecord()` (`src/PlayerProfile.cpp:95`) dispatches to `addCareerShoe` (`:116`) or `addModeShoe` (`:140`) |
| Per-mode history + aggregates | `PlayerProfile.hpp:74-80` (`dailyShoes` / `tournamentShoes` / `multiplayerShoes`, `dailyStats` / `tournamentStats`, `tournamentsCompleted`); `ModeStats` (`GameRecord.hpp:250-256`); `handsWonInShoe` (`GameRecord.hpp:260`); caps 30 / 20 / 20 (`Constants.hpp:149`, `:156`, `:163`), career cap `MAX_LONG_HISTORY_SHOES = 100` (`:214`) |
| Source-switch model | `include/HistoryBrowser.hpp` — `enum class Source`, empty-skipping, labelled. Consumed by `Replay` and by the Progress tab |
| Seed seam | `Deck::shuffleWithSeed` (`src/Deck.cpp:67`), shared shoe builder (`:72-86`), program-defined `shuffleShoe` (`:30`), `lastShuffleSeed` stamped at `:83`, accessor `Deck::shuffleSeed()` (`include/Deck.hpp:36`) |
| Continuation reshuffle | `Deck::reshuffleWithRemaining` (`src/Deck.cpp:101`) reseeds from `std::random_device` at `:139` — a continuation shoe's order is **not** described by the recorded seed |
| Cut card consumes two cards | `Deck::draw()` (`src/Deck.cpp:174-182`), with the empty-shoe guards at `:168` and `:177` |
| Shoe-creation sites (each stamps seed + deck count + card count + mode) | `Game.cpp:483-484` (ordinary), `Game.cpp:1639-1640` (continuation), `SessionLifecycle.cpp:67-68` (tournament), `:245-246` (new game), `:382-383` (Daily) |
| Autosave cadence | `Constants::AUTO_SAVE_EVERY_HANDS = 5` (`Constants.hpp:217`), enforced in `HandEvaluator.cpp` around `:300-308` |
| Non-persisting predicate | `Game::persistsProgress()` / `setPersistsProgress()` (`include/Game.hpp:297-298`, field `:538`); consulted at `Game.cpp:272`, `:283`, `:460`, `:501` and `HandEvaluator.cpp:300`; locked by `tests/test_persists_progress.cpp` |
| Narrow commits | `commitDailyResult()` and `commitTournamentShoe()` in `src/SessionLifecycle.cpp` |
| Daily | `include/DailyChallenge.hpp` / `src/DailyChallenge.cpp` — FNV-1a date seed, `makeDateKey`, fixed rule set, streak, one-attempt gate |
| Deviations | `PlayerStats::recentDeviations` = last 10 (`GameRecord.hpp:56`); cap enforced at `Game.cpp:1193-1195`; **cleared** at a shoe boundary, `HandEvaluator.cpp:194` |
| Chart series | `HUD.hpp:175-176` (`m_bankrollSeries`, `m_edgeSeries`); scoped accessors `activeBankrollSeries()` / `activeEdgeSeries()` at `:96-97` |
| Chart geometry | `include/ChartPrimitives.hpp` — `frame`, `range`, `scaleY`, `polyline`, `runningPeaks`, `drawdownBands`, `bucketExtremes` |
| Dashboard tabs | `StatsDashboard::Tab` = Overview / Hands / Profits / Progress (`StatsDashboard.hpp:28-34`), appended not inserted. `Tab` is *also* the history-browser source switch inside `Replay` — a new `Tab` binding must check both |
| Coordinate basis | `StatsDashboard::worldDrawSize()` (`src/StatsDashboard.cpp`) uses the view size, not window pixels; `GameRenderer::worldSizeOf()` is the same rule for the renderer. Window pixels and world units coincide only at 1600×900 |
| Bet math | `BasicStrategy::calculateKellyBet` (`BasicStrategy.hpp:22`), `calculateRekoBet` (`:39`), `estimateEdgePercent` (`:53`) |
| Trainer | `StrategyTrainer::startSession(deckCount, secondsPerSession)` (`StrategyTrainer.hpp:51`), plus a deterministic variant for tests |
| Player name | `Constants::DEFAULT_PLAYER_NAME` (`Constants.hpp:136`) at the construction sites; the loading constructor adopts the persisted name; `Player::savePath()` is the single `$HOME` resolver |
| Save schema | `include/Serialization.hpp` — one copy, no `src/` twin; shoe-record fields in its shoe block, per-mode keys in the profile block |
| On-screen verification | `tools/visual_check/` — root-window screenshots under Xvfb, driven by python-xlib. **Run one script at a time**: each captures the whole display |

## Open decisions

These need an answer before the relevant feature starts; none of them blocks reading this document.

1. **Which feature is the flagship?** The list's own answer is #1, and it is better positioned than when it was
   written because the hardest part of it is already built and tested. The cheap openers are #4 (a day) and #3 (no
   prerequisite, best value-to-effort).
2. **Do shoe codes leave the app?** A string a friend types is the whole point of the feature, and it is the first
   thing in this app that leaves the machine — which makes the seed's portability a support promise, not an
   implementation detail.
3. **Does the Daily get a comparison half?** It needs #9's ghost, and the fixture (today's recorded Daily shoe)
   exists. Without it the Daily is a shoe, a gate, a streak and practice — which may be enough for a solo app.
4. **Is the Simulation Lab a mode or a dashboard panel?** A mode matches the project's rule; a panel is cheaper.
5. **Is a ghost a race or a study?** Identical mechanics; the copy decides, and the study framing is more honest about
   what is being measured.
6. **Do challenges pay out?** Cosmetic-only for v1 keeps the economy out of scope.
7. **Six tutorial hands or twelve?** Six is a feature; twelve is a campaign, and campaigns need writing.

---

*Proposals only — nothing here is scheduled. If one of these gets picked up, give it its own section in
`NEXT_STEPS.md` with the same fix/test/done-when structure the defects use, and re-verify the citations above against
the tree at that time.*
