# NEXT STEPS 0.5 -- ARCHIVED SECTIONS (moved out of NEXT_STEPS.md 2026-11-22)

> The live file is `.summaries/0.5/NEXT_STEPS.md`. This file holds the sections of
> 0.5's plan whose work is DONE, verbatim, so nothing is lost. It is NOT a round's
> read: the record of a landed item is its manifest's POSTCHECK replayed green
> (`python3 hetero_replay.py --part-b --verify-rows --expect landed`) plus the
> appended `PHASE_LEDGER.md` line. Read this only to recover a decision's reasoning.
> Sections moved: A1 — Repoint the orchestrator at `.summaries/0.5/` ✅ **RESOLVED**, A3 — The U14 coordinate defect is still live in `Replay.cpp` / `ReplayView.cpp` ✅ **RESOLVED**, A5 — Two test seams 0.4 named as "worth adding" and never built ✅ **SHIPPED**, A8 — `IDEAS.md`'s Verified reference table is stale ✅ **RESOLVED**, # PART B — The 0.5 slate (features), B1 — `IDEAS.md` #3: Leak Report — pricing your mistakes in dollars (M) — **DONE (B1b, 2026-11-19)**, B2 — `IDEAS.md` #1: Decision Fork — "what would have happened" (L), B3 — The determinism harness (S) — infrastructure, not a feature, B5 — `IDEAS.md` #8: Practice Tool — counting *or* basic strategy (S), B6 — `IDEAS.md` #7: Achievements *and* Challenges (M) — ~~struck, B6a (module) + B6b (queue/screen/phrase) shipped 2026-11-21~~, # Document audit log

## A1 — Repoint the orchestrator at `.summaries/0.5/` ✅ **RESOLVED**

**Shipped (A1a, `07cf679`):** `hetero_lib.handoff_dir()` is now the single source of truth for the handoff
dir, defaulting to `.summaries/0.5` and overridable by `HETERO_HANDOFF_DIR` and by `hetero_orch.py`'s
`--handoff-dir DIR` (resolved once in `main()` before the first `M.baseline()`, so a round cannot straddle
two dirs). Every handoff path is built through `hetero_lib.handoff_path()`. `hetero_metrics.ALWAYS_ALLOWED`
is **derived** from the resolved dir via `_always_allowed()` over `HANDOFF_ARTIFACTS`, and
`is_handoff_medium()` exempts the artifact names under any `.summaries/<dir>/`. `hetero_healthcheck.py`
grew a handoff probe (`_probe_handoff()`) that builds all four names and AST-scans the harness for a
surviving hard-coded handoff string; `hetero_selftest.py` covers the new controls and prints
`ALL CONTROLS PASS`. `python3 hetero_orch.py --help` shows `--handoff-dir DIR`.

**Shipped (A1b, this commit):** the four harness docs — `hetero_README.md`,
`.summaries/0.5/ORCHESTRATION.md`, `.summaries/0.5/handoff_prompt.md`, `.summaries/0.5/NEXT_STEPS.md` —
now describe `.summaries/0.5/` as the live handoff medium and 0.4 as the archive, and list the flag.

**Deliberately NOT built:** no `.clineignore` change (A10's answer below: 0.4 stays visible to the
planner); the forbidden-read severities stay **basename-keyed**, not path-keyed, so they keep working
across folders; and there is **no C++ test** for any of this — the gate is structurally blind to a docs
round (the suite never moves), so the enforcement for a docs round is `scope_complete`, 6/6 delivered.

---

## A3 — The U14 coordinate defect is still live in `Replay.cpp` / `ReplayView.cpp` ✅ **RESOLVED**

