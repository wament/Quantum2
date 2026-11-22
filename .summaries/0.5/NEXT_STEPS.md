# NEXT STEPS — Blackjack2 (Phase 0.5: features)

**What this file is.** The first document of the 0.5 iteration folder, and the plan. It carries two things:
**Part A** is every piece of work phase 0.4 left open, carried forward verbatim so nothing is silently
dropped; **Part B** is the 0.5 feature slate. Every item is written in the same **fix / test / done-when**
shape the 0.4 defect ledger used, so a round can be dispatched straight out of a section without a
planner re-deriving it.

**Read order for a fresh context window:**

1. `context_concise.md` — the whole project in ~12k tokens (architecture, contracts, traps, status).
2. **this file** — what to do, in what order, with the test to write for each.
3. `ORCHESTRATION.md` — how the work is executed (the two-model orchestrator: setup + usage).
4. `handoff_prompt.md` — the standing brief. Paste it into a fresh window, or feed it to
   `./hetero_orch.py --brief handoff_prompt.md`. Fill in its Step 0 block per iteration.

Companion, not in this folder: **`.summaries/0.4/IDEAS.md`** is still the **source of truth for the
feature designs** (pitch, design detail, headless test surface, edge cases, dependencies per idea). It
stays in 0.4 and is not duplicated here; Part B below points into it. `.summaries/0.4/CONTEXT.md` is the
**evidence record** for every claim — planner-only, ~75k tokens, exceeds the coder's whole window.

**Phase posture.** 0.4 was defect removal with features frozen. 0.5 is the reverse: **feature work is the
point.** What does *not* lift is the discipline — one feature per section, the test written **first** and
**confirmed red**, the full suite re-run after every step, never finish with a lower test count than you
started, one commit per milestone, headless first and `tools/visual_check/` for anything that only shows
up on screen.

---

## Measured baseline — 2026-11-16

Every number below was re-measured in this tree on 2026-11-16, not inherited from 0.4. **Re-measure them
yourself before writing any of them down again**; a doc number that is not a measurement is a liability.

| Fact | Value | How to re-check |
|---|---|---|
| Branch | `3.1`, with docs-only commits for this folder on top of the code baseline | `git rev-parse --abbrev-ref HEAD` |
| Last **code** commit | `9a29148` — the tree 0.5 starts from | `git log --oneline -1 -- src include tests CMakeLists.txt` |
| Last **gameplay** commit | `b59d7de` (milestone 4a — shoe-record share) | `git log --oneline -1 -- src include` |
| Suite | **461/461 green** in `build/` (~12 s serial) | `ctest --test-dir build -N \| tail -1` |
| Preset tree | `out/build/GCC 13.3.0 x86_64-linux-gnu` is **stale at 458** — never quote it | `ctest --test-dir 'out/build/GCC 13.3.0 x86_64-linux-gnu' -N \| tail -1` |
| Working tree | **clean** — `git status --porcelain` is empty | `git status --porcelain` |
| Developer profile | md5 `ac722a6ae5db5ebbde28fac94239fb09`, **1,460,686 bytes** | `md5sum ~/.local/share/blackjack/saves/player_profile.json` |
| 0.4 ledger state | B-series **closed**, U-series **closed** (U15 deactivated), T1/T2/MS1 closed | `context_concise.md` §9 |

**The clean tree is the baseline, and it is new.** Every 0.4 round ran with a dirty tree, which made the
orchestrator's `git status --porcelain` delta the only way to isolate a round's work. At `9a29148` that
debt is paid: `tests/test_logger.cpp` (+82, the three `[B9]` stream cases), the whole harness
(`hetero_*.py`, `.hetero.env`) and the 0.4 docs are all committed. **Keep the tree clean between rounds**
— a round that starts dirty makes `do_not_touch_clean` and `scope_respected` harder to read.

---

## Verification gate — run after EVERY step, not at the end

```bash
cd ~/Documents/Quantum2
cmake --build build -j4 && ctest --test-dir build --output-on-failure   # the shipped orchestrator gate
ctest --test-dir build -N | tail -1                                     # record the count
```

Plus, for the hermeticity clause (this is the one that keeps catching real defects):

```bash
md5sum ~/.local/share/blackjack/saves/player_profile.json   # BEFORE the suite
# … run the suite …
md5sum ~/.local/share/blackjack/saves/player_profile.json   # AFTER, vs a baseline taken OUTSIDE the suite
```

