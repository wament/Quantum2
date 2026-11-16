## Autonomous orchestration framework (how this run is executed)

This plan is carried out by the **heterogeneous Cline orchestrator** (`hetero_orch.py`), not a single model:

- **Planner** = Strata on GPU0 (`localhost:8080`) — `swift-1.5-iq3_s`, 262,144 ctx, **vision** + mmproj, `--kv int8 --kv-resident 32768`, config `~/.cline-planner`. Reads this prompt and the `IDEAS.md`/`NEXT_STEPS.md` ledger, runs in **plan mode** (`-p`), and writes the work order **`.summaries/0.4/TASK.md`**. Screenshot/vision analysis happens here.
- **Coder** = Strata on GPU1 (`localhost:8989`) — `qwen3.8-flash-next-coder-iq1_m`, **65,536 ctx, text-only** (no `--vision`), `--kv q4_0 --kv-resident 32768`, config `~/.cline-worker`. That is **~60,705 usable** after Cline's 4,831-token prompt, so it must read `.summaries/0.4/TASK.md` **first** — `CONTEXT.md` (~75k tokens) exceeds its whole window and the request dies HTTP 400; `NEXT_STEPS.md` (~24.5k) and `IDEAS.md` (~34.4k) fit but spend most of its room, so open them only when `TASK.md` says to. It writes `.summaries/0.4/RESULT.md` back to the planner.
- **Handoff is file-based**: planner writes `TASK.md`; the coder reads it and answers in `RESULT.md`. No live model-to-model calls — this keeps the handoff inspectable, resumable and independent of context-window limits. **`--workers` defaults to 1** (`hetero_orch.py:437`); 2 only when `TASK.md` carries explicit `## Chunk N` headings.
- **Measurement**: each round appends one JSON line to `.summaries/0.4/METRICS.jsonl` (`hetero_metrics.py`) — six hard checks: `gate_passed`, `test_count_not_lower`, `scope_respected`, `scope_complete`, `do_not_touch_clean`, `no_forbidden_reads`; `--strict` makes a failure change the exit code.
- **`## Files in scope` is enforced in both directions.** `scope_respected` fails an edit outside the declared set; `scope_complete` fails a declared **literal** file that the round never changed. So name every file you expect to be written, one bullet each — a two-file job that declares one file and writes one is a PASS, and a job that declares two and writes one is a FAIL. Globs (`tests/**`) are satisfied by any matching edit and are never demanded by name.
- **Every path in `## Do NOT touch` must be a full repo-relative path that exists.** A guard naming a bare `ideas_handoff_prompt.md` while the real file is `.summaries/0.4/ideas_handoff_prompt.md` watches nothing: `git status --porcelain -- <nowhere>` prints nothing, so the vacuous guard votes CLEAN and inflates the `do_not_touch_clean` number. `do_not_touch_observable` reports how many guards are actually resolvable.
- Run sequence: `export PATH="$HOME/.local/bin:$PATH"` → `set -a; source .hetero.env; set +a` → `./hetero_setup.py` (resolves served model ids) → `./hetero_healthcheck.py` (preflight) → `./hetero_orch.py "<task>" --verify`; the default `--check-cmd` is `cmake --build build -j4 && ctest --test-dir build --output-on-failure`. Add `--brief ideas_handoff_prompt.md` for a feature round, `--vision "<script>"` for screenshots. **Keep the suite green every round.**
- The five historical breaks this framework fixed are recorded once in `hetero_README.md` — read it rather than re-deriving them.

You are continuing work on Blackjack2 (C++17 game / C++20 tests, SFML 3, CMake, Catch2 v3.6.0), a desktop blackjack teaching simulator. Phase 0.4 is a QA-hardening pass: defect removal, not feature work.

> **This is the DEFECT prompt.** For a **feature** round — building one of `IDEAS.md`'s ten ideas — paste
> **`ideas_handoff_prompt.md`** instead: same steps, same verification gate, same discipline, plus a Step 0 prefill and
> a per-idea table (rules inherited, blocking Open decision, the first red test, whether it draws anything).

## State right now (read before Step 0)