**Recorded in 0.4, never fixed.** U14 (the stats dashboard laid out against `window.getSize()` while
drawing into the fixed 1600×900 `gameView`, so at 900×560 the whole panel drew at 56% scale into the
window's top-left) was fixed in `StatsDashboard.cpp`. The 0.4 ledger records, in the same entry:
**"`Replay.cpp` / `ReplayView.cpp` are recorded as carrying the same defect with no harness coverage."**

**Verified at `9a29148`** — **nine** live window-pixel reads in the two files (`src/Replay.cpp` 2,
`src/ReplayView.cpp` 7), e.g. `src/Replay.cpp:769`, `:1033`, `src/ReplayView.cpp:108`, `:134`, `:164`,
`:255`, `:449`, `:525`, `:618`. The renderer's rule is
`GameRenderer::worldSizeOf(game)` (`src/GameRenderer.cpp:37`) and `StatsDashboard::worldDrawSize()`; window
pixels and world units coincide **only at 1600×900**, which is the only size any harness runs at by default.

**Why it matters to 0.5 specifically:** **#1 Decision Fork and #4b both live in Replay.** B2 and A2 will
add rows and panes to a screen laid out in the wrong coordinate space, and then verify them at 1600×900 —
where the defect is invisible by construction.

**Fix.** Convert the Replay layout reads to world units through the same helper, and derive every position
from the view size.

**Test.** Extend `tools/visual_check/` with a Replay check that runs at **1600×900, 1280×800 and 900×560**,
resolves every row **by name** from `Blackjack2 --print-layout[=WxH]`, crops in **world** units through
`resizeView`'s letterbox, and asserts the window is alive (baseline ink) before trusting any 0 diff. Prove
it non-vacuous by breaking the code and watching it go red.

**Done when.** The Replay screens survive all three sizes with a harness that fails at 900×560 if the
conversion is reverted.
**Shipped (2026-11-18, round A3).** All nine window-pixel reads are gone — `grep -c "window[.]getSize()"`
is **0** in both files. The route is the one the rest of the renderer already follows: a file-local
`worldDrawSize(window)` in each TU reads `window.getView().getSize()` and falls back to
`Constants::WINDOW_WIDTH/HEIGHT` — deliberately **not** `StatsDashboard`'s fallback, which reads the OS
window and would reintroduce the basis this file had. Every position now comes from the new
`ReplayLayout::Geometry` / `geometryFor(worldW, worldH)` (SFML-free, `Game&`-free, so a test TU reaches
it): `tableW/tableH`, `tableCenterX/dealerY/playerY`, `sliderLeft/sliderTop/sliderW/sliderH`,
`controlsTop/barW/legendRightX`, `panelX/panelH`, `summaryTop`, `scrollTrackH/visibleRows`. The cursor is
**converted, never compared raw**: `Replay::processEvents` maps the `MouseMoved` position, the slider
`MouseButtonPressed` hit-test and the slider drag fraction through `window.mapPixelToCoords` before any
comparison, and `replayCursorPos` / `sliderBounds` are documented as world geometry.

**Headless test.** `ReplayLayout: the Replay geometry is the same world layout at 1600x900, 1280x800 and
900x560` (`[Replay][ReplayLayout][U14]`) in `tests/test_replay_layout.cpp` — field-for-field identical
geometry at the three sizes, `visibleRows == 19` at every size and specifically **not** the 11 the window
read produced, and a non-positive size falling back to the 1600×900 default. It went red first (the TU
would not compile: `ReplayLayout::Geometry` / `geometryFor` did not exist), green after. Suite 461 → **462**.

**Harness.** `tools/visual_check/check_replay_sizes.py`, 31 checks, green at all three sizes — see its
row in `tools/visual_check/README.md` for the measured numbers. The one thing the previous round got
wrong is what this round fixed: its navigation (main `DailyChallenge` → `dailysummary History` →
`dailyhistory slot1`) never reached the Replay **PLAYING** screen, so every `rs_*_playing.png` read the
bare backdrop (0.078/0.078/0.118) at 1600×900 and 1280×800 and the **Daily** list at 900×560, and R1–R4
/ R7–R9 measured empty space. The path that works is size-independent and derived from layout constants:
the main menu's `ReviewHistory` row by name, then the Replay list's own **row 0** at world (650, 140)
from `ReplayLayout`'s four constants mapped through the letterbox. R8 was also provably weak — an ink
probe on a band whose bare table green already reads luma ~0.14–0.16, above `INK` 0.095 — and is now a
**gold-pixel count** (328/214/115 with the fix, **0** with it reverted).

**Non-vacuity, measured.** `git stash push -- src/Replay.cpp src/ReplayView.cpp` (header, test and script
kept so the build compiles) → **17/31**, with R1/R2/R3/R4/R5/R7/R8 red at **both 1280×800 and 900×560**
and every PLAYING band reading the bare backdrop. The 1600×900 column stays green there — the defect is
invisible at that size by construction, which is why the old single-size harness could never see it.

**Deliberately NOT built here:** no Decision Fork (B2), no two-replay comparison (A2), no Leak Report,
no A5 overlap seam, and **no `--print-layout` entry for Replay rows** — the list's geometry comes from
`ReplayLayout`'s constants, which is layout-constant derivation rather than a new dump section.

**What this makes cheap for the slate:** B2 (#1 Decision Fork) and A2 now draw into a Replay that is
world-sized at every window, so their panes/rows inherit a coordinate space that survives a resize; the
`ReplayLayout::Geometry` fields (`summaryTop`, `panelX/panelH`, `controlsTop/barW`) are the slots they
should read rather than new literals. Part A order continues **A5 → A4 → A9 → the Part B slate → A2**.

---

## A5 — Two test seams 0.4 named as "worth adding" and never built ✅ **SHIPPED**

Both seams landed, and each one caught a live defect.

**Seam 1 — per-screen layout overlap.** A `TEST_CASE("Layout overlap <screen>")` per screen, each asserting
at **1600×900 AND 900×560** that no two rects the renderer is allowed to *draw* overlap, using the shared
`PresentationLayout::rectsOverlap` / `rectInside` / `rowRect` predicates:
`Menu`, `Daily` and `Progress` in `tests/test_presentation_layout.cpp`; `Replay` there too; `Game` in
`tests/test_hud_layout.cpp`. Suite went 462 → **508**.

**What the seam caught (real, fixed here):** `ReplayLayout::geometryFor` set `panelH = worldH − 60`, and
`ReplayView::drawAnalysisOverlay` draws the analysis panel from y = 10 — so the panel's band ran to world
y 850, painting empty panel background **across the round-slider track (y 750) and the control bar (y 840)**.
Fixed in the header: `geometryFor` now carries `panelTop` (the 10 the renderer hard-codes today) and
`panelH = worldH − 220`, so the band stops at world y 690. `ReplayView` reads `g.panelH`, so the drawn
rect follows the header — no renderer edit. B2/A2 must read `panelTop`/`panelH`, not new literals.

**Seam 2 — the state-field sweep, as a test.** `tests/test_state_resets.cpp`, one named
`TEST_CASE("State field reset <field>")` per `HUDState` field — **all 41**, driven through
`Game(true)` + `test_support::IsolatedHome` + `startNewGame()` + `updateHUDStateForTest()` /
`advanceTurnState()`. Each case names its writer and its reset path **by function**, and classifies the
field: *per-frame synced* (poison, re-sync, must return to the live-derived value), *self-expiring timer*
(arm, tick past lifetime, reaches 0), *cleared with its partner*, or **dead — no writer anywhere**
(`kellyFraction`, `riskSliderDragging`, `decksRemaining`: placeholders, not proofs — the first round that
writes one owes a real reset path).

**What the seam caught (real, fixed here):** `HUDState::graphView` is written only by
`Game::cycleGraphView()` and cleared by **nothing** — `Game::resetShoeAnalytics()` deliberately leaves it
(the view persists across shoes inside one play window), and `SessionLifecycle::beginExclusiveSession()`
did not name it. A second session inherited the first one's session-wide charts. Fixed by adding the clear
to `beginExclusiveSession()` — the single B25 clear site — together with `HUD::setAllGraphScope(false)`,
because the HUD mirrors the same preference per pane and resetting one without the other is half a fix.

**Deliberately NOT built here:** no B1 (Leak Report) surface, no `StatsLayout` header extraction (the
Progress case mirrors `src/StatsDashboard.cpp`'s chart fractions as literals — that duplication is the
seam's contract, and extracting the header is the cheap rule-7 follow-up), no per-test HOME guard
(the process-scope guard already covers it), no new enum value.

**Done when** — met: a `Layout overlap <screen>` case exists for Menu / Game / Replay / Daily / Progress,
and the state-field sweep runs as a test with a named case per field. Both seams were **shown red** with
the thing they check broken (the old `panelH`; the two `beginExclusiveSession` lines removed; a Daily
row pitch moved to `0.02f`), and the red output is in `RESULT.md`.

**Carried forward:** B1 (#3 Leak Report) is unblocked and writes its screen against
`"Layout overlap <screen>"` and, if it adds a `HUDState` field, against `"State field reset <field>"`.
Hover bands overlap **by design** (`hitTestRowBand` picks the nearest centre) — any future overlap seam
must keep the drawn-rect / hover-band distinction or it will report false positives on the menu.

---

## A8 — `IDEAS.md`'s Verified reference table is stale ✅ **RESOLVED**

**Shipped (A8a, audit at `7fd9e4b`, driven by hand; A8b, applied at `19a32c5`, suite 461):** A8a audited
all **28 rows** of the Verified reference table by grepping each cited symbol and reading the hit —
**17 TRUE / 9 DRIFTED / 2 FALSE** — and wrote paste-ready replacement text into `.summaries/0.5/EVIDENCE.md`
§A8a. A8b applied all **11** non-TRUE rows verbatim (rows 1, 2, 3, 7, 8, 9, 10, 13, 20 DRIFTED; rows 15, 16
FALSE), rewrote the TRUE rows that still carried bare line numbers (5, 6, 14, 18, 19) to name functions, and
repointed the table's and the file's own status headers. The two flatly-false claims were `ChartPrimitives::runningPeaks`
(the real symbol is **`runningPeak`, singular** — `runningPeaks` exists nowhere in the tree) and "`Tab` is *also*
the history-browser source switch inside `Replay`" (the source switch is **`enum class Source` in `include/HistoryBrowser.hpp`**;
inside `Replay`, `Tab` is a **keyboard key**, `sf::Keyboard::Key::Tab`, labelled `"Tab: switch history"` in `src/ReplayView.cpp`).
That false `Tab` claim existed in **six** places — the IDEAS.md table, idea #2's prose, `context_concise.md` §3 and §16,
the A9 table row and the B1 paragraph — all six corrected this round.

**Census, measured:** whole-file `file.cpp:NNN`/`file.hpp:NNN` citations in `IDEAS.md` **35 → 9**; line numbers
inside the table region **51 → 0**. The table now names no bare line anywhere.

**Deliberately not built:** no source re-audit (A8b applies A8a's verdicts, it does not re-derive them), no idea
re-scoped, no A9 decision answered while the table was open, no code touched.

**Standing rule, unchanged.** A `file:line` citation in these docs has a half-life of one feature — **name the
function, not the line**. Test **IDs** shift when tests are inserted: treat numeric IDs as provenance, not addresses,
locate a test by its **name**, and get current numbers from `ctest -N`.

---

# PART B — The 0.5 slate (features)

**The rule that makes this survivable: one feature per round.** #1, #2 and #3 are each large enough to be a
whole round on their own. Two features in one pass is not "efficient" — it is an untestable merge, and it is
literally how 0.4 got its defect list. Each item below gets its own commits, its own verification, and its
own on-screen check if it draws anything.

**The order is a sequence, not a menu.** It was set 2026-11-13 and re-sequenced the same day when #6 was
shelved. `IDEAS.md` is the **source of truth for each design** (pitch → experience → design detail →
implementation sketch → **headless test surface** → edge cases → dependencies → open questions). Read the
idea end to end before writing code; this section is the sequencing and the gate, not a summary of the design.

| # | Item | Size | Section | Depends on |
|---|---|---|---|---|
| — | The A-series harness + seam work | S | Part A | nothing — **A8 closed, A3 first** |
| **3** | **Leak Report** — pricing your mistakes in dollars | M | **B1** | nothing. **First up**: self-contained, best value-to-effort on the list |
| **1** | **Decision Fork** — "what would have happened" | L | **B2** | nothing hard; the reconstruction it needs is built and tested. Largest of the approved three, so it goes second, once the cheap seams exist |
| — | **The determinism harness** (`IDEAS.md`, *Ideas the seed makes possible* #4) | S | **B3** | Infrastructure, not a feature. Retires the shuffle-flake class suite-wide |
| **2** | **Simulation Lab** (Monte Carlo) | L | **B4** | the `BetPolicy` extraction out of `BettingHandler`, which is its own first commit |
| **8** | **Practice Tool** — counting *or* basic strategy | S | **B5** | nothing. A rename + a chooser + a mask over `HUDState` |
| **7** | **Achievements *and* Challenges** | M | **B6** | the per-mode aggregates (built), the toast queue, and a settled answer on what a challenge is |
| **4b** | The two-replay comparison screen | M | **A2** | **B2** — it reuses the fork's divergence machinery |
| — | #5 Bet Spread Designer · #9 Ghost Rival · #10 Onboarding Campaign | L/M/L | — | **Postponed 2026-11-13.** Design intact, not scheduled, and **nothing may be built "for" them** |

**If only three get built:** #4 (done) → **#3** → **#1**. All three leave a seam the rest of the list uses.

**Three things every item in this slate inherits, non-negotiably** (full statements in `context_concise.md`
§5 and `IDEAS.md` "The rules every idea inherits"):

- **Rule 5 — `Game::persistsProgress()`.** #1, #2, #4b and #8 all run on the live `Game`. Each one ships the
  same test: **a full run leaves the saved profile byte-identical.** `setPersistable(false)` (a blanket
  write-off for a seat that builds its own table) and the narrow commits (`commitDailyResult` /
  `commitTournamentShoe`) are siblings, not substitutes.
- **Rule 4 — say which mode you read.** Career `longHistory` is Regular-only; Daily / tournament /
  multiplayer shoes live in their own capped vectors (30 / 20 / 20). Reuse `include/HistoryBrowser.hpp`;
  never invent a second source model. Because the caps evict, a measure "over history" is a measure over a
  **window** — evaluate at booking time and keep aggregates incremental.
- **Rule 7 — extract the helper, then test it.** Any new string, table, chart or geometry goes into a pure
  function with no window and no `Game&`. Every feature that skipped this is on 0.4's defect list.
  `ChartPrimitives.hpp` and `HistoryBrowser.hpp` are the pattern.

---

## B1 — `IDEAS.md` #3: Leak Report — pricing your mistakes in dollars (M) — **DONE (B1b, 2026-11-19)**

**What shipped.** `Tab::Leaks` **appended** to `StatsDashboard::Tab` (a fifth tab inside the existing
Statistics screen, reached from the main menu's `Statistics` row and cycled by Left/Right — no new
`AppMode`, no new `MenuOption`, no new key binding), plus `StatsDashboard::setLeakData()` /
`setLeakShoes()` / `leakRows()` / `formatLeakRows()` / `leakTotal()` / `leakHonestyLabel()` /
`leakModeLabel()` / `drawLeaksTab()` and the pure from-shoes reader
`statsdashboard::leakDeviationsFromShoes()` in `src/StatsDashboard.cpp`, fed once at entry from
`SessionLifecycle::startStatsSession()`. `tests/test_leak_report.cpp` (#516–#521, 6 cases) went **red
first** — the compiler named the missing members — and is green; the suite moved 515 → **521**, clean
at `-j4` and `-j8`. The A9 answer: this is `StatsDashboard::Tab`, the dashboard's own enum cycled by
Left/Right in `InputHandler::processStatsDashboardEvents` — **not** `enum class Source` in
`HistoryBrowser.hpp` (the Tab-key switch in `Replay.cpp`, reused by the Progress tab as `progressSource_`).

**What was deliberately NOT built.** The **Drill these** button — the seam that feeds #8's Practice Tool,
which is B5, later in the slate (the string is absent from `src`/`include`/`tools`, and the postcheck
asserts it); the **shoe-end summary screen** (the idea's "Leaks section on the summary") — this round's
surface is the dashboard tab; and the **continuation-shoe reconstruction** (`reshuffleWithRemainingWithSeed`)
— continuation shoes are refused by the reader, not reconstructed. Nothing new is persisted; `DeviationRecord`
stays exactly 9 fields.

**What this makes cheap next.** B2 (#1 Decision Fork) prices a *branch* with the same `actionEV()` call this
made a *deviation* cost — the table, the per-unit-to-dollar scaling and the "say which mode" label already
exist, so a fork's "here is what you gave up" line is a formatting task, not a new model; the from-shoes
walk is the same one #1's fork and #9's ghost need. Also corrected here: the idea doc's "soft 18 vs 2" is
**not** EV-equivalent (0.058837/unit = $0.59 at the $10 minimum); the genuine near-zero pair is 16 vs 10,
stand vs hit, 0.000604/unit.

**The pitch.** The app already knows every place you deviated from basic strategy. It does not know what
that *cost* you. Price each one against an action-EV table and hand back a ranked list: "you lost an
expected **$12.40** this shoe, and **$8.10** of it was standing on 16 vs a 10."

**The pitch.** The app already knows every place you deviated from basic strategy. It does not know what
that *cost* you. Price each one against an action-EV table and hand back a ranked list: "you lost an
expected **$12.40** this shoe, and **$8.10** of it was standing on 16 vs a 10."

**Why now.** `DeviationRecord` already carries `playerValue`, `dealerUpValue`, `wasSoft`, `wasPair`,
`pairValue`, `actionTaken`, `correctAction`, `bet`, `won`, and the advisor already computes `correctAction`
via `BasicStrategy::getRecommendedAction`. Every input is already in memory. The only missing piece is an
EV table, and that table has the same shape as the strategy tables the project already maintains.

**Pure module to extract (rule 7).** `include/ActionEV.hpp` / `src/ActionEV.cpp` — a `constexpr` per-action
EV table indexed like the existing strategy tables, plus `actionEV(const HandSituation&, char action,
const GameRules&)` and `leakDollars(const DeviationRecord&, const GameRules&)`, plus
`leakReportFor(deviations, rules)` → a ranked `std::vector<Leak>` sorted by dollars with a **stable
tie-break** so the UI does not jitter. No SFML, no `Game&`.

**The test that must go red first.** Every cell of the EV table against a published reference set — this is
a data table, so test it **exhaustively, not by sampling**. Then: a hand-built `DeviationRecord` prices to
an exact dollar figure; **a deviation where you got *lucky* still shows a negative EV** (the pedagogically
important case, and the one most likely to be "fixed" wrongly later — pin it by name); and
`surrenderType == Off` produces **no** surrender delta.

**The gotchas that will bite, read off `IDEAS.md` before coding:**

- **`recentDeviations` holds the last ten and is cleared at a shoe boundary** — the cap erases the front, and
  `HandEvaluator` clears the list at the boundary. A **career** leak ledger cannot be built from it: derive
  it from the recorded shoes at read time, consistent with "the record is the source of truth". **Decide this
  before writing code.**
- **Deviations are recorded per *play*, not per *hand*** — a split hand contains several. Group by hand
  first, or summing double-counts.
- **Doubling changes the stake** — price at total wagered, not the original bet.
- **Suppress near-zero deltas.** Where two actions are EV-equivalent (soft 18 vs 2 is the classic), showing
  it as a "leak" teaches the wrong lesson.
- **Honesty label:** these are infinite-deck EVs; print "approximate, count ignored" **in the panel**, not
  in a tooltip nobody reads.
- **Say which mode you are pricing** (rule 4) — a career number covering Regular play only has to say so.

**Answer first (A9):** where it lives — a new `AppMode` row, a `Tab::Leaks` appended to `StatsDashboard`,
or folded into `Hands`. Remember `Tab` is **not** the history-browser source switch — that is `enum class Source`
in `include/HistoryBrowser.hpp`, cycled by the `Tab` **key** in `src/Replay.cpp`; a new `Tab` binding must check
**which of the two it means**. Append, never insert: `Tab`'s numeric order drives the tab cycle and the label table.

**Done when.** The pure module is registered in `CMakeLists.txt` and its tests went red first; the ranked
list renders from the module's data (one source of truth for draw and test); the new strings pass
`isSfmlSafeAscii`; the full suite is green at or above 461, clean at `-j4`/`-j8`, 10× soak clean, profile
md5 unmoved; a clean configure into a fresh directory exits 0; `IDEAS.md` marks #3 **Built** in place with
what shipped, what was deliberately not built, and what the feature made cheap next.

**Deliberately not built here:** the **Drill these** button — it feeds #8's Practice Tool, which is B5,
later in the slate. Record it as the seam; do not build it early.

## B2 — `IDEAS.md` #1: Decision Fork — "what would have happened" (L)

**The pitch.** Pause a Replay at any decision point, choose the action you *didn't* take, and watch the
hand play out from that branch. Two lines, one divergence point. "You hit 16 vs a 10. Standing pushes. Here
it is." This is what turns the app from *a game you can review* into *a game you can learn from* — the
advisor and the trainer can only say what was right in the abstract; a fork shows you the consequence.

**Why now.** Every part of a fork already exists as a separate part: `ShoeRecord` carries `shoeDecks` +
`shuffleSeed`, and `Deck::create(shoeDecks)` + `shuffleWithSeed(shuffleSeed)` reproduces the order card for
card, cut card included, proven by tests; `Deck::setCards()` installs an exact order; the round engine is a
tick-driven state machine a headless `Game` runs without a window. The riskiest third (exact
reconstruction) is built and tested. **Nobody has screwed them together yet.**

**Pure module to extract (rule 7).** `include/DecisionFork.hpp` / `src/DecisionFork.cpp` — owns a headless
`Game`, a restored `Deck`, and the resulting `RoundRecord`; pure logic, no SFML beyond types. Plus the
helper `deckStateAtDeal(shoe, cardsDealtSoFar)` — reconstruct from the seed, then drop the first *n* dealt
cards **from the back** (the back is right because `Deck::draw()` pops `cards.back()`).

**The test that must go red first.** Restore a recorded shoe to just before a known decision, apply each
legal action, assert the resulting `RoundRecord` matches a hand-written expectation — the deck order is
fixed, so outcomes are exact. Assert the fork-marker set for a recorded shoe equals **exactly** the set of
rounds where the human had a choice. And assert **a fork leaves the saved profile byte-identical** — that is
the "never authoritative" rule as a test, and it is the one rule that, if broken, silently corrupts saved
progress.

**Design constraints, settled — do not re-open:**

- **Fork scope: this round only, for v1.** *Rest of shoe* is dramatic and drifts; it is v2.
- **Forks are never authoritative.** Never touch `PlayerStats`, never write `longHistory`, never unlock an
  achievement, never move the bankroll. Run on a throwaway headless `Game` with `setPersistsProgress(false)`
  — the shared predicate, not a fork-specific conditional.
- **Fork budget:** unlimited per view, cap stored concurrent forks per shoe (say 8).
- **Legal fork points: player decisions only** — hit / stand / double / split / surrender / insurance.
  Betting what-ifs belong to the postponed #5.
- **Label it study** (rule 8): a fork reveals the dealer's hole card. Say so in the UI, unmissably, and keep
  it out of the Daily and out of any race.
- **Forks live in memory only**, keyed by `(shoeIndex, roundIndex, handIndex)`. Pinning one to the profile
  later means a `forks` array on `ShoeRecord` under the schema policy — not now.
- `AppMode` gains **`ReplayFork`** with its own tick/draw/input path, appended, per the rule that a mode owns
  its state machine.

**The gotchas that will bite:**

- **The cut card consumes two cards.** When `Deck::draw()` turns the cut card it immediately pops a second
  (`Deck.cpp:174-182`). A reconstruction that replays one card per deal lands one card out and prints a
  **confidently wrong verdict**. Nothing looks wrong on screen — this is the bug that bites hardest.
- **Mid-shoe reshuffle.** After `reshuffleWithRemaining()` the remaining cards are re-ordered from a fresh
  OS seed, so a fork past that point is not derivable from the recorded seed. Detect it
  (`ShoeRecord::isContinuation`) and **refuse to fork past a reshuffle** rather than inventing an answer.
  **Do not write `reshuffleWithRemainingWithSeed(played, seed)` speculatively** — it gets written by the
  first feature that genuinely needs exact order past a reshuffle.
- **Card drift on long forks** is realistic, not a bug — but it must be stated on screen, or players read the
  second line as fate.
- **Surrender and insurance** change the card count in ways the reconstruction must model explicitly.
- **ASCII only** for the fork marker (`>>`), never a typographic glyph — a multi-byte literal reaching
  `sf::Text` is decoded as ANSI and renders as tofu (U13).

**Answer first (A9):** fork depth (one decision, or a walk), and the cut-card question.

**Done when.** All of B1's done-when, plus: the on-screen check for the fork markers and the two-line strip
resolves rows by name from `--print-layout`, and **A3 (the Replay world-units fix) has landed first** —
verifying a new Replay pane at 1600×900 alone is verifying nothing.

## B3 — The determinism harness (S) — infrastructure, not a feature

`IDEAS.md`, *Ideas the seed makes possible* #4: **a determinism harness for the whole suite.** One trainer
session is already pinned by a deterministic seed variant; the seed seam generalises it, so any test that
needs a known shoe can pin it without an OS-RNG flake.

**Why it is its own round and not a side-quest inside a feature:** the suite's history is shuffle-related
flakes — B18 (three tests asserting against an unseeded OS RNG), B20 (`#175` flaked under `-j8` because
`startNewShoeForTest()` → `startNewShoe()` discards the seeded deck and shuffles from the OS RNG), B19, and
the fixed-`floor(rounds/5)` autosave assertion that was wrong because a split round settles **two** hands.
This retires that whole class at once, and it is cheap while the seam is fresh.

**The rule that governs it:** **seed the shuffle, never change it.** New RNG goes through
`Deck::shuffleWithSeed`; the shuffle is **program-defined** (`shuffleShoe`), not `std::shuffle`, whose output
is implementation-defined — that is what makes a seed mean the same shoe on every machine, and what makes a
shoe code portable. **Never add a parallel engine.**

**Test.** The harness's own test is that a test using it is deterministic across runs and across `-j8`, and
that a test which *forgets* to re-seed after crossing a shoe boundary is caught. A test crossing a shoe
boundary must **re-seed the deck afterwards** (B18/B20).

**Done when.** Every test that needs a known shoe pins one through the harness; the 10× `-j8` soak is 10
clean / 0 failing; and **no per-test HOME guard was added** — isolation is **process-scope**
(`test_support::IsolatedHome`, PID-namespaced, locked by `tests/test_process_isolation.cpp`), and a
per-test guard is a defect.

---

**What this unlocks:** A2 (#4b, the two-replay comparison) reuses this machinery, and #3's "reference line"
## B5 — `IDEAS.md` #8: Practice Tool — counting *or* basic strategy (S)

**B5a — SHIPPED (rename + chooser as a state inside the tool).** See `.summaries/0.5/RESULT.md` for the
measurements. What shipped: the one label string in `src/GameRenderer.cpp`'s menu-label switch
(`"Practice Basic Strategy"` → `"Practice Tool"`); the pure chooser module `include/PracticeChooser.hpp`
(branch enum `None`/`Counting`/`BasicStrategy`, the transition function, the label strings, ASCII-guarded);
the chooser as a state inside `StrategyTrainer` (`openChooser()` / `chooseBranch()` / `moveChooserRow()` /
`chooserRowRects` + `chooserIndexAt`, the two rows drawn, the in-tool title `"PRACTICE TOOL"` with the chosen
branch named under it); and the session gated behind the choice in `src/InputHandler.cpp`
(`case MenuOption::StrategyTrainer:` opens the chooser instead of calling `startTrainerSession()`, and
`processTrainerEvents()` consumes the choosing event and returns — U1's shape). The Counting branch ships as a
**labelled stub**: choosing it records `Branch::Counting`, deals no shoe, and the screen says the drill arrives
in B5b. Suite 546 → 553 (7 new cases, red first). **Deliberately NOT built — B5b owns all of it:** the
`HUDState` `visibleFields` mask (authored as coherent groups), `DrillScorer`, the fresh practice bankroll, the
count label, `drillBest` outside the career aggregates, and the byte-identical-profile test for both branches.
`AppMode` stays at 15 enumerators for the whole of B5 — the counting branch is a state, not a mode.

**Re-scoped 2026-11-13.** The count-only drill is no longer a separate menu destination. It **lives with
the strategy trainer**, and the trainer's name changes to describe what it already is: a place to
*practise*. Flow: main menu → **Practice Tool** → *choose what to practise: **Counting** or **Basic
Strategy*** → the chosen screen.

**B5b — SHIPPED (the Counting branch: the mask + the drill + the practice bankroll).** See `.summaries/0.5/RESULT.md`
for the measurements. What shipped: the `HUDState` `visibleFields` mask as a `std::uint32_t` over the existing struct
with `enum class FieldGroup` — **coherent groups only**, Money / Count / Cards / Advisor / Analytics / Streak /
Overlays, the group being the smallest addressable unit (no single-field bit is reachable, and a mask naming a bit no
group owns addresses nothing) — consumed **only** in `src/HUD.cpp`, where a gated box keeps its title and gets an
empty value text so the layout does not move; `src/GameRenderer.cpp` untouched, no `StatBox::setVisible`, no second
draw path. The pure module `include/DrillScorer.hpp` + `src/DrillScorer.cpp` (no SFML type, no `Game&`): its own
shoe through `Deck::create` + `Deck::shuffleWithSeed` (rule 3, no second RNG), its own practice stack seeded fresh
from `GameConfig::STARTING_BANKROLL`, wagers only through `placeWager` clamped to `[MINIMUM_BET, MAXIMUM_BET]` and
to its own stack, **never** `Game::confirmBet`. "Hide" is never "don't compute": the count comes from
`Game::syncCounting` / the drill's own shoe and is asserted correct with Money, Cards, Advisor and Analytics hidden.
`practice::CountScale` + `countScaleLabel` live in `include/PracticeChooser.hpp` — the module that owns the strings —
and are `using`-declared into `drill::`, one enum, never a parallel one ("True Count (Hi-Lo)" / "Betting Count (Reko)").
`drillBest` is per `DrillType`, kept out of the career aggregates: **no profile field, no schema change**
(`include/Serialization.hpp`, `src/PlayerProfile.cpp` byte-identical). The branch is armed in
`src/InputHandler.cpp`'s `processTrainerEvents` on `Branch::Counting` through the module-scope `drill::liveDrill()`
(`include/StrategyTrainer.hpp` is off-limits, so the drill gets no trainer members and `draw()`'s signature stays
fixed), with `game.setPersistsProgress(false)` on entry and the restored `game.setPersistsProgress(true)` in
`returnToMainMenu` so no later session inherits the opt-out (rule 5). The A5 named case
`State field reset visibleFields` is appended to `tests/test_state_resets.cpp`. Suite **569 → 592** (23 new cases,
red first — the restored round's build died on `CountScale` not being declared in `practice` and on
`std::uint32_t` without `<cstdint>`). **Deliberately NOT built:** `drillBest` **persistence** (the round that
persists it owes the schema round-trip test), the three counting sub-drills as three features (shipped as one
bet-to-edge drill with the general mask), the **Drill these** button (needs B1's leak-report seam; a postcheck
asserts the string stays absent), and the drill screen's named `Layout overlap` case (needs the geometry
accessors, i.e. the round that widens `include/StrategyTrainer.hpp`). `AppMode` stays at 15 enumerators —
the counting branch is a state inside the tool.

**Why it is a day and not a week.** `HUDState` already carries every displayed number as a separate field —
`bankroll`, `currentBet`, `runningCount`, `trueCount`, `edgePercent`, `basicStrategyHint`,
`cardsRemaining`, `countingStyleName`. A counting drill is therefore a **mask over `HUDState`** (a
`visibleFields` bitmask), not a new render path: build the state and let the existing renderer draw what it
is told.

**The rename is one string, and knowing that is the whole point of scoping it this way.** The row label is
`"Practice Basic Strategy"`, set in the menu-label switch in `src/GameRenderer.cpp`
(`case MenuOption::StrategyTrainer:`). Change that string and the row reads **Practice Tool**. Everything
keyed off the row is an **enum**, not a label, and stays unchanged: `MenuOption::StrategyTrainer` (row
identity, geometry-table index, hover hit-test), `AppMode::StrategyTrainer` (the state machine), and the
`--print-layout` row key `StrategyTrainer` — **so the visual-check scripts keep working across this
rename.** Nothing in the profile stores a label, so no schema is touched.

**The test that must go red first.**

- **The chooser is a state machine, so test it as one:** it lands on the chooser; it advances to exactly one
  branch; it cannot be skipped; Escape returns to the menu; **no shoe is dealt while the chooser is up.**
- With a given mask, `HUDState` has exactly the expected fields populated and the rest at defaults.
- `DrillScorer` on a synthetic series returns hand-computed error and correlation, **including the
  all-bets-identical case** (correlation is undefined — decide what you return, and test it).
- **A practice run leaves the profile byte-identical — for both branches.** The feature's one non-negotiable
  test (rule 5), and the counting branch is the one that has to earn it, because it drives the real betting
  path.
- The new strings are ASCII (`isSfmlSafeAscii`, the #326 pattern).
- **The row did not move:** `--print-layout` still prints `main 5 StrategyTrainer` at the same world Y, with
  the label now reading "Practice Tool" — the dump key is the enum, never the label.

**The gotchas that will bite:**

- **Faces hidden but totals visible defeats the drill** — and vice versa. Author the mask as coherent
  **groups**, not per-field.
- **The count must stay correct while other things are hidden.** Don't let "hide" become "don't compute".
- **The counting branch bets with something.** If it reuses the betting path, the bankroll it wagers from is
  a **practice** bankroll, seeded fresh — never the career's. The mask hides the number; it must not silently
  reuse the money.
- **Reko and Hi-Lo scales differ.** Label which count is on screen, or the drill teaches a number that will
  not match the player's normal game.
- **A rename makes comments lie.** `tools/visual_check/` names rows by label in its comments (the retired
  `check_menu.py` comments a hover at `y=460` as "Achievements" while the binary's table says that row is
  **Tournament** — see A4/U15). Update every comment naming a renamed row **in the same commit**, and never
  take a coordinate from a comment: take it from `--print-layout`.
- **Two screens, one input event.** The click that chooses a branch must not also act inside the branch.
- **Data:** a `drillBest` per drill type, under the schema policy — a **practice** stat, kept **out of the
  career aggregates**, because a number earned with the bankroll hidden is not comparable to one earned in play.

**Answer first (A9):** decision #10 — counting branch as a **state** inside the tool (smaller, keeps the
row identity stable) or a **new `AppMode`** (what the project's rule prefers)? Also: do the three counting
sub-drills stay, or ship one (bet-to-edge is the valuable one) with the mask built general?

**Done when.** All of B1's done-when, plus the byte-identical test for **both** branches, plus the
## B6 — `IDEAS.md` #7: Achievements *and* Challenges (M) — ~~struck, B6a (module) + B6b (queue/screen/phrase) shipped 2026-11-21~~

**B6b is DONE (2026-11-21).** What shipped: the toast queue (`include/ToastQueue.hpp` + `src/ToastQueue.cpp`,
registered in **both** production source lists) — queue + timer + push order + per-entry lifetime in one change, a
queued toast not expiring while queued, `GameTiming::ACHIEVEMENT_TOAST_SECONDS` the ONE lifetime, ticked only at
`src/RoundEngine.cpp`; `AchievementFeeder::recordHandAchievements` building ONE `HandEvent` and feeding **both**
evaluators from it (the win count tallied in the same seat-0 loop that sets `wonAny`, so no new round-path plumbing);
`Game::syncToastToHud()` as the ONE mirror to the legacy `HUDState` pair, so `tests/test_achievements.cpp` stayed
green **untouched**; `SessionLifecycle::beginExclusiveSession()` disarming on every exclusive entry (B25);
`Game::armChallenge()` refusing while a Daily runs; and the Achievements screen's `CHALLENGES` section (armed marker,
name, description, `streak N / best M` from the manager's own `currentStreak`/`bestStreak`, the tag rule as the
section's note line) plus the exact locked phrase `Challenges never run inside the Daily` in gold at world x 40 on
the footer line — all in world units inside the band the same `ListLayout` derives, with the `rowCount` argument to
`achievementListLayout` unchanged so the `ach` pitch stays 12 rows. Proven on screen by `tools/visual_check/check_challenges.py`
(10/10 at 1600x900, 1280x800 and 900x560; C4 reads **0 gold** with the phrase line commented out — the non-vacuity proof).
**Deliberately NOT built here:** payouts (challenges stay cosmetic-only for v1, A9 #7); challenges inside the Daily
(rule 4 — said in the UI in the locked words, never silently refused); any picker screen or multi-arm set (A9 #9:
**ONE** active challenge; `ChallengePicker`/`chooseChallenge`/`selectChallenge` do not exist in `src` or `include`);
and the **Progress-tab / `ModeStats` tag readout** — `src/StatsDashboard.cpp` is guarded this round, the record tag
(`underConstraint`/`constraintId`) already ships from B6a, so **that readout is the next cheap step**: it is a display
change over data that already exists on the record.

**Re-scoped 2026-11-13.** The earlier framing — "achievements *become* a challenge framework" — is dropped.
The twelve achievements stay **exactly as they are**: one-shot unlocks, fed by cumulative career and
per-shoe counters, persisted as `unlockedAchievementIds`. Challenges are added **beside** them, and they are
a **different kind of thing**, not a harder rung of the same ladder.

**The line between the two, stated once — this is the whole design:**

| | **Achievement** (exists, unchanged) | **Challenge** (new) |
|---|---|---|
| What it is | a thing that **happened** to you while you played | a **constraint you play under**, chosen before the shoe |
| Shape | cumulative counters crossing a threshold, unlocked **once** | **all-or-nothing**: the shoe (or run of shoes) is met, or it is not |
| Progress bar | yes — "4 of 5 pairs split" is the honest readout | **no** — a challenge in progress is not progress, it is a live attempt that can die on the next hand |
| Why it's hard | it takes a lot of play (it is *long*, not *hard*) | **difficult** (a hard predicate under modified rules) **or** a **long streak one bad hand ends** |
| Agency | never chosen; fires in ordinary play | **opt-in**, always; it changes the rules of the shoe |

**The architecture: two evaluators over one feed, not one framework.** `AchievementManager` is already
almost the evaluator a challenge needs — a static table built in the constructor, a `HandEvent` struct fed
per hand, an `onNewShoe()` hook, per-shoe accumulators, `resetPerShoe()`. What it is **not** is a rule
setter: it answers yes/no about ordinary play, and a challenge has to change the game being played. So:
leave `AchievementManager` answering its twelve questions, and add `ChallengeManager` **beside** it taking
the same `HandEvent` stream **plus the constraint the shoe is played under**. Nothing new is plumbed into
the round path, and **the achievements cannot regress because their code path is not the one being edited.**

**Pure module (rule 7).** `include/Challenge.hpp` — `struct ChallengeDef { id, name, description,
Constraint, Scope, target, Kind }`, the static table, and the predicate over `HandEvent` + accumulators.
That is the testable half; the screen is not. `ChallengeManager` gets `arm(id)` / `disarm()`,
`rulesForShoe(baseRules) -> GameRules` (the constraint applied to a **copy** — the seat plays under it
exactly as the Daily seat plays the Daily's fixed set), `recordHand()`, `onShoeBooked()` returning
`MET` / `MISSED(byHowMuch)` and advancing or breaking a streak, `active()`, `met()`, `currentStreak(id)`,
`bestStreak(id)`. `AchievementFeeder` — which already owns the game→manager seam and the toast — feeds
**both** evaluators.

**The raw material already exists and is persisted:** per-mode `ModeStats` (`shoesPlayed`, `bestBankroll`,
`mostHandsWon`, `bestFinish`), `tournamentsCompleted`, and `handsWonInShoe(shoe)` as a record-derived
per-shoe measure. And **`dailyStreak` is a working streak implementation** — a counter keyed on a day with a
break rule — to model a multi-shoe challenge's structure on.

**The hard rules, in priority order:**

1. **Never re-order the existing 12.** Their ids are persisted through `Achievement::toInt/fromInt`; new ids
   **append**. Renumbering silently rewrites everyone's unlocks — **a data bug with no visible symptom**,
   discovered late. This is the single most dangerous rule in this feature.
2. **The constraint is a `GameRules` *value*, never a widening of `GameRules`.** Every modifier worth using
   is already a field (double only on 9–11, surrender off, dealer hits soft 17, split restrictions, max split
   hands, forced flat betting, one hand only), and the app already plays a fixed rule set for the Daily — so
   "a shoe played under a rule set that is not the career's" is a solved problem in this tree, twice.
3. **A challenge must never be un-completable by accident.** If a constraint disables surrender, a challenge
   requiring surrender must not be selectable alongside it. Validate the pair at construction, or generate
   challenges from the active rule set.
4. **A challenge never runs inside the Daily** — the Daily's fixed rule set is what makes its streak mean
   anything. This is a rule, not a v1 shortcut: say it in the UI.
5. **A shoe played under a constraint is tagged in its record** (schema policy). Its result is **not
   comparable** to ordinary play: it must not enter the Daily streak, and any chart, `ModeStats` aggregate or
   series that mixes it has to say so. Current answer: challenge shoes **do** feed the career aggregates,
   **tagged** — hiding them would make the career history a lie about what was played.
6. **Evaluate at booking time, not by scanning later** — the per-mode vectors are capped (30/20/20), so a
   streak is settled when the shoe is booked; the aggregates are incremental precisely so a peak survives
   eviction.
7. **The streak break is evaluated in exactly one place, at the shoe boundary**, beside `onNewShoe()` /
   `resetPerShoe()`. A continuation shoe (`isContinuation`) is **not** a new shoe and does not advance a
   streak. Do not redefine it here.
8. **A toast with a real lifetime is required the moment two things can complete together** — an achievement
   and a challenge completing on the same hand is the **normal** case, not the edge case. Design the queue
   and the timer in one change.

**Answer first (A9):** decisions #7 (do challenges pay out? cosmetic-only for v1 keeps the economy out of
scope), #8 (do constraint shoes feed the aggregates? current answer: yes, tagged), #9 (how many active at
once, and where is one chosen?).

**Done when.** All of B1's done-when, plus: `AchievementManager`'s twelve definitions, ids, feed and
persistence are **unchanged** and the achievement tests are green untouched (if sharing code needs a change
to it, that is a separate commit with its own tests), plus the un-completable-pair validation test, plus the
toast-queue test.

---

# Document audit log

**2026-11-16 — folder opened at HEAD `9a29148` (branch `3.1`), suite 461/461, tree clean; the folder itself
landed as `06566f6`, docs-only, so the code baseline is unchanged.** This file was
written from `.summaries/0.4/NEXT_STEPS.md`, `.summaries/0.4/context_concise.md`,
`.summaries/0.4/IDEAS.md`, `.summaries/0.4/EVIDENCE.md` and `.summaries/0.4/RESULT.md`, plus a direct pass
over the harness source. Every live number in the baseline table was re-measured on 2026-11-16, not
inherited.

Claims established in this pass, and where they came from:

- **A1 (the `.summaries/0.4/` hard-coding) is new** — read off `hetero_orch.py:69`,
  `hetero_metrics.py:53` and `:64-69`, and `hetero_healthcheck.py:78` at `9a29148`. It was not in any 0.4
  document.
- **A3 (the U14 defect in Replay) is a 0.4 record, re-verified** — the 0.4 ledger names it; the nine
  `window.getSize()` reads in `src/Replay.cpp` / `src/ReplayView.cpp` (2 + 7) were confirmed by grep at this
  HEAD.
- **A6 (B9) is recorded as CLOSED, not open.** 0.4's Definition of done closes it by attribution to the
  developer's own manual playtesting. `context_concise.md` §9's phrasing ("stays unreproducible and carries
  no test") reads as open; it is not. This file states the closed form and the standing reopen rule.
- **A8 (the stale citation table) was arithmetic, not opinion:** the table said "checked at `8a1ae19`, suite
  416" while the tree was `9a29148` at 461. **Closed 2026-11-18: A8a audited all 28 rows at `7fd9e4b` (17 TRUE /
  9 DRIFTED / 2 FALSE), A8b applied the 11 non-TRUE rows and rewrote the rest to name functions at `19a32c5`
  (suite 461). Census: whole-file `file:line` citations in `IDEAS.md` 35 → 9; line numbers in the table region
  51 → 0.** See `.summaries/0.5/EVIDENCE.md` §A8a/§A8b.
- **A5's two unbuilt seams** were listed as "also worth adding" in 0.4's Testing strategy and are not ticked
  in its Definition of done; the other two are.
- **The 0.4 tree is committed.** `9a29148` carries `tests/test_logger.cpp` (+82), the whole harness and the
  0.4 docs, so the "dirty tree" caveat that ran through every 0.4 round no longer applies.

**2026-11-18 — A1 closed at HEAD `665ea41` (branch `3.1`), suite 461/461.** A1a shipped at `07cf679`:
`hetero_lib.handoff_dir()` is the single source of truth for the handoff dir (default `.summaries/0.5`,
overridable by `HETERO_HANDOFF_DIR` and by `hetero_orch.py`'s `--handoff-dir DIR`, resolved once in
`main()` before the first `M.baseline()`); every handoff path goes through `hetero_lib.handoff_path()`;
`hetero_metrics.ALWAYS_ALLOWED` is derived from the resolved dir (`_always_allowed()` over
`HANDOFF_ARTIFACTS`) and `is_handoff_medium()` exempts the artifact names under any `.summaries/<dir>/`;
`hetero_healthcheck.py`'s `_probe_handoff()` builds the four names and AST-scans for a surviving
hard-coded handoff string; `./hetero_selftest.py` prints `ALL CONTROLS PASS`. A1b — this round — updated
the four harness docs and ran the smoke proof. Claims verified by reading the harness source and running
the controls, not inherited. What was **not** built: no `.clineignore` change (A10 answered above: 0.4
stays visible to the planner, forbidden reads stay basename-keyed), and no C++ test — the gate cannot see
a docs round, so the enforcement is `scope_complete`.

**Update this file in the same round as the code.** A `file:line` citation here has a half-life of one
feature — a full pass over the ideas ledger's reference table found eight rows that had drifted within a day
and one that was flatly false. Prefer naming the **function**. If a fix reveals that a claim in these docs is
wrong, **correct the doc** rather than quietly working around it: the next window trusts it, and a silent
edit is how a stale claim survives.
