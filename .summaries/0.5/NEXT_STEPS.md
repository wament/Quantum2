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
