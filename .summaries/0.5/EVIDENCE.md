# EVIDENCE — phase 0.5 evidence ledger (Blackjack2, branch `3.1`)

The ledger the `NEXT_STEPS.md` rows point at: measured evidence entries, **newest first**. `LEDGER.md` is the
orchestrator's append-only round log and is never edited here; `RESULT.md` is the coder's reply and is the
source of the entries copied below.

This file is opened **empty** for 0.5, deliberately: an evidence entry is a measurement, and no 0.5 round has
run yet. The first entry to be written belongs to `NEXT_STEPS.md` **A1** (the orchestrator repoint), whose
done-when is a measured one — `hetero_healthcheck.py` exit 0, and a smoke round's four handoff files present
under `.summaries/0.5/` with `.summaries/0.4/` untouched.

**Entry format** (copy it from 0.4's `EVIDENCE.md`): a dated heading, the quoted §11-style evidence line the
status tracker will carry, then the source (`RESULT.md:<lines>`) it was taken from, verbatim. Draft an entry
in `RESULT.md`; the planner writes it here.

## Current measured baseline (2026-11-16)

Suite **461/461**, 0 failed at `-j8` in `build/` (`ctest --test-dir build -N` → 461; the preset tree
`out/build/GCC 13.3.0 x86_64-linux-gnu` is stale at 458 — not the gate's directory); code HEAD `9a29148`
(branch `3.1`, last gameplay commit `b59d7de`); working tree **clean**; developer profile
`~/.local/share/blackjack/saves/player_profile.json` md5 `ac722a6ae5db5ebbde28fac94239fb09`, 1,460,686 bytes,
unchanged across the suite run; suite status **green, hermetic, flake-free**.

## §A/§B evidence entries

## A1b — smoke proof at `665ea41` (2026-11-18)

**A1 is closed**: A1a shipped at `07cf679`, A1b is the four docs. The handoff dir is resolved, not fixed:
`hetero_lib.handoff_dir()` is the single source of truth (default `.summaries/0.5`), overridable by
`HETERO_HANDOFF_DIR` and by `hetero_orch.py`'s `--handoff-dir DIR`; every handoff path is built through
`hetero_lib.handoff_path()`; `hetero_metrics.ALWAYS_ALLOWED` is derived from the resolved dir
(`_always_allowed()` over `HANDOFF_ARTIFACTS`) and `is_handoff_medium()` exempts the artifact names
under any `.summaries/<dir>/`; `FORBIDDEN_READS` stays basename-keyed so 0.4 stays planner-visible and
coder-forbidden by name.

**The four handoff files under `.summaries/0.5/`** (measured `ls -l --time-style=+%F_%T`, 2026-11-18):

```
-rw-rw-r-- 4168 2026-11-18_05:53:20 .summaries/0.5/LEDGER.md
-rw-rw-r-- 4348 2026-11-18_05:45:50 .summaries/0.5/METRICS.jsonl
-rw-rw-r-- 8046 2026-11-18_06:14:19 .summaries/0.5/RESULT.md
-rw-rw-r--   85 2026-11-18_06:11:49 .summaries/0.5/TASK.md
```

**0.4 untouched:** `git status --porcelain -- .summaries/0.4` → empty (exit 0).

**Postcheck 1 (the red proof) before / after the edits:**

```
$ bash -c '! grep -qE "does not exist yet|hard-wired to|The handoff files" hetero_README.md \
    .summaries/0.5/ORCHESTRATION.md .summaries/0.5/handoff_prompt.md .summaries/0.5/NEXT_STEPS.md'
BEFORE: exit 1  (hetero_README.md 1 hit, ORCHESTRATION.md 3, handoff_prompt.md 1, NEXT_STEPS.md 0)
AFTER:  exit 0  (0 hits in all four)
```

**Postcheck 2 (guard, green before and after):** all four files name `summaries/0.5` → `all_four_name_0.5`, exit 0.

**Controls:**

```
$ ./hetero_healthcheck.py   → exit 0
  [ OK ] handoff paths    .summaries/0.5 -> TASK.md, RESULT.md, LEDGER.md, EVIDENCE.md; all str,
           repo-relative, no `/`-on-a-str left in the harness
  [healthcheck] ALL GREEN — safe to launch the orchestrator.

$ ./hetero_selftest.py      → exit 0
  ALL CONTROLS PASS

$ python3 hetero_orch.py --help | grep -c -- '--handoff-dir'   → 3
```

**Smoke round:** a one-line `.summaries/0.5/TASK.md` (no `## Files in scope` section — a declared literal
that is not written fails `scope_complete`) plus `python3 hetero_phase.py --only A8b --skip-plan --max-items 1
--no-commit` → exit 1, `0/1 item(s) DONE`. The verdict is **not** A8b's postchecks this time: the phase
halted at PREFLIGHT with `tree is not clean at this item's start: …` because this round's own docs edits are
the dirt and `git` mutation is forbidden (`head_unchanged` is a HARD check, the driver commits). The
evidence is the four files under 0.5 above plus the empty 0.4 porcelain — exactly the A1 done-when.

**Gate:** `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure` → exit 0,
`100% tests passed, 0 tests failed out of 461`; `ctest --test-dir build -N | tail -1` → `Total Tests: 461`.
Developer profile md5 unchanged: `ac722a6ae5db5ebbde28fac94239fb09`, 1,460,686 bytes.

Source: `.summaries/0.5/RESULT.md` (the A1b round, 2026-11-18).

---

## A8a — Verified reference table audit at `7fd9e4b` (2026-11-18)

Audited by hand in VS Code (no coder round). **HEAD `7fd9e4b`, suite 461/461.** The table under
audit is `## Verified reference table` in `.summaries/0.4/IDEAS.md` — **28 content rows** — and it
declares itself "Checked against source at HEAD `8a1ae19`, suite **416/416**." **45 tests' worth of
work has landed under it.** Every claim was checked by grepping the cited symbol in the cited file
and reading the hit; locations below are named **by function**, never by line, because a file:line
citation in these docs has a half-life of one feature.

**Verdicts: 17 TRUE, 9 DRIFTED (the thing exists, the citation moved), 2 FALSE (the claim is
wrong).** A8b applies the replacement text verbatim; it does not re-audit.

| row | claim as written | verdict | current location, named by function | replacement text |
|---|---|---|---|---|
| 1 Shoe identity | `ShoeRecord`: `shuffleSeed`/`shoeDecks`/`shoeCardCount` (`GameRecord.hpp:202-217`), `mode` (`:197`), `isContinuation` (`:191`), `completed` (`:199`), `bankrollAtShoeEnd` (`:200`) | **DRIFTED** | `struct ShoeRecord` in `include/GameRecord.hpp`: the B21 identity block (`shuffleSeed`, `shoeDecks`, `shoeCardCount`) follows the `// B21: a shoe is identified by how it was built` comment; `mode`, `isContinuation`, `completed`, `bankrollAtShoeEnd` are the shoe-status fields above it | `ShoeRecord`: `shuffleSeed` / `shoeDecks` / `shoeCardCount` (the B21 identity block in `struct ShoeRecord`, `include/GameRecord.hpp`), plus `mode`, `isContinuation`, `completed` and `bankrollAtShoeEnd` — the shoe-status fields in the same struct |
| 2 Shoe-mode router | `enum class ShoeMode` (`GameRecord.hpp:179`); `PlayerProfile::addShoeRecord()` (`src/PlayerProfile.cpp:95`) dispatches to `addCareerShoe` (`:116`) or `addModeShoe` (`:140`) | **DRIFTED** | `enum class ShoeMode` in `include/GameRecord.hpp` (TRUE as cited); `PlayerProfile::addShoeRecord()` in `src/PlayerProfile.cpp` (TRUE as cited) routes to `PlayerProfile::addCareerShoe()` and `PlayerProfile::addModeShoe()`, both defined in the same file | `enum class ShoeMode` (`include/GameRecord.hpp`); `PlayerProfile::addShoeRecord()` (`src/PlayerProfile.cpp`) dispatches to `PlayerProfile::addCareerShoe()` or `PlayerProfile::addModeShoe()` — both in the same file |
| 3 Per-mode history + aggregates | `PlayerProfile.hpp:74-80` (`dailyShoes`/`tournamentShoes`/`multiplayerShoes`, `dailyStats`/`tournamentStats`, `tournamentsCompleted`); `ModeStats` (`GameRecord.hpp:250-256`); `handsWonInShoe` (`GameRecord.hpp:260`); caps 30/20/20 (`Constants.hpp:149`,`:156`,`:163`), career cap `MAX_LONG_HISTORY_SHOES = 100` (`:214`) | **DRIFTED** | the per-mode vectors and stats members in `class PlayerProfile` (`include/PlayerProfile.hpp`) — TRUE as cited; `struct ModeStats` and `inline int handsWonInShoe(const ShoeRecord&)` in `include/GameRecord.hpp` — moved; the three `MAX_HISTORY_SHOES` constants in `namespace Daily` / `TournamentHistory` / `MultiplayerHistory`, and `MAX_LONG_HISTORY_SHOES = 100`, in `include/Constants.hpp` — moved | `PlayerProfile.hpp` (the `dailyShoes` / `tournamentShoes` / `multiplayerShoes` vectors, `dailyStats` / `tournamentStats`, `tournamentsCompleted`); `ModeStats` and `handsWonInShoe()` (`include/GameRecord.hpp`); the namespace-qualified per-mode `MAX_HISTORY_SHOES` caps (30 / 20 / 20) and `MAX_LONG_HISTORY_SHOES = 100` (`include/Constants.hpp`) — **name the qualified constant, never the line** |
| 4 Source-switch model | `include/HistoryBrowser.hpp` — `enum class Source`, empty-skipping, labelled. Consumed by `Replay` and by the Progress tab | **TRUE** | `enum class Source { Career, Daily, Tournament, Shared }` in `include/HistoryBrowser.hpp`; consumed in `src/Replay.cpp` and in `src/StatsDashboard.cpp` (the Progress tab) | *(no change — verified at `7fd9e4b`)* |
| 5 Seed seam | `Deck::shuffleWithSeed` (`src/Deck.cpp:67`), shared shoe builder (`:72-86`), program-defined `shuffleShoe` (`:30`), `lastShuffleSeed` stamped at `:83`, accessor `Deck::shuffleSeed()` (`include/Deck.hpp:36`) | **TRUE** | `Deck::shuffleWithSeed`, the shared shoe builder it delegates to, the program-defined `shuffleShoe`, the `lastShuffleSeed` stamp inside that builder, and the `Deck::shuffleSeed()` accessor in `include/Deck.hpp` — every cited line lands on its symbol | *(no change — verified at `7fd9e4b`)* |

| 6 Continuation reshuffle | `Deck::reshuffleWithRemaining` (`src/Deck.cpp:101`) reseeds from `std::random_device` at `:139` — a continuation shoe's order is **not** described by the recorded seed | **TRUE** | `Deck::reshuffleWithRemaining` in `src/Deck.cpp`, reseeding from `std::random_device`; the same fact is documented in the `ShoeRecord` comment block ("Consumers that need the shoe's exact ORDER … must treat `isContinuation`") | *(no change — verified at `7fd9e4b`)* |
| 7 Cut card consumes two cards | `Deck::draw()` (`src/Deck.cpp:174-182`), with the empty-shoe guards at `:168` and `:177` | **DRIFTED** | `Deck::draw()` in `src/Deck.cpp` — the B8 empty-shoe guard (`return Card{}`) and the cut-card branch that sets `cutCardReached` then guards the second empty `back()` | `Deck::draw()` (`src/Deck.cpp`) — the cut-card branch consumes the cut card as its own draw, behind the B8 empty-shoe guards (see the `B8 guard` comments inside the same function) |
| 8 Shoe-creation sites (each stamps seed + deck count + card count + mode) | `Game.cpp:483-484` (ordinary), `Game.cpp:1639-1640` (continuation), `SessionLifecycle.cpp:67-68` (tournament), `:245-246` (new game), `:382-383` (Daily) | **DRIFTED and INCOMPLETE** | the sites stamping `currentShoeRecord.shoeDecks` / `.shoeCardCount` / `.shuffleSeed` / `.mode`: in `src/Game.cpp` the ordinary-shoe stamp and the continuation-shoe stamp; in `src/SessionLifecycle.cpp` the tournament stamp (TRUE as cited), the new-game stamp, the Daily stamp, **and a site the table does not list — the `ShoeMode::Imported` guest shoe** (`#4` milestone 4a) | **the sites that stamp `currentShoeRecord` (`shuffleSeed` + `shoeDecks` + `shoeCardCount` + `mode`): the ordinary-shoe and continuation-shoe stamps in `src/Game.cpp`; the tournament, new-game, Daily and Imported-guest stamps in `src/SessionLifecycle.cpp`. Grep `currentShoeRecord.shoeDecks` to enumerate them — do not trust a fixed list: a guest-shoe site appeared since this row was written** |
| 9 Autosave cadence | `Constants::AUTO_SAVE_EVERY_HANDS = 5` (`Constants.hpp:217`), enforced in `HandEvaluator.cpp` around `:300-308` | **DRIFTED** | `AUTO_SAVE_EVERY_HANDS = 5` in `include/Constants.hpp` — moved; the enforcement in `src/HandEvaluator.cpp` where the constant is read (TRUE as cited) | `Constants::AUTO_SAVE_EVERY_HANDS = 5` (`include/Constants.hpp`), enforced where the constant is read in `src/HandEvaluator.cpp` |
| 10 Non-persisting predicate | `Game::persistsProgress()` / `setPersistsProgress()` (`include/Game.hpp:297-298`, field `:538`); consulted at `Game.cpp:272`, `:283`, `:460`, `:501` and `HandEvaluator.cpp:300`; locked by `tests/test_persists_progress.cpp` | **DRIFTED** | `Game::persistsProgress()` / `Game::setPersistsProgress()` and the `persistsProgress_` field in `include/Game.hpp` — moved; consulted at four sites in `src/Game.cpp` and one in `src/HandEvaluator.cpp` (TRUE as cited); locked by `tests/test_persists_progress.cpp` (exists, 7 `TEST` sites) | `Game::persistsProgress()` / `setPersistsProgress()` and the `persistsProgress_` field (`include/Game.hpp`); consulted at every seat-save site in `src/Game.cpp` and in `src/HandEvaluator.cpp` — **grep `persistsProgress` to enumerate the call sites**; locked by `tests/test_persists_progress.cpp` |
| 11 Narrow commits | `commitDailyResult()` and `commitTournamentShoe()` in `src/SessionLifecycle.cpp` | **TRUE** | `SessionLifecycle::commitDailyResult()` and `SessionLifecycle::commitTournamentShoe()` in `src/SessionLifecycle.cpp` — no line cited, both present | *(no change — verified at `7fd9e4b`)* |
| 12 Daily | `include/DailyChallenge.hpp` / `src/DailyChallenge.cpp` — FNV-1a date seed, `makeDateKey`, fixed rule set, streak, one-attempt gate | **TRUE** | `DailyChallenge` in `include/DailyChallenge.hpp` / `src/DailyChallenge.cpp` — the FNV-1a date seed, `makeDateKey`, the fixed rule set, the streak and the one-attempt gate all present | *(no change — verified at `7fd9e4b`)* |
| 13 Deviations | `PlayerStats::recentDeviations` = last 10 (`GameRecord.hpp:56`); cap enforced at `Game.cpp:1193-1195`; **cleared** at a shoe boundary, `HandEvaluator.cpp:194` | **DRIFTED** | `recentDeviations` in `include/GameRecord.hpp` (TRUE as cited); the cap enforcement in `src/Game.cpp` — moved; the shoe-boundary clear in `src/HandEvaluator.cpp` (TRUE as cited) | `PlayerStats::recentDeviations` = last 10 (`GameRecord.hpp`); the cap enforced in `src/Game.cpp` (grep `recentDeviations`); **cleared** at the shoe boundary in `src/HandEvaluator.cpp` |

| 14 Chart series | `HUD.hpp:175-176` (`m_bankrollSeries`, `m_edgeSeries`); scoped accessors `activeBankrollSeries()` / `activeEdgeSeries()` at `:96-97` | **TRUE** | `m_bankrollSeries` / `m_edgeSeries` members and the `activeBankrollSeries()` / `activeEdgeSeries()` accessors in `include/HUD.hpp` — both cited ranges land on their symbols | *(no change — verified at `7fd9e4b`)* |
| 15 Chart geometry | `include/ChartPrimitives.hpp` — `frame`, `range`, `scaleY`, `polyline`, **`runningPeaks`**, `drawdownBands`, `bucketExtremes` | **FALSE** | `include/ChartPrimitives.hpp` / `src/ChartPrimitives.cpp` provide `frame`, `range`, `scaleY`, `polyline`, **`runningPeak` (singular)**, `drawdownBands`, `bucketExtremes`. **`runningPeaks` does not exist anywhere in the tree** — `grep -rn runningPeaks include src tests tools` returns nothing | `include/ChartPrimitives.hpp` — `frame`, `range`, `scaleY`, `polyline`, **`runningPeak`**, `drawdownBands`, `bucketExtremes` (the drawdown helper is documented as `runningPeak[i] - values[i]`) |
| 16 Dashboard tabs | `StatsDashboard::Tab` = Overview / Hands / Profits / Progress (`StatsDashboard.hpp:28-34`), appended not inserted. **`Tab` is *also* the history-browser source switch inside `Replay` — a new `Tab` binding must check both** | **FALSE** (second sentence) | the enum and its four names in `include/StatsDashboard.hpp` are TRUE as cited. **The "also" claim is wrong:** the history-browser source switch is `enum class Source` in `include/HistoryBrowser.hpp`, consumed as `Source::Career/Daily/Tournament/Shared` in `src/Replay.cpp`. The only `Tab` inside `Replay` is the **keyboard key** `sf::Keyboard::Key::Tab` in `src/Replay.cpp` (the source-cycle hotkey) and the string `"Tab: switch history"` in `src/ReplayView.cpp` | `StatsDashboard::Tab` = Overview / Hands / Profits / Progress (`include/StatsDashboard.hpp`), appended not inserted. **The history-browser source switch is a different enum — `enum class Source` in `include/HistoryBrowser.hpp`, cycled by the `Tab` *key* in `src/Replay.cpp`. A new `Tab` binding must check which of the two it means.** |
| 17 Coordinate basis | `StatsDashboard::worldDrawSize()` (`src/StatsDashboard.cpp`) uses the view size, not window pixels; `GameRenderer::worldSizeOf()` is the same rule for the renderer. Window pixels and world units coincide only at 1600×900 | **TRUE** | `StatsDashboard::worldDrawSize()` in `src/StatsDashboard.cpp`; `GameRenderer::worldSizeOf()` in `include/GameRenderer.hpp`, whose comment states the rule verbatim ("a fixed 1600x900 letterboxed into the window by `resizeView()` … window pixels and world units coincide only at exactly 1600x900 … U3/U11"); `Constants::WINDOW_WIDTH = 1600` / `WINDOW_HEIGHT = 900` | *(no change — verified at `7fd9e4b`. **A3 owns the nine `window.getSize()` call sites in `src/Replay.cpp` / `src/ReplayView.cpp` that still break this rule**)* |
| 18 Bet math | `BasicStrategy::calculateKellyBet` (`BasicStrategy.hpp:22`), `calculateRekoBet` (`:39`), `estimateEdgePercent` (`:53`) | **TRUE** | `calculateKellyBet`, `calculateRekoBet`, `estimateEdgePercent` in `include/BasicStrategy.hpp` — all three cited lines land exactly | *(no change — verified at `7fd9e4b`)* |
| 19 Trainer | `StrategyTrainer::startSession(deckCount, secondsPerSession)` (`StrategyTrainer.hpp:51`), plus a deterministic variant for tests | **TRUE** | `StrategyTrainer::startSession` in `include/StrategyTrainer.hpp` (cited line exact), with the deterministic test variant beside it | *(no change — verified at `7fd9e4b`)* |
| 20 Player name | `Constants::DEFAULT_PLAYER_NAME` (`Constants.hpp:136`) at the construction sites; the loading constructor adopts the persisted name; `Player::savePath()` is the single `$HOME` resolver | **DRIFTED** | `DEFAULT_PLAYER_NAME` in `include/Constants.hpp` — moved; `Player::savePath()` in `include/Player.hpp` — TRUE as cited | `Constants::DEFAULT_PLAYER_NAME` (`include/Constants.hpp`) at the construction sites; the loading constructor adopts the persisted name; `Player::savePath()` (`include/Player.hpp`) is the single `$HOME` resolver |
| 21 Save schema | `include/Serialization.hpp` — one copy, no `src/` twin; shoe-record fields in its shoe block, per-mode keys in the profile block | **TRUE** | `include/Serialization.hpp` exists and carries the shoe block, the per-mode profile keys and `unlockedAchievementIds`; **`src/Serialization.cpp` does not exist** — the "no twin" claim verified by absence | *(no change — verified at `7fd9e4b`)* |

| 22 On-screen verification | `tools/visual_check/` — root-window screenshots under Xvfb, driven by python-xlib. **Run one script at a time**: each captures the whole display | **TRUE** | `tools/visual_check/harness.py` (python-xlib, root-window capture) with `check_daily_summary.py`, `check_shoe_code.py`, `check_shoe_share.py`, `check_u3_u11.py`, `capture_progress_tab.py`; the README states the one-at-a-time rule verbatim ("Every script captures the **root window** (`import -window root`) … Two scripts launched concurrently each capture the *other's* window") | *(no change — verified at `7fd9e4b`)* |
| 23 Achievements (keep as-is) | `include/Achievement.hpp` — `Achievement::Id` **0..11, persisted, append-only** (`toInt`/`fromInt`); `AchievementManager::recordHand(HandEvent)` + `onNewShoe()`; `CareerProgress` / `ShoeProgress` + `resetPerShoe()`; unlocked set persisted as `unlockedAchievementIds` (`include/Serialization.hpp`, read with `jsonOrArray<int>`); fed by `include/AchievementFeeder.hpp` (which also owns the toast); drawn by `AppMode::Achievements` | **TRUE** | `enum class Id : int` in `include/Achievement.hpp` runs **FirstDeal = 0 … DeviationFree = 11 — exactly 0..11, verified value by value**; `recordHand` / `onNewShoe` / `resetPerShoe` present; `unlockedAchievementIds` in `include/Serialization.hpp`; `include/AchievementFeeder.hpp` present | *(no change — verified at `7fd9e4b`. **The 0..11 bound is the load-bearing claim and it holds — append-only, never renumber**)* |
| 24 Menu row **label** | the menu-label switch in `src/GameRenderer.cpp` (`case MenuOption::StrategyTrainer: label = "Practice Basic Strategy";` — the string a rename changes, and the only place it lives) | **TRUE** | the menu-label switch in `src/GameRenderer.cpp` — `case MenuOption::StrategyTrainer:` with `label = "Practice Basic Strategy"` appears exactly once in the tree (no line cited) | *(no change — verified at `7fd9e4b`)* |
| 25 Menu row **geometry** | `mainMenuItems()` + `mainMenuRowYAt(index, worldH)` in `include/GameRenderer.hpp` — design-height-900 positions scaled by `worldH/900`, read by both the drawing and the hover hit-test (one source of truth; U3/U11) | **TRUE** | `mainMenuItems()` and `mainMenuRowYAt(index, worldH)` in `include/GameRenderer.hpp` (no line cited) | *(no change — verified at `7fd9e4b`)* |
| 26 Menu row **key** for the harness | `layoutdump::menuOptionName()` / `pauseOptionName()` in `include/LayoutDump.hpp` — enum names, never labels; dumped as `main <index> <key> <world-y>` by `--print-layout`, locked by `tests/test_layout_dump.cpp` | **TRUE** | `layoutdump::menuOptionName()` / `pauseOptionName()` in `include/LayoutDump.hpp`; `--print-layout` present; `tests/test_layout_dump.cpp` exists with 8 `TEST` sites | *(no change — verified at `7fd9e4b`)* |
| 27 Streak precedent (for a challenge) | `dailyStreak` in the profile + the Daily's day-keyed one-attempt gate (`include/DailyChallenge.hpp`) — a counter with an explicit break rule, evaluated at a boundary | **TRUE** | `dailyStreak` in `include/PlayerProfile.hpp` (no line cited); the day-keyed gate in `include/DailyChallenge.hpp` | *(no change — verified at `7fd9e4b`)* |
| 28 A seat playing a rule set that is not the career's | the Daily's fixed rule set (`include/DailyChallenge.hpp`) and the tournament's — the precedent a challenge constraint builds on; `GameRules` is **not** widened for it | **TRUE** | the Daily's fixed rule set in `include/DailyChallenge.hpp`; `struct GameRules` in `include/GameRules.hpp` carries **zero** challenge fields (`grep -c Challenge include/GameRules.hpp` → 0), so the "not widened" claim holds | *(no change — verified at `7fd9e4b`)* |

### The row that is flatly false, called out on its own

**Row 15 — `runningPeaks` does not exist.** The symbol is **`runningPeak`, singular**
(`include/ChartPrimitives.hpp`, defined in `src/ChartPrimitives.cpp`). A contributor who greps the
documented name finds nothing and concludes the primitive is missing — the exact failure the table
exists to prevent. This is not a moved citation; it is a wrong name.

**Row 16's second sentence is also false, and it is the more dangerous of the two.** It tells a
contributor that `Tab` is *also* the history-browser source switch inside `Replay`, so a new `Tab`
binding "must check both." It is not: the source switch is **`enum class Source`** in
`include/HistoryBrowser.hpp`. Inside `Replay`, `Tab` is a **keyboard key** (`sf::Keyboard::Key::Tab`
cycles Career → Daily → Tournament). The advice points at the wrong pair of symbols, and a
contributor who follows it will grep for a binding that does not exist.

### Citation census (for A8b's postcheck)

Measured at `7fd9e4b`, before any edit:

| Measure | Count |
|---|---|
| `file.cpp:NNN` / `file.hpp:NNN` citations, whole `IDEAS.md` | **35** |
| …of which inside the table region | 26 |
| bare `` `:NNN` `` continuation citations, whole file | **25** (all 25 are in the table) |
| **total line numbers inside the table region** | **51** |

**A8b's postcheck 1 as written (`≤ 23`) cannot pass: the file is at 35 today.** The phase-open
annotation "23" was measured with a narrower pattern over the table only. The check is corrected in
the manifest to (a) whole-file count **must not rise above 35**, and (b) the table region's line-number
count **must fall from 51 to ≤ 5** — which is what "name the function, not the line" actually means,
and which a round that edits nothing cannot pass.

Source: hand audit at `7fd9e4b`, 2026-11-18. Method: `grep -n '<symbol>'` in the cited file, read
the hit; 28 rows, 61 symbol lookups. `.summaries/0.4/IDEAS.md` was **not** modified by A8a.

## A8b — applied at `19a32c5` (2026-11-18)

**A8b — applied at HEAD `19a32c5`** (`git rev-parse --short HEAD` at round start), suite **461/461**
(`ctest --test-dir build -N | tail -1` → `Total Tests: 461`). A8a's audit point remains `7fd9e4b`.
This round **applied** A8a's verdicts; it did not re-audit and invented no verdict.

### Census, measured before and after

| Measure | Before A8b | After A8b |
|---|---|---|
| `grep -E -o "[A-Za-z0-9_./]+\.(cpp\|hpp):[0-9]+" .summaries/0.4/IDEAS.md \| wc -l` (whole file) | **35** | **9** |
| `sed -n "/## Verified reference table/,/## Open decisions/p" … \| grep -oE "[:][0-9]+" \| wc -l` (table region) | **51** | **0** |

`A8b-census` (the citation census; there is no C++ test in a docs round) went **RED → GREEN**: 51 against
the `≤ 5` gate before, 0 after. The whole-file count fell 35 → 9 and never rose above 35. The 9 that
remain are all **prose** citations outside the table region (idea bodies; one line carries two) and are
deliberately left alone: this round's contract is the table.

### Rows applied (11) — replacement text written as A8a wrote it

| row | verdict | what was written |
|---|---|---|
| 1 Shoe identity | DRIFTED | B21 identity block + shoe-status fields named by struct in `include/GameRecord.hpp` |
| 2 Shoe-mode router | DRIFTED | `PlayerProfile::addShoeRecord()` → `addCareerShoe()`/`addModeShoe()`, both named |
| 3 Per-mode history + aggregates | DRIFTED | members named in `PlayerProfile.hpp`; `ModeStats`/`handsWonInShoe()`; namespace-qualified `MAX_HISTORY_SHOES` caps named, never lined |
| 7 Cut card consumes two cards | DRIFTED | `Deck::draw()` + the `B8 guard` comments inside the same function |
| 8 Shoe-creation sites | DRIFTED and INCOMPLETE | sites that stamp `currentShoeRecord`; the **Imported-guest** stamp in `src/SessionLifecycle.cpp` added, with the "grep `currentShoeRecord.shoeDecks`, do not trust a fixed list" instruction |
| 9 Autosave cadence | DRIFTED | `Constants::AUTO_SAVE_EVERY_HANDS = 5` (`include/Constants.hpp`), enforced where read in `src/HandEvaluator.cpp` |
| 10 Non-persisting predicate | DRIFTED | `persistsProgress()`/`setPersistsProgress()` + `persistsProgress_` field; "grep `persistsProgress` to enumerate the call sites" |
| 13 Deviations | DRIFTED | `recentDeviations` named; cap site named by grep; clear named in `src/HandEvaluator.cpp` |
| 20 Player name | DRIFTED | `DEFAULT_PLAYER_NAME` (`include/Constants.hpp`); `Player::savePath()` (`include/Player.hpp`) |
| 15 Chart geometry | **FALSE** | **`runningPeak`** (singular) + the `runningPeak[i] - values[i]` drawdown note |
| 16 Dashboard tabs | **FALSE** | the source switch is `enum class Source` in `include/HistoryBrowser.hpp`, cycled by the `Tab` **key** in `src/Replay.cpp`; "a new `Tab` binding must check which of the two it means" |

### Rows left TRUE (17) — verdict unchanged, citation form rewritten where it carried a bare line

Rewritten to name functions (A8a verdict TRUE, the citation still pointed at a line): **5 Seed seam**,
**6 Continuation reshuffle**, **14 Chart series**, **18 Bet math**, **19 Trainer**. Left exactly as written
(no line cited, already verified): **4, 11, 12, 17, 21, 22, 23, 24, 25, 26, 27, 28**. Row 17 keeps A8a's
note that **A3 owns the nine `window.getSize()` reads in `src/Replay.cpp` / `src/ReplayView.cpp`** — A3 is
the next item.

### Rows skipped

None. All 28 rows were visited; 11 were corrected, 5 had their citation form rewritten, 12 were already
line-free and TRUE.

### Disagreements between a replacement text and the line

None recorded. A8b did not re-audit, so no replacement text was contradicted by a line it read; the two
rows A8a called FALSE were written with A8a's corrected wording, not with an improvised verdict.

### The same false claim, corrected everywhere it existed (six places)

IDEAS.md table row 16 · IDEAS.md idea #2 prose (the fifth-tab bullet) · `context_concise.md` §3 ·
`context_concise.md` §16 (including `runningPeaks` → `runningPeak`) · `NEXT_STEPS.md` A9 table row for
#3 Leak Report · `NEXT_STEPS.md` B1 "Answer first (A9)" paragraph. All six now say the source switch is
`enum class Source` in `include/HistoryBrowser.hpp` and that `Tab` there is a keyboard key.

### Headers repointed

IDEAS.md line ~10 (the file's own "Citations" status claim) and the table header at ~1543 now read
"re-audited row by row at HEAD `19a32c5` (suite 461), applied by A8b … naming the function beats naming
the line", with `7fd9e4b` kept as the audit point and `8a1ae19`/416 named only as the superseded header.
`context_concise.md` §16's header (line ~586) was repointed the same way.

### Not touched

`.summaries/0.4/CONTEXT.md`, `first_handoff.md`, `LEDGER.md`, `NEXT_STEPS.md`, `hist_proof.cpp`,
`main.cpp`, `CMakeLists.txt`, `src/GameRenderer.cpp`, `src/Replay.cpp`, `src/ReplayView.cpp`,
`tests/test_logger.cpp` — byte-identical. `git status --porcelain -- .summaries/0.4` lists **only**
`.summaries/0.4/IDEAS.md`. No code, no test, no A3/A5/A9/Part B work. The ideas mirror under
`.summaries/0.5/ideas/` was **regenerated**, not edited: `python3 hetero_ideas_split.py --force`, then
`--check` → exit 0.

