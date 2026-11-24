# CONTEXT (concise) — Blackjack2, entering phase 0.5

**What this file is.** The compacted working brief for a fresh context window: the whole project — what it
is, how it is built, the contracts every change inherits, the traps that have already cost real defects, and
the measured state of the tree. Read it top to bottom in one pass; it is sized to leave most of a window
free to work in.

**It is the 0.5 copy of `.summaries/0.4/context_concise.md`,** pruned for the work ahead: the 0.4 defect
narrative is compressed to its conclusions, and everything a feature round needs is kept in full. What was
dropped is listed at the end (§17) so nothing is silently lost.

**Nothing here overrides the source.** If this file and the code disagree, **the code wins.** If the code and
`.summaries/0.4/CONTEXT.md` disagree, `CONTEXT.md` is historical record and stays byte-identical — the
correction belongs here.

**Read order:** this file → `NEXT_STEPS.md` (what to do, in order) → `ORCHESTRATION.md` (how the work is
executed) → `handoff_prompt.md` (the standing brief to paste). Feature designs live in
`.summaries/0.4/IDEAS.md`.

---

## 1. Measured state — 2026-11-16

Every number below was re-measured in this tree on 2026-11-16, not inherited. **Re-measure before writing
any of them down again.**

| Fact | Value |
|---|---|
| Branch | `3.1`, with docs-only commits for this folder on top of the code baseline |
| Last **code** commit | `9a29148` — the tree 0.5 starts from |
| Last **gameplay** commit | `b59d7de` (milestone 4a — shoe-record share) |
| Suite | **461/461 green** in `build/` (~12 s serial) — the directory the shipped gate tests |
| Stale tree | `out/build/GCC 13.3.0 x86_64-linux-gnu` reads **458** — never quote it |
| Working tree | **clean** (`git status --porcelain` empty) — new; every 0.4 round ran dirty |
| Developer profile | `~/.local/share/blackjack/saves/player_profile.json` → md5 `ac722a6ae5db5ebbde28fac94239fb09`, **1,460,686 bytes** |
| 0.4 ledger | B-series **closed**, U-series **closed** (U15 deactivated, not fixed), T1/T2/MS1 closed. Carried items: `NEXT_STEPS.md` Part A |
| 0.5 slate | #4 **BUILT**, #6 **SHELVED**; next up **#3 Leak Report** |

**The suite's growth is the discipline made visible:** 264 (start of 0.4) → 303 → 316 → 325 → 378 → 395 →
416 → 424 → 435 → 440 → 444 → 452 → 457 → **461**. Every fix and every feature landed with its own test.

---

## 2. Project snapshot

- **What:** a desktop blackjack **teaching** simulator — Kelly betting, Hi-Lo/Reko counting, a
  basic-strategy advisor, per-shoe + session analytics, replay and shoe history, player profiles, side bets,
  a strategy trainer, a tournament mode, achievements, a Daily Challenge, and shoe codes. It is a tool that
  teaches, not a game that retains.
- **Stack:** **C++17** for the game, **C++20 for the tests** (`CMakeLists.txt` sets the test target to 20 —
  `test_achievements.cpp` uses designated initializers MSVC rejects under 17). **SFML 3** (`find_package`
  asks 3.0; **installed is 3.1.0** — do not "fix" it). CMake ≥ 3.10. **Catch2 v3.6.0** via `FetchContent`.
  Vendored `nlohmann/json` in `include/nlohmann`.
- **Build (dev preset):** `cmake --preset "GCC 13.3.0 x86_64-linux-gnu"` →
  `out/build/GCC 13.3.0 x86_64-linux-gnu/`. **The orchestrator gate uses plain `build/`:**
  `cmake --build build -j4 && ctest --test-dir build --output-on-failure`.
- **Tests:** **one** Catch2 binary, `Blackjack2Tests`, with an **explicit source list** in `CMakeLists.txt` —
  *not* a glob. A new `tests/*.cpp` means editing that list, and an unregistered TU is invisible: it looks
  like coverage and is nothing. It links `SFML::Graphics` **and** `SFML::Audio`.
- **Layout:** `include/` (46 headers) · `src/` (34 sources) · `tests/` (53 files) · `main.cpp` ·
  `tools/visual_check/` (the on-screen harness) · `.summaries/<phase>/` (the markdown ledgers).
