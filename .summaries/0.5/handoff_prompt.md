# HANDOFF PROMPT — Blackjack2, phase 0.5

**What this is.** The standing brief for a Blackjack2 round. Paste it into a fresh context window, or point
the orchestrator at it (`--brief handoff_prompt.md`) and the planner reads it as its first input. It is
written to be used **many times over the life of the phase** — once per iteration, per feature, per
context window — without being rewritten. The only part that changes between iterations is **Step 0**.

> **This is the GAME brief** — it tells a planner/coder pair what to build. For work on the
> **harness** (the `hetero_*.py` tools, the queue, the gates, triaging a round), paste
> **`.summaries/0.5/hetero_maintainer_prompt.md`** instead: same discipline, same measure-before-
> touching ritual, plus the traps and the gates. Do not mix them — a harness window that starts
> editing C++ is a round with two suspects.

**Phase 0.5 is the feature phase.** 0.4 (QA hardening) is closed: the B-series, the U-series and T1/T2/MS1
are all Resolved with fix commit + named regression test, and the suite is **461/461**. 0.5 builds features,
and carries the short list of things 0.4 left open.

---

## How to use this prompt over many iterations

**The loop, every time:**

1. **Fill in Step 0** (below) with the one item you are doing. One item. Not two.
2. **Paste** the whole file into a fresh window — or run
   `./hetero_orch.py "<the Step 0 goal, one line>" --brief handoff_prompt.md --verify --strict`.
3. **The agent does Steps 1→4 in order.** It reads, it measures, it reports state **before** writing code,
   it waits for your go-ahead, then it works, then it reports.
4. **At the end of the round, update the docs in the same commit** — `NEXT_STEPS.md` (strike the item,
   record what shipped and what was deliberately not built), `IDEAS.md` (mark the idea **Built**, in place),
   `context_concise.md` (any contract or trap the round discovered), and this file's **State right now**
   numbers.
5. **Commit.** Leave the tree clean.
6. **Next iteration:** open a **fresh** window, re-read Step 0, and start again. A fresh window is the point
   — the files are the memory, which is why they must be honest.

**Three rules about using it, earned the hard way:**

- **Never trust the numbers in it.** They are a snapshot from 2026-11-16. Step 2 exists to re-measure them,
  and Step 2 runs **before** any code. A stale prompt reproduces stale assumptions in a window that has no
  way to check them — 0.4 lost real rounds to exactly that.
- **One item per round.** Two features in one pass is an untestable merge, and it is literally how 0.4 got
  its defect list. It also makes an on-screen check meaningless, because a failure names two suspects.
- **If the round finds the prompt wrong, fix the prompt in the same commit.** A silent workaround is how a
  stale claim survives.

---

## Autonomous orchestration framework (how this run is executed)

Full setup and usage: **`.summaries/0.5/ORCHESTRATION.md`**. The essentials:

- This plan is carried out by the **heterogeneous Cline orchestrator** (`hetero_orch.py`), not a single model.
- **Planner** = Strata on GPU0 (`localhost:8080`) — `swift-1.5-iq3_s`, 262,144 ctx, **vision** + mmproj,
  `--kv int8 --kv-resident 32768`, config `~/.cline-planner`. Reads this prompt and the ledgers, runs in
  **plan mode** (`-p`), and writes the work order **`.summaries/0.5/TASK.md`**. Screenshot/vision analysis
  happens here.
- **Coder** = Strata on GPU1 (`localhost:8787`) — `qwen3.8-flash-next-coder-iq1_m`, **65,536 ctx,
  text-only** (no `--vision`), `--kv q4_0 --kv-resident 32768`, config `~/.cline-worker`. That is
  **~60,705 usable** after Cline's 4,831-token prompt, so it must read `.summaries/0.5/TASK.md` **first** —
  `CONTEXT.md` (~75k tokens) exceeds its whole window and the request dies HTTP 400; `NEXT_STEPS.md` (~24.5k)
  and `IDEAS.md` (~34.4k) fit but spend most of its room, so open them only when `TASK.md` says to. It writes
  `.summaries/0.5/RESULT.md` back to the planner. `context_concise.md` (~12k) is the one big doc it may read.