- Test suite is **461/461 green** in `build/` (~12s serial; clean at `-j4` and `-j8`), code HEAD `838ad65` (branch `3.1`; the last **gameplay** commit is `b59d7de` — the Daily's one-and-done screens + B28 and the `--print-layout` layout-dump seam landed earlier, at `66dbd4d`/`b8663a6` and `7b70367`; `838ad65` added only the orchestrator plus `tests/test_hetero_smoke.cpp`); the suite count reads **458** in `out/build/GCC 13.3.0 x86_64-linux-gnu`, which is **stale** — it predates the three uncommitted `[B9]` stream cases in `tests/test_logger.cpp` (that file is dirty at +82 lines); **457** was the committed count at `b59d7de`. Configure + build clean (warnings only — the pre-existing implicit-this deprecation in GameRenderer.cpp's modeTable() lambdas). **A clean configure + build into a fresh directory was verified on 2026-11-13**, and the suite is hermetic (the developer's real profile md5 is unchanged across the round: `~/.local/share/blackjack/saves/player_profile.json` → `ac722a6ae5db5ebbde28fac94239fb09`, 1,460,686 bytes).
- **B20 — the one `-j8` flake is FIXED.** Test **#175** ("U12: the session accumulator spans shoes…") failed 1 of the first 10 `-j8` runs. It passes in isolation, and a clean `HEAD` worktree with no U12 part-1 code showed the **same rate**, so it was **pre-existing, not a U12 regression**. Root cause = the **B18 class**: `startNewShoeForTest()` → `startNewShoe()` throws the test's seeded neutral deck away and shuffles from the **OS RNG**, so the rounds driven after the boundary varied per process. Re-seed after the boundary. **Measured: 120 single-test runs = 12/120 failing before, 0/120 after.** If you add a test that crosses a shoe boundary, it must re-seed the deck afterwards for the same reason.
- §11 defect count: the **B-series is essentially done**. Only B9 remains, and it is ⚠️ **Partly** — Logger flush + summary-overlay bounds are fixed (#292–#294, #296/#297), but one unreproducible R-time crash still has no test.
- UI/UX backlog (U1–U13): **CLOSED as of 2026-11-12.** **U12 is Resolved — all three parts** (per-graph view toggle #241–#244, session view #175/#176, axis bounds #301–#304), after §10 #8/#9 were decided on 2026-11-11. Note the accepted semantics: part 1 is a per-graph **view** toggle (click a pane → that pane flips per-shoe ↔ per-session; `G` = all three), **not** the per-series **visibility** toggle the original write-up proposed — see the §5 decision of 2026-11-12. U4/U5/U7/U8/U9/U10 landed earlier; **U1, U2, U3, U6, U11** were fixed on 2026-11-09 (`e7677fe`, tests #317–#325) and **verified on screen**, and **U13** (non-ASCII text reaching SFML → mojibake) was found by that screenshot pass and fixed too (#326). **Caveat (2026-11-13): the U3 and U11 halves of that on-screen verification were void** — the harness clicked hard-coded row pixels, and `460` is Tournament in the 10-row menu, so its "Achievements at 900×560" screenshots were the tournament screen. Both are re-verified by measurement now (`check_u3_u11.py`, 38/38; §13's 2026-11-13 entry). The fixes were real; the instrument was not.
- **B17 was NOT complete and is now closed.** The five-file HOME redirect left 68 round-driving `Game(true)` cases unguarded; a serial bisect found Test #99 (`tests/test_settlement.cpp`) rewriting the developer's real 9.3 MB career profile. Isolation is now **process-scope** (`tests/test_process_isolation.cpp` + `test_support::ProcessHomeIsolation`), locked by #327, and the re-bisect shows zero writers. **Never** add a per-test HOME guard again; the process guard covers everything. **The md5 gate has a false-positive direction:** if the developer runs the real app in the same window (a manual playtest), it legitimately writes that file and is indistinguishable from a leak by md5/mtime alone — check for a manual run before bisecting. Size discriminates: a real playtest leaves the file at full size (9.3 MB, 100 shoes at the T2 cap), whereas the B17 writer truncated it to 1.34 MB of test data.
- **The presentation seam is now closed as a tooling problem.** `tools/visual_check/` runs the real binary under Xvfb, drives it with synthetic X11 input (python-xlib — xdotool/scrot are not installed) and captures PNGs. Read `tools/visual_check/README.md` before writing any new scenario: it records four traps that cost real time (arrow-key navigation wraps; Escape at the main menu closes the window; a 0 bet cannot be confirmed and OfferInsurance swallows H/S; SFML decodes `std::string` as ANSI, not UTF-8).

## What is left — choose Step 0 from here

Phase 0.4 is **complete**: the B-series, the U-series and T1/T2 are all Resolved, and §11 has nothing Open. **MS1**
(per-mode shoe history) and **B26** landed on 2026-11-12 and are both Resolved — see §11 and §5's decision of
2026-11-12 for the storage shape (career `longHistory` stays Regular-only; Daily/tournament get their own capped
vectors + `ModeStats`; `ShoeRecord::mode` is the router key; `shoesFinished` is NOT record-derived). The suite
is hermetic and flake-free. The productive Step 0 options are now: **open phase 0.5**, take a UX refinement that
resists headless locking (see the visual-check note below), or verify the new save schema on screen. MS1's UI half
**is** verified on screen — `tools/visual_check/check_mode_history.py` (ALL PASS) covers the Replay source switch and
the mode rows; its README records a trap that cost real time (a seed profile missing a nested required key makes
`PlayerProfile::load` relocate the file, so the app opens on the name-entry screen and every crop compares 0).

  T1 — **RESOLVED 2026-11-12.** Scoped by measurement, which **overturned the write-up**. The real 9,591,391-byte profile was **64.6% indentation whitespace** (`PlayerProfile.cpp:190` wrote `dump(2)`; 427,145 lines), 31.8% `longHistory` rounds, 8.3% stored deck arrays, and only **0.2% `currentHistory` (22,888 bytes)** — so the per-round `RoundRecord` append at `HandEvaluator.cpp:295` that T1 was written as was **never the cost**, and it was left alone deliberately. Shipped: `dump()` (compact), and a shoe stored as **`shoeDecks` + `shuffleSeed`** — two integers that rebuild it exactly — replacing the 313-card array whose *sole* consumer (`Replay.cpp`) needed only the shoe's size. Real file: **9,591,391 → 2,724,930 bytes (71.6%)**. Locked by **#257–#261**.

  B21 — **RESOLVED 2026-11-12, in both directions.** `shuffleSeed` was declared, serialized and documented as a real seed, and **never assigned** (100/100 shoes carried 0). *Gameplay* now records it: `Deck` already stored `lastShuffleSeed` on every reorder path and simply had **no accessor**, so `Deck::shuffleSeed()`/`Deck::shoeDecks()` were added and all four shoe-creation sites write the real seed and deck count — production keeps the OS seed, so real shoe order stays unpredictable. *Replay* reads it: `Replay::buildSteps()` rebuilds the shoe from the record and takes `totalCards` from it. A latent second bug fell out: `lastShuffleSeed` was an **uninitialized member**, so a Deck filled by `create()`/`setCards()` without a shuffle would have serialized indeterminate garbage as a plausible seed; now `= 0`. Locked by **#13–#16** and **#258/#259**.

  B9 — **RESOLVED 2026-11-12.** The intermittent `R`-time crash was the developer's **own manual playtesting**, which is exactly why it never produced a clean record. No product-code change was made for it; see the scaffold note below before reopening.

  B22 — **RESOLVED 2026-11-12, and it caught a B21 regression.** `ShoeRecord::isContinuation` was declared, set at one site, had **zero readers**, and was **not serialized in either direction** — a saved continuation shoe loaded back as an ordinary one. Writing the B21 continuation test is what found it, and the same test exposed that `reshuffleWithRemaining()` shuffles the full deck **minus every card already dealt**, so a continuation shoe is smaller than `shoeDecks*52+1` and the seed rebuilds a shoe that was never dealt. The pre-B21 array captured the real shoe and got that for free; the seed schema had silently inflated Replay's `cardsRemaining`/`trueCount` for every continuation shoe. Fixed by storing `shoeCardCount`; both fields now serialized; locked by **#17** `[Continuation]`. **Read §13's third entry before touching `ShoeRecord`.**

  Shuffle determinism — **DONE 2026-11-12.** `Deck` used `std::shuffle`, which draws indices through `std::uniform_int_distribution` — implementation-defined, so a recorded `shuffleSeed` pinned a shoe only within one standard library. Both shuffle sites now call a local `shuffleShoe()`: hand-written Fisher-Yates over `std::mt19937` with rejection sampling, so the order is specified by the program. **The timing was the point** — history had been wiped hours earlier, so no existing shoe order needed preserving. Frozen by **#18** `[Golden]` (first eight cards + cut-card index for seed `0xC0FFEE`), verified identical across 20 runs.

  B23 — **RESOLVED 2026-11-12.** The player's **displayed** name was hard-coded at four `Player("William")` sites, and `Player`'s loading constructor never synced the seat's display `name` from the loaded profile. U7's name-entry screen, its gate and its persistence all worked — the **persisted** `profile.name` round-tripped — but `GameRenderer.cpp:564` draws `Player::getName()`, so the screen showed the hard-coded name on every launch while the file held the entered one. Production now passes `Constants::DEFAULT_PLAYER_NAME` as a placeholder and the constructor adopts the persisted name; first-startup prompting is unchanged. Locked by **#312–#314**, with **#312** confirmed red before the fix (`"Player" == "Ada"`). NPC names in `GameConfig::NPC_CONFIGS` are intentional characters and stay. **The lesson:** the existing U7 tests covered the persisted half of the round-trip exhaustively and never once asserted the displayed half — the defect lived in the untested half of something that looked covered.

  **Schema policy is now settled** (it was an open question): future features will add profile fields — write unconditionally, read with `j.value(key, default)` as a partial-write guard, never keep a reader for a field that is no longer written, and bump-and-wipe when a field's *meaning* changes.

  B25 — **RESOLVED 2026-11-12. Session-kind flags outlive their session.** `tournamentActive_` is set true by `startTournamentSession()` and was cleared by **nothing**, so tournament → quit to menu → **Play Game** ran the "ordinary" game under tournament rules: `Game.cpp:1432` swaps in `tournament->aiAdvice()`, the escalating per-stage minimum bet applies, and the shoe boundary routes to `finishTournamentShoe()`. The Daily shipped with the identical defect on `dailyActive_` (the next ordinary game would have shown the Daily banner and **booked a Daily result for ordinary play**) and was caught before release. `grep 'tournamentActive_ = '` returning two hits — one `true`, one in the new Daily path — is the whole diagnosis. Fix is the **rule, not two patches**: `SessionLifecycle::beginExclusiveSession()` clears every session-kind flag, and each entry point that builds a table calls it before claiming its own. Locked by the `[B25]` cases, all confirmed red before the fix. **The lesson: a mode flag set on entry must be cleared on every *other* entry — "set when I start" without "clear when someone else starts" is a leak with a delay long enough that nobody connects the two screens.**


  Daily Challenge — **SHIPPED 2026-11-12** (the shoe, the gate, the streak, the menu row; **not** the comparison). One shoe per calendar day, identical on every machine. Seeded by **FNV-1a 64-bit over `Daily::kSeedSalt + "YYYY-MM-DD"`, written out in full** — `std::hash<std::string>` is implementation-defined and is the same defect class as the old `std::shuffle` shoe. Civil-date arithmetic is written out too, so "yesterday" means the same thing on every standard library. Rules are **fixed** (`Daily::dailyRules()`): comparison is meaningless if two players run different rules. The seat is **`setPersistable(false)`**, and the reason is not the obvious one — `rememberTableSettings()` stamps `gameRules_` onto the profile at *every* save point, so a persisting Daily seat would silently overwrite the player's **custom rules** with the Daily's. The only durable write is `commitDailyResult()`, a read-modify-write of the career file touching the Daily fields alone. The one-attempt gate keys on the day the shoe **started**, so midnight mid-shoe resumes the shoe in hand; a scored day offers yesterday's as labelled practice that never moves the streak. The gate is a pure function (`Daily::gateFor`) because `activateMainMenuOption` is private and an unassertable rule is a rule that drifts. Frozen by 26 `[Daily]` cases including a `[Golden]` date→seed set computed **outside** the build.

  B24 — **RESOLVED 2026-11-12, and it is a pre-existing data-loss bug, not a Daily one.** `j.value(key, default)` applies its default **only when the key is absent**; a key present with the **wrong type throws** `type_error.302`, and `PlayerProfile::load`'s recovery for a throw is *"relocate the file, start fresh"*. So one corrupt field destroyed the whole profile — bankroll, 100 shoes of history, every achievement. `"name": 12345` in a save file did this. Found by the Daily's own schema test. Fix: the `jsonOr*` helpers in `Serialization.hpp` treat a wrong-typed field like a missing one; nested `stats`/`rollup`/`gameRules` are guarded by `is_object()`. **Stated limitation:** top-level fields only — a nested object with wrong-typed members still throws and still relocates the file. **The lesson: a "safe" default is only as safe as the failure it anticipates, and the blast radius here was the whole file, not the field.**

  Menu navigation is now **index-driven off `mainMenuItems()`**, the table that already drives rows, hover bands and click selection. It was a hand-written switch over every option in both directions with `default:` arms that silently swallowed anything new — the mechanism by which Achievements / Custom Game Rules / Statistics were once unreachable by arrow keys (test #17). Adding a menu row is now one edit, not five, and `test_menu_navigation.cpp` asserts its expected order **against the table**, so the test cannot go stale alongside it.


  **`IDEAS.md` is the single feature ledger and the source of truth for it** — it absorbed the 2026-11-12 review of itself, so there is no separate review layer to read alongside it. Net effect of this phase on the backlog: every hard dependency the list cites (B1, B2, B4, B5, B8, B13, B14, B15, B16, U3, U5, U7, T2) is **Resolved**; **#4 Shoe Codes is half built** (the Daily shipped; the code and comparison halves remain); **#1 Decision Fork's** hardest part (exact deck reconstruction) exists and is tested; **#6 Bankroll Chart shipped** as the dashboard's Progress tab. The state lives in the doc's own **Build order**, **Verified reference table** and **Open decisions** sections, and the constraints every idea inherits are stated once at the top as rules 1–8.

  Dead constant — **DELETED 2026-11-12.** `Constants::BET_BUCKET_WIDTH` had zero users; a comment at the site records why it cannot exist (U12's axis grows per view, so the bucket width is computed at runtime). `BET_BUCKET_COUNT` is live (HUD + tests) and stays.

  History reset — the developer's 9.3 MB profile was **wiped** and legacy-schema support removed, by the developer's decision. Backup: `~/.local/share/blackjack/pre-t1-backup/player_profile.pre-t1-2026-11-12.json.bak` (outside the saves dir, so the app never loads it). Verified: that backup **still loads** under the new schema (100 shoes, 1,688 rounds) and resaves to 2,724,930 bytes — `rounds` is unchanged and the removed key is ignored. Pre-T1 shoes carry seed 0, so their replay rebuilds a valid 313-card shoe rather than the historical order.

**Rule learned from B20, apply it to new tests:** a test that crosses a shoe boundary must **control the deck after the boundary** — `startNewShoe()` discards the seeded shoe and shuffles from the OS RNG. Choose the remedy by the assertion: `startNewShoeWithSeedForTest`/`shuffleWithSeed` for band/span assertions sampled from a distribution (the B18 case), but a **controlled injected deck** where the test asserts **exact round counts** — a seeded real shuffle is reproducible and can still fail deterministically on a natural. Gate it the way B18 was gated: a 100+ run single-test soak, never one green run.

**Rule learned from T1, apply it to any size/perf item: measure the artifact before scoping the fix.** T1's write-up named a specific line (`HandEvaluator.cpp:295`) and a specific symptom (9.3 MB). Profiling the file showed the named structure was **0.2%** of it, while **64.6% was indentation** from one `dump(2)` and 8.3% was a deck array whose only reader needs its length. Fixing what the write-up named would have spent the effort and moved the number by 0.2%. Decompose the artifact first, then pick the lever. Two corollaries that fell out, both now closed by B21: (1) **a field's comment is not evidence** — `shuffleSeed` was documented as a real seed and was always 0, so verify a field is *assigned* before building on it; (2) **a member with no initializer is a silent data-corruption channel** — `lastShuffleSeed` was uninitialized, so any record written from a Deck that had never been shuffled would have serialized indeterminate garbage as a plausible-looking seed. Also: **when a `from_json` key stops being written, it must stop being required** — `j.at(...)` throws, so an old and a new save are only both loadable if the old key becomes `j.contains(...)`-guarded. (This project no longer needs that guard: history was reset and legacy support was removed by decision — but the rule stands for any future schema change that keeps compatibility.)

Recorded, not fixed (do not re-derive): `Card::getSuitSymbol()` returned `u8"♠"[0]` — a truncated byte that can never be a suit glyph; removed as dead code in `667cd16`.

The one case that resisted a fix, now closed by attribution:
  B9  **Resolved 2026-11-12.** Logger flush and the overlay bounds guard were fixed with tests; the intermittent `R`-time crash was the developer's **own manual playtesting**, which is why it never yielded a clean record (one playtest hit, three failed replays, one clean 60-cycle soak). No product-code change was made for it. **A repro scaffold remains in place**: `tests/test_analytics.cpp:575`, `TEST_CASE("REPRO stats flow: play -> quit-to-menu -> open dashboard", "[StatsRepro][TEMP]")` — it drives the reported flow with an injected 12-card shoe, is B17-isolated, and prints `[REPRO]` diagnostics to stderr. It **passes headless**. Start there rather than writing a new harness if the crash ever reappears from ordinary play; the `[TEMP]` tag is deliberate (scaffolding, not a locked regression) — do not silently promote it to a permanent test, since it asserts nothing about the crash.

Why these resist tests: every one needs an SDL window context and a screenshot/Xvfb image diff to assert anything visual; no pure headless unit test can lock pixel-level rendering (CONTEXT §3 testing blind spot / §11 verdicts). Do NOT paper them over with headless tests — that is exactly the mistake 0.4 kept making until it started extracting strings/layout into pure helpers.

## Step 0 — this iteration
Branch:            3.1   <- edit if different
Focus this round:  <phase 0.5 feature work — use `ideas_handoff_prompt.md` for that; the slate is
  #3 Leak Report -> #1 Decision Fork -> the determinism harness -> #2 Simulation Lab -> #8 Practice Tool
  -> #7 Achievements and Challenges, one feature per round. #4 is BUILT, **#6 is SHELVED (2026-11-13 —
  the whole entry, Progress tab included; do not do chart work)**, and #5/#9/#10 are postponed. If this
  IS a defect round, name the ID.>
Already done:      0.4 is closed. Code HEAD b59d7de = 5ec2ff7 + the #4 shoe-code codec (1629c0e) + the import
  layer (d37a47f) + the surface (40bcc9b) + the Daily's one-and-done screens (66dbd4d, B28 b8663a6, the
  on-screen check that locked them) + **the shoe-record share, milestone 4a (b59d7de)**, which took the suite to
  **457**; the suite is **461/461** now — 457 → 458 when 838ad65 added the orchestrator plus tests/test_hetero_smoke.cpp
  → 461 with the three uncommitted `[B9]` stream cases in tests/test_logger.cpp (HEAD is 838ad65, branch 3.1) — clean
  configure and a fresh-directory build verified. The persistsProgress() seam, MS1 per-mode history, B26 and
  B27 have all landed; **the #6 Progress tab landed and is now SHELVED**, and on
  2026-11-13 the U3/U11 on-screen evidence was re-derived: `Blackjack2 --print-layout` +
  `include/LayoutDump.hpp` + `tests/test_layout_dump.cpp` (#417–#424) +
  `tools/visual_check/check_u3_u11.py` (38/38).
  **#4 Shoe Codes is a shipped feature** (milestones 1/2a/2b, #425–#444): pause → **C** copies a 26-character
  token; a friend pastes it under **Load Shoe Code** (the menu's 11th row) and plays the same shoe under the
  sender's rules. The loaded shoe is a **guest** — `ShoeMode::Imported` routed to nothing, `persistsProgress()`
  false, ephemeral seat, and `beginExclusiveSession()` restores the flag (B25). Measured on screen by
  `tools/visual_check/check_shoe_code.py` (11/11). Only the comparison half remains, and **it is NOT blocked on #9**
  (corrected 2026-11-13): **the live ghost is DEAD** — a shoe is a function of the actions taken on it, so two
  diverging lines are two different shoes, and a ghost seat beside the felt is confusion. The comparison is
  **post-hoc: two replays side by side**. Its transfer question is **ANSWERED (#13): the `ShoeRecord` itself, copied
  to the clipboard** — the record carries the cards, so a shared record replays with no seed and no code (~24 KB for
  a 54-round shoe). **Milestone 4a (Copy-shoe on the Daily summary + on the Replay list + a guarded guest import) is
  buildable now; 4b (the side-by-side screen) lands after #1 Decision Fork (#14).** Import constraints: stamp
  a button opening **either** side in the full replay. **Milestone 4a is BUILT (2026-11-13): `ShoeShare.hpp/.cpp`
  (a guarded, non-throwing parse that never reaches `PlayerProfile::load()`), Copy-shoe on the Daily summary
  (`X`) and on the Replay list (`C`), paste (`V`), and a session-only `Shared` history source. Suite 452 → 457,
  `check_shoe_share.py` 7/7, `check_daily_summary.py` 18 → 20.** The paste's success path is not measurable on
  screen here (no xclip/xsel). See IDEAS.md decisions #4/#13/#14 and CONTEXT §5/§13.
  **The Daily is one-and-done** (milestone 3, #270–#277): a scored day opens the **summary** and deals
  **nothing** — the gate answers `GateAction::ShowSummary`; the summary carries the run, a **copy button** for
  the share text, and the door to the **past-dailies list**, where practice now lives and where each run's row
  carries a **Replay** row for its recorded shoe (a run pairs with its shoe by `ShoeRecord::dateKey`, because
  the two lists are capped independently). Measured by `tools/visual_check/check_daily_summary.py` (18/18;
  restoring the old defect turns 9 of 18 red). **B28** is the defect it surfaced and closed: a per-frame
  consumer of `Player::getProfile()` (by value) costs **481 ms of CPU per second at 60 fps** on a full Daily
  history — read shoe history **once at the screen's entry point**.
  **§11's one item, U15, is DEACTIVATED (2026-11-13),
  not fixed:** five visual-check scripts that navigate by hard-coded row pixels are parked in
  `tools/visual_check/retired/` (banner each + acceptance criteria in that README), so the on-screen evidence for
  U1/U2/U6/U12p1/MS1/#6 is **retired, not green**; `harness.py` and `check_u3_u11.py` stay live and were re-run
  green after the move, and `check_shoe_code.py` (added the same day) is the name-driven, asserting template.
  **`IDEAS.md` #6 is SHELVED (2026-11-13) — the whole entry, including the Progress tab that shipped 2026-11-12.**
  The user's read: the charts convey nothing, and the bottom chart plots the shoe in play, which the dashboard is
  reached by leaving. Checked against the screen and upheld — a title plus a 13px y-**range** caption, and **no axis
  values, ticks, gridlines, base line, units or legend** (`tools/visual_check/evidence/shelved_2_progress_tab.png`).
  **The ledger's claim that "both charts are labelled with the axis they show" is struck: true of the source, false
  on the screen.** Shelved with it: the chart hit-test layer, hover-to-inspect, the `edgeSeries` overlay, and
  decision **#11** (recorded **MOOT**, with the finding that made it moot). `ChartPrimitives` is built, tested, and
  has **no consumer** (all 10 call sites are in `drawProgressTab()`). **The tab stays, DECIDED 2026-11-13** — asked
  leave / hide / remove, the user chose **leave it exactly as it is**: shelved on the roadmap, visible, **nothing
  touched**. Closed; do not re-open it, and do not read "shelve" as licence to delete shipped UI. **Lesson: green
  geometry tests and a passing ink-luma probe do not prove a chart communicates.**
Anything I should know: IDEAS.md is the single feature ledger (it absorbed the review of itself — there is no
  separate review layer). Its reference table was checked at 8a1ae19 / 416/416; re-check any file:line before
  building on it. Any surface reading shoe history must state WHICH MODE it reads (IDEAS.md rule 4).
  **On-screen work: never hard-code a row pixel** — resolve rows by name from `--print-layout`, crop a row's
  SLOT not its hover band, and assert the window is alive before trusting a 0 diff
  (`tools/visual_check/README.md`; CONTEXT §5's decision of 2026-11-13).

## Step 1 — read these, in this order, before touching code
All live in `.summaries/0.4/` on branch `3.1`. (`master` is a frozen checkpoint at 380da26 and does NOT contain them — if they're missing, you are on the wrong branch.)

1. `.summaries/0.4/CONTEXT.md` **§13 (Document audit log)** — what has actually been verified, and how. Read first; it tells you which claims in these docs are load-bearing and which were inherited from a playtest. **The sixth-round entry is the newest and describes the per-mode history split.**
2. `.summaries/0.4/CONTEXT.md` — the rest, fully. Background, evidence, guardrails. §5 (persistence + data model) is the one a feature work touches most.
3. `.summaries/0.4/NEXT_STEPS.md` — the actionable ledger, and its new **"Opening phase 0.5"** paragraph.
4. `.summaries/0.4/IDEAS.md` — **the feature backlog and the source of truth for it.** (In 0.4 this file was "do not read"; in 0.5 it is the backlog.) **The rules every idea inherits** (rules 1–8) is at the top, then the ten ideas, then **Build order**, **Verified reference table** and **Open decisions**. It absorbed the 2026-11-12 review of itself, so there is no separate review layer.

Key sections: CONTEXT §3 testing blind spot · §4 architecture map · §5 persistence & data model · §6 evidence log (§6.9 "cleared — not bugs", §6.10 B13 proof) · §7 conventions · §8 environment (incl. the `-M` trap) · §10 open decisions · §11 status tracker. NEXT_STEPS: Verification gate · Triage table · Phases 0–5 · Testing strategy · Definition of done · Explicitly out of scope.

## Step 2 — establish real state, do not trust the docs blindly
The docs were written at a point in time and may be stale. Before coding:

  git status && git --no-pager log --oneline -3
  # the gate's directory is `build/` — that is what the shipped default --check-cmd tests, so count in the SAME
  # directory the gate gates on. `ctest --test-dir build -N` → **461**; the older preset tree
  # `out/build/GCC 13.3.0 x86_64-linux-gnu` is **stale at 458** (it predates the three uncommitted `[B9]` stream
  # cases in tests/test_logger.cpp) — never quote its number as the suite count.
  cmake --build build -j4 && ctest --test-dir build -j8 --output-on-failure
  ctest --test-dir build -N | tail -1
  # a fresh-directory clean configure + build is still a separate, required check (an incremental build hides a
  # non-compiling header): cmake --preset "GCC 13.3.0 x86_64-linux-gnu" && cmake --build 'out/build/GCC 13.3.0 x86_64-linux-gnu' --parallel

Then report back, BEFORE writing any code:
  - current test count and pass/fail (baseline now 461/461; never finish with a lower count than you started)
  - which §11 IDs are actually still open — verify against the source, don't trust the table
  - any doc claim that no longer matches the code
  - your proposed plan for this round's focus, and any open §10 decision that blocks it

Calibration: every `file:line` citation has been re-checked against the current source and holds. The suite grew from the old 277/277 baseline to **326/326** as tests were added with each fix, and the whole B-series is essentially done except B9 — so the "open reds are B1,B5,B8,B9,B10,B11" line in these docs is stale, as is any list that still names U1/U2/U3/U6/U11 as open. Citations stay trustworthy until the **code** moves, not until the docs do — so if `git status` is clean and `git log --oneline -- include src tests CMakeLists.txt` shows no code change since `b59d7de` (the last **gameplay** commit; HEAD is `838ad65`, which added only the orchestrator and `tests/test_hetero_smoke.cpp`), trust the citations and spend your effort on the §11 **Evidence** column instead: several rows are marked code-only or "not re-run this pass", and those are the ones worth re-testing. If any code has landed since, re-verify the sites you're about to touch. Note that some historical §13 entries cite test IDs from before a +3 numbering shift (B13 was #270; it is now #273) — use the current IDs in §5, §6.10 and §11.

Wait for my go-ahead.

## Step 3 — working rules
- One bug = one commit. Test first, then fix: several items specify a test that must FAIL before the fix. If it passes immediately, you edited the wrong file (see B15).
- Re-run the full suite after every fix. Never finish with a lower test count than you started.
- Headless-first tests only: `Game(true)` + `setDeck(...)` + `*ForTest()` accessors. No display in the test suite. For anything that only shows up on screen, use `tools/visual_check/` (Xvfb + python-xlib screenshots) as the verification step — the U-series is now locked **both** ways: pure geometry helpers in `include/PresentationLayout.hpp` asserted headlessly (#317–#326), and the drawn result confirmed by screenshot.
- **A string reaching `sf::Text` must be ASCII, or built as `sf::String(U"…")`/`std::u32string`.** SFML 3 decodes `std::string`/`const char*` as ANSI through `std::locale` (`SFML/include/SFML/System/String.hpp:173`), so a UTF-8 source literal arrives as several code points and the 0x80-range one has no glyph. `isSfmlSafeAscii()` + test #326 enforce it on the hint helpers. Do not blame the font before checking its cmap: `assets/fonts/noto/NotoSans-Regular.ttf` **does** have U+203A (`guilsinglright`); it has **no** U+2191/U+2193 arrows.
- New JSON fields must be optional with a default. Never break a legacy profile.
- `Player::getProfile()` returns BY VALUE — never bind it to `const auto&`.
- If a doc is wrong, FIX THE DOC in the same commit. Don't work around it silently.
- **B15 lands before B12/B13/B14.** There are two live copies of `Serialization.hpp`: the shipped binary compiles `src/`'s copy via `src/PlayerProfile.cpp`, while `test_profile_settings.cpp` / `test_game_rules.cpp` / `test_achievements.cpp` compile `include/`'s. A schema fix in the wrong copy goes green with an unchanged binary.
- **B1 has SEVEN `saveProfile()` call sites**, not three — the table is in the B1 entry (the seventh, `SessionLifecycle.cpp:293`, was added after the six were enumerated). Gating three leaves the bug.
- `.summaries/0.4/hist_proof.cpp` is the checked-in B13 proof; it exits **0** once B13 is fixed (it exited **1** while open) and is the fastest way to confirm a B13 fix reached the *shipped* schema rather than just the tested one.
- Never append `-M` to a command copied from `compile_commands.json` — it overwrites the `.o` with the dependency list. See CONTEXT §8.

## Step 4 — before you finish
- Update the §11 status tracker in CONTEXT.md.
- Append any decision made to the decision list in CONTEXT.md §5.
- Add a dated entry to CONTEXT.md §13 if you corrected any claim in these docs.
- Tell me: what landed, what's still open, what you'd do next — and, for any vision-critical U-item, how you verified it on screen (`tools/visual_check/`, Xvfb/screenshot). A screenshot tells you *what* is broken, not *why*: test a suspected cause against the artifact (font cmap, library header) before writing it into §5.

## Hard guardrails
**Phase 0.4's "no new features" is lifted — 0.5 IS the feature phase.** What does not lift is the discipline: one
feature per `NEXT_STEPS.md` section, test written first and confirmed red, full suite re-run after every step, never
finish with a lower test count than you started, and the same verification gate (headless first; `tools/visual_check/`
for anything that only shows up on screen).
- Do not revive Feature 6 (KO / Wong Halves / Omega II counting).
- Do not widen `GameRules` beyond exposing `maxSplitHands` (B10); U12's "session view" is a NEW dataset, not a GameRules change.
- Do not change the `AppMode` enum except by adding a value with its own state machine.
- Do not "fix" the `handActions` indexing — it is correct; see CONTEXT §6.9.
- Do not re-litigate anything already cleared in §6.9.
- **Schema:** write new fields unconditionally, read them with a default (`j.value(key, default)` / the `jsonOr*` helpers). The old "every field optional" phrasing is superseded by §5's policy of 2026-11-12. Two live traps: `j.value()` does **not** cover a wrong-typed key, and **nested reads are still strict** — `from_json(RoundRecord&)` and `from_json(HandOutcome&)` use `j.at()` for every field, and a throw there relocates the whole profile (B24's stated limitation, B26's dead guard). A guard placed *after* the statement it guards is not a guard.
- **Any new surface that reads shoe history must state which mode it reads.** Career `longHistory` is Regular-only; Daily/tournament shoes are in their own capped vectors, so `getLongHistory()` alone silently omits them. Reuse `include/HistoryBrowser.hpp` rather than inventing a second source model.
- **A feature that runs on the live `Game` and must not touch the career profile needs `persistsProgress()`** (§B.3). `setPersistable(false)` is a blanket gate for a seat that builds its own table; the narrow commit (`commitDailyResult` / `commitTournamentShoe`) is for recording exactly one thing. Neither is the predicate.
- **A test that crosses a shoe boundary must re-seed the deck afterwards** (B18/B20), and any test driving a real `Game`/`Player` must run under `test_support::IsolatedHome` (B17). Never add a per-test HOME guard — the process-scope guard covers everything.
- **A `file:line` citation in these docs has a half-life of one feature.** A full pass over the ideas ledger's reference table found eight rows that had drifted within a day and one that was flatly false. Re-verify against source before building on any of them.
- **A screenshot is evidence only if the script resolves its targets from the binary.** The U3/U11 "verified on screen" claim survived an audit and a §11 row for four days while its harness clicked a hard-coded `y=460` that had become a different menu row — the photographs were of the Tournament screen. So: resolve rows by name from `Blackjack2 --print-layout` (never a pixel literal), crop a row's **slot** (`pitch/2`) and not its hover **band** (the band overlaps neighbours by design), crop in **world** units through `resizeView`'s letterbox, and assert the window is alive (baseline ink) before trusting any 0 diff. Run the visual scripts **one at a time** — two instances on one display capture each other and every diff reads 0. Prove a check non-vacuous by breaking the code and watching it go red.