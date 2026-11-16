# IDEAS HANDOFF PROMPT — Blackjack2 (feature rounds built from `IDEAS.md`)

You are building **one feature** in Blackjack2 (C++17 game / C++20 tests, SFML 3, CMake, Catch2 v3.6.0), a desktop
blackjack teaching simulator. Phase 0.4 (QA hardening) is closed; this is feature work, and the backlog is
`.summaries/0.4/IDEAS.md`. **One round = one feature.**

> **This is the FEATURE prompt** — the reusable twin of `handoff_prompt.md`, which serves the 0.4 **defect** ledger.
> Same steps, same verification gate, same discipline, pointed at `IDEAS.md`. Fill in Step 0, paste, run. It is written
> to serve any of the ten ideas without being rewritten: the per-idea table under Step 0 is where the round is chosen.
## Autonomous orchestration framework (how this run is executed)

This feature round is carried out by the **heterogeneous Cline orchestrator** (`hetero_orch.py`), not a single model:

- **Planner** = Strata on GPU0 (`localhost:8080`) — `swift-1.5-iq3_s`, 262,144 ctx, **vision** + mmproj, `--kv int8 --kv-resident 32768`, config `~/.cline-planner`. Reads this prompt and the `IDEAS.md`/`NEXT_STEPS.md` ledger, runs in **plan mode** (`-p`), and writes the work order **`.summaries/0.4/TASK.md`**. Screenshot/vision analysis happens here.
- **Coder** = Strata on GPU1 (`localhost:8989`) — `qwen3.8-flash-next-coder-iq1_m`, **65,536 ctx, text-only** (no `--vision`), `--kv q4_0 --kv-resident 32768`, config `~/.cline-worker`. That is **~60,705 usable** after Cline's 4,831-token prompt, so it must read `.summaries/0.4/TASK.md` **first** — `CONTEXT.md` (~75k tokens) exceeds its whole window and the request dies HTTP 400; `NEXT_STEPS.md` (~24.5k) and `IDEAS.md` (~34.4k) fit but spend most of its room, so open them only when `TASK.md` says to. It writes `.summaries/0.4/RESULT.md` back to the planner.
- **Handoff is file-based**: planner writes `TASK.md`; the coder reads it and answers in `RESULT.md`. No live model-to-model calls — this keeps the handoff inspectable, resumable and independent of context-window limits. **`--workers` defaults to 1** (`hetero_orch.py:437`); 2 only when `TASK.md` carries explicit `## Chunk N` headings.
- **Measurement**: each round appends one JSON line to `.summaries/0.4/METRICS.jsonl` (`hetero_metrics.py`) — six hard checks: `gate_passed`, `test_count_not_lower`, `scope_respected`, `scope_complete`, `do_not_touch_clean`, `no_forbidden_reads`; `--strict` makes a failure change the exit code.
- **`## Files in scope` is enforced in both directions.** `scope_respected` fails an edit outside the declared set; `scope_complete` fails a declared **literal** file that the round never changed — so name every file you expect to be written, one bullet each. Globs (`tests/**`) are satisfied by any matching edit and are never demanded by name.
- Run sequence: `export PATH="$HOME/.local/bin:$PATH"` → `set -a; source .hetero.env; set +a` → `./hetero_setup.py` (resolves served model ids) → `./hetero_healthcheck.py` (preflight) → `./hetero_orch.py "<task>" --verify`; the default `--check-cmd` is `cmake --build build -j4 && ctest --test-dir build --output-on-failure`. Add `--brief ideas_handoff_prompt.md` for a feature round, `--vision "<script>"` for screenshots. **One round = one feature; keep the suite green.**
- The five historical breaks this framework fixed are recorded once in `hetero_README.md` — read it rather than re-deriving them.


**The five principles this prompt carries** — the same ones the defect rounds earned, restated for feature work:

1. **The docs are claims, not state.** Establish the tree's real state by building and running it, every round,
   before writing anything. Citations have a half-life of one feature.
2. **Write the test first and prove it red.** A feature test that passes on the first run is measuring code that
   already exists — you built the wrong thing, or the test is vacuous.
3. **Extract the decision into a pure helper, then test that.** Rule 7. Every feature that ships a string, a table,
   a chart or a geometry inside a `draw*()` becomes the next defect list; `ChartPrimitives`, `HistoryBrowser`,
   `PresentationLayout` and `LayoutDump` are the pattern, not decoration.
4. **Anything that draws gets measured, not looked at.** `tools/visual_check/` prints PASS/FAIL from pixels, with the
   row geometry read from the binary (`--print-layout`). A screenshot is not evidence; a measured, non-vacuous check is.
5. **One feature, one `NEXT_STEPS.md` section, one commit per milestone — and the docs move with the code.**
   `IDEAS.md` is a menu; the section it gets in `NEXT_STEPS.md` is the plan.

---