- **Handoff is file-based**: planner writes `TASK.md`; the coder reads it and answers in `RESULT.md`. No live
  model-to-model calls — this keeps the handoff inspectable, resumable and independent of context-window
  limits. **`--workers` defaults to 1**; 2 only when `TASK.md` carries explicit `## Chunk N` headings.
- **Measurement**: each round appends one JSON line to `.summaries/0.5/METRICS.jsonl` (`hetero_metrics.py`) —
  six hard checks: `gate_passed`, `test_count_not_lower`, `scope_respected`, `scope_complete`,
  `do_not_touch_clean`, `no_forbidden_reads`; `--strict` makes a failure change the exit code.
- **`## Files in scope` is enforced in both directions.** `scope_respected` fails an edit outside the declared
  set; `scope_complete` fails a declared **literal** file the round never changed. So name **every** file you
  expect to be written, one bullet each — a two-file job that declares one file and writes one is a PASS, and
  a job that declares two and writes one is a **FAIL**. Globs (`tests/**`) are satisfied by any matching edit
  and are never demanded by name.
- **Every path in `## Do NOT touch` must be a full repo-relative path that exists.** A guard naming a bare
  filename while the real file is nested watches nothing: `git status --porcelain -- <nowhere>` prints
  nothing, so the vacuous guard votes CLEAN and inflates the `do_not_touch_clean` number.
- **Run sequence:** `export PATH="$HOME/.local/bin:$PATH"` → `set -a; source .hetero.env; set +a` →
  `./hetero_setup.py` → `./hetero_healthcheck.py` → `./hetero_orch.py "<task>" --verify --strict`; the
  default `--check-cmd` is `cmake --build build -j4 && ctest --test-dir build --output-on-failure`. Add
  `--vision "<script>"` for screenshots. **Keep the suite green every round.**
- **The handoff dir is resolved, not fixed.** `hetero_lib.handoff_dir()` is the single source of truth
  (default `.summaries/0.5`); `HETERO_HANDOFF_DIR` and `hetero_orch.py`'s `--handoff-dir DIR` repoint it,
  and the value is fixed once in `main()` before the first `M.baseline()`, so a round cannot straddle two
  dirs. Every handoff path is built through `hetero_lib.handoff_path()`, `hetero_metrics.ALWAYS_ALLOWED`
  is derived from the resolved dir (`_always_allowed()` over `HANDOFF_ARTIFACTS`), and
  `is_handoff_medium()` exempts the artifact names under any `.summaries/<dir>/`. `FORBIDDEN_READS` stays
  keyed by **basename**, so `.summaries/0.4/CONTEXT.md` remains planner-only while staying off-limits to
  the coder by name. `hetero_healthcheck._probe_handoff()` AST-scans for a surviving hard-coded handoff
  string. A1 is closed (A1a `07cf679`, A1b the docs) — do not hand-edit 0.4's files either way.
- The five historical breaks this framework fixed are recorded once in `hetero_README.md` and
  `ORCHESTRATION.md` §9 — read them rather than re-deriving them.

---

---

## State right now (edit the numbers at the top of every round)

Measured **2026-11-18**. Re-measure every one before quoting it: `git rev-parse --short HEAD`,
`ctest --test-dir build -N | tail -1`, `md5sum ~/.local/share/blackjack/saves/player_profile.json`.

- Test suite is **461/461 green** in `build/` (~12 s serial; clean at `-j4` and `-j8`; 10-run `-j8` soak
  10 clean / 0 failing). `ctest --test-dir build -N | tail -1` → `Total Tests: 461`. The preset tree
  `out/build/GCC 13.3.0 x86_64-linux-gnu` is **stale at 458** — never quote its number.