"md5 stable across a soak" is **not** sufficient: a soak compares runs to each other, so a writer that
emits identical content every run looks stable from run 1 — that is how B17's writer survived. If the md5
moved, check whether the developer ran the real app in the window before treating it as a leak; size
discriminates.

**Full gate commands** (the fast gate is for the loop, the full gate is the only thing that counts as done):

```bash
# fast — one test file, seconds
ctest --test-dir build -R 'Leak|Report' --output-on-failure
# full — the whole suite
cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure
# clean-configure — an incremental build hides a non-compiling header
cmake -B /tmp/bj_clean -S . && cmake --build /tmp/bj_clean -j8 && ctest --test-dir /tmp/bj_clean -j8
# 10× soak — the flake check
for i in $(seq 10); do ctest --test-dir build -j8 -Q > /dev/null 2>&1 || echo "FAIL run $i"; done
```

⚠ **Never run `cmake --build` concurrently with a `ctest` run against the same `build/`.**
`catch_discover_tests` re-runs the test binary; a parallel ctest still holds it mapped → `Text file busy`,
the binary gets deleted, and the next ctest reports stale results.

---
# PART A — Outstanding work carried forward from 0.4

**Read this first: 0.4 closed almost everything.** The B-series, the U-series and T1/T2/MS1 are all
Resolved, each with a fix commit and a named regression test; the suite grew 264 → **461** to carry them.
What is listed below is the complete remainder, and it is short. Two of these items (**A1**, **A8**) are
not game-code work at all — A1 is the harness, A8 is the citation table — and both are now **closed**, so
the table no longer gates anything: every row of it names a function.

**Order: A3 → A5 → A4 → A9 → the Part B slate → A2 last (it is blocked on B2).** A6 and A7 are
watch items, not tasks.

---

## A1 — Repoint the orchestrator at `.summaries/0.5/` ✅ **RESOLVED** -> archived in NEXT_STEPS.archive.md (work DONE; its own postchecks replay green 2026-11-22; the record is PHASE_LEDGER.md)
## A2 — `IDEAS.md` #4's last half: the two-replay comparison screen (milestone 4b) ⏸ **blocked on B2**