## State right now (edit the two numbers at the top of every round)

- Suite **461/461** green, 0 failed at `-j8` in `build/` (~12s; the shipped default gate tests `build/`, and
  `ctest --test-dir build -N` → **461** — the preset tree `out/build/GCC 13.3.0 x86_64-linux-gnu` is **stale at
  458**, never quote its number), code HEAD `838ad65` (branch `3.1`; the last **gameplay** commit is `b59d7de` =
  the shoe-record share, milestone 4a, which took the suite to 457; `838ad65` added only the orchestrator plus
  `tests/test_hetero_smoke.cpp`, and the three uncommitted `[B9]` stream cases in `tests/test_logger.cpp` carry it
  to 461); configure + build clean (warnings only — the pre-existing implicit-`this` deprecation in
  `GameRenderer.cpp`'s `modeTable()` lambdas), and a **fresh-directory** clean build exits 0. The suite is
  hermetic: `test_support::ProcessHomeIsolation` covers every process, and the developer's real profile md5 is
  stable across a suite run (`ac722a6ae5db5ebbde28fac94239fb09`, 1,460,686 bytes, unchanged across the round).
- **#4 Shoe Codes is a SHIPPED FEATURE** (milestones 1, 2a, 2b all landed 2026-11-13; **the #4 slate item is DONE** —
  only the comparison half remains, and **it is NOT blocked on #9** — see the ghost bullet below). A player pauses, presses **C**, and
  sends a 26-character token; a friend pastes it under **Load Shoe Code** (the menu's 11th row) and plays the same
  shoe — same decks,
  same seed, same rules, same seats, same counting style. The loaded shoe is a **guest**: `ShoeMode::Imported`
  is routed to nothing by `addShoeRecord()`, the session runs with `persistsProgress()` false on an ephemeral
  seat, and `beginExclusiveSession()` restores the flag so it cannot outlive the session (B25). Locked by
  `#425–#444` and measured on screen by `tools/visual_check/check_shoe_code.py` (**11/11**, no row pixel in the
  file, the Daily as the drift control, the saved profile byte-identical). Two seams make the on-screen check
  possible: `--print-shoe-code=6x1234` (a real token; no Python codec) and `--load-shoe-code=TOKEN` (drives the
  import under Xvfb, where SFML's `TextEntered` carries no unicode).
- **The Daily is ONE SHOE PER DAY, and a scored day opens the SUMMARY** (milestone 3, 2026-11-13: `66dbd4d` +
  **B28** `b8663a6` + the on-screen check that locked them). A player reported *"after the first shoe is done, it starts playing another"* —
  that was **two** defects: `Daily::gateFor()` routed a scored day into **yesterday's** shoe as practice, and the run
  had **no end-of-run screen at all**. The gate now answers `GateAction::ShowSummary` (appended, never inserted) and a
  scored day deals **nothing**; `finishDailyShoe()` ends the run **on** `AppMode::DailySummary`, which carries the
  run's numbers, a **copy button** (`C`) for the share text, the door to the **past-dailies list**, and the menu.
  Practice **moved one level deeper** — onto that list, where the player picks *which* day, and each run's row carries
  a **Replay** row for its recorded shoe. A run and its recorded shoe pair by **`ShoeRecord::dateKey`**, because
  `dailyHistory` and `dailyShoes` are capped **independently** (index correspondence dies at the first eviction).
  Pure modules: `Daily::SummaryData` / `summaryFor()` / `summaryText()`, and **`include/DailyHistoryRows.hpp`** (no
  `Game`, no window, no clock). Locked by **`#270–#277`** and measured on screen by
  `tools/visual_check/check_daily_summary.py` (**18/18**; restoring the old defect turns **9 of 18 red**).
- **B28's rule, for every screen that reads shoe history:** a **per-frame consumer of `Player::getProfile()` is a
  defect on arrival** — `getProfile()` returns BY VALUE, and the Daily's new screens paid **4.0 ms per copy, twice a
  frame = 481 ms of CPU per second at 60 fps** on a full Daily history. Read it **once at the screen's entry point**
  and cache; the test that ships with a cache is the **staleness** one (#276), never a timing assertion.
- **THE LIVE GHOST IS DEAD (decided 2026-11-13, by the user) — and #4's comparison half was never blocked on it.**
  The user's words: *"once they diverge from the actions I take, our gameplay will be totally different… adding a
  ghost during gameplay would not work and lead to confusion."* The reason is arithmetic: **a shoe is a function of
  the actions taken on it**, so the first divergence makes the two lines **two different shoes** — a ghost seat
  beside the felt is a second table the player reads as one. **The comparison is now post-hoc: two replays side by
  side**, divergence points marked, each opening that round in Replay. Consequences: **#9's live half is dead**
  (ghost seat, race strip, anything drawn beside the felt during play — do not build a "ghost" type for it), its
  surviving half (recorded action stream, divergence detection, the end-of-shoe comparison) is now **#4's**
  comparison half, and **the Daily's comparison belongs to #4, not #9**. **The shareable artifact is the
  `ShoeRecord` itself, copied to the clipboard — no new format (decision #13, ANSWERED 2026-11-13).** The record
  already carries the action sequence **and the cards**, and `Replay::loadShoe()` builds its steps from
  `RoundRecord::dealerCards` / `HandOutcome::cards` — so **a shared record replays with no seed and no code**.
  `to_json`/`from_json` for `ShoeRecord` exist: copy is `dump()`, import is `parse()`. Measured: **23,928 compact
  JSON bytes** for a 54-round shoe. **The code shares a *shoe*; the record shares a *result*.** (The distilled
  action stream proposed earlier is **rejected**, and its 1,700× size argument is moot.) **Three constraints, all
  read off the tree:** the record's own `mode` is **untrusted** and `PlayerProfile::addShoeRecord()` **routes on
  it** — stamp `mode = Imported` on arrival (which already routes to nothing); **never route a paste through
  `PlayerProfile::load()`** (strict `j.at()` reads + that loader **relocates the whole profile** on a throw); and
  it is a **guest** (rule 5, byte-identical-profile test). **Milestone 4a — a Copy-shoe row on the Daily summary
  (`dailySummaryRows()`) + a copy action on the Replay list + the guarded guest import — needs nothing that does
  not exist. Milestone 4b — the side-by-side screen — lands after #1 Decision Fork (decision #14), which builds the
  divergence machinery.** **MILESTONE 4a IS BUILT (2026-11-13): `ShoeShare.hpp/.cpp`, Copy-shoe on the Daily
  summary (`X`), copy (`C`) + paste (`V`) on the Replay list with a status line, and a session-only `Shared`
  history source.** Suite 452 → **457**; `check_shoe_share.py` **7/7**, `check_daily_summary.py` **18 → 20**.
  The parse never throws and never reaches `PlayerProfile::load()` (whose recovery is to relocate the profile),
  validates card ranges (`from_json(Card&)` has NO range check; the sprite sheet is indexed by value/suit), and
  stamps `mode = Imported` + clears `dateKey`. **The paste's success path is NOT measured on screen** — no
  xclip/xsel here, so nothing outside the app can fill the clipboard. **4b (the side-by-side screen) is what
  waits on #1.** **And #6 is SHELVED (2026-11-13) — the whole entry, Progress tab included** (see the shelving
  section below). The slate now: **#3 Leak Report is up**, then #1 → harness → #2 → #8 → #7.
- **`IDEAS.md` is the single feature ledger and the source of truth for it** — ten ideas, the rules every idea
  inherits (1–8), the Build order, the Verified reference table, and the Open decisions. It absorbed the 2026-11-12
  review of itself, so there is no second layer to read. Its citations were checked at HEAD `8a1ae19` / **416/416**.
- **Built already, so do not rebuild it:** `#4` ships **both** the shoe-code feature **and** the Daily's
  one-and-done screens (the code, the import, the summary, the past-dailies list, the replay from it, and the
  shoe-record share). **`#6` shipped as the dashboard's Progress tab and is SHELVED — do not extend it.** The seams
  below exist, are tested, and are the shared wins the list depends on:
  `Game::persistsProgress()` (rule 5) · `include/HistoryBrowser.hpp` (rule 4's source model) ·
  `include/PresentationLayout.hpp` (menu/list/hand layout, world
  units) · `include/LayoutDump.hpp` + `Blackjack2 --print-layout` (the row geometry the renderer draws, for the
  harness) · `Deck::shuffleWithSeed` / `shuffleShoe` (rule 3's portable seed) · `test_support::IsolatedHome` ·
  `tools/visual_check/` (**four** live measuring scripts — `check_u3_u11.py` 38, `check_shoe_code.py` 11,
  `check_daily_summary.py` 20, `check_shoe_share.py` 7 — driven by `harness.py`; the five hard-coded-pixel ones are
  in `retired/`). **`include/ChartPrimitives.hpp` is on that list's history, not on it: built and headless-tested,
  with no consumer since #6 was shelved (all 10 call sites are in `drawProgressTab()`).**
- **The 0.5 slate, re-sequenced 2026-11-13:** `#3 → #1 → determinism harness → #2 → #8 → #7`, **one feature per
  round**, with **#4 BUILT** and **#6 SHELVED**. **#5, #9 and #10 are postponed** — their designs stay in `IDEAS.md`, and
  building their plumbing early (`BetPolicy` ahead of #2, an importable shoe ahead of #9, tutorial hooks ahead of #10)
  is scope creep with a nice name. Two entries were re-scoped: **#7 is "Achievements *and* Challenges"** (the twelve
  achievements stay untouched; a challenge is a **chosen constraint played under**, **all-or-nothing**, no progress
  bars, never inside the Daily, tagged in the record); **#8 is the "Practice Tool"** (the trainer's menu label becomes
  "Practice Tool", the row opens a **Counting / Basic Strategy** chooser, and the count-only drill is the Counting
  branch).
- **§11's one item, U15, is DEACTIVATED (2026-11-13), not fixed** — five `tools/visual_check/` scripts that navigate
  by **hard-coded row pixels** (the class that voided the U3/U11 evidence) are parked in `tools/visual_check/retired/`
  by the user's decision, because they produced false-positive failures after every new feature. `harness.py` and
  `check_u3_u11.py` stay live (both resolve rows by name from `--print-layout`; re-run green after the move, 38/38).
  **Consequence:** the on-screen evidence for U1, U2, U6, U12 part 1, MS1 and the Progress tab is **retired, not
  green**. Do NOT resurrect a retired script as evidence; new on-screen checks resolve rows **by name**
  (`harness.layout()` / `row_y()`) and assert. The rewrite of the five is a post-slate suite-revamp task. A feature
  round that finds a defect gives it a new ID (B29, U16, …) and a row, and fixes it in its **own** commit — it does
  not fold a defect into the feature commit. (**B28 is used**, 2026-11-13: the Daily's new screens copying the whole
  profile twice a frame.)

---

## Step 0 — this iteration (fill this in, then paste)

```
Branch:              3.1   <- edit if different
Feature this round:  <IDEAS.md #N — name. One number.>
Effort:              <S / M / L / XL, from IDEAS.md's scale>
Already done:        <"nothing" / "the pure module + its tests">
Open decisions answered this round: <IDEAS.md Open decisions #… — the answer, or "none blocks me">
Anything I should know: <optional>
```

### The round that is next — paste-ready (#3 Leak Report; #6 is SHELVED)

```
Branch:              3.1
Feature this round:  #3 Leak Report — EV-priced mistakes (M)
Effort:              M
Already done:        the deviation data this feature prices. DeviationRecord captures playerValue,
                     dealerUpValue, wasSoft, wasPair, pairValue, actionTaken, correctAction, bet and
                     won; the advisor computes correctAction, and the HUD already shows deviations.
                     Nothing new has to be plumbed into the round path.
Open decisions answered this round: none — #3 has no open decision blocking it. (IDEAS.md #11 is
                     MOOT as of 2026-11-13: it was about chart clicks, and #6 is shelved.)
Anything I should know: the EV table is a PURE module (no window, no Game&) and the report's numbers
                     must come from the SAME table the HUD reads, so the screen and the HUD cannot
                     disagree — that is the whole point of the feature and the test that ships with
                     it. Price a KNOWN deviation list to the cent. Read over the NAMED history
                     (rule 4: career / Daily / tournament are three sources, and HistoryBrowser is
                     the source model — do not invent a fourth). A deviation's cost is an EXPECTED
                     value, so label it as one: "you lost an expected $12.40", never a plain dollar
                     figure that reads as a realised loss. Rule 6: any aggregate over history is a
                     measure over a CAPPED WINDOW, and the caps (30 Daily / 20 tournament) mean
                     "this month" is not a stable denominator. Rule 7: extract the table and the
                     ranking, then test them headlessly. The report screen's rows go in a NEW
                     LayoutDump section so the harness resolves them BY NAME — never a pixel.
                     Do NOT start the round by touching StatsDashboard: #6 is SHELVED (see below).
```

### #6 IS SHELVED — 2026-11-13, the whole entry, Progress tab included

The user's read, checked against the screen and upheld: the Progress tab's charts convey nothing — a title and a
13px caption giving a y **range**, and **no axis values, no ticks, no gridlines, no base line, no units, no
legend** — and the bottom chart plots `game.shoe_.bankrollSeries`, the shoe **in play**, which the dashboard is
only reachable by leaving. Evidence: `tools/visual_check/evidence/shelved_2_progress_tab.png`.

**Shelved with it:** the chart hit-test layer, hover-to-inspect, the `edgeSeries` overlay, log-vs-linear, and
decision **#11** (recorded **MOOT**, with the finding that made it moot — see `IDEAS.md` #6 in place).
**Struck:** the ledger's claim that "both charts are labelled with the axis they show". It was true of the source
and false on the screen.
**Left behind:** `ChartPrimitives` is built, headless-tested, and has **no consumer** — all 10 of its call sites are
inside `drawProgressTab()`. It is not the shared win the ledger said it was.
**Survives:** the U14 fix, the Source-vs-Scope vocabulary decision, and `HistoryBrowser` reuse.
**The tab stays, DECIDED 2026-11-13:** asked leave / hide (`advanceTab()`'s cycle + the label table) / remove
(strands `ChartPrimitives` as dead code), the user chose **leave it exactly as it is** — shelved on the roadmap,
visible, **nothing touched**. Zero code change. **Closed — do not re-open it, and do not read "shelve" as licence
to delete shipped UI.**

### Prefill per idea — copy one row into Step 0

The exact first assertions live in that idea's own **§Headless test surface**; the column points at it, it does not
replace it. "Rules" are the `IDEAS.md` rules that constrain this idea, at minimum. "Blocked by" numbers are
`IDEAS.md`'s **Open decisions** as of 2026-11-13 (the list is 12 items with statuses).

| # | `Feature this round:` | Rules it inherits | Blocked by (Open decisions) | First red test (see that idea's §Headless test surface) | Draws anything? |
|---|---|---|---|---|---|
| **4** | `#4 Shoe Codes` — **BUILT, all four milestones (2026-11-13): the codec `1629c0e`, the import layer `d37a47f`, the surface `40bcc9b`, the Daily's one-and-done screens `66dbd4d` + B28 `b8663a6` + the on-screen check that locked them.** | 1, 2, 3, 5, 6, 8 | **#2** and **#3** are ANSWERED (codes leave the app by paste; a distilled payload, not a seed dump) | — nothing left that is buildable: the only remaining half is **"play the same shoe as your friend and see the difference"**, which is **NOT blocked on #9** (the live ghost is DEAD, 2026-11-13 — divergence makes two lines two different shoes); the design is **two replays side by side**. Its transfer question is **ANSWERED (#13) and BUILT as milestone 4a (2026-11-13): the `ShoeRecord` on the clipboard** — `ShoeShare.hpp/.cpp`, Copy-shoe on the Daily summary (`X`) and on the Replay list (`C`), paste (`V`), a session-only `Shared` source. Suite 452 → **457**, `check_shoe_share.py` **7/7**. **4b (the side-by-side screen) lands after #1 (#14)**. **Do not build a ghost type, a ghost seat, or a race strip** | shipped — the code display, the entry screen, the summary, the past-dailies list, the replay row, **the shoe-record share** |
| **6** | **`#6` — SHELVED 2026-11-13, the whole entry, including the Progress tab that shipped 2026-11-12.** Do NOT build the chart hit-test layer, the hover-to-inspect, the `edgeSeries` overlay, or any chart work. | — | **#11 is MOOT** (it asked what a chart click does; there is no chart to click) | — (the tab **stays**, decided 2026-11-13 — leave it exactly as it is, nothing touched; see the shelving section above) | the tab draws today; **`ChartPrimitives` has no consumer** (all 10 call sites are in `drawProgressTab()`) |
| **3** | `#3 Leak Report — EV-priced mistakes (M)` — **NOW FIRST UP** (#4 built, #6 shelved) | 4, 6, 7 | none | the EV table prices a known deviation list to the cent, over the **named** history; the report's numbers derive from the same table the HUD reads | yes — the report screen |
| **1** | `#1 Decision Fork — what would have happened (L)` — approved, 4th | 1, 2, 5, 8 | rule 8's label (study, never in a Daily) | reconstruct a recorded shoe from its seed, fork at a real decision point, assert the alternative line's outcome; **refuses to fork past a reshuffle**; a run leaves the profile byte-identical | yes — the fork screen |
| — | `Determinism harness (infrastructure, S)` — 5th | 3 | none | every seed-dependent test pins its shoe through `Deck::shuffleWithSeed`; a pinned shoe reproduces a hard-coded card order | no |
| **2** | `#2 Simulation Lab — Monte Carlo (L)` — approved, 6th | 1, 3, 5, 8 | **#5** a mode or a dashboard panel? | `BetPolicy` extracted from `BettingHandler` and asserted pure; N runs on a **pinned** seed are deterministic, and any distribution assertion is seeded, never OS-RNG | yes — the lab surface |
| **8** | `#8 Practice Tool — Counting / Basic Strategy (S)` — re-scoped, 7th | 5, 7 | **#10** a state inside the tool, or a new `AppMode`? | the chooser **lands**, advances to exactly one branch, cannot be skipped, and **deals no shoe while it is up**; the mask populates exactly the expected `HUDState` fields; a practice run leaves the profile **byte-identical** in **both** branches; the row key is still `StrategyTrainer` at the same world Y | yes — the chooser and the drill screen |
| **7** | `#7 Achievements and Challenges (M)` — re-scoped, 8th | 4, 6, 7 | **#7** pay out? · **#8** do constraint shoes feed the aggregates? · **#9** how many active, chosen where? | the **12 achievements unchanged** (a profile with only `unlockedAchievementIds` loads all 12 in the right state); a challenge completes **exactly once** and a failed attempt zeroes the streak; **the constraint reaches the table** — the game refuses the disallowed action; no un-completable (constraint, predicate) pair is constructible; the Daily refuses a constraint | yes — the two lists, the shoe banner, the summary |
| **5, 9, 10** | **POSTPONED 2026-11-13 — not in the slate.** Their designs stay in `IDEAS.md`; **do not build their plumbing ahead of them** (no `BetPolicy` before #2, no importable shoe / ghost type before #9, no tutorial-objective hooks before #10). **And #9's live half is DEAD, not postponed: no ghost seat, no race strip, nothing drawn beside the felt during play** | — | — | — | — |

**The slate, in order (re-sequenced 2026-11-13 when #6 was shelved):** `#3 → #1 → determinism harness → #2 → #8 →
#7`, with **#4 BUILT** and **#6 SHELVED**.
**One feature per round** — #1, #2 and #3 are each large enough to be a whole round on their own.
If only three get built: `#4 → #3 → #1`.

---

## Step 1 — read these, in this order, before touching code

All live in `.summaries/0.4/` on branch `3.1`. (`master` is a frozen checkpoint at `380da26` and does NOT contain them —
if they are missing, you are on the wrong branch.)

1. **`IDEAS.md` — "The rules every idea inherits" (rules 1–8), all eight.** They are properties of the current tree,
   not preferences: a shoe is its seed (1) · a seed describes a *fresh* shoe, a continuation shoe is a different object
   (2) · a seed means the same shoe on every machine, so new RNG goes through `Deck::shuffleWithSeed` (3) · any surface
   reading shoe history must say **which mode** it reads (4) · a session that must not touch the career profile says so
   with `Game::persistsProgress()` (5) · the schema policy (6) · extract the helper, then test it (7) · the
   reconstruct-past-shoe power is a **cheating lens** and must be labelled as study, never usable inside a Daily (8).
2. **`IDEAS.md` — the chosen idea, end to end**: Pitch → Why this app → The experience → Design detail → Implementation
   sketch → **Headless test surface** → Edge cases & gotchas → Dependencies → Open questions → Where it grows. Then
   **Build order**, **Open decisions**, and the **Verified reference table** rows your idea touches.
3. **`CONTEXT.md` §13 (Document audit log), newest entries first** — what has actually been verified and how. It is the
   record of which claims are load-bearing, and it is where "verified on screen" claims have already been found void once.
4. **`CONTEXT.md` §5 (persistence + data model), §4 (architecture map), §7 (conventions), §3 (the testing blind spot),
   §8 (environment, incl. the `-M` trap).** §5 is the one feature work touches most.
5. **`NEXT_STEPS.md` — "Opening phase 0.5", the Verification gate, and Testing strategy.** Your feature gets its own
   `NEXT_STEPS.md` section with the same fix/test/done-when structure the defects used.
6. **`tools/visual_check/README.md` — if the feature draws anything.** Its traps are the cheap way to avoid re-deriving
   them: run one script at a time; navigate by clicking the row the renderer draws; crop in **world** units; a seeded
   profile must write every nested required key.

Key sections: CONTEXT §3 blind spot · §4 architecture map · §5 persistence & data model · §6.9 "cleared — not bugs" ·
§7 conventions · §8 environment · §10 open decisions · §11 status tracker. NEXT_STEPS: Verification gate ·
Testing strategy · Definition of done · Explicitly out of scope.

## Step 2 — establish real state, do not trust the docs blindly

The docs are a point-in-time snapshot. Before coding:

```bash
git status && git --no-pager log --oneline -3
cmake --preset "GCC 13.3.0 x86_64-linux-gnu"
cmake --build 'out/build/GCC 13.3.0 x86_64-linux-gnu' --parallel
ctest --test-dir 'out/build/GCC 13.3.0 x86_64-linux-gnu' -j8 --output-on-failure
./out/build/'GCC 13.3.0 x86_64-linux-gnu'/Blackjack2 --print-layout=1600x900 | head   # the row table, if you draw rows
```

Then report back, BEFORE writing any code:
- current test count and pass/fail (baseline **461/461**; never finish with a lower count than you started);
- **the reference-table rows your idea builds on, re-verified against source** — the table was checked at `8a1ae19`
  (suite 416) and a citation's half-life is one feature; name the function, not the line, in anything you write down;
- which `IDEAS.md` **Open decisions** block this feature, and the answer you propose for each;
- the **pure helper** you will extract (module, functions, what it does not depend on) and the **test that must go red
  first** — say what it asserts and why it fails before the code exists;
- your milestone breakdown (each = one commit) and the on-screen check the feature needs, if it draws anything.

Calibration: the suite grew 316 → 378 → 395 → 416 → 424 → 435 → 440 → 444 → **452** as tests landed with each change,
and §11 has nothing Open (B28, found by the last feature, was closed in its own commit the same day), so any prompt
text that still names B-series defects or U1–U14 as open is stale. Citations stay trustworthy until the
**code** moves, not until the docs do — if `git status` is clean and `git log --oneline -- include src tests
CMakeLists.txt` shows no code change since the state line above, trust the table and spend the effort on the idea's
own design detail. If code has landed since, re-verify the sites you are about to touch. Test **IDs** shift when tests
are inserted (the suite is at 452; §13's older entries cite pre-shift IDs) — use `ctest -N` for current numbers.

**Wait for my go-ahead.**

---

## Step 3 — working rules (feature edition)

- **One feature per round.** It gets its own `NEXT_STEPS.md` section (fix / test / done-when) and its own commits:
  pure module + tests first, then the wiring, then the surface, then the on-screen check. Do not start a second idea
  inside the same pass, and do not "while I'm here" a change that belongs to another idea.
- **Test first, and prove it red.** The idea's §Headless test surface is the list. A test that passes before the code
  exists is vacuous — the 0.4 rounds found this shape repeatedly (a check that has only ever reported 0 is
  indistinguishable from one pointed at empty space).
- **Headless-first.** `Game(true)` + `setDeck(...)` / `startNewShoeWithSeedForTest()` + `*ForTest()` accessors; no
  display, no audio device, no filesystem outside the isolated temp `$HOME`. New pure modules go in `include/` with no
  SFML window type and no `Game&`, so a test TU can reach them (that is why `ReplayLayout`, `PresentationLayout`,
  `ChartPrimitives`, `HistoryBrowser`, `ModeStatsLabels` and `LayoutDump` exist).
- **Register every new test file in `CMakeLists.txt`.** A test TU that is not registered is not built and not run —
  it looks like coverage and is nothing.
- **The non-persisting test is not optional** for anything that runs on the live `Game` (#1, #2, #4, #8, #10): use
  `Game::persistsProgress()`, and ship the test that a full run leaves the saved profile **byte-identical**.
  `setPersistable(false)` (a seat that builds its own table) and the narrow commits (`commitDailyResult` /
  `commitTournamentShoe`) are siblings, not substitutes.
- **Say which mode you read.** Career `longHistory` is Regular-only; Daily / tournament / multiplayer shoes are in
  their own capped vectors (30 / 20 / 20). Reuse `include/HistoryBrowser.hpp`; do not invent a second source model.
  Anything measured "over history" is measured over a **window** — evaluate at the moment the shoe is booked and keep
  aggregates incremental so a peak survives eviction.
- **Schema (rule 6):** write new fields unconditionally, read them with a default (`j.value(key, default)` / the
  `jsonOr*` helpers). `j.value()` does **not** cover a wrong-typed key, and **nested reads are still strict** —
  `from_json(RoundRecord&)` / `from_json(HandOutcome&)` use `j.at()` for every field, and a throw there makes the
  loader relocate the whole profile and start fresh. A guard placed *after* the statement it guards is not a guard.
  A hand-authored seed profile must write every nested required key, or the app opens on the name-entry screen and
  every screenshot measures the same unrelated screen.
- **`Player::getProfile()` returns BY VALUE** — never bind it to `const auto&`.
- **Hermeticity:** any test driving a real `Game`/`Player` runs under `test_support::IsolatedHome`; never add a
  per-test HOME guard (the process-scope guard covers everything). A test that crosses a shoe boundary must control
  the deck **after** the boundary (`startNewShoe()` shuffles from the OS RNG) — re-seed with
  `startNewShoeWithSeedForTest()`/`shuffleWithSeed` for distribution-shaped assertions, inject a controlled deck where
  the test asserts exact round counts. Gate a flake-prone test with a 100+ run single-test soak, never one green run.
- **New RNG goes through the seed seam** (`Deck::shuffleWithSeed`), never a parallel engine, and never an unseeded
  statistical assertion — that is the B18/B20 flake class.
- **A string reaching `sf::Text` must be ASCII, or built as `sf::String(U"…")`/`std::u32string`.** SFML 3 decodes
  `std::string` as ANSI through `std::locale`. `isSfmlSafeAscii()` + test #326 enforce it. Do not blame the font
  before checking its cmap.
- **Layout is in world units**, derived from the view size (`GameRenderer::worldSizeOf`, `StatsDashboard::worldDrawSize`,
  `PresentationLayout`), never `window.getSize()` while drawing into the fixed 1600×900 `gameView`, and never a
  hard-coded pixel. Window pixels and world units coincide at exactly one window size.
- **On-screen verification, when it draws anything:** write a `tools/visual_check/check_<feature>.py` that prints
  PASS/FAIL from pixels. Resolve rows **by name** from `--print-layout` (never a pixel literal); crop a row's **slot**
  (`pitch/2`), not its hover **band**; crop in world units through `resizeView`'s letterbox; assert the window is alive
  (baseline ink) before trusting a 0 diff; run scripts **one at a time**; and prove the check non-vacuous by breaking
  the code and watching it go red.
- **Re-run the full suite after every commit**, and the 10× `-j8` soak before you call the round done. Never finish
  with a lower count than you started.
- **If a doc is wrong, fix the doc in the same commit.** Do not work around it silently — the next window trusts it.
- Never append `-M` to a command copied from `compile_commands.json` (it overwrites the `.o` with the dependency list).

---

## Step 4 — before you finish

- **Give the feature its `NEXT_STEPS.md` section** (fix / test / done-when), marked Resolved with its commit hashes and
  test IDs, and update the triage table's phase-0.5 row.
- **Update `IDEAS.md` in place.** Mark the idea **Built** with what shipped, what was deliberately **not** built, and
  what the feature made cheap next (the #6 Progress-tab and Daily entries are the model: status line + the remaining
  work stated as the idea). Close any **Open decision** the feature answered, and add the new ones it opened.
- **Add a §11 row for every defect the feature surfaced**, in its own commit, with its own test — the Progress tab
  found U14, the U-series screenshots found U13, the ideas round found B22. A feature round that finds nothing is
  rarer than a feature round that writes the finding down.
- **Append every decision made to CONTEXT §5's decision list**, with what was rejected and why.
- **Add a dated entry to CONTEXT §13** recording what was verified and how — including, if you corrected a claim in
  these docs, that you corrected it.
- **Tell me:** what landed, what is still open, what you would do next, and — for anything that draws — **how you
  verified it on screen** (the script, the check count, the measured numbers). A screenshot tells you *what* is on
  screen, not *why*: test a suspected cause against the artifact (font cmap, library header, layout constant) before
  writing it into §5.

## Definition of done — one feature

- [ ] The pure module exists, has no window/`Game&` dependency, is registered in `CMakeLists.txt`, and its tests went
      **red first**.
- [ ] Full suite green at the end and **at or above** the starting count; clean at `-j4` and `-j8`; the 10× `-j8` soak
      is 10 clean / 0 failing; the developer's real profile md5 is unchanged across the suite.
- [ ] A clean configure + build into a **fresh directory** exits 0 (an incremental build hides a non-compiling header).
- [ ] If it runs on the live `Game`: the byte-identical-profile test ships with it.
- [ ] If it reads shoe history: it names the mode, and reuses `HistoryBrowser`.
- [ ] If it draws: a `tools/visual_check/check_<feature>.py` prints PASS/FAIL, is proven non-vacuous, and is listed in
      that README's table; the layout is world-unit derived and survives 1600×900 / 1280×800 / 900×560.
- [ ] New profile fields follow the schema policy, and the load path still loads an older file.
- [ ] `IDEAS.md`, `NEXT_STEPS.md`, CONTEXT §5 / §11 / §13 all updated in the same round.
- [ ] Any cheating-lens surface is labelled as study and is not reachable inside a Daily.

## Hard guardrails

- **`IDEAS.md` is a menu, not a plan.** The plan is the `NEXT_STEPS.md` section the picked idea gets. Nothing else in
  the menu becomes "while I'm here" work.
- **Do not build ahead of a postponed idea.** #5, #9 and #10 are postponed (2026-11-13): no `BetPolicy` extraction
  before #2, no importable shoe / ghost type before #9, no tutorial-objective hooks before #10. A seam gets written by
  the round that needs it, which is the same rule that keeps the continuation-shoe reconstruction unwritten.
  **And #9's LIVE half is dead outright (2026-11-13), not postponed: no ghost seat, no race strip, nothing drawn
  beside the felt during play** — a shoe is a function of the actions taken on it, so two diverging lines are two
  different shoes. The comparison is **post-hoc: two replays side by side** (`IDEAS.md` #4's comparison half,
  decisions #4/#13/#14).
- **One feature per round, and #1 / #2 / #3 are each a whole round.** Merging two features into one pass is how 0.4
  got its defect list; it also makes the on-screen check meaningless, because a failure names two suspects.
- **Do not revive Feature 6** (KO / Wong Halves / Omega II). **Do not widen `GameRules`** — reuse existing fields as
  modifiers; the narrow `const GameRules&` threading is the constraint. **`AppMode` grows only by adding a value with
  its own state machine**, never ad-hoc booleans in `update()`. **No second currency, shops, cosmetics, or networking**
  (see IDEAS.md "Deliberately not proposed").
- **Do not re-litigate anything CONTEXT §6.9 cleared** — the `handActions` indexing and the settlement math are correct.
- **Do not build the continuation-shoe reconstruction speculatively.** `reshuffleWithRemainingWithSeed(played, seed)`
  gets written by the first feature that genuinely needs exact order past a reshuffle; until then, forks, codes and
  ghosts **refuse** continuation shoes.
- **Do not add a parallel game engine.** Point the existing headless `Game(true)` at the question.
- **Do not paper over a presentation problem with a headless test.** Extract the helper, assert the helper, and measure
  the drawn result with the harness — both halves, every time.
- **Do not touch the developer's real profile.** Temp `$HOME` for manual runs too; check the run log for
  `Corrupt profile … relocated` before trusting a blank or unexpected screenshot.