- Branch **`3.1`**, with docs-only commits for this folder on top of the code baseline. HEAD reads
  **`19a32c5`** (measured at this round's start: `git rev-parse --short HEAD`); last **code** commit
  **`9a29148`**; last **gameplay** commit **`b59d7de`** (milestone 4a — shoe-record share). A higher HEAD
  than `9a29148` is docs/harness, not code; the code baseline is `9a29148`. The A8a audit point is
  **`7fd9e4b`**; A8b applies it at `19a32c5`.
- Working tree **dirty at round start** — `.summaries/0.5/LEDGER.md` and `.summaries/0.5/TASK.md` are
  pre-dirty because the orchestrator writes them before the round begins. That is not this round's doing;
  `scope_complete` judges by content hash for exactly this reason. Keep **`.summaries/0.4`** clean:
  `git status --porcelain -- .summaries/0.4` must print nothing.
- Developer profile `~/.local/share/blackjack/saves/player_profile.json` → md5
  **`ac722a6ae5db5ebbde28fac94239fb09`**, **1,460,686 bytes**, unchanged across a suite run.
- 0.4's ledgers are **closed**: B-series, U-series, T1/T2/MS1 all Resolved. **U15 is Deactivated, not
  fixed.** B9 is closed by attribution (the intermittent crash came from the developer's own manual
  playtesting); standing rule: if it reappears from ordinary play, reopen as a **new ID with a clean capture**.
- 0.5 slate: **#4 BUILT**, **#6 SHELVED** (the whole entry, Progress tab included — the tab stays, nothing
  touched). Next up **#3 Leak Report**. Then **#1 Decision Fork** → the determinism harness → **#2
  Simulation Lab** → **#8 Practice Tool** → **#7 Achievements & Challenges** → **#4b** (the two-replay
  comparison, blocked on #1). **#5, #9, #10 postponed; #9's live half is DEAD.**

---

## What is left — choose Step 0 from here

**Part A (carried from 0.4)** — `.summaries/0.5/NEXT_STEPS.md` Part A:

| Item | What | Size | Gate |
|---|---|---|---|
| **A1** | **DONE** — repoint the orchestrator at `.summaries/0.5/`: `hetero_lib.handoff_dir()` as the single source of truth, `--handoff-dir DIR`, derived `ALWAYS_ALLOWED` + `is_handoff_medium`, healthcheck probe 7, selftest controls. A1a `07cf679`, A1b the four docs | S | closed — do not reopen |
| **A8** | **DONE — A8a `7fd9e4b` audit, A8b applied at `19a32c5`**: 28-row audit (17 TRUE / 9 DRIFTED / 2 FALSE), all 11 non-TRUE rows applied, every table citation now names a function | S | closed — do not reopen |
| **A3** | The U14 coordinate defect is live in `Replay.cpp` / `ReplayView.cpp` (9 `window.getSize()` reads) | M | **before B2** — the fork and 4b both live in Replay |
| **A5** | Two test seams 0.4 named and never built: per-screen layout-overlap; "state field written, never cleared" | S | **before B1** |
| **A4** | U15: rewrite the five retired pixel-driven visual-check scripts | M | **post-slate** |
| **A9** | Answer the open decision for the idea you are about to build | S | **before that idea's first commit** |
| A2 | #4 milestone 4b — the two-replay comparison screen | M | **blocked on B2** |
| A6 | B9's intermittent crash — watch item; reopen only with a clean capture | — | not work |
| A7 | `ChartPrimitives` has no live consumer — **do not touch, do not delete** | — | not work |
| A10 | `.clineignore` and the 0.4 folder — decide once | S | at the start |

**Part B (the 0.5 slate)** — one feature per round, in this order:

| Order | Item | Size | Section |
|---|---|---|---|
| 1 | **#3 Leak Report** — pricing your mistakes in dollars | M | **B1** — first up, self-contained, best value-to-effort |
| 2 | **#1 Decision Fork** — "what would have happened" | L | **B2** — the flagship; needs A3 first |
| 3 | The determinism harness | S | **B3** — infrastructure; retires the shuffle-flake class |
| 4 | **#2 Simulation Lab** (Monte Carlo) | L | **B4** — opens with the `BetPolicy` extraction as its own commit |
| 5 | **#8 Practice Tool** — counting *or* basic strategy | S | **B5** — a rename + a chooser + a mask over `HUDState` |
| 6 | **#7 Achievements *and* Challenges** | M | **B6** — two evaluators over one feed |
| 7 | **#4b** the two-replay comparison | M | **A2** — reuses B2's divergence machinery |