**What is left of #4.** #4 shipped the codec (`1629c0e`), the import layer (`d37a47f`), the surface
(`40bcc9b`), the Daily's one-and-done screens (`66dbd4d` + B28 `b8663a6` + `e0dbffd`) and milestone **4a**,
the shoe-record share (`b59d7de`, tests #453–#457). **Only the side-by-side comparison screen remains.**

**The design, settled 2026-11-13 — do not re-open it.** The **live ghost is dead**: a shoe is a function of
the actions taken on it, so two diverging lines are two *different shoes*, and a seat playing the other
line during play is confusion. The comparison is **post-hoc: two replays side by side**. Its two open
questions are **answered** — the transfer artifact is the `ShoeRecord` itself on the clipboard (decision
#13, built as 4a), and the screen lands **after #1 Decision Fork as milestone 4b** (decision #14).

**Why it is blocked:** the fork builds the one piece that does not exist — reconstruct a shoe, walk its
steps, **align two lines and mark where they diverge** — and then deep-link a divergence into the Replay
at that round. 4b reuses that machinery rather than paying for it twice. **Do not start it before B2
(#1 Decision Fork) lands.**

**Done when.** Two records loaded, divergence points marked, each opening that round in Replay. The
fixture (today's recorded Daily shoe) already exists, and the two-local-records version needs nothing new.

---

## A3 — The U14 coordinate defect is still live in `Replay.cpp` / `ReplayView.cpp` ✅ **RESOLVED** -> archived in NEXT_STEPS.archive.md (work DONE; its own postchecks replay green 2026-11-22; the record is PHASE_LEDGER.md)
## A4 — U15: five retired visual-check scripts, deactivated not fixed 🟡

`tools/visual_check/retired/` holds `check_menu.py`, `check_u6.py`, `check_u12_click.py`,
`check_mode_history.py`, `check_progress_tab.py`. They navigate by **hard-coded row pixels**, so every
feature that moves a menu row aims them at the wrong row. They are **parked for the post-slate suite
revamp, not deleted, and must not be run as evidence** — the U3/U11 "verified on screen" claim survived
four days on a harness clicking a `y=460` that had become the Tournament row.

**This is scheduled work, not a note:** the 0.4 README puts the rewrite **post-slate**, so it is
deliberately *not* in the Part B slate. Do it once, at the end, against the row tables the features have
moved. The template is the live scripts that resolve rows by name: `harness.py`, `check_u3_u11.py`,
`check_shoe_code.py`, `check_daily_summary.py`, `check_shoe_share.py`.

**Done when.** Each rewritten script resolves by name, is listed in `tools/visual_check/README.md`'s table,
and has been proven red by breaking the code it checks — or is deleted with a stated reason.

---

## A5 — Two test seams 0.4 named as "worth adding" and never built ✅ **SHIPPED** -> archived in NEXT_STEPS.archive.md (work DONE; its own postchecks replay green 2026-11-22; the record is PHASE_LEDGER.md)
## A6 — B9's intermittent crash: closed by attribution, not by a capture ⚪ watch item

B9 is **closed** — flush-per-record (`d6d6436`), the overlay-bounds guard (`facea14`), and the StreamLog
half locked by the three `B9 stream:` cases in `tests/test_logger.cpp` (#359–#361). The original
intermittent `R`-time crash was **attributed to the developer's own manual playtesting**, which is why it
never produced a clean record. No product-code change was made for it; the repro scaffold at
`tests/test_analytics.cpp:575` drives the reported play → quit-to-menu → dashboard flow and passes.

**The standing rule: if it reappears from ordinary play, reopen it as a new ID with a clean capture.** Do
not treat this as open work.

**Optional cheap insurance, if a spare round exists:** there is **no AddressSanitizer in the configured
build** (`CMakeCache.txt` has no `-fsanitize`; `nm build/Blackjack2 | grep -c asan_report` is 0), so the
next occurrence has no instrumentation. A one-off ASan/UBSan configure into a **separate** build dir
(never `build/` — see the gate warning above) would capture it. Note the 0.3 caveat about "~75 SFML tests
failing at exit from libdbus LeakSanitizer teardown" is **stale**, and `ASAN_OPTIONS=detect_leaks=0` is a
no-op here.

---

## A7 — `ChartPrimitives` is built, tested, and has no live consumer ⚪ do not touch

**Stale as of B4c (2026-11-20): `ChartPrimitives` now HAS a live consumer** — `GameRenderer::drawSimulationLab`
calls `chart::frame/range/isFlat/scaleX/scaleY/polyline/drawdownBands/bucketExtremes` on the world-units basis
(and `src/SimLabSurface.cpp` calls `chart::runningPeak` for the band behind the "Max drawdown" row). The file
is still **do not touch**: B4c consumes it read-only.

`IDEAS.md` #6 was **SHELVED 2026-11-13** — the whole entry, **including the Progress tab that shipped**
(the charts carry a title and a y-range caption and nothing else: no axis values, ticks, gridlines, base
line, units or legend). `include/ChartPrimitives.hpp` survives with `drawProgressTab()` as its only caller.

**Three things are settled and closed — do not re-open them:**

- **The tab stays, exactly as it is.** Asked leave / hide / remove, the user chose **leave it**: shelved on
  the roadmap, visible, **nothing touched**. Shelving is **not** licence to delete shipped UI.
- The chart hit-test layer, hover-to-inspect, the `edgeSeries` overlay and decision #11 are shelved with
  it. Decision #11 is recorded **MOOT, not answered** — and the finding that made it moot is the part to
  keep: a **top-chart** point is a recorded `ShoeRecord`, a **bottom-chart** point is a round of the shoe
  **in play**, and opening the second means leaving the table mid-shoe. **Any future chart with a click
  starts from that asymmetry, and from the axis labelling this one never had.**
- What survives the shelving: the U14 fix, the Source-vs-Scope vocabulary decision, and `HistoryBrowser`
  reuse.

**Done when.** Nothing. This row exists so a future window does not "helpfully" delete it.

---
## A8 — `IDEAS.md`'s Verified reference table is stale ✅ **RESOLVED** -> archived in NEXT_STEPS.archive.md (work DONE; its own postchecks replay green 2026-11-22; the record is PHASE_LEDGER.md)
## A9 — Open decisions to answer **before** the first commit of each idea

`IDEAS.md`'s "Open decisions" list is not homework; each one is a fork in the design, and answering it
mid-commit is how a feature lands half-built. Answer in the round's opening report, not during it.

| Idea | The decision to close first |
|---|---|
| **#3 Leak Report** | Where does it live — a new `AppMode` row, a dashboard tab, or a panel inside the existing Overview? (The project's rule prefers a mode with its own state machine; a tab is cheaper, and `Tab` is **not** the history-browser source switch — that is `enum class Source` in `include/HistoryBrowser.hpp`, cycled by the `Tab` **key** in `src/Replay.cpp`. A new `Tab` binding must check **which of the two it means**.) |
| **#1 Decision Fork** | Fork depth: one decision, or a walk? And the cut-card question — `Deck::draw()` consumes **two** cards at the cut card, so a fork at the cut is not a fork at a round. |
| **#2 Simulation Lab** | Decision **#5**: a mode, or a dashboard panel? A mode matches the project's rule; a panel is cheaper. |
| **#8 Practice Tool** | Decision **#10**: is the counting branch a **state inside the tool** (smaller, keeps the row's identity stable) or a **new `AppMode`** (what the project's rule prefers for a thing with its own machine)? |
| **#7 Achievements & Challenges** | Decision **#7**: do challenges pay out (cosmetic-only for v1 keeps the economy out of scope)? Decision **#8**: do constraint shoes feed the career aggregates and the Progress tab (current answer: **yes, tagged**)? Decision **#9**: how many challenges are active at once, and where is one chosen (one is a rule; a choice of three is a screen)? |
| **#4b comparison** | **Both answered 2026-11-13** (#13, #14) — nothing to decide, only to build. |
| **#12 six tutorial hands or twelve** | **Deferred with the postponed #10.** Do not answer it early. |

---

.clineignore currently ignores `.summaries/0.0/` … `.summaries/0.3/` and **deliberately does not ignore
`.summaries/0.4/`** — that folder is the archive and the evidence record. `.summaries/0.5/` is the live
handoff medium and is new, so it is **visible to both agents by default**, which is what we want.
`.summaries/0.4/`** — that folder is the live handoff medium and the evidence record. `.summaries/0.5/` is
**ANSWERED (2026-11-18, at `665ea41`): yes — 0.4 stays visible, and `.clineignore` is unchanged.**
The planner still reads `.summaries/0.4/CONTEXT.md` and `.summaries/0.4/IDEAS.md`, and the
forbidden-read severities stay **basename-keyed** in `hetero_metrics.py` (`FORBIDDEN_READS`), so the
coder is stopped from opening them by measurement, not by the ignore file. Repointing the harness with
`--handoff-dir` changes nothing here: the ignore file and the measurement are independent of the
resolved dir. Add `.summaries/0.4/` to `.clineignore` only if the planner demonstrably stops needing
it — it has not.
measurement, not by the ignore file. Add `.summaries/0.4/` to `.clineignore` only if the planner
demonstrably stops needing it.

⚠ **Never add a blanket `.summaries/` rule.** That is one of the five historical breaks: it made every
handoff file invisible to both agents, which is why the orchestrator appeared to "not work".
`hetero_healthcheck.py:73-85` fails the preflight if that line appears — keep it that way.

---



# PART B — The 0.5 slate (features) -> archived in NEXT_STEPS.archive.md (work DONE; its own postchecks replay green 2026-11-22; the record is PHASE_LEDGER.md)
## B1 — `IDEAS.md` #3: Leak Report — pricing your mistakes in dollars (M) — **DONE (B1b, 2026-11-19)** -> archived in NEXT_STEPS.archive.md (work DONE; its own postchecks replay green 2026-11-22; the record is PHASE_LEDGER.md)
## B2 — `IDEAS.md` #1: Decision Fork — "what would have happened" (L) -> archived in NEXT_STEPS.archive.md (work DONE; its own postchecks replay green 2026-11-22; the record is PHASE_LEDGER.md)
## B3 — The determinism harness (S) — infrastructure, not a feature -> archived in NEXT_STEPS.archive.md (work DONE; its own postchecks replay green 2026-11-22; the record is PHASE_LEDGER.md)
## B4 — `IDEAS.md` #2: The Simulation Lab, Monte Carlo (L) — ~~struck, B4c shipped 2026-11-20~~

**B4c shipped (2026-11-20) — three things, same wording as the B1b precedent.** What shipped: the Lab as a
**mode** (`AppMode::Simulation` appended 15 -> 16, `MenuOption::SimulationLab` appended 11 -> 12, the menu row
last), a setup screen (hand count from a fixed list, bet policy from `BetPolicyId`, bankroll), a progress poll
in `update()` that returns before RoundEngine, and a results screen — convergence plot through `ChartPrimitives`
on the world-units basis, realised edge, risk of ruin, expected hands to double, the variance band, hands count,
the real-time estimate and the **seed printed with the result** — every row drawn from the pure `simlab::`
surface helper, one source of truth for the screen and `tests/test_sim_lab_surface.cpp`. `setPersistsProgress(false)`
is the whole gate; a full Lab run leaves the saved profile **byte-identical**.
What was **deliberately not built**: the parallel version, "save this run" (no `simulations` array — results are
ephemeral), the #5 bet-spread designer. What is **not in the tree**: B4b's run engine (`include/Simulator.hpp`,
`src/Simulator.cpp`, `tests/test_simulator.cpp` do not exist at `8abdc9c`), so the Lab runs on `simlab::demoSummary`
and the results header says `DEMO (run engine B4b pending)` on screen; `simlab::fromResult(const SimResult&)` is
the one seam left for B4b.
**Side effect: `ChartPrimitives` gains its first live consumer here** — `drawSimulationLab` calls
`chart::frame/range/isFlat/scaleX/scaleY/polyline/drawdownBands/bucketExtremes` — so A7's "no live consumer"
row above is stale as of this round (the file is still do-not-touch; B4c consumes it read-only).
**The pitch.** "Run 50,000 hands with *these* rules and *this* bet spread — what actually happens?"
Convergence plot, realised house edge, risk of ruin, expected time to double, and the variance band you
should expect to live inside. It is the only feature in the app that answers a question about the **future**
rather than the past, and the only one that answers the question the whole app is really about: **does
counting plus Kelly actually work, and what does it feel like over 10,000 hands when you cannot sit through
10,000 hands?**

**First commit is the extraction, not the simulation.** `BetPolicy` — an interface with
`betFor(trueCount, bankroll, min, max)` — ships `Flat`, `Kelly(fraction)`, `RekoRamp`,
`BasicStrategyNoCount`. These already exist as scattered logic in `BettingHandler` and
`BasicStrategy::calculateKellyBet` / `calculateRekoBet`; **the work is extracting them behind one seam, not
writing them.** Strategy policy is separate (`BasicOnly` vs `CountAwareDeviations`) so you can measure the
cost of playing basic strategy while betting like a counter.

⚠ **Do not do this extraction early "to be useful."** It is the shared piece the postponed #5 and #9 want,
and building it ahead of #2 is scope creep with a nice name. It lands **in this round, as its own commit,
before any simulation code exists.**

**Pure module (rule 7).** `include/Simulator.hpp` / `src/Simulator.cpp` — owns N headless `Game`s, a policy,
and an aggregate `SimResult` (hands, shoes, net, realised edge, peak, max drawdown, ruin count, percentile
array, convergence series sampled every *k* hands). **No SFML types at all**, so it links into the test
binary trivially.

**Threading: start simple.** One worker thread, N games sequentially, chunked so the UI can poll progress.
The 0.3 per-instance concurrency spec describes the parallel version — **do not start there.** Sequential
is fast enough for 50k hands and removes every shared-state question.

**The test that must go red first.** A fixed seed reproduces a `SimResult` **exactly, bit for bit**. Flat
betting over a very large run converges to the theoretical edge within a stated, generous band — with the
seed fixed so it is deterministic, **not flaky**. Ruin detection, stop conditions, and policy boundaries
(never below `MINIMUM_BET`, never above `MAXIMUM_BET`, never above bankroll). And **a simulated run leaves
the saved profile byte-identical.**

**The gotchas that will bite:**

- **Per-round disk writes will stall this.** The autosave is gated to `AUTO_SAVE_EVERY_HANDS = 5`, so a
  50,000-hand run writes the profile 10,000 times. The structural answer is `setPersistsProgress(false)` —
  which gates the write, history **and** achievement paths together — **not** a tighter cadence, and not a
  per-path conditional. A per-path conditional is exactly how this goes wrong.
- **Determinism is mandatory, through the app's own seam.** Every run takes a seed **and prints it**, so a
  result can be re-run or argued about. Seed with `Deck::shuffleWithSeed`; a second RNG means the Lab
  measures a shoe the game cannot produce.
- **A long headless soak is precisely how you fall off the end of a shoe.** `Deck::draw()` guards both empty
  cases, so the soak ends the shoe instead of crashing — the sim must treat a shoe end as a **stop
  condition**, not an error.
- **Speed vs realism.** A sim that never pauses plays faster than a human. Report hands **and** an estimated
  real-time equivalent, or the numbers mislead about how long this takes to live through.
- **Results are ephemeral by default.** "Save this run" would be a `simulations` array on the profile under
  the schema policy — and is probably unnecessary.

**Answer first (A9):** decision #5 — a mode (`AppMode::Simulation`) or a dashboard panel? Leaning **mode**,
which matches the project's rule. And: is the Lab on the main menu, or tucked behind the dashboard as
"advanced"? It is the most powerful thing in the app and the least game-like.

**Done when.** All of B1's done-when, plus the byte-identical-profile test, plus the results screen's tab
## B5 — `IDEAS.md` #8: Practice Tool — counting *or* basic strategy (S) -> archived in NEXT_STEPS.archive.md (work DONE; its own postchecks replay green 2026-11-22; the record is PHASE_LEDGER.md)
## B6 — `IDEAS.md` #7: Achievements *and* Challenges (M) — ~~struck, B6a (module) + B6b (queue/screen/phrase) shipped 2026-11-21~~ -> archived in NEXT_STEPS.archive.md (work DONE; its own postchecks replay green 2026-11-22; the record is PHASE_LEDGER.md)
# Testing strategy for 0.5 — the seam, from the other side

0.4's thesis was that the suite was fully green while the game carried user-visible defects, because the
headless contract deliberately excludes the layers they lived in: **mode lifecycle + persistence
integration, HUD state lifetime, and strings inside `draw*()`.** The logic underneath was correct in every
case. 0.5 writes features **into those same untested layers**, so the seam is the risk, not the maths.

Three habits, and they are the whole strategy:

1. **The pure module first, and its tests red first.** Every feature in the slate names one (`ActionEV`,
   `DecisionFork`, `Simulator` + `BetPolicy`, the `HUDState` mask, `Challenge`). A new module goes in
   `include/` with **no SFML window type and no `Game&`**, so a test TU can reach it. That is why
   `ReplayLayout`, `PresentationLayout`, `ChartPrimitives`, `HistoryBrowser`, `ModeStatsLabels` and
   `LayoutDump` exist.
2. **Register every new test file in `CMakeLists.txt`.** The suite is **one** Catch2 binary,
   `Blackjack2Tests`, with an **explicit source list — not a glob.** A test TU that is not registered is not
   built and not run: it looks like coverage and is nothing.
3. **Both halves, every time.** Assert the helper headlessly **and** measure the drawn result with
   `tools/visual_check/`. Never paper over a presentation problem with a headless test, and never treat a
   screenshot as understanding — it tells you *what*, not *why*.

**Prove every check non-vacuous.** A check that has only ever reported 0 is indistinguishable from one
pointed at empty space. Break the code and watch it go red. This project has been burned by it: the U3/U11
"verified on screen" claim survived an audit and a ledger row for four days on a harness clicking a
hard-coded `y=460` that had become a different menu row.

**Headless driving:** `Game(true)` + `setDeck(...)` / `startNewShoeWithSeedForTest()` /
`startSessionWithSeedForTest()` + the `*ForTest()` accessors. No display, no audio device, no filesystem
outside the isolated temp `$HOME`.

**On-screen driving** (verified on this machine: `Xvfb` ✔, ImageMagick `import` ✔, `xwd` ✔, `convert` ✔,
python3 + `python-xlib 0.33` ✔; **`xdotool` ✘ and `scrot` ✘ are NOT installed** — input is raw XTEST via
python-xlib):

```bash
Xvfb :97 -screen 0 1600x1024x24 >/dev/null 2>&1 &
DISPLAY=:97 stdbuf -oL ./build/Blackjack2 > /tmp/run.log 2>&1 &
DISPLAY=:97 import -window root /tmp/shot.png
```

Rules: resolve rows **by name** from `Blackjack2 --print-layout[=WxH]` (never a pixel literal); crop a row's
**slot** (`pitch/2`), not its hover **band**; crop in **world** units through `resizeView`'s letterbox;
assert the window is alive (baseline ink) before trusting a 0 diff; run the scripts **one at a time** (two
instances on one display capture each other and every diff reads 0). Screenshots land in
`tools/visual_check/shots/` (git-ignored); override with `BJ_SHOTS` / `BJ_REPO` / `BJ_BIN`.

---
# Definition of done — one 0.5 feature

- [ ] The pure module exists, has no window / `Game&` dependency, is registered in `CMakeLists.txt`, and its
      tests went **red first**.
- [ ] Full suite green at the end and **at or above** the starting count (461 at the time of writing); clean
      at `-j4` **and** `-j8`; the 10× `-j8` soak is 10 clean / 0 failing; the developer's real profile md5 is
      unchanged across the suite.
- [ ] A clean configure + build into a **fresh directory** exits 0 — an incremental build hides a
      non-compiling header.
- [ ] If it runs on the live `Game`: the **byte-identical-profile** test ships with it.
- [ ] If it reads shoe history: it **names the mode**, and reuses `HistoryBrowser`.
- [ ] If it draws: a `tools/visual_check/check_<feature>.py` prints PASS/FAIL, is **proven non-vacuous**, and
      is listed in that README's table; the layout is **world-unit derived** and survives 1600×900 /
      1280×800 / 900×560.
- [ ] New profile fields follow the schema policy (write unconditionally, read with `j.value(key, default)`),
      and the load path still loads an older file.
- [ ] Every new string reaching `sf::Text` is ASCII, or built as `sf::String(U"…")` (U13).
- [ ] Any cheating-lens surface is **labelled as study** and is not reachable inside a Daily.
- [ ] `IDEAS.md` (mark the idea **Built**, in place: what shipped, what was deliberately **not** built, what
      the feature made cheap next), this file, and the 0.4 ledgers' §11-equivalents are updated **in the same
      round**.
- [ ] The tree is **clean** at the end of the round.

---

# Explicitly out of scope for 0.5

- **No `BetPolicy` extraction ahead of #2, no importable-shoe / ghost plumbing ahead of #9, no
  tutorial-objective hooks ahead of #10.** #5, #9 and #10 are postponed with their designs intact. A seam gets
  written by the round that needs it.
- **#9's live half is DEAD, not postponed:** no ghost seat, no race strip, nothing drawn beside the felt
  during play. A shoe is a function of the actions taken on it, so two diverging lines are two *different*
  shoes. Comparison is **post-hoc: two replays side by side.** Do not re-open it as a copy question.
- **Do not revive Feature 6** (KO / Wong Halves / Omega II counting). The app's identity is Reko + Kelly, and
  a fourth counting style multiplies the surface of every count-dependent readout.
- **Do not treat #6's shelving as licence to delete shipped UI.** The Progress tab stays, exactly as it is.
- **Do not widen `GameRules`** — reuse existing fields as modifiers; keep the narrow `const GameRules&`
  threading.
- **`AppMode` grows only by appending a value with its own state machine** — never ad-hoc booleans in
  `update()`. Same for `ShoeMode`, `MenuOption` and `Tab`: **append, never insert** — persisted integers and
  the tab cycle depend on the numeric order, and every range bound must name the **last** enum value (a
  `ShoeMode` bound at `Multiplayer` silently rewrote saved `Imported` records to `Regular`).
- **Do not build the continuation-shoe reconstruction speculatively.** Until a feature genuinely needs exact
  order past a reshuffle, forks, codes and comparisons **refuse** continuation shoes.
- **Do not add a parallel game engine, and do not add a second RNG.** Point the existing headless `Game(true)`
  at the question; seed through `Deck::shuffleWithSeed`.
- **No second currency, shops, cosmetics, or real-time multiplayer networking.**
- **Do not re-litigate anything 0.4 cleared:** the `handActions` flat indexing is correct (seats act strictly
  in order, so any slot after the current one is empty), and the settlement math is correct. Clearing it is a
  finding, not a fix.
- **Do not correct history.** `.summaries/0.4/CONTEXT.md`, `first_handoff.md` and `LEDGER.md` are the record
  of what was true when written and stay **byte-identical**; `LEDGER.md` is appended by the orchestrator,
  never by an agent. Editing a stale number in a historical file is a scope violation, not a fix.
- **Do not invent a number.** If a claim you are about to write is not a measured value, measure it first
  (`ctest -N`, `git rev-parse HEAD`, `md5sum`).
- **Do not touch the developer's real profile.** Temp `$HOME` for manual runs too; check the run log for
  `Corrupt profile … relocated` before trusting a blank or unexpected screenshot.

---

# Document audit log -> archived in NEXT_STEPS.archive.md (work DONE; its own postchecks replay green 2026-11-22; the record is PHASE_LEDGER.md)