- **What the app is unusually good at, and what the 0.5 slate is built on:** it records **everything** (a
  shoe's exact order in sixteen bytes, per-round count and edge, every strategy deviation) and it has a real
  **headless engine**. Most 0.5 features are therefore not new engines — they are new *questions the player
  can ask of data the app is already writing down*.

---
## 3. Architecture map

State is owned by `Game`; presentation and settlement are delegated friends.

| Concern | Owner |
|---|---|
| Loop, mode dispatch | `Game::run()` / `update()`, `AppMode` (`include/Game.hpp`) |
| Round/turn state machine | `RoundEngine::tick(dt, Game&)` |
| Settlement / blackjack check | `HandEvaluator` |
| Deal + side-bet resolution | `RoundDealer::deal()` / `resolveSideBets()` |
| Betting sizing | `BettingHandler` (composed, pure) — **the source of the `BetPolicy` extraction, 0.5 B4** |
| Session entry points | `SessionLifecycle` — `startNewGame`, `startTournamentSession`, `startTrainerSession`, `startStatsSession`, `startDailySession`, `beginExclusiveSession()` |
| Achievements | `AchievementManager` (rules) + `AchievementFeeder` (game → manager + toast) — **the feed 0.5 B6's challenges will share** |
| Presentation | `GameRenderer` (single `modeTable()` dispatch), `HUD`, `StatBox`, `FontManager`, `Graphics`, `ChartPrimitives` |
| Input | `InputHandler` — event-driven for menus/play; **polled** for the rules panel (B6) |
| Persistence | `PlayerProfile` + `include/Serialization.hpp` |
| History source switching | `include/HistoryBrowser.hpp` (pure, tested: Career / Daily / Tournament) |
| Layout geometry for tooling | `include/LayoutDump.hpp` (`--print-layout`) |
| Shoe codes / import / share | `include/ShoeCode.hpp` · `include/ShoeImport.hpp` · `include/ShoeShare.hpp` |
| Daily | `include/DailyChallenge.hpp` + `include/DailyHistoryRows.hpp` |

**`AppMode`:** `MainMenu, Playing, Paused, ReplayHistory, ReplayPlaying, StrategyTrainer, Tournament,
Achievements, GameRules, StatsDashboard, NameEntry, ShoeCodeEntry, DailySummary, DailyHistory`.
**Append only, and only with its own tick/draw/input path** — never ad-hoc booleans in `update()`.

**`ShoeMode`** (`include/GameRecord.hpp`): `Regular = 0` (the only mode feeding career stats),
`DailyChallenge`, `Tournament`, `Multiplayer` (reserved, no producer), `Imported`.
**Appended values only — never insert**: persisted integers must not shift. Every range bound must name the
*last* enum value — a `ShoeMode` bound at `Multiplayer` silently rewrote saved `Imported` records to
`Regular`.

**Choke points — centralise shared side effects here, never add a second call site:**
`Game::resetShoeAnalytics()` (every per-shoe reset), `syncBettingAndSideBet()` (HUD sync),
`SessionLifecycle::beginExclusiveSession()` (clears every other session kind),
`PlayerProfile::addShoeRecord()` (the mode router), `Game::persistsProgress()` (the non-persisting-session
predicate), and `mainMenuItems()` / `gameRuleRows()` — the one source of truth shared by drawing, hover,
click, keyboard nav and `--print-layout`.

**`Tab`** (`StatsDashboard::Tab` = Overview / Hands / Profits / Progress, appended not inserted) is **not**
overloaded: the history-browser source switch is a **different enum** — `enum class Source` in
`include/HistoryBrowser.hpp`, cycled by the `Tab` **key** (`sf::Keyboard::Key::Tab`) in `src/Replay.cpp`
(label string `"Tab: switch history"` in `src/ReplayView.cpp`). **A new `Tab` binding must check which of the two it means** — this matters for 0.5 B1 (a `Tab::Leaks`) and B4 (a results tab).

---

## 4. Persistence and the data model

**One schema header.** `include/Serialization.hpp` is the only copy (B15 deleted `src/Serialization.hpp`).
Any schema edit targets that file alone. Verify with `g++ -I include -M src/PlayerProfile.cpp` — hand-written
include list, **no `-o`** (see §8's `-M` trap).

**Two-tier read contract.** Four core keys use `j.at()` and therefore **throw** if absent: `name`,
`bankroll`, `stats`, `longHistory`. Every additive key uses `j.value(key, default)` and degrades. The `at()`
half is what turns a truncated file into a total wipe, because the load path recovers from a throw by moving
the damaged file aside (`*.corrupt.<ts>.json`) and starting fresh.

**Three traps in that contract, each one a defect that actually shipped:**

1. `j.value(key, default)` applies its default only when the key is **absent**. A key present with the
   **wrong type** throws `type_error.302` (B24 destroyed an entire profile this way).
2. **Nested reads are still strict** — `from_json(RoundRecord&)` and `from_json(HandOutcome&)` use `j.at()`
   for every field, and a throw there relocates the whole profile (B24, B26). So a hand-authored profile for
   a test must write **every nested required key**.
3. **A guard placed *after* the statement it guards is not a guard** (B26: the B24 guard was added *below*
   the unguarded `j.at("rounds")` it was meant to replace — dead code).

**"The record is the source of truth."** `save()` does not write in-memory stats verbatim: when
`longHistory` is non-empty it recomputes every record-derivable stat via `careerStatsFromHistory()` and
overwrites them, keeping only the non-recordable trackers (`splits`, `doubles`, `betsPlaced`, `betSum`,
`betDistribution`, strategy counters). Guardrails: `tests/test_stats_batching.cpp` proves the recompute
matches the live per-hand increments; `test_profile_settings.cpp` locks B13 — an in-progress shoe's rounds
survive a save/load and still book into career stats. `currentHistory` **is** serialised, read guarded so
legacy mid-shoe-quit saves still load.

**`gameRules` nested object keys:** `numDecks`, `dealerStandsOnSoft17`, `doublesAfterSplitAllowed`,
`resplitAcesAllowed`, `resplitTensAllowed` (B12 fixed the `resplitTentsAllowed` typo; the typo'd key survives
only as an additive read fallback), `surrenderType`, `maxSplitHands` (a real, persisted, user-editable field,
cycled only through `{2, 3, 4, Unlimited}`; the `-1` unlimited sentinel is guarded explicitly at **both**
enforcement sites — `Game.cpp` and `RoundEngine.cpp` — so it never reads as a large finite cap).

---
**A shoe is its seed, not a copy of itself.** `ShoeRecord` stores `shoeDecks` + `shuffleSeed` +
`shoeCardCount` (+ `mode` + `dateKey`) — sixteen bytes. `Deck::create(decks)` then `shuffleWithSeed(seed)`
rebuilds that shoe card for card, cut card included (proven by the `[Golden]` cases). The shuffle is
**program-defined** (`shuffleShoe`, `src/Deck.cpp`) — not `std::shuffle`, whose output is
implementation-defined — so a seed means the same shoe on every machine. **Any new RNG-dependent feature goes
through `Deck::shuffleWithSeed`; never a parallel engine**, or the feature measures a shoe the game cannot
produce. This is the seam 0.5's whole slate stands on.

**A seed describes a *fresh* shoe.** For `isContinuation == true`, `create + shuffleWithSeed` rebuilds a shoe
that was **never dealt** (the suite asserts the reconstruction differs from the real order). Consequences,
all live in 0.5: Replay is correct because it takes its card count from `shoeCardCount`, not from the
reconstruction; **forks must refuse to fork past a reshuffle** (B2); shoe codes must refuse continuation
shoes; comparisons must refuse them too. The seam to build **when a feature genuinely needs it** (never
speculatively) is `reshuffleWithRemainingWithSeed(played, seed)`.

**Per-mode history is separate, and capped.** Career `longHistory` is **Regular-only**
(`MAX_LONG_HISTORY_SHOES = 100`, oldest-first roll-up). Daily, tournament and multiplayer shoes live in their
own capped vectors (**30 / 20 / 20**), tagged by `ShoeRecord::mode` and routed by
`PlayerProfile::addShoeRecord()`. Daily *results* are a separate capped list (30). Any surface that reads
shoe history must state **which mode** it reads — `getLongHistory()` alone silently omits Daily and
tournament play. Reuse `HistoryBrowser.hpp` rather than inventing a second source model. Because the caps
evict, a measure taken "over history" is a measure over a **window**: evaluate at the moment the shoe is
booked, and keep aggregates incremental so a peak survives eviction.

**Schema policy (set 2026-11-12).** Write new fields unconditionally; read them with `j.value(key, default)`.
That is a partial-write guard, not legacy support — **a reader for a field that is no longer written is
banned.** When a field's *meaning* changes, bump a schema version and wipe-and-rebuild; do not carry a
translation branch. Legacy schema support was removed and history reset on 2026-11-12.

**An imported shoe is a GUEST:** `ShoeMode::Imported`, routed to **nothing** by `addShoeRecord()` — no history
list, no career stat, structurally un-bookable as a Daily attempt. The session is also
`persistsProgress = false`. A guest is not a source: it must not re-encode (a chain of re-imports launders
provenance). **Never route a paste through the profile loader** — a truncated or hostile paste must be parsed
in its own guarded path that cannot reach the loader, or one bad paste costs the player their career.

**Shoe codes, settled:** the v1 format is **fixed** and `shuffleShoe` is **frozen** — changing it invalidates
every code in the wild, so it is a version bump with a stated migration. The code is a **distilled payload,
not a seed dump** (shoe identity + rule set + mode + seats + counting style + starting bankroll, with the
seed scrambled in). Two enforced rules: **no padding bits**, and **a reversal is not a scramble**. The
decoder **rejects, never repairs** — it never clamps a decoded value. Refusals: a **continuation** shoe, and
a **Daily** shoe (the date *is* the seed, so a Daily code is a solved puzzle).

**The Daily is ONE SHOE PER DAY, and a scored day opens the SUMMARY — never another shoe.**
`Daily::gateFor()` answers `ShowSummary`. The Daily's fixed rule set is what makes its streak comparable —
which is why a challenge must never run inside it, and why no cheating-lens surface is reachable there.

---
## 5. The rules every change inherits

These are **properties of the current tree, not preferences.** `IDEAS.md` numbers them 1–8; every 0.5
feature inherits all of them. §4 above already carries rules 1–4 and 6 (a shoe is its seed · a seed describes
a *fresh* shoe · new RNG goes through `Deck::shuffleWithSeed` · say which mode you read · the schema policy).
The remainder:

**Rule 5 — a session that must not touch the career profile says so with one predicate.**
`Game::persistsProgress()` gates the write path, the history path **and** the achievement path together, and
`tests/test_persists_progress.cpp` locks it. The test every such feature carries is the same: **a run leaves
the saved profile byte-identical.** Two sibling mechanisms exist and **neither is a substitute:**
`setPersistable(false)` is a blanket write-off for a seat that builds its own table (the Daily, the
tournament, every NPC), and the narrow commit (`commitDailyResult()` / `commitTournamentShoe()`) records
exactly one thing by read-modify-write of the career file. The trap the Daily taught: the profile's own
`currentHistory` is the **career's** in-progress shoe, so a non-career session must never let it into its
records — which is why `addModeShoe` takes the caller's rounds verbatim while `addCareerShoe` overwrites them.
**#1, #2, #4b, #8 and #10 all run on the live `Game`, so all of them inherit this.**

**Rule 7 — anything that draws a new string, chart, or layout goes through a pure helper:** a function with
no window and no `Game&`, and test that. Every feature that skips this becomes untestable, which is the root
cause of the whole 0.4 defect list. `ChartPrimitives.hpp` and `HistoryBrowser.hpp` are the pattern to copy.
Layout is part of it: derive every position from the **view** size
(`StatsDashboard::worldDrawSize()`, `GameRenderer::worldSizeOf()`), never from absolute pixels or window
pixels — window pixels and world units coincide only at 1600×900.

**Rule 8 — the app can reconstruct any past shoe exactly, and a fork reveals the dealer's hole card.** That
is a **cheating lens**. Anything shipping on it must be labelled **study**, and none of it may be usable
inside a Daily — the app can rebuild today's shoe from its date, so a Daily is a solved puzzle to anyone who
knows that. This binds 0.5's B1 (leak EVs), B2 (the fork), A2 (the comparison) and #4's codes.

**Three more, earned the hard way — two in 0.4, one in 0.5 (not in `IDEAS.md`'s list):**

- **A mode flag set on entry must be cleared on every other entry.**
  `SessionLifecycle::beginExclusiveSession()` is the single place. B25: `tournamentActive_` was set by the
  tournament entry point and cleared by *nothing*, so a later ordinary game ran under tournament rules — the
  Daily's flag arrived with the same defect and was caught pre-ship. Every 0.5 feature that adds a session
  kind (Simulation Lab, Practice Tool, Challenges) is exactly this shape.
- **`Player::getProfile()` returns by value.** Never bind it to `const auto&` (it dangles — this has caused a
  bug). And **a per-frame consumer of it is a defect on arrival**: read shoe history **once at entry** and
  cache. B28 was the Daily's new screens copying the whole career profile **twice a frame** — measured at
  **481 ms of CPU per second at 60 fps** on a 3.55 MB profile. The test that ships with a cache is the
  **staleness** one, not the speed one.

- **A new screen is testable only through a named overlap case, and a new `HUDState` field only through a
  named reset case.** Both were earned in 0.5 (A5), and every 0.5 feature inherits them.

  **The shape a new screen must satisfy:** a `TEST_CASE("Layout overlap <screen>")` that asserts, at
  **1600×900 AND 900×560**, that no two rects the renderer is allowed to **draw** overlap — using the
  shared `PresentationLayout::rectsOverlap` / `rectInside` predicates, in **world units** only. Three
  traps are load-bearing: assert on **drawn rects, never hover bands** (hover bands overlap *by design* —
  `hitTestRowBand` resolves by nearest centre, so a band-based seam reports false positives on the menu
  forever); a screen that lays out in the **fixed** world (HUD, Replay) is size-independent by construction,
  so its 900×560 pass proves that invariance rather than a reflow; and a pair that legitimately overlaps —
  a full-height scroll track crossing a control band — is **excluded with the reason stated in the case**,
  not hidden in a helper. A check that has only ever reported 0 is indistinguishable from one pointed at
  empty space, so every new overlap case must be shown red once with the thing it checks broken.

  **The shape a new `HUDState` field must satisfy:** a `TEST_CASE("State field reset <field>")` that
  drives a real `Game` under `test_support::IsolatedHome` and names its writer and reset path **by
  function**. Exactly one of four classifications, and the classification is the contract:
  **per-frame synced** (poison it, re-sync, it must return to the live-derived value — never sticky),
  **self-expiring timer** (arm it, tick past its lifetime, it reaches 0), **cleared with its partner**
  (the field is emptied by the path that owns the value it belongs to), or **dead — no writer anywhere**
  (a placeholder, not a proof: the first round that adds a writer owes a real reset path). A session-
  scoped preference is the B25 shape — set on entry, it must be cleared in `SessionLifecycle::beginExclusiveSession()`,
  and when the HUD mirrors a preference per pane, **both halves** go back together or the fix is half a fix.
  `Game::updateHUDState()` reads `players[0]` unguarded, so every such case must `startNewGame()` first.
---

## 6. Conventions to preserve

Several of 0.4's defects were deviations from exactly these.

- **Headless-first tests.** `Game(bool headless)` + `setDeck(...)` + `*ForTest()` accessors. No display, no
  audio device, no filesystem outside a temp dir.
- **One source of truth shared by draw and test.** `mainMenuItems()` / `gameRuleRows()` return the same data
  the renderer paints. Extend this to the remaining display strings — it is what makes presentation defects
  testable at all.
- **Additive JSON**, per §4's schema policy.
- **Centralise shared side effects in the existing choke points** (§3), not a second call site.
- **`AppMode` owns its state machine.** Add a mode value with its own tick/draw/input path; never ad-hoc
  booleans scattered through `update()`.
- **Narrow `const GameRules&` threading** — do not hand out mutable game-wide config.
- **Enum-driven identity.** Every menu/row key in the tree is an **enum**, not a label; display order comes
  from `mainMenuItems()`. That is why `LayoutDump`'s keys are enum names and why the visual-check scripts
  survive a rename (this is what makes 0.5 B5's "Practice Tool" rename a one-string change).
  `MenuOption` / `AppMode` / `ShoeMode` / `Tab` values are **appended**, never inserted — navigation, the tab
  cycle and tests assert them by number.
- **Test naming:** flat `TEST_CASE`s with bracketed tags (e.g. `[ActionEV][Leak]`); read the numeric ctest
  ids **after** discovery, never predict them.
- **Style:** Allman braces, **ASCII-only literals** (U13: a UTF-8 literal reaching `sf::Text` is decoded as
  ANSI, so one glyph becomes three code points — build as `sf::String(U"…")` if you truly need one).

---

## 7. Environment, traps, and recipes

**Verified on this machine:** `Xvfb` ✔, ImageMagick `import` ✔, `xwd` ✔, `convert` ✔, python3 +
`python-xlib 0.33` ✔. **`xdotool` ✘ and `scrot` ✘ are NOT installed** — never write a repro recipe around
them; input is raw XTEST via python-xlib.

**⚠ Never append `-M` to a command copied out of `compile_commands.json`.** The CMake compile line ends in
`-MD -MT <obj> -MF <dep> -o <obj> -c <src>`. Adding `-M` switches GCC to dependency mode, and in that mode
the dependency list is written to the `-o` **target** — straight over the `.o`. The object is silently
replaced with text, the next link dies with `file format not recognized; treating as linker script`, and the
blame lands on whatever you edited last. This cost four clobbered objects once. Run sweeps with a
hand-written include list and no `-o`; if you reuse a real compile command, strip `-o`/`-c` first.

**⚠ Never run `cmake --build` concurrently with a `ctest` run against the same `build/`.**
`catch_discover_tests` re-runs the test binary; a parallel ctest still holds it mapped → `Text file busy`,
the binary gets deleted, and the next ctest reports stale results.

**Asking the binary where its rows are — never guess a pixel.**
`Blackjack2 --print-layout[=WxH]` prints the row tables the renderer *and* the hit-tests read, then exits
without a window. Every live script in `tools/visual_check/` resolves rows **by name** through it. A
hard-coded row pixel in that directory is a defect, and it has already voided a verification pass once
(U3/U11 "verified on screen" for four days while its harness clicked a `y=460` that had become the
Tournament row — the photographs were of the Tournament screen). Two more exit-before-any-window seams exist
so the harness never re-implements app logic: `--print-shoe-code=6x1234` prints a real 26-character token,
and `--load-shoe-code=TOKEN` starts the guest shoe the code describes. (The second is the only way to drive
the import path under Xvfb: SFML cannot create an X input context there, so `TextEntered` never carries
unicode and the entry screen's typing cannot be driven synthetically.)

**On-screen harness rules:** resolve rows by name from `--print-layout`; crop a row's **slot** (`pitch/2`),
not its hover **band** (the band overlaps neighbours by design); crop in **world** units through
`resizeView`'s letterbox; assert the window is alive (baseline ink) before trusting a 0 diff; run the scripts
**one at a time** (two instances on one display capture each other and every diff reads 0); prove every check
**non-vacuous by breaking the code and watching it go red**. Screenshots land in `tools/visual_check/shots/`
(git-ignored); override with `BJ_SHOTS`/`BJ_REPO`/`BJ_BIN`. Five hard-coded-pixel scripts were **retired**
(U15) to `tools/visual_check/retired/` — parked, not deleted, and **must not be run as evidence**.

**Driving the game headlessly:**

```bash
Xvfb :97 -screen 0 1600x1024x24 >/dev/null 2>&1 &
DISPLAY=:97 stdbuf -oL ./build/Blackjack2 > /tmp/run.log 2>&1 &
# keys/clicks: python-xlib Xlib.display().screen().root + fake_input KeyPress/KeyRelease,
#              MotionNotify + ButtonPress for the mouse
DISPLAY=:97 import -window root /tmp/shot.png
```

Wrap the run in `stdbuf -oL` or the log is block-buffered and useless mid-run — and `stdbuf` is not enough if
the process dies: the logger flushes **per record** (`std::endl`), because a misleading log is worse than no
log. A suspected settlement bug during the crash hunt turned out to be exactly this: stdout block-buffering
truncating the log at a buffer boundary. **The game was right; the log was lying.**

**Hermeticity gate.** Capture `md5sum ~/.local/share/blackjack/saves/player_profile.json` **before** and
**after** the suite, against a baseline taken *outside* the suite. "md5 stable across a soak" is **not**
sufficient: a soak compares runs to each other, so a writer that emits identical content every run looks
stable from run 1 — that is how B17's writer survived. The gate also has a **false-positive direction**: if
the developer ran the real app in the window, the profile legitimately changed; check for a manual run before
treating a moved md5 as a leak, and size discriminates. Isolation is **process-scope**
(`test_support::IsolatedHome`, PID-namespaced, in `tests/test_process_isolation.cpp`) — **never add a
per-test HOME guard.**

**Flake classes, all closed, all with the same shape:** an unseeded shuffle reseeds from `std::random_device`,
so any test asserting against a random shoe is sweeping one random shoe per run (B18); a test crossing a shoe
boundary must **re-seed the deck afterwards** (B18/B20); a fixed `floor(rounds/5)` autosave assertion is
wrong because a split round settles **two** hands (B18). Use `Deck::shuffleWithSeed(seed)` /
`StrategyTrainer::startSessionWithSeedForTest()` — **seed the shuffle, never change it.** 0.5 B3 generalises
this into a harness.

**Doc drift in `.summaries/0.3/` — do not trust these:**
1. **There is no AddressSanitizer in the configured build** (`CMakeCache.txt` has no `-fsanitize`;
   `nm build/Blackjack2 | grep -c asan_report` is 0). The 0.3 caveat about "~75 SFML tests failing at exit
   from libdbus LeakSanitizer teardown" does not apply; `ASAN_OPTIONS=detect_leaks=0` is a no-op.
2. Tests are one binary with an **explicit** source list, not a glob.
3. Installed SFML is **3.1.0**, not 3.0.

**`clite` lives in `~/.local/bin`** and is absent from a stripped non-login non-interactive environment
(`.bashrc` returns early on its `case $- in *i*)` guard; `.profile` is login-only).
`hetero_lib.bootstrap_path()` resolves and prepends it explicitly, so the orchestrator is immune;
cron/systemd jobs need the PATH set in the unit/crontab. Do not add it to `.bashrc` again.

## 8. Working contract and hard guardrails

**The gate, run after EVERY step:**

```bash
cmake --build build -j4 && ctest --test-dir build --output-on-failure   # the shipped orchestrator gate
ctest --test-dir build -N | tail -1                                      # record the count
```

**0.4's "no new features" is lifted — 0.5 is the feature phase.** What does not lift is the discipline:
**one feature per `NEXT_STEPS.md` section**; the test written **first** and **confirmed red**; the full suite
re-run after every step; **never finish with a lower test count than you started**; headless first,
`tools/visual_check/` for anything that only shows up on screen; one commit per milestone.

**Do not:**

- Revive Feature 6 (KO / Wong Halves / Omega II counting).
- Widen `GameRules` beyond exposing `maxSplitHands` (B10). A new dataset is not a `GameRules` change; a
  challenge's constraint is a `GameRules` **value**.
- Change the `AppMode` enum except by **appending** a value with its own state machine. Same for `ShoeMode`,
  `MenuOption`, `Tab`.
- "Fix" the `handActions` flat indexing — it is correct (§10). Clearing it is a finding, not a fix.
- Re-litigate anything already cleared in §10.
- Build plumbing ahead of a postponed idea (no `BetPolicy` extraction ahead of #2, no shared-shoe / ghost
  plumbing ahead of #9, no tutorial hooks ahead of #10).
- Add a parallel game engine, or a second RNG.
- Treat #6's shelving as licence to delete shipped UI.
- Correct history. `.summaries/0.4/CONTEXT.md`, `first_handoff.md` and `LEDGER.md` are the record of what was
  true when written and stay **byte-identical**; `LEDGER.md` is appended by the orchestrator, never by an
  agent. Editing a stale number in a historical file is a scope violation, not a fix.
- Invent a number. If a claim you are about to write is not a measured value, measure it first (`ctest -N`,
  `git rev-parse HEAD`, `md5sum`).
- Treat a screenshot as understanding. A screenshot tells you *what* is broken, not *why* — test a suspected
  cause against the artifact (font cmap, library header, layout constant) before writing it into a doc.

**A `file:line` citation in these docs has a half-life of one feature.** A full pass over the ideas ledger's
reference table found eight rows that had drifted within a day and one that was flatly false. Prefer naming
the **function** over the line, and re-verify against source before building on any of them. Test **IDs**
shift when tests are inserted and the shift is not uniform across citations made on different dates — treat
IDs as **provenance, not addresses**, and locate a test by its **name**.

**If a fix reveals that a finding in these docs is wrong, correct the doc** rather than quietly working
around it — the next window trusts it, and a silent edit is how a stale claim survives.

---

---
## 9. Status tracker — where 0.4 landed

**Nothing in `.summaries/0.4/CONTEXT.md` §11 is Open.** The full per-ID table with commit hashes and test
numbers lives in `context_concise.md` §9 of 0.4 and in `NEXT_STEPS.md`'s triage table; it is not reproduced
here because 0.5 does not act on it. The shape of it, so a new window trusts the ledger:

- **B-series (B1–B28): closed.** Five 🔴 (B1 tournament overwrote the career profile, B2 toast never cleared,
  B3 side bet always printed "WON", B4 Reko count seeded from the compile-time deck count, B13 quitting
  mid-shoe deleted those hands), a long 🟠 band (escrow, input throttling, save-on-quit, empty-shoe guard,
  atomic save, the two `Serialization.hpp` copies, suite hermeticity, trainer mid-retry, hard-coded player
  name, one wrong-typed field destroying the profile, session-kind flags outliving their session, the Windows
  POSIX include, the Daily's per-frame profile copy), a 🟡 band (dead config, banner labels, the schema typo,
  dead reconstruction code, three unseeded tests, a `-j8` flake), and 🟢 tech debt (a seed field never
  assigned, a flag never read, save amplification, unbounded history, per-mode history missing entirely).
- **U-series (U1–U14): closed.** U15 (five visual-check scripts navigating by hard-coded pixel) is
  **Deactivated, not fixed** — retired to `tools/visual_check/retired/`, and it is 0.5's A4.
- **T1/T2/MS1: closed.**
- **B9 is closed by attribution** (the intermittent crash came from the developer's own manual playtesting);
  the flush and bounds guards shipped, and the StreamLog half is locked by the `B9 stream:` cases. Standing
  rule: if it reappears from ordinary play, reopen as a **new ID with a clean capture**.

**The defining fact of 0.4, and the reason 0.5's risk is where it is:** the suite was fully green while the
game carried user-visible defects, because the headless contract deliberately excludes the layers they lived
in — **mode lifecycle + persistence integration, HUD state lifetime, and strings inside `draw*()`.** The
logic underneath was correct in every case (B3 computed the right payout; the renderer threw the sign away).
0.5 writes features **into those same layers.** Hence `NEXT_STEPS.md` A5, and the Testing strategy.

**Carried forward into 0.5:** `NEXT_STEPS.md` Part A — A1 (the orchestrator is wired to `.summaries/0.4/`),
A2 (#4's comparison half, blocked on B2), A3 (the U14 coordinate defect live in `Replay.cpp`/`ReplayView.cpp`),
A4 (U15's retired scripts), A5 (two unbuilt test seams), A6 (B9 watch item), A7 (`ChartPrimitives` with no
consumer), A8 (the stale citation table), A9 (open decisions), A10 (`.clineignore`).

---

## 10. Cleared — investigated and **not** bugs

Recorded so the next window does not re-litigate them.

- **`handActions` flat indexing.** `Game::split()` appends the new hand at the end of the seat's vector while
  `handActions` is indexed flat, which *looks* like an off-by-one. It is safe: seats act strictly in order, so
  any slot after the current one is still empty. Verified with a standalone simulation, and the indexing is
  bounded correctly (no out-of-bounds). **Do not "fix" this without also changing turn order.**
- **A suspected settlement bug** during the crash hunt was **stdout block-buffering** truncating the log
  mid-line at a buffer boundary. The game was right; the log was lying.
- **Pause menu, trainer feedback and tournament UI** all render correctly; **window resizing** works well on
## 11. Decisions digest

Long-form rationales — **including what was rejected, and why** — live in `.summaries/0.4/CONTEXT.md` §5.
Every open 0.4 decision is **resolved**; do not reopen them. The 0.5 open decisions are in
`NEXT_STEPS.md` A9.

| # | Question | Answer |
|---|---|---|
| 1 | Do Tournament results touch the career profile? | **(b) a separate tournament history.** Career preservation via B1's gating; the separate store landed as MS1 (`tournamentShoes`) |
| 2 | When does the main bet leave the bankroll? | **(a) escrow at commit** (Model C) — `Player::pendingMainBet_`, side bet `pendingSideBet_` |
| 3 | $1,000 or $10,000 starting bankroll? | **$10,000 everywhere**; human and NPC share `STARTING_BANKROLL = 10000` |
| 4 | `maxSplitHands` — expose, restrict, or delete? | **Expose**, restricted to `{2, 3, 4, Unlimited}` |
| 5 | Keep the console control banner? | **Keep, trimmed** along the bottom middle |
| 6 | Name-entry screen in scope? | **In scope, implemented** — auto-prompt when the profile has no name, editable from the menu |
| 7 | Achievement toast duration? | **4 s** (`ACHIEVEMENT_TOAST_SECONDS`) — and 0.5 B6 must design the **queue** and the timer in one change |
| 8 | Bets-Placed histogram bounds? | **[10, 100] default, growing to the largest placed wager, hard-capped at `MAXIMUM_BET = 1000`** |
| 9 | Session view: a new dataset, or a view over per-shoe accumulators? | **A new session-scoped accumulator.** A session = one open play window, spanning shoes; resets only on open/close; distinct from career `longHistory` and per-shoe analytics |
| 13/14 | What is the shareable artifact, and where does the comparison land? | The **`ShoeRecord`**, on the clipboard — already replayable. The comparison screen lands **after #1 Decision Fork, as #4's milestone 4b** |

**Structural decisions worth carrying into 0.5:**

- **U1: hover is a visual state, not a selection.** Hover paints a pill + leading marker and never mutates
  `menuSelection`; gold stays reserved for the keyboard-selected row; a click activates.
- **U13: a string reaching `sf::Text` must be ASCII-only, or built as `sf::String(U"…")`.** SFML 3's
  `sf::String(const std::string&, const std::locale&)` is an **ANSI** conversion, so a UTF-8 literal becomes
  *three* code points. (The first explanation — "the font has no glyph" — was **wrong**; the Noto cmap maps
  U+203A fine.) Recorded trap: `Card::getSuitSymbol()` returns `u8"♠"[0]`, a single `char` — the truncated
  first byte of a UTF-8 sequence; it is **dead code**, so a trap, not a defect.
- **U12's per-graph control is a *view* toggle, not a *visibility* toggle:** a left click inside a side-panel
  pane moves only that pane between per-shoe and per-session; `G` applies one view to all.
- **Source and Scope are separate controls, never one list.** Career/Daily/Tournament is the **source**;
  Shoe/Session is the **scope**; each chart's title strip names its own axis.
- **A challenge is a constraint you play under, not a harder achievement.** No progress bars on challenges;
  never inside the Daily; tagged in the record; the constraint is a `GameRules` **value**.
- **The live ghost is dead.** A shoe is a function of the actions taken on it, so two diverging lines are two
  *different* shoes. Comparison is **post-hoc: two replays side by side.**

---

## 12. What is genuinely good (do not regress it)

These all held up under adversarial playtesting, and several 0.5 features will lean on them:

- **Core blackjack logic is correct.** Deal, hit, stand, double, split, surrender, insurance, dealer policy
  and settlement produced correct outcomes and correct bankroll arithmetic across many hands and multiple
  seats. B3 and B5 were a *display* bug and a *timing* question — neither is a settlement error. **The
  engine can be trusted to simulate; that is 0.5 B4's premise.**
- **The headless test suite is real** and asserts behaviour, not implementation.
- **The rules panel actually works.** Every rule change took effect in the live game. **That is B4's challenge
  constraint and B6's `rulesForShoe()` premise.**
- **Window resizing is handled well** on the main table.
- **Achievement unlocking, trainer feedback, the tournament's blind structure and the pause menu** all behave
  and render as intended.
- **The additive-schema discipline paid off** — profiles from earlier phases still load.
- **The seed seam is proven** (`[Golden]` reconstruction cases) — **B2's fork stands on it.**
## 13. Feature backlog — the 0.5 slate

`IDEAS.md` (in `.summaries/0.4/`) is the **source of truth for the designs**; this is the **sequencing**.
Order set 2026-11-13, re-sequenced the same day when #6 was shelved. **One feature per round.**

| # | Feature | Effort | Slate | New engine? | Depends on |
|---|---|---|---|---|---|
| 4 | **Shoe Codes + Daily Challenge** | S | **BUILT 2026-11-13** — codec `1629c0e`, import `d37a47f`, surface `40bcc9b`, Daily screens `66dbd4d`+B28 `b8663a6`+`e0dbffd`, **4a shoe-record share `b59d7de`** | No | — **only 4b (the comparison) is left, and it is blocked on #1** |
| 6 | Bankroll Chart tab | M | **SHELVED 2026-11-13** — the whole entry, **including the Progress tab that shipped** (the charts convey nothing: no axis values, ticks, gridlines, units or legend) | — | Leaves `ChartPrimitives` built with **no live consumer** |
| 3 | **Leak Report** — pricing your mistakes in dollars | M | **NOW FIRST UP** (`NEXT_STEPS.md` B1) | No | nothing. Self-contained, best value-to-effort |
| 1 | **Decision Fork** — "what would have happened" | L | 2nd (B2) | No — reuses the headless engine | the reconstruction, which is built and tested |
| — | The determinism harness | S | 3rd (B3) | Infrastructure | retires the shuffle-flake class suite-wide |
| 2 | **Simulation Lab** (Monte Carlo) | L | 4th (B4) | No — points the existing engine at a question | the `BetPolicy` extraction out of `BettingHandler` |
| 8 | **Practice Tool** — counting *or* basic strategy | S | 5th (B5) | No | nothing. A rename + a chooser + a count mask over `HUDState` |
| 7 | **Achievements *and* Challenges** | M | 6th (B6) | No | the per-mode aggregates (built), the toast queue, a settled answer on what a challenge is |
| 5, 9, 10 | Bet Spread Designer · Ghost Rival · Onboarding Campaign | L/M/L | **Postponed 2026-11-13** | — | design intact, not scheduled, **nothing may be built "for" them**. **#9's live half is DEAD, not postponed** |

**If only three get built:** #4 (done) → #3 → #1.

**The pattern worth noticing:** five of the ten ideas (#1, #2, #4, #8, #10) need the same thing — **a game
that runs without writing to the profile.** That is `Game::persistsProgress()`, one predicate consulted by
the save path, the history path and the achievement path together. It is built, and `tests/test_persists_progress.cpp`
locks it. The cheap high-value ideas are mostly presentation plus one or two pure functions, because the app
already records everything and already has a headless engine.

---

## 14. Document map

| File | Role | Who writes it |
|---|---|---|
| `.summaries/0.5/context_concise.md` (this) | The compacted working brief — architecture, contracts, traps, status | Maintained with the code |
| `.summaries/0.5/NEXT_STEPS.md` | **The plan.** Part A = what 0.4 left open; Part B = the feature slate, fix/test/done-when per item | Planner |
| `.summaries/0.5/ORCHESTRATION.md` | **Setup + usage of the two-model orchestrator** | Maintained with the harness |
| `.summaries/0.5/handoff_prompt.md` | The standing brief — paste into a fresh window, or `--brief` it | **You** |
| `.summaries/0.5/TASK.md` | This round's work order, planner → coder, cap **6,000 tokens** | Planner (via the orchestrator) |
| `.summaries/0.5/RESULT.md` | Coder → planner report | Coder |
| `.summaries/0.5/LEDGER.md` | Append-only round log | **Orchestrator only** |
| `.summaries/0.5/METRICS.jsonl` | One measured record per round | Orchestrator (`hetero_metrics.py`) |
| `.summaries/0.5/EVIDENCE.md` | Measured evidence entries, newest first, that the ledger rows point at | Planner |
| `.summaries/0.4/IDEAS.md` | **Feature backlog — the source of truth for each design. Not a plan**; nothing in it is committed work | Planner |
| `.summaries/0.4/CONTEXT.md` (~75k tokens) | The **evidence record** for 0.4: methodology, the full §13 audit log, long-form §5 rationales | **Planner only** — exceeds the coder's whole window. **Byte-identical: never edit** |
| `.summaries/0.4/NEXT_STEPS.md`, `context_concise.md`, `EVIDENCE.md`, `RESULT.md`, `LEDGER.md`, `first_handoff.md`, `hist_proof.cpp` | 0.4's record | Frozen. `hist_proof.cpp` compiles the real `PlayerProfile` with no game/display/framework and exits 0 when B13 holds |

**Regenerate the handoff prompt whenever the ledgers change:** a stale prompt reproduces stale assumptions in
a fresh window that has no way to check them. 0.4 lost real rounds to exactly that.

**The standalone proof, reproducible in 30 seconds:**

```bash
g++ -std=c++17 -I include -I /usr/local/include .summaries/0.4/hist_proof.cpp \
    src/PlayerProfile.cpp src/Logger.cpp -o /tmp/hist_proof -L/usr/local/lib -lsfml-graphics -lsfml-system
/tmp/hist_proof   # exits 0 ("OK", hands 8 → 9); 1 means you edited the wrong file
```

## 15. The orchestration framework — the essentials

**Full setup and usage: `ORCHESTRATION.md` in this folder.** The essentials, so a window can act without
opening it:

Two local models, one loop, pinned to separate GPUs. They **never talk to each other** — they talk through
**markdown files**, which makes every handoff inspectable, resumable and context-window-free.

| | Planner / Reasoner | Coder |
|---|---|---|
| Endpoint | Strata `localhost:8080` | Strata `localhost:8787` |
| Model | `swift-1.5-iq3_s` | `qwen3.8-flash-next-coder-iq1_m` |
| GPU | 0 | 1 |
| Context | 262,144 (~257,313 usable) | **65,536 (~60,705 usable)** |
| KV | `int8 --kv-resident 32768` | `q4_0 --kv-resident 32768` |
| Vision | **yes** (+ mmproj) | **no** |
| Cline mode | plan-like (reads, screenshots, decides, writes `TASK.md`) | act (edits, builds, tests, writes `RESULT.md`) |
| Config dir | `~/.cline-planner` | `~/.cline-worker` |

Cline's system prompt + tool schemas cost **4,831 tokens** before any task content, and the server **never
truncates** — an over-long request dies with HTTP 400. So `n_ctx − 4831` is a hard wall. That is why
`TASK.md` is capped at **6,000 tokens** and why the coder reads `TASK.md` **first**: `CONTEXT.md` (~75k
tokens) exceeds its whole window, and `NEXT_STEPS.md` / `IDEAS.md` fit but spend most of its room.

**Measurement:** each round appends one JSON line to `METRICS.jsonl` — six hard checks: `gate_passed`,
`test_count_not_lower`, `scope_respected`, **`scope_complete`**, `do_not_touch_clean`,
`no_forbidden_reads`. `scope_respected` fails an edit outside the declared set; `scope_complete` fails a
declared **literal** file the round never changed — so `TASK.md` must name **every** file it expects to be
written. Prove the checker can go red with `./hetero_selftest.py`; inspect what an agent actually did with
`./hetero_trace.py coder --tools`.

**⚠ The harness is still wired to `.summaries/0.4/`.** `HANDOFF_DIR` is a module constant in
`hetero_orch.py:69` and `hetero_metrics.py:53`, not a flag. Until `NEXT_STEPS.md` **A1** lands, every round's
`TASK.md` / `RESULT.md` / `LEDGER.md` / `METRICS.jsonl` will be written into **0.4**.

---

## 16. The rows 0.5 builds on (from `IDEAS.md`'s Verified reference table)

**Re-audited row by row at HEAD `19a32c5`, suite 461, applied by A8b — citations name functions, never lines.**
The audit point was `7fd9e4b`; the earlier `8a1ae19`/416 header is kept only as the audit point. See `.summaries/0.5/EVIDENCE.md` §A8a/§A8b.

| Thing | Where it lives |
|---|---|
| Shoe identity | `ShoeRecord`: `shuffleSeed` / `shoeDecks` / `shoeCardCount`, `mode`, `isContinuation`, `completed`, `bankrollAtShoeEnd` (`GameRecord.hpp`) |
| Shoe-mode router | `enum class ShoeMode`; `PlayerProfile::addShoeRecord()` → `addCareerShoe` / `addModeShoe` |
| Per-mode history + aggregates | `PlayerProfile.hpp` (`dailyShoes` / `tournamentShoes` / `multiplayerShoes`, `dailyStats` / `tournamentStats`, `tournamentsCompleted`); `ModeStats`; `handsWonInShoe`; caps 30/20/20 and career `MAX_LONG_HISTORY_SHOES = 100` (`Constants.hpp`) |
| Source-switch model | `include/HistoryBrowser.hpp` — `enum class Source`, empty-skipping, labelled |
| Seed seam | `Deck::shuffleWithSeed`, the shared shoe builder, program-defined `shuffleShoe`, `lastShuffleSeed`, accessor `Deck::shuffleSeed()` |
| Continuation reshuffle | `Deck::reshuffleWithRemaining` reseeds from `std::random_device` — a continuation shoe's order is **not** described by the recorded seed |
| Cut card consumes two cards | `Deck::draw()` — the cut-card branch pops a second card. **B2's hardest bug** |
| Non-persisting predicate | `Game::persistsProgress()` / `setPersistsProgress()`; consulted on the save, history and achievement paths; locked by `tests/test_persists_progress.cpp` |
| Narrow commits | `commitDailyResult()` and `commitTournamentShoe()` in `src/SessionLifecycle.cpp` |
| Deviations | `PlayerStats::recentDeviations` = last 10, cap enforced by erasing the front, **cleared at a shoe boundary**. **B1's career ledger cannot use it** |
| Bet math | `BasicStrategy::calculateKellyBet`, `calculateRekoBet`, `estimateEdgePercent` — **B4's `BetPolicy` extraction source** |
| Betting sizing | `BettingHandler` (composed, pure) — **the extraction site** |
| Trainer | `StrategyTrainer::startSession(deckCount, secondsPerSession)` + a deterministic variant — **B5's base, B1's "Drill these" target** |
| HUD fields | `HUDState` carries `bankroll`, `currentBet`, `runningCount`, `trueCount`, `edgePercent`, `basicStrategyHint`, `cardsRemaining`, `countingStyleName` — **B5's mask** |
| Achievements | `AchievementManager` (static table, `HandEvent` feed, `onNewShoe()`, per-shoe accumulators, `resetPerShoe()`) + `AchievementFeeder` (game → manager + toast) — **B6's shared feed** |
| Daily | `include/DailyChallenge.hpp` — FNV-1a date seed, `makeDateKey`, fixed rule set, streak, one-attempt gate; `DailyHistoryRows.hpp` |
| Chart series / geometry | `HUD::m_bankrollSeries` / `m_edgeSeries` + scoped accessors; `include/ChartPrimitives.hpp` (`frame`, `range`, `scaleY`, `polyline`, **`runningPeak`** — singular, `runningPeaks` does not exist in the tree — `drawdownBands`, `bucketExtremes`) — **no live consumer (A7)** |
| Dashboard tabs | `StatsDashboard::Tab` = Overview / Hands / Profits / Progress, **appended**; the history-browser source switch is a **different enum** — `enum class Source` in `include/HistoryBrowser.hpp`, cycled by the `Tab` **key** in `src/Replay.cpp`. A new `Tab` binding must check which of the two it means |
| Coordinate basis | `StatsDashboard::worldDrawSize()`; `GameRenderer::worldSizeOf()`. Window pixels and world units coincide only at 1600×900. **`Replay.cpp`/`ReplayView.cpp` still use `window.getSize()` — A3** |
| Menu row identity | `MenuOption` enum + `mainMenuItems()` + the `--print-layout` key (`include/LayoutDump.hpp`). **B5's rename touches the label switch in `src/GameRenderer.cpp` and nothing else** |
| Autosave cadence | `Constants::AUTO_SAVE_EVERY_HANDS = 5`, enforced in `HandEvaluator.cpp` — **B4's stall** |

---

## 17. What this 0.5 copy dropped (so nothing is silently lost)

This file is the 0.5 working brief, not a complete archive. Everything below is still in
`.summaries/0.4/context_concise.md` and, for the evidence narrative, in `.summaries/0.4/CONTEXT.md`. Go there
before re-deriving any of it.

- **The full §9 per-ID defect table** — every B1–B28, U1–U15, T1/T2/MS1 row with its severity glyph, its
  fix commit hash and its ctest ID. Compressed here to the shape of it (§9). The 0.4 `NEXT_STEPS.md` triage
  table is the same data with the primary site column.
- **`CONTEXT.md` §6 (the evidence log)** — the narrative of *how* each finding was established: Xvfb +
  python-xlib + 139 screenshots; the bankroll arithmetic that distinguished a display bug from a settlement
  bug; the two-readouts-on-one-screen signature of B4; the mtime-vs-exit-time asymmetry of B7.
- **`CONTEXT.md` §13 (the document audit log, ~1,745 lines)** — every dated correction, including which
  structural claims in earlier revisions were **wrong** and what replaced them.
- **`CONTEXT.md` §5's long-form rationales** — including what was rejected, and why.
- **The 0.4 per-defect writeups** (`NEXT_STEPS.md` 0.4, ~1,180 lines) — evidence, fix, test, done-when for
  each. 0.5 acts on none of them except through Part A.
- **The 0.4 "Definition of done" tick list** and the phase-by-phase narrative of how the suite grew.
- **The `IDEAS.md` per-idea long form** — not duplicated here at all. Read the idea you are building, end to
  end, every round.

**Why the pruning is safe:** 0.4's defects are closed and each carries a named regression test in the suite,
so the suite is the durable record of them. What 0.5 needs is the **contracts** (kept in full), the
**traps** (kept in full), the **environment recipes** (kept in full), and the **conclusions** (compressed).

It writes `/tmp/hist_proof_profile.json`, never the real save. Safe with a live profile present.

---


---

  the main table.
- **Suite hermeticity** post-B17/B18/B19: soak measured 12 clean / 0 failing, every run green, real profile
  md5 stable against an outside baseline.
- **The rules panel actually works.** Every rule change took effect in the live game. Only the *seed* (B4)
  and the *input throttling* (B6) were ever wrong.

---