---

## Step 0 — this iteration (fill this in, then paste)

```
ITEM:            <e.g. A1 | B1 (#3 Leak Report) | B2 (#1 Decision Fork)>
GOAL (one line): <what the round must produce>
MILESTONES:      <each = one commit; pure module + tests → wiring → surface → on-screen check>
FILES IN SCOPE:  <every file this round will write, one bullet each — scope_complete FAILS a
                  declared file that is not changed>
DO NOT TOUCH:    <full repo-relative paths that exist>
OPEN DECISIONS:  <the IDEAS.md decision(s) this item forces, and the answer you propose>
FIRST RED TEST:  <the test that must fail before the code exists, and why it fails>
VISION:          <the tools/visual_check/ script this round needs, if it draws anything>
```

**A8 is CLOSED — write no A8 Step 0 block.** A8a audited the table at `7fd9e4b` (28 rows: 17 TRUE / 9 DRIFTED / 2 FALSE); A8b applied all 11 non-TRUE rows and rewrote the rest to name functions at `19a32c5`.
The next item is **A3** (the Replay coordinate basis) — see `NEXT_STEPS.md` §A3; answer no A9 decision while the table is open.

---

## Step 1 — read these, in this order, before touching code

All live in `.summaries/0.5/` on branch `3.1`. (`master` is a frozen checkpoint at `380da26` and does **not**
contain them — if they are missing, you are on the wrong branch.)

1. **`context_concise.md` — all of it.** The whole project in ~12k tokens: architecture map (§3), the
   persistence and data model (§4), the rules every change inherits (§5), conventions (§6), the environment
   traps and recipes (§7), the working contract (§8), what 0.4 cleared as *not* bugs (§10), the decisions
   digest (§11), and the rows 0.5 builds on (§16). This is the one large document a coder may read whole.
2. **`NEXT_STEPS.md` — the Verification gate, then Part A, then the section you are building.** Each item is
   fix / test / done-when. The gotchas listed under your item are the ones that will bite you.
3. **`.summaries/0.4/IDEAS.md` — the chosen idea, end to end**: Pitch → Why this app → The experience →
   Design detail → Implementation sketch → **Headless test surface** → Edge cases & gotchas → Dependencies →
   Open questions → Where it grows. Then **Build order**, **Open decisions**, and the **Verified reference
   table** rows your idea touches.
4. **`IDEAS.md` — "The rules every idea inherits" (rules 1–8), all eight.** They are properties of the
   current tree, not preferences: a shoe is its seed (1) · a seed describes a *fresh* shoe, a continuation
   shoe is a different object (2) · a seed means the same shoe on every machine, so new RNG goes through
   `Deck::shuffleWithSeed` (3) · any surface reading shoe history must say **which mode** it reads (4) · a
   session that must not touch the career profile says so with `Game::persistsProgress()` (5) · the schema
   policy (6) · extract the helper, then test it (7) · the reconstruct-past-shoe power is a **cheating
   lens**, must be labelled study, and is never usable inside a Daily (8).
5. **`ORCHESTRATION.md` — §1, §4, §5, §7** if you are driving the harness; the whole thing if you are
   changing it.
6. **`.summaries/0.4/CONTEXT.md` §13 (Document audit log), newest entries first** — what has actually been
   verified and how, and which claims are load-bearing. It is where a "verified on screen" claim has already
   been found void once. **Planner only: ~75k tokens. A coder opening it dies HTTP 400.**
7. **`tools/visual_check/README.md` — if the feature draws anything.** Its traps are the cheap way to avoid
   re-deriving them: run one script at a time; navigate by clicking the row the renderer draws; crop in
   **world** units; a seeded profile must write every nested required key.

---

## Step 2 — establish real state, do not trust the docs blindly

The docs are a point-in-time snapshot. Before coding:

