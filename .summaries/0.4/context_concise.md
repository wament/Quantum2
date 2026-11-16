# CONTEXT (concise) — Blackjack2

**What this file is.** A compacted working brief distilled from `.summaries/0.4/CONTEXT.md`
(2,367 lines / 301,823 bytes / ~75k tokens). This file is **628 lines / 44,791 bytes / ~11k tokens —
6.8× smaller** — so it fits the coder's usable window (~60,705 tokens) with ~50k left to work in.
`CONTEXT.md` stays on disk as the **evidence record** — the prose of *how* each finding was
established (§6), the full §13 audit log, and the long-form §5 decision rationales live only there.
**Nothing here overrides it**; if this file and the source disagree, the source wins, and if the
source and `CONTEXT.md` disagree, fix `CONTEXT.md`.

**Compacted 2026-11-16.** Every live number below was re-measured that day, not inherited.

**Read order:** this file → `NEXT_STEPS.md` (what to change, in order) → `IDEAS.md` (feature
backlog, only when a feature round is scheduled) → `TASK.md` (this round's work order).

---

## 1. Measured state (2026-11-16)

| Fact | Value |
|---|---|
| Branch / HEAD | `3.1` / `838ad65` (added only the orchestrator + `tests/test_hetero_smoke.cpp`) |
| Last **gameplay** commit | `b59d7de` (milestone 4a — shoe-record share) |
| Suite | **461/461 green** in `build/` (~12 s serial) — the directory the shipped gate uses |
| Stale counts | `out/build/GCC 13.3.0 x86_64-linux-gnu` reads **458**; committed count at `b59d7de` was **457** |
| Dirty file | `tests/test_logger.cpp` at **+82** — three uncommitted `[B9]` stream cases (ctest #359/#360/#361) |
| Real profile | `~/.local/share/blackjack/saves/player_profile.json` → md5 `ac722a6ae5db5ebbde28fac94239fb09`, **1,460,686 bytes** |
| §11 open items | **None.** B-series closed, U-series closed (U15 *deactivated*), T1/T2/MS1 closed |
| Historical, byte-identical | `CONTEXT.md` `6d3562857085e150cd9843c1983e79ad`, `first_handoff.md` `1739ad7e08114855f592721b09ca78c2` |

**The defining fact of phase 0.4:** the suite was fully green while the game carried user-visible
defects, because the headless contract deliberately excludes the layers they lived in — mode
lifecycle + persistence integration, HUD state lifetime, and strings inside `draw*()`. The logic
underneath was correct in every case (B3 computed the right payout; the renderer threw the sign
away). Two structural habits close that gap: **persistence round-trip integration tests**
(play → change mode → save → reload → assert invariants) and **renderer-string extraction** (move
display strings out of `draw*()` into pure helpers and assert on the strings).

---

## 2. Project snapshot

- **What:** desktop blackjack *teaching* simulator — Kelly betting, Hi-Lo/Reko counting,
  basic-strategy advisor, per-shoe + session analytics, replay/shoe history, player profiles,
  side bets, strategy trainer, tournament, achievements, Daily Challenge, shoe codes.
- **Stack:** C++17 for the game, **C++20 for the tests** (`CMakeLists.txt` sets the test target to
  20 — `test_achievements.cpp` uses designated initializers MSVC rejects under 17). SFML 3
  (`find_package` asks 3.0; **installed is 3.1.0** — do not "fix" it). CMake ≥3.10. Catch2
  **v3.6.0** via `FetchContent`. Vendored `nlohmann/json` in `include/nlohmann`.
- **Build (dev preset):** `cmake --preset "GCC 13.3.0 x86_64-linux-gnu"` →
  `out/build/GCC 13.3.0 x86_64-linux-gnu/`. **The orchestrator gate uses plain `build/`**:
  `cmake --build build -j4 && ctest --test-dir build --output-on-failure`.
- **Tests:** ONE Catch2 binary, `Blackjack2Tests`, with an **explicit source list** in
  `CMakeLists.txt` — *not* a glob. A new `tests/*.cpp` means editing that list. It links
  `SFML::Graphics` **and** `SFML::Audio` (SoundManager is in the test binary; headless-safe).
  Test-only shared infra lives in `tests/` (`test_support.hpp`), not `include/`.
- **Entry:** `main.cpp` → `Game::run()`. Three **windowless tool seams** that exit before any
  window and touch no profile: `--print-layout[=WxH]` (the row tables the renderer *and* the
  hit-tests read), `--print-shoe-code=DECKSxSEED`, `--load-shoe-code=TOKEN`.
- **Save file:** `$HOME/.local/share/blackjack/saves/player_profile.json`
  (`getSavePath()`, `src/Player.cpp`); falls back to `saves/player_profile.json` when `HOME` unset.
- **Window:** 1600×900 default, resizable. Everything draws into the **fixed 1600×900 world view**
  (`gameView`) with letterbox resize — layout must be derived from the view size
  (`StatsDashboard::worldDrawSize`), never `window.getSize()` (that was U14).
- **Key constants** (`include/Constants.hpp`): `STARTING_BANKROLL = 10000` (human *and* NPC),
  `MAXIMUM_BET = 1000`, `AUTO_SAVE_EVERY_HANDS = 5`, `MAX_LONG_HISTORY_SHOES = 100`,
  `ACHIEVEMENT_TOAST_SECONDS = 4.0`.

---

## 3. Architecture map

State is owned by `Game`; presentation and settlement are delegated friends.

| Concern | Owner |
|---|---|
| Loop, mode dispatch | `Game::run()` / `update()`, `AppMode` (`include/Game.hpp`) |
| Round/turn state machine | `RoundEngine::tick(dt, Game&)` |
| Settlement / blackjack check | `HandEvaluator` |
| Deal + side-bet resolution | `RoundDealer::deal()` / `resolveSideBets()` |
| Betting sizing | `BettingHandler` (composed, pure) |
| Session entry points | `SessionLifecycle` — `startNewGame`, `startTournamentSession`, `startTrainerSession`, `startStatsSession`, `startDailySession`, `beginExclusiveSession()` |
| Achievements | `AchievementManager` (rules) + `AchievementFeeder` (game → manager + toast) |
| Presentation | `GameRenderer` (single `modeTable()` dispatch), `HUD`, `StatBox`, `FontManager`, `Graphics`, `ChartPrimitives` |
| Input | `InputHandler` — event-driven for menus/play; **polled** for the rules panel (B6) |
| Persistence | `PlayerProfile` + `include/Serialization.hpp` |
| History source switching | `include/HistoryBrowser.hpp` (pure, tested: Career / Daily / Tournament) |
| Layout geometry for tooling | `include/LayoutDump.hpp` (`--print-layout`) |

**`AppMode`:** `MainMenu, Playing, Paused, ReplayHistory, ReplayPlaying, StrategyTrainer,
Tournament, Achievements, GameRules, StatsDashboard, NameEntry, ShoeCodeEntry, DailySummary,
DailyHistory`.

**`ShoeMode`** (`include/GameRecord.hpp`): `Regular = 0` (the only mode feeding career stats),
`DailyChallenge`, `Tournament`, `Multiplayer` (reserved, no producer), `Imported`.
**Appended values only — never insert**: persisted integers must not shift. Every range bound must
name the *last* enum value — a `ShoeMode` bound at `Multiplayer` silently rewrote saved `Imported`
records to `Regular`.

**Choke points — centralise shared side effects here, never add a second call site:**
`Game::resetShoeAnalytics()` (every per-shoe reset), `syncBettingAndSideBet()` (HUD sync),
`SessionLifecycle::beginExclusiveSession()` (clears every other session kind),
`PlayerProfile::addShoeRecord()` (the mode router), `Game::persistsProgress()` (the
non-persisting-session predicate), and `mainMenuItems()` / `gameRuleRows()` — the one source of
truth shared by drawing, hover, click, keyboard nav and `--print-layout`.

---

## 4. Persistence and the data model

**One schema header.** `include/Serialization.hpp` is the only copy (B15 deleted
`src/Serialization.hpp`). Any schema edit targets that file alone. Verify with
`g++ -I include -M src/PlayerProfile.cpp` — hand-written include list, **no `-o`** (see §8).

**Two-tier read contract.** Four core keys use `j.at()` and therefore **throw** if absent:
`name`, `bankroll`, `stats`, `longHistory`. Every additive key uses `j.value(key, default)` and
degrades. The `at()` half is what turns a truncated file into a total wipe, because the load path
recovers from a throw by moving the damaged file aside and starting fresh.

**Three traps in that contract, each one a defect that actually shipped:**
1. `j.value(key, default)` applies its default only when the key is **absent**. A key present with
   the **wrong type** throws `type_error.302` (B24 destroyed an entire profile this way).
2. **Nested reads are still strict** — `from_json(RoundRecord&)` and `from_json(HandOutcome&)` use
   `j.at()` for every field, and a throw there relocates the whole profile (B24, B26).
3. **A guard placed *after* the statement it guards is not a guard** (B26: the B24 guard was added
   *below* the unguarded `j.at("rounds")` it was meant to replace — dead code).

**"The record is the source of truth."** `save()` does not write in-memory stats verbatim: when
`longHistory` is non-empty it recomputes every record-derivable stat via
`careerStatsFromHistory()` (`src/PlayerProfile.cpp`) and overwrites them, keeping only the
non-recordable trackers (`splits`, `doubles`, `betsPlaced`, `betSum`, `betDistribution`, strategy
counters). Guardrails: `tests/test_stats_batching.cpp` proves the recompute matches the live
per-hand increments; `test_profile_settings.cpp` locks B13 — an in-progress shoe's rounds survive a
save/load and still book into career stats. `currentHistory` **is** serialised (B13), read guarded
so legacy mid-shoe-quit saves still load.

**`gameRules` nested object keys:** `numDecks`, `dealerStandsOnSoft17`,
`doublesAfterSplitAllowed`, `resplitAcesAllowed`, `resplitTensAllowed` (B12 fixed the
`resplitTentsAllowed` typo; the typo'd key survives only as an additive read fallback),
`surrenderType`, `maxSplitHands` (B10: a real, persisted, user-editable field, cycled only through
`{2, 3, 4, Unlimited}`; the `-1` unlimited sentinel is guarded explicitly at **both** enforcement
sites — `Game.cpp` and `RoundEngine.cpp` — so it never reads as a large finite cap).

**A shoe is its seed, not a copy of itself.** `ShoeRecord` stores `shoeDecks` + `shuffleSeed` +
`shoeCardCount` (+ `mode` + `dateKey`). `Deck::create(decks)` then `shuffleWithSeed(seed)` rebuilds
that shoe card for card, cut card included (proven by the `[Golden]` cases). The shuffle is
**program-defined** (`shuffleShoe`, `src/Deck.cpp`) — not `std::shuffle`, whose output is
implementation-defined — so a seed means the same shoe on every machine. **Any new RNG-dependent
feature goes through `Deck::shuffleWithSeed`; never a parallel engine**, or the feature measures a
shoe the game cannot produce.

**A seed describes a *fresh* shoe.** For `isContinuation == true`, `create + shuffleWithSeed`
rebuilds a shoe that was **never dealt** (the suite asserts the reconstruction differs from the real
order). Consequences: Replay is correct because it takes its card count from `shoeCardCount`, not
from the reconstruction; forks must refuse to fork past a reshuffle; shoe codes must refuse
continuation shoes; ghosts must not race on one. The seam to build **when a feature genuinely needs
it** (not speculatively) is `reshuffleWithRemainingWithSeed(played, seed)`.

**Per-mode history is separate, and capped.** Career `longHistory` is **Regular-only**
(`MAX_LONG_HISTORY_SHOES = 100`, oldest-first roll-up). Daily, tournament and multiplayer shoes live
in their own capped vectors (30 / 20 / 20), tagged by `ShoeRecord::mode` and routed by
`PlayerProfile::addShoeRecord()`. Daily *results* are a separate capped list (30). Any surface that
reads shoe history must state which mode it reads — `getLongHistory()` alone silently omits Daily
and tournament play. Reuse `HistoryBrowser.hpp` rather than inventing a second source model. Because
the caps evict, a measure taken "over history" is a measure over a **window**: evaluate at the
moment the shoe is booked, and keep aggregates incremental so a peak survives eviction.

**Schema policy (set 2026-11-12).** Write new fields unconditionally; read them with
`j.value(key, default)`. That is a partial-write guard, not legacy support — **a reader for a field
that is no longer written is banned.** When a field's *meaning* changes, bump a schema version and
wipe-and-rebuild; do not carry a translation branch. Legacy schema support was removed and history
reset on 2026-11-12.

---

## 5. The rules every change inherits

These are properties of the current tree, not preferences. `IDEAS.md` numbers them **1–8**; rules
**1–4** and **6** are restated in §4 above, so only the remainder appear here — keep `IDEAS.md`'s
numbering when citing one.

**Rule 5 — a session that must not touch the career profile says so with one predicate.**
`Game::persistsProgress()` gates the write path, the history path **and** the achievement path
together, and `tests/test_persists_progress.cpp` locks it. The test every such feature carries is
the same: **a run leaves the saved profile byte-identical.** Two sibling mechanisms exist and
neither is a substitute: `setPersistable(false)` is a blanket write-off for a seat that builds its
own table (the Daily, the tournament, every NPC), and the narrow commit (`commitDailyResult()` /
`commitTournamentShoe()`) records exactly one thing by read-modify-write of the career file. The
trap the Daily taught: the profile's own `currentHistory` is the **career's** in-progress shoe, so a
non-career session must never let it into its records — which is why `addModeShoe` takes the
caller's rounds verbatim while `addCareerShoe` overwrites them.

**Rule 7 — anything that draws a new string, chart, or layout goes through a pure helper:** a
function with no window and no `Game&`, and test that. Every feature that skips this becomes
untestable, which is the root cause of the whole 0.4 defect list. `ChartPrimitives.hpp` and
`HistoryBrowser.hpp` are the pattern to copy. Layout is part of it: derive every position from the
view size, never from absolute pixels or window pixels.

**Rule 8 — the app can reconstruct any past shoe exactly, and a fork reveals the dealer's hole
card.** That is a **cheating lens**. Anything shipping on it must be labelled study, and none of it
may be usable inside a Daily — the app can rebuild today's shoe from its date, so a Daily is a
solved puzzle to anyone who knows that.

**Two more, earned the hard way in 0.4 (not in `IDEAS.md`'s list):**

- **A mode flag set on entry must be cleared on every other entry.**
  `SessionLifecycle::beginExclusiveSession()` is the single place. B25: `tournamentActive_` was set
  by the tournament entry point and cleared by *nothing*, so a later ordinary game ran under
  tournament rules — the Daily's flag arrived with the same defect and was caught pre-ship.
- **`Player::getProfile()` returns by value.** Never bind it to `const auto&` (it dangles — this has
  caused a bug before). **A per-frame consumer of it is a defect on arrival** (B28: the Daily's new
  screens copied the whole profile twice a frame — 4.0 ms/copy → 481 ms of CPU per second at 60 fps
  on a 3.55 MB profile). Read shoe history **once at entry** and cache; the test that ships with a
  cache is the **staleness** one, not the speed one.

---

## 6. Conventions to preserve

Several of the defects in §9 are deviations from exactly these.

- **Headless-first tests.** `Game(bool headless)` + `setDeck(...)` + `*ForTest()` accessors. No
  display, no audio device, no filesystem outside a temp dir.
- **One source of truth shared by draw and test.** `mainMenuItems()` / `gameRuleRows()` return the
  same data the renderer paints. Extend this to the remaining display strings — it is what makes
  the presentation defects testable at all.
- **Additive JSON**, per §4's policy.
- **Centralise shared side effects in the existing choke points** (§3), not a second call site.
- **`AppMode` owns its state machine.** Add a mode value with its own tick/draw/input path; never
  ad-hoc booleans scattered through `update()`.
- **Narrow `const GameRules&` threading** — do not hand out mutable game-wide config.
- **Enum-driven identity.** Every menu/row key in the tree is an **enum**, not a label; display
  order comes from `mainMenuItems()`. That is why `LayoutDump`'s keys are enum names and why the
  visual-check scripts survive a rename. `MenuOption`/`AppMode` values are **appended**, never
  inserted — navigation and tests assert them by number.
- **Test naming:** flat `TEST_CASE`s with bracketed tags (e.g. `[Logger][B9]`); read the numeric
  ctest ids **after** discovery, never predict them.
- **Style:** Allman braces, ASCII-only literals.

---

## 7. Environment, traps, and recipes

**Verified on this machine:** `Xvfb` ✔, ImageMagick `import` ✔, `xwd` ✔, `convert` ✔, python3 +
`python-xlib 0.33` ✔. **`xdotool` ✘ and `scrot` ✘ are NOT installed** — never write a repro recipe
around them; input is raw XTEST via python-xlib.

**⚠ Never append `-M` to a command copied out of `compile_commands.json`.** The CMake compile line
ends in `-MD -MT <obj> -MF <dep> -o <obj> -c <src>`. Adding `-M` switches GCC to dependency mode,
and in that mode the dependency list is written to the `-o` **target** — straight over the `.o`. The
object is silently replaced with text, the next link dies with `file format not recognized; treating
as linker script`, and the blame lands on whatever you edited last. This cost four clobbered objects
once. Run sweeps with a hand-written include list and no `-o`; if you reuse a real compile command,
strip `-o`/`-c` first.

**⚠ Never run `cmake --build` concurrently with a `ctest` run against the same `build/`.**
`catch_discover_tests` re-runs the test binary; a parallel ctest still holds it mapped →
`Text file busy`, the binary gets deleted, and the next ctest reports stale results.

**Asking the binary where its rows are — never guess a pixel.**
`Blackjack2 --print-layout[=WxH]` prints the row tables the renderer *and* the hit-tests read, then
exits without a window. Every live script in `tools/visual_check/` resolves rows **by name** through
it. A hard-coded row pixel in that directory is a defect, and it has already voided a verification
pass once (U3/U11 "verified on screen" for four days while its harness clicked a `y=460` that had
become the Tournament row — the photographs were of the Tournament screen).

**On-screen harness rules:** resolve rows by name from `--print-layout`; crop a row's **slot**
(`pitch/2`), not its hover **band** (the band overlaps neighbours by design); crop in **world** units
through `resizeView`'s letterbox; assert the window is alive (baseline ink) before trusting a 0 diff;
run the scripts **one at a time** (two instances on one display capture each other and every diff
reads 0); prove every check **non-vacuous by breaking the code and watching it go red**.
Screenshots land in `tools/visual_check/shots/` (git-ignored); override with `BJ_SHOTS`/`BJ_REPO`/`BJ_BIN`.
Five hard-coded-pixel scripts were **retired** (U15) to `tools/visual_check/retired/` — parked, not
deleted, and **must not be run as evidence**.

**Driving the game headlessly:**

```bash
Xvfb :97 -screen 0 1600x1024x24 >/dev/null 2>&1 &
DISPLAY=:97 stdbuf -oL ./build/Blackjack2 > /tmp/run.log 2>&1 &
# keys/clicks: python-xlib Xlib.display().screen().root + fake_input KeyPress/KeyRelease,
#              MotionNotify + ButtonPress for the mouse
DISPLAY=:97 import -window root /tmp/shot.png
```

Wrap the run in `stdbuf -oL` or the log is block-buffered and useless mid-run — and `stdbuf` is not
enough if the process dies: the logger flushes **per record** (`std::endl`), because a misleading log
is worse than no log. A suspected settlement bug during the crash hunt turned out to be exactly
this: stdout block-buffering truncating the log at a buffer boundary. The game was right; the log
was lying.

**Hermeticity gate.** Capture `md5sum ~/.local/share/blackjack/saves/player_profile.json` **before**
and **after** the suite, against a baseline taken *outside* the suite. "md5 stable across a soak" is
**not** sufficient: a soak compares runs to each other, so a writer that emits identical content
every run looks stable from run 1 — that is how B17's writer survived. The gate also has a
**false-positive direction**: if the developer ran the real app in the window, the profile
legitimately changed; check for a manual run before treating a moved md5 as a leak, and size
discriminates. Isolation is **process-scope** (`test_support::IsolatedHome`, PID-namespaced, in
`tests/test_process_isolation.cpp`) — **never add a per-test HOME guard.**

**Flake classes, all closed, all with the same shape:** an unseeded shuffle reseeds from
`std::random_device`, so any test asserting against a random shoe is sweeping one random shoe per
run (B18); a test crossing a shoe boundary must **re-seed the deck afterwards** (B18/B20); a
fixed `floor(rounds/5)` autosave assertion is wrong because a split round settles **two** hands
(B18). Use `Deck::shuffleWithSeed(seed)` / `StrategyTrainer::startSessionWithSeedForTest()` —
seed the shuffle, never change it.

**Doc drift in `.summaries/0.3/` — do not trust these:**
1. **There is no AddressSanitizer in the configured build** (`CMakeCache.txt` has no `-fsanitize`;
   `nm Blackjack2 | grep -c asan_report` is 0). The 0.3 caveat about "~75 SFML tests failing at exit
   from libdbus LeakSanitizer teardown" does not apply; `ASAN_OPTIONS=detect_leaks=0` is a no-op.
2. Tests are one binary with an **explicit** source list, not a glob.
3. Installed SFML is **3.1.0**, not 3.0.

**`clite` lives in `~/.local/bin`** and is absent from a stripped non-login non-interactive
environment (`.bashrc` returns early on its `case $- in *i*)` guard; `.profile` is login-only).
`hetero_lib.bootstrap_path()` resolves and prepends it explicitly, so the orchestrator is immune;
cron/systemd jobs need the PATH set in the unit/crontab. Do not add it to `.bashrc` again.

---

## 8. Working contract and hard guardrails

**The gate, run after EVERY fix:**

```bash
cmake --build build -j4 && ctest --test-dir build --output-on-failure   # the shipped orchestrator gate
ctest --test-dir build -N | tail -1                                      # record the count
```

Phase 0.4's "no new features" is **lifted — 0.5 is the feature phase.** What does not lift is the
discipline: **one feature per `NEXT_STEPS.md` section**; the test written **first** and **confirmed
red**; the full suite re-run after every step; **never finish with a lower test count than you
started**; headless first, `tools/visual_check/` for anything that only shows up on screen;
one-bug-one-commit.

**Do not:**
- Revive Feature 6 (KO / Wong Halves / Omega II counting).
- Widen `GameRules` beyond exposing `maxSplitHands` (B10). A new dataset (U12's session view) is not
  a `GameRules` change.
- Change the `AppMode` enum except by **appending** a value with its own state machine.
- "Fix" the `handActions` flat indexing — it is correct (§10). Clearing it is a finding, not a fix.
- Re-litigate anything already cleared in §10.
- Build plumbing ahead of a postponed idea (no `BetPolicy` extraction ahead of #2, no shared-shoe
  plumbing ahead of #9, no tutorial hooks ahead of #10).
- Correct history. `CONTEXT.md`, `first_handoff.md` and `LEDGER.md` are the record of what was true
  when written and stay **byte-identical**; `LEDGER.md` is appended by the orchestrator, never by an
  agent. Editing a stale number in a historical file is a scope violation, not a fix.
- Invent a number. If a claim you are about to write is not a measured value, measure it first
  (`ctest -N`, `git rev-parse HEAD`, `md5sum`).
- Treat a screenshot as understanding. A screenshot tells you *what* is broken, not *why* — test a
  suspected cause against the artifact (font cmap, library header) before writing it into a doc.

**A `file:line` citation in these docs has a half-life of one feature.** A full pass over the ideas
ledger's reference table found eight rows that had drifted within a day and one that was flatly
false. Prefer naming the **function** over the line, and re-verify against source before building on
any of them.

**If a fix reveals that a finding in these docs is wrong, correct the doc** rather than quietly
working around it — the next window trusts it, and a silent edit is how a stale claim survives.

---

## 9. Status tracker

**Nothing in `CONTEXT.md` §11 is Open.** Severity glyphs are the originals
(🔴 critical · 🟠 major · 🟡 minor · 🟢 tech · ✅ cleared).

| ID | What it was | Status |
|---|---|---|
| B1 🔴 | Tournament overwrites the career profile | **Resolved 2026-11-07** `5107aa7` |
| B2 🔴 | Achievement toast never clears | **Resolved 2026-11-06** `f3aeb1f` (4 s) |
| B3 🔴 | Side bet always reports "WON" (renderer `abs()` before the sign test) | **Resolved 2026-11-06** `c7978f1` |
| B4 🔴 | Reko count seeded from the compile-time deck count | **Resolved 2026-11-06** `3924b56` |
| B13 🔴 | Quitting mid-shoe deletes those hands from career stats | **Resolved 2026-11-06** `387a3e0` |
| B5 🟠 | Main bet never escrowed; bankroll can go negative | **Resolved 2026-11-07** `4f85d37` — escrow at commit |
| B6 🟠 | Rules-panel keyboard edit unthrottled (frame-rate dependent) | **Resolved 2026-11-06** `584aa4b` — edge-triggered |
| B7 🟠 | Escape-to-quit skips the profile save | **Resolved 2026-11-06** `11b187b` |
| B8 🟠 | `Deck::draw()` no empty-shoe guard | **Resolved 2026-11-07** `11f6f50` |
| B9 🟠 | Flaky crash + unflushable logger | **Resolved 2026-11-12**, all three clauses: flush-per-record `d6d6436`, overlay-bounds guard `facea14`, and the StreamLog half locked 2026-11-16 by the `B9 stream:` cases in `tests/test_logger.cpp` (#359–#361). The original intermittent crash stays **unreproducible** and carries no test |
| B14 🟠 | Non-atomic save; corrupt file → silent wipe | **Resolved 2026-11-06** `9d1d125` |
| B15 🟠 | Two live copies of `Serialization.hpp` | **Resolved 2026-11-06** `9a89185` |
| B17 🟠 | Suite not hermetic: shared `/tmp` HOME dirs flaked `ctest -j8`, and the suite wrote the **developer's real** profile | **Resolved 2026-11-09** — one shared RAII `test_support::IsolatedHome` (PID-namespaced), **process** scope |
| B19 🟠 | Trainer presents a natural blackjack when the shoe empties mid-retry | **Resolved 2026-11-09** — end the session, do not present the hand |
| B23 🟠 | Displayed player name hard-coded (`Player("William")` at four sites) | **Resolved 2026-11-12** — the profile owns the name |
| B24 🟠 | One wrong-typed field destroyed the entire profile | **Resolved 2026-11-12** |
| B25 🟠 | Session-kind flags outlive their session | **Resolved 2026-11-12** — `beginExclusiveSession()` |
| B27 🟠 | A Windows release blocked by test-only POSIX (`<unistd.h>` in `test_support.hpp`, ~25 TUs) | **Resolved 2026-11-12** |
| B28 🟠 | Daily's new screens copied the whole profile twice per frame | **Resolved 2026-11-13** `b8663a6` — cache at entry; `dailyHistoryRows()` returns const& |
| B10 🟡 | `maxSplitHands` dead config | **Resolved 2026-11-07** `69cd9e8` |
| B11 🟡 | Startup control banner mislabels the betting-phase keys | **Resolved 2026-11-07** |
| B12 🟡 | Save-schema typo `resplitTentsAllowed` | **Resolved 2026-11-06** |
| B16 🟡 | `reconstructDeckAtRound()` dead and wrong | **Resolved 2026-11-07** `5f81d48` |
| B18 🟡 | Three tests asserted against an unseeded OS RNG | **Resolved 2026-11-09** — `Deck::shuffleWithSeed`, `startSessionWithSeedForTest()` |
| B20 🟡 | `#175` flaked under `ctest -j8` on an unseeded shuffle | **Resolved 2026-11-12** |
| B21 🟢 | `ShoeRecord::shuffleSeed` serialized + documented but **never assigned** | **Resolved 2026-11-12** — the shoe is stored as its seed |
| B22 🟢 | `ShoeRecord::isContinuation` set, never read, never serialized | **Resolved 2026-11-12** |
| B26 🔴 | The B24 nested-read guard was **dead code** (placed below the statement it guards) | **Resolved 2026-11-12** |
| U1, U2, U3, U6, U11 🟡 | Vision-critical set (menu hover/selection, pause panel, reflow, card fan + totals, resize drift) | **Resolved 2026-11-09**; the on-screen evidence was **re-derived by measurement 2026-11-13 (38/38)** after the old harness proved void — the *fixes* stood, the *instrument* was broken |
| U4, U5, U7, U8, U9, U10 🟡 | UI/UX set (betting hint, count-box label, name entry, bankroll parity, side-bet paytable, stats) | **Resolved this phase** |
| U12 🟡 | Side-panel graphs: no per-graph control, no session view, Bets-Placed axis spanned `[0, 1000]` | **Resolved 2026-11-12** — all three parts |
| U13 🟡 | Non-ASCII text reaching SFML as `std::string` renders as tofu | **Resolved 2026-11-09** — locked by `isSfmlSafeAscii` |
| U14 🟡 | Stats dashboard laid out in window pixels while drawing into the 1600×900 world view | **Resolved 2026-11-12** |
| U15 🟡 | Five visual-check scripts navigate by **hard-coded row pixels** | **Deactivated 2026-11-13** — retired to `tools/visual_check/retired/`. **Not fixed**; must not be run as evidence |
| T1 🟢 | Save amplification (profile rewritten every settled round) | **Resolved 2026-11-12** — write cadence gated (`AUTO_SAVE_EVERY_HANDS = 5`), storage compacted, shoe stored as a seed |
| T2 🟢 | Unbounded history | **Resolved** — `MAX_LONG_HISTORY_SHOES = 100` + oldest-first roll-up |
| MS1 🟢 | Daily/tournament sessions recorded **no history at all** | **Resolved 2026-11-12** — per-mode capped vectors, career stats untouched |

---

## 10. Cleared — investigated and **not** bugs

Recorded so the next window does not re-litigate them.

- **`handActions` flat indexing.** `Game::split()` appends the new hand at the end of the seat's
  vector while `handActions` is indexed flat, which *looks* like an off-by-one. It is safe: seats
  act strictly in order, so any slot after the current one is still empty. Verified with a
  standalone simulation. **Do not "fix" this without also changing turn order.** Separately checked:
  the indexing is bounded correctly (no out-of-bounds).
- **A suspected settlement bug** during the crash hunt was **stdout block-buffering** truncating the
  log mid-line at a buffer boundary. The game was right; the log was lying.
- **Pause menu, trainer feedback and tournament UI** all render correctly; **window resizing** works
  well on the main table.
- **Suite hermeticity** post-B17/B18/B19: soak measured 12 clean / 0 failing, every run green, real
  profile md5 stable against an outside baseline.

---

## 11. Decisions digest

Long-form rationales — **including what was rejected, and why** — live in `CONTEXT.md` §5. Every
open decision is **resolved**; do not reopen them.

| # | Question | Answer |
|---|---|---|
| 1 | Do Tournament results touch the career profile? | **(b) a separate tournament history.** Career preservation via B1's gating; the separate store landed as MS1 (`tournamentShoes`) |
| 2 | When does the main bet leave the bankroll? | **(a) escrow at commit** (Model C) — `Player::pendingMainBet_`, side bet `pendingSideBet_` |
| 3 | $1,000 or $10,000 starting bankroll? | **$10,000 everywhere**; human and NPC share `STARTING_BANKROLL = 10000` |
| 4 | `maxSplitHands` — expose, restrict, or delete? | **Expose**, restricted to `{2, 3, 4, Unlimited}` |
| 5 | Keep the console control banner? | **Keep, trimmed** along the bottom middle (unblocked B11) |
| 6 | Name-entry screen in scope for 0.4? | **In scope, implemented** `e157052` — auto-prompt when the profile has no name, editable from the menu |
| 7 | Achievement toast duration? | **4 s** (`ACHIEVEMENT_TOAST_SECONDS`) |
| 8 | Bets-Placed histogram bounds? | **[10, 100] default, growing to the largest placed wager, hard-capped at `MAXIMUM_BET = 1000`** |
| 9 | Session view: a new dataset, or a view over per-shoe accumulators? | **A new session-scoped accumulator.** A session = one open play window, spanning shoes; resets only on open/close; distinct from career `longHistory` and per-shoe analytics |
| 13/14 | What is the shareable artifact? | The **`ShoeRecord`**, on the clipboard — already replayable |

**Structural decisions worth carrying:**

- **U1: hover is a visual state, not a selection.** Hover paints a pill + leading marker and never
  mutates `menuSelection`; gold stays reserved for the keyboard-selected row; a click activates.
- **U13: a string reaching `sf::Text` must be ASCII-only, or built as `sf::String(U"…")`.** SFML 3's
  `sf::String(const std::string&, const std::locale&)` is an **ANSI** conversion, so a UTF-8 literal
  becomes *three* code points. (The first explanation — "the font has no glyph" — was **wrong**; the
  Noto cmap maps U+203A fine.) Recorded trap: `Card::getSuitSymbol()` returns `u8"♠"[0]`, a single
  `char` — the truncated first byte of a UTF-8 sequence; it is **dead code**, so a trap, not a defect.
- **U12's per-graph control is a *view* toggle, not a *visibility* toggle:** a left click inside a
  side-panel pane moves only that pane between per-shoe and per-session; `G` applies one view to all.
- **Shoe codes:** the v1 format is **fixed** and `shuffleShoe` is **frozen** — changing it invalidates
  every code in the wild, so it is a version bump with a stated migration. The code is a **distilled
  payload, not a seed dump** (shoe identity + rule set + mode + seats + counting style + starting
  bankroll, with the seed scrambled in). Two enforced rules: **no padding bits**, and **a reversal is
  not a scramble**. The decoder **rejects, never repairs** — it never clamps a decoded value.
  Refusals: a **continuation** shoe, and a **Daily** shoe (the date *is* the seed, so a Daily code is
  a solved puzzle).
- **An imported shoe is a GUEST:** `ShoeMode::Imported`, routed to **nothing** by `addShoeRecord()` —
  no history list, no career stat, structurally un-bookable as a Daily attempt. The session is also
  `persistsProgress = false`; the test proves the saved profile is **byte-identical** across an
  import. A guest is not a source: it must not re-encode (a chain of re-imports launders provenance).
- **The Daily is ONE SHOE PER DAY, and a scored day opens the SUMMARY — never another shoe.**
  `Daily::gateFor()` answers `ShowSummary` (appended to `GateAction`); `finishDailyShoe()` ends the
  run **on** `AppMode::DailySummary`. **Practice was not removed — it moved one level deeper**, onto
  the past-dailies list, where the player chooses *which* day. A run's **result** and its recorded
  **shoe** pair by **`dateKey`, not by index** (the two lists are capped independently, so index
  correspondence breaks the moment one drops an entry). The past-dailies list is **two rows per run**
  (a run row + its Replay row), because a *row* is the unit the existing hover/click/keyboard/
  `--print-layout` machinery understands; a run whose shoe rolled off the cap gets **no** Replay row,
  expressed as data, not a draw-time special case.
- **The Daily's summary numbers come from the CAREER FILE** (the Daily seat is ephemeral), and its
  share text is a **pure function** of them — `Daily::SummaryData` / `summaryFor()` / `summaryText()`.
- **The on-screen harness reads row geometry from the binary** (`--print-layout`), never a pixel.
- **The two ideas documents are merged; `IDEAS.md` is the single source of truth for the backlog.**
- **A comparison is TWO REPLAYS SIDE BY SIDE, never a ghost during play.** A blackjack shoe is a
  function of the actions taken on it: the first time two lines diverge they are no longer playing
  the same shoe. Comparison happens post-hoc, where neither line can contaminate a decision.

---

## 12. What is genuinely good (do not regress it)

These all held up under adversarial playtesting:

- **Core blackjack logic is correct.** Deal, hit, stand, double, split, surrender, insurance, dealer
  policy and settlement produced correct outcomes and correct bankroll arithmetic across many hands
  and multiple seats. B3 and B5 were a *display* bug and a *timing* question — neither is a
  settlement error.
- **The headless test suite is real** and asserts behaviour, not implementation.
- **The rules panel actually works.** Every rule change took effect in the live game. Only the *seed*
  (B4) and the *input throttling* (B6) were ever wrong.
- **Window resizing is handled well** on the main table.
- **Achievement unlocking, trainer feedback, the tournament's blind structure and the pause menu**
  all behave and render as intended.
- **The additive-schema discipline paid off** — profiles from earlier phases still load.

---

## 13. Feature backlog (the 0.5 slate)

`IDEAS.md` is the source of truth. **One feature per round** — each gets its own `NEXT_STEPS.md`
section, its own commits, its own verification, and its own on-screen check if it draws anything.
Two in one pass is not "efficient", it is an untestable merge. Effort: S < 1 day · M 1–2 d ·
L 3–5 d · XL ≥ 1 week.

| # | Feature | Effort | Slate |
|---|---|---|---|
| 4 | **Shoe Codes + Daily Challenge** — codec, import, surface, the Daily's one-and-done screens, the shoe-record share | S remaining | **BUILT 2026-11-13** (`1629c0e` codec · `d37a47f` import · `40bcc9b` surface · `66dbd4d`/`b8663a6`/`e0dbffd` Daily screens · `b59d7de` 4a share) |
| 6 | Bankroll Chart tab | — | **SHELVED 2026-11-13** — the whole entry, **including the Progress tab that shipped** (the charts convey nothing: no axis values, ticks, gridlines, units or legend). Leaves `ChartPrimitives` built with no live consumer |
| 3 | **Leak Report** — pricing your mistakes in dollars | M | **NOW FIRST UP.** Self-contained, no prerequisite, best value-to-effort |
| 1 | **Decision Fork** — "what would have happened" | L | 4th. The reconstruction it needs is built and tested; what remains is wiring, cut-card replay, UI. Largest of the approved three |
| — | The determinism harness | S | 5th. Infrastructure, not a feature: retires the shuffle-flake class suite-wide |
| 2 | **Simulation Lab** (Monte Carlo) | L | 6th. Needs `BetPolicy` extracted out of `BettingHandler` |
| 8 | **Practice Tool** — counting *or* basic strategy | S | 7th. A rename of the strategy trainer + a "what do you want to practise" chooser + a count mask over `HUDState`. Best live test of `persistsProgress()` |
| 7 | **Achievements *and* Challenges** | M | 8th. The existing twelve achievements stay; challenges are the *other* kind of thing |
| 5, 9, 10 | Bet Spread Designer · Ghost Rival · Onboarding Campaign | L/M/L | **Postponed 2026-11-13** — design intact, not scheduled, **nothing may be built "for" them**. **#9's live half is DEAD, not postponed**: no ghost seat, no race strip during play — comparison is post-hoc, two replays side by side |

The cheap high-value ideas are mostly presentation plus one or two pure functions; the app already
records everything (a shoe's exact order in sixteen bytes, per-round count and edge, every strategy
deviation) and already has a headless engine. Most ideas are new *questions the player can ask of
data the app is already writing down*.

---

## 14. Document map

| File | Role | Who writes it |
|---|---|---|
| `context_concise.md` (this) | The compacted working brief — architecture, contracts, traps, status | Maintained alongside `CONTEXT.md` |
| `CONTEXT.md` | The **evidence record**: methodology (§6), full §13 audit log, long-form §5 rationales | **Planner only** — ~75k tokens, exceeds the coder's whole window |
| `NEXT_STEPS.md` | What to change, in what order, with the test to write for each | Planner |
| `IDEAS.md` | Feature backlog, source of truth. **Not a plan** — nothing in it is committed work | Planner |
| `handoff_prompt.md` | The standing **defect** brief (paste into a fresh window) | **You** |
| `ideas_handoff_prompt.md` | The standing **feature** brief — same steps/gate, plus a Step 0 prefill and a per-idea table | **You** |
| `TASK.md` | This round's work order, planner → coder, cap **6,000 tokens** | Planner (via the orchestrator) |
| `RESULT.md` | Coder → planner report | Coder |
| `LEDGER.md` | Append-only round log | **Orchestrator only** |
| `METRICS.jsonl` | One measured record per round | Orchestrator (`hetero_metrics.py`) |
| `first_handoff.md`, `hist_proof.cpp` | Historical record; `hist_proof.cpp` compiles the real `PlayerProfile` with no game/display/framework and exits 0 when B13 holds | Frozen |

Regenerate both handoff prompts whenever `CONTEXT.md` §10–§13 change: a stale prompt reproduces
stale assumptions in a fresh window that has no way to check them.

**The standalone proof, reproducible in 30 seconds:**

```bash
g++ -std=c++17 -I include -I /usr/local/include .summaries/0.4/hist_proof.cpp \
    src/PlayerProfile.cpp src/Logger.cpp -o /tmp/hist_proof -L/usr/local/lib -lsfml-graphics -lsfml-system
/tmp/hist_proof   # exits 0 ("OK", hands 8 → 9) now that B13 is Resolved; 1 means you edited the wrong file
```

It writes `/tmp/hist_proof_profile.json`, never the real save. Safe with a live profile present.

---

## 15. The orchestration framework (shipped design)

Two local models, one loop, pinned to separate GPUs. They **never talk to each other** — they talk
through markdown files, which makes every handoff inspectable, resumable and context-window-free.

| | Planner / Reasoner | Coder |
|---|---|---|
| Endpoint | Strata `localhost:8080` | Strata `localhost:8989` |
| Model | `swift-1.5-iq3_s` | `qwen3.8-flash-next-coder-iq1_m` |
| GPU | 0 | 1 |
| Context | 262,144 (~257,313 usable) | **65,536 (~60,705 usable)** |
| KV | `int8 --kv-resident 32768` | `q4_0 --kv-resident 32768` |
| Vision | **yes** (+ mmproj) | **no** |
| Cline mode | plan-like (reads, screenshots, decides, writes `TASK.md`) | act (edits, builds, tests, writes `RESULT.md`) |
| Config dir | `~/.cline-planner` | `~/.cline-worker` |

Cline's system prompt + tool schemas cost **4,831 tokens** before any task content, and the server
**never truncates** — an over-long request dies with HTTP 400. So `n_ctx − 4831` is a hard wall.
That is why `TASK.md` is capped at 6,000 tokens and why the coder reads `TASK.md` **first**.

```bash
export PATH="$HOME/.local/bin:$PATH"
set -a; source .hetero.env; set +a
./hetero_setup.py            # resolve live model ids, write both role configs, sync .hetero.env
./hetero_healthcheck.py      # preflight; exits non-zero so a round cannot start broken
./hetero_orch.py "<task>" --verify
```

Useful flags: `--brief ideas_handoff_prompt.md` (a feature round) ·
`--vision "DISPLAY=:97 python3 tools/visual_check/check_u3_u11.py"` (screenshot first; the planner
reads the images, the coder cannot) · `--skip-plan` (dispatch the `TASK.md` already on disk) ·
`--workers 2` (**only** with explicit `## Chunk N` headings in `TASK.md`; default is 1) ·
`--check-cmd '...'` · `--thinking high`.

Measurement: each round appends one JSON line to `METRICS.jsonl` — five hard checks:
`gate_passed`, `test_count_not_lower`, `scope_respected`, `do_not_touch_clean`,
`no_forbidden_reads`; `--strict` makes a failure change the exit code. Prove the checker can go red
with `./hetero_selftest.py`. Inspect what an agent actually did with `./hetero_trace.py coder --tools`.
Worked examples: `hetero_EXAMPLES.md`.

**⚠ `CONTEXT.md`'s final section ("Autonomous orchestration framework", lines ~2340–2367) is
STALE.** It describes the **retired** design — `PLAN.md` as the handoff, LM Studio on
`localhost:1234`, `Qwen3.5-9B` as the worker, 64k context, `--workers 2`. The shipped design is the
table above. `CONTEXT.md` is historical record and stays byte-identical, so the correction lives
here and in `handoff_prompt.md`, not there.

---

## 16. What compaction dropped (so nothing is silently lost)

- **`CONTEXT.md` §6 (evidence log)** — the narrative of *how* each finding was established
  (Xvfb + python-xlib + 139 screenshots; the bankroll arithmetic that distinguished a display bug
  from a settlement bug; the two-readouts-on-one-screen signature of B4; the mtime-vs-exit-time
  asymmetry of B7). Read it before re-deriving any of it.
- **`CONTEXT.md` §13 (document audit log, ~1,745 lines)** — every dated correction, including which
  structural claims in earlier revisions were **wrong** and what replaced them. Read §13 before
  treating any statement in these docs as settled.
- **`CONTEXT.md` §5's rejected alternatives** — each decision records what was rejected and why.
  That is the part that stops a new window re-proposing it.
- **`NEXT_STEPS.md`'s per-defect fix recipes** with the named test to write, and **`IDEAS.md`'s**
  per-idea pitch / sketch / test surface / gotchas / dependencies.
- **The per-test ctest id tables** inside each §11 row. Read ids from `ctest -N` after discovery.

**Maintenance rule:** when `CONTEXT.md` gains a §13 entry, a §5 decision, or a §11 row, mirror the
*durable* part here (rules, contracts, traps, status) — not the narrative. Keep §1's measured table
honest: re-measure it, don't inherit it.
