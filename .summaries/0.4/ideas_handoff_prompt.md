# IDEAS HANDOFF PROMPT — Blackjack2 (feature rounds built from `IDEAS.md`)

You are building **one feature** in Blackjack2 (C++17 game / C++20 tests, SFML 3, CMake, Catch2 v3.6.0), a desktop
blackjack teaching simulator. Phase 0.4 (QA hardening) is closed; this is feature work, and the backlog is
`.summaries/0.4/IDEAS.md`. **One round = one feature.**

> **This is the FEATURE prompt** — the reusable twin of `handoff_prompt.md`, which serves the 0.4 **defect** ledger.
> Same steps, same verification gate, same discipline, pointed at `IDEAS.md`. Fill in Step 0, paste, run. It is written
> to serve any of the ten ideas without being rewritten: the per-idea table under Step 0 is where the round is chosen.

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

- Suite **424/424** green (~15s serial; clean at `-j4`/`-j8`, 10-run `-j8` soak 10 clean / 0 failing), code HEAD
  `5ec2ff7`; configure + build clean (warnings only — the pre-existing implicit-`this` deprecation in
  `GameRenderer.cpp`'s `modeTable()` lambdas). The suite is hermetic: `test_support::ProcessHomeIsolation` covers every
  process, and the developer's real profile md5 is stable across a suite run.
- **`IDEAS.md` is the single feature ledger and the source of truth for it** — ten ideas, the rules every idea
  inherits (1–8), the Build order, the Verified reference table, and the Open decisions. It absorbed the 2026-11-12
  review of itself, so there is no second layer to read. Its citations were checked at HEAD `8a1ae19` / **416/416**.
- **Built already, so do not rebuild it:** `#6` ships as the dashboard's **Progress** tab; the **Daily Challenge** half
  of `#4` ships. The seams below exist, are tested, and are the shared wins the list depends on:
  `Game::persistsProgress()` (rule 5) · `include/HistoryBrowser.hpp` (rule 4's source model) ·
  `include/ChartPrimitives.hpp` (chart geometry) · `include/PresentationLayout.hpp` (menu/list/hand layout, world
  units) · `include/LayoutDump.hpp` + `Blackjack2 --print-layout` (the row geometry the renderer draws, for the
  harness) · `Deck::shuffleWithSeed` / `shuffleShoe` (rule 3's portable seed) · `test_support::IsolatedHome` ·
  `tools/visual_check/` (six measured scripts).
- **Nothing in CONTEXT §11 is Open.** 0.4's defect work is closed; a feature round that finds a defect gives it a new
  ID (B28, U15, …) and a row, and fixes it in its **own** commit — it does not fold a defect into the feature commit.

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

### Prefill per idea — copy one row into Step 0

The exact first assertions live in that idea's own **§Headless test surface**; the column points at it, it does not
replace it. "Rules" are the `IDEAS.md` rules that constrain this idea, at minimum.

| # | `Feature this round:` | Rules it inherits | Blocked by (Open decisions) | First red test (see that idea's §Headless test surface) | Draws anything? |
|---|---|---|---|---|---|
| 4 | `#4 Shoe Codes — encode/decode + checksum (S)` | 1, 2, 3, 6, 8 | #2 do codes leave the app? · #3 the Daily comparison half? | a code round-trips to the exact shoe; a corrupted code is **rejected**, not silently reseeded; a continuation shoe refuses to encode | a code entry/display surface |
| 3 | `#3 Leak Report — EV-priced mistakes (M)` | 4, 6, 7 | none | the EV table prices a known deviation list to the cent, over the **named** history; the report's numbers derive from the same table the HUD reads | yes — the report screen |
| 1 | `#1 Decision Fork — what would have happened (L)` | 1, 2, 5, 8 | #1 which flagship? (the cheating-lens label is settled by rule 8) | reconstruct a recorded shoe from its seed, fork at a real decision point, assert the alternative line's outcome; **refuses to fork past a reshuffle**; a run leaves the profile byte-identical | yes — the fork screen |
| — | `Determinism harness (infrastructure, S)` | 3 | none | every seed-dependent test pins its shoe through `Deck::shuffleWithSeed`; a pinned shoe reproduces a hard-coded card order | no |
| 2 | `#2 Simulation Lab — Monte Carlo (L)` | 1, 3, 5, 8 | #4 a mode or a dashboard panel? | `BetPolicy` extracted from `BettingHandler` and asserted pure; N runs on a **pinned** seed are deterministic, and any distribution assertion is seeded, never OS-RNG | yes — the lab surface |
| 8 | `#8 Count-Only Drill Mode (S)` | 5, 7 | none | the HUD filter shows the count and nothing count-adjacent; a drill run leaves the profile **byte-identical** | yes — the drill screen |
| 7 | `#7 Achievements → Challenges (M)` | 6, 7 | #6 do challenges pay out? | each challenge predicate fires on a scripted run and refuses on a near-miss; a challenge over per-mode aggregates reads the **named** mode | yes — the challenge list |
| 5 | `#5 Bet Spread Designer (L)` | 5, 6 (+ #2's `BetPolicy`) | — | a spread applied to a pinned shoe yields the exact wager per shoe-count state; an invalid spread is rejected at edit time | yes — the editor |
| 9 | `#9 Ghost Rival (M)` | 1, 2, 8 (+ #4's codes, #6's primitives) | #5 a race or a study? | replaying a recorded shoe's line reproduces its outcomes; a ghost **refuses a continuation shoe**; deltas derive from the stored records | yes — the ghost screen |
| 10 | `#10 Onboarding Campaign (L)` | 5, 7 | #7 six tutorial hands or twelve? | the scripted step machine advances only on the required action and cannot be skipped; a campaign run leaves the profile byte-identical | yes — every campaign screen |

**Build order, if the choice is open:** `#4 → #3 → #1 → determinism harness → #2 → #8 → #7 → #5 → #9 → #10`.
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
- current test count and pass/fail (baseline **424/424**; never finish with a lower count than you started);
- **the reference-table rows your idea builds on, re-verified against source** — the table was checked at `8a1ae19`
  (suite 416) and a citation's half-life is one feature; name the function, not the line, in anything you write down;
- which `IDEAS.md` **Open decisions** block this feature, and the answer you propose for each;
- the **pure helper** you will extract (module, functions, what it does not depend on) and the **test that must go red
  first** — say what it asserts and why it fails before the code exists;
- your milestone breakdown (each = one commit) and the on-screen check the feature needs, if it draws anything.

Calibration: the suite grew 316 → 378 → 395 → 416 → **424** as tests landed with each change, and §11 has nothing Open,
so any prompt text that still names B-series defects or U1–U14 as open is stale. Citations stay trustworthy until the
**code** moves, not until the docs do — if `git status` is clean and `git log --oneline -- include src tests
CMakeLists.txt` shows no code change since the state line above, trust the table and spend the effort on the idea's
own design detail. If code has landed since, re-verify the sites you are about to touch. Test **IDs** shift when tests
are inserted (the suite is at 424; §13's older entries cite pre-shift IDs) — use `ctest -N` for current numbers.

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