```bash
git status && git --no-pager log --oneline -3
ctest --test-dir build -N | tail -1                       # the gate's directory
cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure
md5sum ~/.local/share/blackjack/saves/player_profile.json # before AND after the suite
Blackjack2 --print-layout=1600x900 | head                 # the row table, if you draw rows
```

Then report back, **BEFORE writing any code**:

- current test count and pass/fail (baseline **461/461**; never finish with a lower count than you started);
- **the reference-table rows your idea builds on, re-verified against source** — the table was re-audited row by row
  by A8a at `7fd9e4b` and applied by A8b at `19a32c5` (suite 461); see `.summaries/0.5/EVIDENCE.md` §A8a/§A8b. A citation's half-life is one feature. **Name the function, not the line,** in
  anything you write down;
- which `IDEAS.md` **Open decisions** block this feature, and the answer you propose for each;
- the **pure helper** you will extract (module, functions, what it does *not* depend on) and the **test that
  must go red first** — say what it asserts and why it fails before the code exists;
- your milestone breakdown (each = one commit) and the on-screen check the feature needs, if it draws;
- **the byte-identical-profile test**, if the feature runs on the live `Game` — name it now.

**Calibration.** The suite grew 264 → 303 → 316 → 325 → 378 → 395 → 416 → 424 → 435 → 440 → 444 → 452 → 457
→ **461** as tests landed with each change, and 0.4's §11 has nothing Open, so any prompt text that still
names B-series defects or U1–U14 as open is stale. Citations stay trustworthy until the **code** moves, not
until the docs do: if `git status` is clean and `git log --oneline -- include src tests CMakeLists.txt` shows
no code change since the state line above, trust the table and spend the effort on the idea's own design. If
code has landed since, re-verify the sites you are about to touch. Test **IDs** shift when tests are inserted,
and the shift is not uniform across citations made on different dates — treat IDs as **provenance, not
addresses**, locate a test by its **name**, and get current numbers from `ctest -N`.

## Step 3 — working rules

- **One feature per round.** It gets its own `NEXT_STEPS.md` section and its own commits: **pure module +
  tests first, then the wiring, then the surface, then the on-screen check.** Do not start a second idea
  inside the same pass, and do not "while I'm here" a change that belongs to another idea.
- **Test first, and prove it red.** The idea's §Headless test surface is the list. A test that passes before
  the code exists is vacuous — a check that has only ever reported 0 is indistinguishable from one pointed at
  empty space. Break the code and watch it go red, then restore it.
- **Headless-first.** `Game(true)` + `setDeck(...)` / `startNewShoeWithSeedForTest()` + the `*ForTest()`
  accessors; no display, no audio device, no filesystem outside the isolated temp `$HOME`. New pure modules go
  in `include/` with **no SFML window type and no `Game&`**, so a test TU can reach them (that is why
  `ReplayLayout`, `PresentationLayout`, `ChartPrimitives`, `HistoryBrowser`, `ModeStatsLabels` and
  `LayoutDump` exist).
- **Register every new test file in `CMakeLists.txt`.** The suite is one Catch2 binary with an **explicit
  source list, not a glob.** A test TU that is not registered is not built and not run — it looks like
  coverage and is nothing.
- **The non-persisting test is not optional** for anything that runs on the live `Game` (#1, #2, #4b, #8):
  use `Game::persistsProgress()`, and ship the test that a full run leaves the saved profile
  **byte-identical**. `setPersistable(false)` (a seat that builds its own table) and the narrow commits
  (`commitDailyResult` / `commitTournamentShoe`) are siblings, not substitutes.
- **Say which mode you read.** Career `longHistory` is Regular-only; Daily / tournament / multiplayer shoes
  are in their own capped vectors (30 / 20 / 20). Reuse `include/HistoryBrowser.hpp`; do not invent a second
  source model. Because the caps evict, a measure "over history" is a measure over a **window** — evaluate at
  booking time, keep aggregates incremental so a peak survives eviction.
- **A mode flag set on entry must be cleared on every other entry** —
  `SessionLifecycle::beginExclusiveSession()` is the single place (B25). Every 0.5 feature that adds a session
  kind is this shape.
- **`Player::getProfile()` returns by value.** Never bind it to `const auto&` (it dangles), and **a per-frame
  consumer of it is a defect on arrival** — read shoe history **once at entry** and cache (B28: 481 ms of CPU
  per second at 60 fps). The test that ships with a cache is the **staleness** one, not the speed one.
- **Schema:** write new fields unconditionally, read them with `j.value(key, default)` / the `jsonOr*`
  helpers. Two live traps: `j.value()` does **not** cover a wrong-typed key, and **nested reads are still
  strict** — `from_json(RoundRecord&)` and `from_json(HandOutcome&)` use `j.at()` for every field, and a throw
  there relocates the whole profile. **A guard placed *after* the statement it guards is not a guard.**
- **Layout is in world units.** Derive every position from the view size (`StatsDashboard::worldDrawSize()`,
  `GameRenderer::worldSizeOf()`), never from absolute or window pixels — they coincide only at 1600×900.
  Verify at 1600×900, 1280×800 **and** 900×560.
- **ASCII only** for any string reaching `sf::Text`, or build it as `sf::String(U"…")` (U13).
- **A test that crosses a shoe boundary must re-seed the deck afterwards** (B18/B20), and any test driving a
  real `Game`/`Player` must run under `test_support::IsolatedHome` (B17). **Never add a per-test HOME guard**
  — the process-scope guard covers everything.
- **A `file:line` citation in these docs has a half-life of one feature.** A full pass over the ideas
  ledger's reference table found eight rows that had drifted within a day and one that was flatly false.
  Re-verify against source before building on any of them.
- **A screenshot is evidence only if the script resolves its targets from the binary.** Resolve rows by name
  from `Blackjack2 --print-layout` (never a pixel literal), crop a row's **slot** (`pitch/2`) and not its
  hover **band**, crop in **world** units through `resizeView`'s letterbox, and assert the window is alive
  (baseline ink) before trusting a 0 diff. Run the visual scripts **one at a time** — two instances on one
  display capture each other and every diff reads 0. Prove a check non-vacuous by breaking the code and
  watching it go red.

## Step 4 — before you finish

- Re-run the **full** gate, not the fast one, and record the count:
  `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure` then `ctest -N | tail -1`.
- Clean configure + build into a **fresh directory** exits 0 (`cmake -B /tmp/bj_clean -S . && …`) — an
  incremental build hides a non-compiling header.
- 10× `-j8` soak: 10 clean / 0 failing. Profile md5 unchanged against a baseline taken outside the suite.
- Every test you added is **registered** in `CMakeLists.txt`, and every new check is **proven non-vacuous**.
- Update the docs **in the same round**:
  - `NEXT_STEPS.md` — strike the item; record what shipped, what was deliberately **not** built, and what
    the feature made cheap next.
  - `.summaries/0.4/IDEAS.md` — mark the idea **Built**, in place, with the same three things.
  - `context_concise.md` — any new contract, trap, rule or cleared-not-bug the round discovered.
  - `handoff_prompt.md` — the **State right now** numbers, and Step 0 for the next iteration.
  - `EVIDENCE.md` — the measured evidence entry the ledger row points at.
- Commit. Leave `git status --porcelain` **empty**.
- Tell me: what landed, what's still open, what you'd do next — and, for anything that draws, **how you
  verified it on screen** (`tools/visual_check/`, Xvfb/screenshot), with the non-vacuity proof. A screenshot
  tells you *what* is on screen, not *why*: test a suspected cause against the artifact (font cmap, library
  header, layout constant) before writing it into a doc.

---

## Definition of done — one 0.5 feature

- [ ] The pure module exists, has no window / `Game&` dependency, is registered in `CMakeLists.txt`, and its
      tests went **red first**.
- [ ] Full suite green at the end and **at or above** the starting count (461 at the time of writing); clean
      at `-j4` **and** `-j8`; the 10× `-j8` soak is 10 clean / 0 failing; the developer's real profile md5 is
      unchanged across the suite.
- [ ] A clean configure + build into a **fresh directory** exits 0.
- [ ] If it runs on the live `Game`: the **byte-identical-profile** test ships with it.
- [ ] If it reads shoe history: it **names the mode**, and reuses `HistoryBrowser`.
- [ ] If it draws: a `tools/visual_check/check_<feature>.py` prints PASS/FAIL, is **proven non-vacuous**, and
      is listed in that README's table; the layout is **world-unit derived** and survives 1600×900 /
      1280×800 / 900×560.
- [ ] New profile fields follow the schema policy, and the load path still loads an older file.
- [ ] Every new string reaching `sf::Text` is ASCII, or built as `sf::String(U"…")`.
- [ ] Any cheating-lens surface is **labelled as study** and is not reachable inside a Daily.
- [ ] `IDEAS.md`, `NEXT_STEPS.md`, `context_concise.md` and this prompt are updated **in the same round**.
- [ ] The tree is **clean**.

---

---
## Hard guardrails

- **`IDEAS.md` is a menu, not a plan.** The plan is the `NEXT_STEPS.md` section the picked idea gets. Nothing
  else in the menu becomes "while I'm here" work.
- **Do not build ahead of a postponed idea.** #5, #9 and #10 are postponed (2026-11-13): no `BetPolicy`
  extraction before #2, no importable shoe / ghost type before #9, no tutorial-objective hooks before #10. A
  seam gets written by the round that needs it. **And #9's LIVE half is dead outright, not postponed: no ghost
  seat, no race strip, nothing drawn beside the felt during play** — a shoe is a function of the actions taken
  on it, so two diverging lines are two different shoes. The comparison is **post-hoc: two replays side by
  side.**
- **One feature per round, and #1 / #2 / #3 are each a whole round.** Merging two features into one pass is
  how 0.4 got its defect list; it also makes the on-screen check meaningless, because a failure names two
  suspects.
- **Do not revive Feature 6** (KO / Wong Halves / Omega II). **Do not widen `GameRules`** — reuse existing
  fields as modifiers; the narrow `const GameRules&` threading is the constraint. **`AppMode` grows only by
  appending a value with its own state machine**, never ad-hoc booleans in `update()`; same for `ShoeMode`,
  `MenuOption` and `Tab` — **append, never insert**, and every range bound must name the **last** enum value.
  **No second currency, shops, cosmetics, or networking.**
- **Do not treat #6's shelving as licence to delete shipped UI.** The Progress tab stays exactly as it is;
  `ChartPrimitives` stays with no live consumer.
- **Do not re-litigate anything 0.4 cleared** — the `handActions` flat indexing and the settlement math are
  correct.
- **Do not build the continuation-shoe reconstruction speculatively.**
  `reshuffleWithRemainingWithSeed(played, seed)` gets written by the first feature that genuinely needs exact
  order past a reshuffle; until then, forks, codes and comparisons **refuse** continuation shoes.
- **Do not add a parallel game engine, and do not add a second RNG.** Point the existing headless `Game(true)`
  at the question; seed through `Deck::shuffleWithSeed`.
- **Do not paper over a presentation problem with a headless test.** Extract the helper, assert the helper,
  and measure the drawn result with the harness — both halves, every time.
- **Do not touch the developer's real profile.** Temp `$HOME` for manual runs too; check the run log for
  `Corrupt profile … relocated` before trusting a blank or unexpected screenshot.
- **Do not correct history.** `.summaries/0.4/CONTEXT.md`, `first_handoff.md` and `LEDGER.md` stay
  **byte-identical**; `LEDGER.md` is appended by the orchestrator, never by an agent.
- **Do not invent a number.** Measure it first (`ctest -N`, `git rev-parse HEAD`, `md5sum`).
- **Do not add a blanket `.summaries/` rule to `.clineignore`** — it blinds both agents to the handoff medium,
  and the healthcheck fails on it.

---

*End of the standing brief. Fill in Step 0, paste, run. One item per round; keep the suite green; leave the
files honest for the next window.*


**Wait for my go-ahead.**

---
