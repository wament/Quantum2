# CONTEXT — Blackjack2 Phase 0.4 (QA hardening)

**Purpose:** Self-contained background for the phase-0.4 defect-removal pass. Read this **before**
`.summaries/0.4/NEXT_STEPS.md`, which is the actionable ledger. This file explains *how* the findings were
established, what evidence backs them, what was investigated and cleared, and which project rules constrain the
fixes. It supersedes nothing in `.summaries/0.3/` — 0.3 remains the authority on architecture and feature
history; this file is the authority on current defects.

**Provenance:** every finding below came from *playing the built game*, not from reading it. Source reading was
used only afterwards to explain what was observed. Where a claim is code-only (not reproduced on screen) it is
labelled as such.

**Status: audited 2026-11-06 on branch `3.1` (HEAD `356fc31`).** Baseline is now **277/277 passing**; every
`file:line` citation re-checked and correct against HEAD, including the fiddly ones (`Game.cpp:1012`, `810`, …) in
§1. Several *structural* claims in the original revision were wrong and have been corrected in place — §13 lists
exactly which, so you can tell a verified claim from an inherited one. Nine defects are already **Resolved**
(B2,B3,B4,B6,B7,B12,B13,B14,B15); see the tracker in §11. Read §13 before treating any statement here as settled.

---

## 1. Project snapshot

- **What:** Desktop blackjack simulator — Kelly betting, Hi-Lo/Reko counting, basic-strategy advisor, per-shoe
  analytics, replay/shoe history, player profiles, side bets, strategy trainer, tournament, achievements.
- **Stack:** C++17 for the game, C++20 for the tests (`CMakeLists.txt:4` and `:198`); SFML 3.x — `CMakeLists.txt`
  requires ≥3.0 and this machine has **3.1.0** (`find_package` reports "Found SFML 3.1.0"); CMake ≥3.10; Catch2
  **v3.6.0** pulled by `FetchContent` (`CMakeLists.txt:124-130`); vendored nlohmann/json in `include/nlohmann`.
- **Build:** `cmake --preset "GCC 13.3.0 x86_64-linux-gnu"` → `out/build/GCC 13.3.0 x86_64-linux-gnu/`.
- **Test:** `ctest --test-dir 'out/build/GCC 13.3.0 x86_64-linux-gnu'`. Baseline **277/277 pass** (HEAD `356fc31`).
- **Entry:** `main.cpp` → `Game::run()` (`src/Game.cpp:185`).
- **Save file:** `$HOME/.local/share/blackjack/saves/player_profile.json`
  (`getSavePath()`, `src/Player.cpp:14-25`; falls back to `saves/player_profile.json` if `HOME` is unset).
- **Window:** 1600×900 default, resizable (`Constants::WINDOW_WIDTH/HEIGHT`).

**The working tree is clean, and every line number in these two docs is accurate against `HEAD`.** An earlier
revision of this file warned that 11 files carried uncommitted Tournament-refactor changes and that line numbers
referred to the working tree rather than `HEAD`. That work has since landed as **`96fd416 "new horizons"`** on
branch `3.1`, together with these three documents. On **2026-11-06** every `file:line` citation in this file and
in `NEXT_STEPS.md` was re-checked against that commit; the citations held, including the fiddly ones
(`Game.cpp:1012`, `Game.cpp:810`, `Game.cpp:1340`/`:1499`, `RoundDealer.cpp:35`/`:45`/`:46`,
`GameRenderer.cpp:1020-1023`, `GameRecord.hpp:307`, `PlayerProfile.hpp:66`, `Constants.hpp:273`). Trust the line
numbers. Two of these shifted a few commits later (B4/B6 moved `activeTrueCount()` 483→1012 and `Game::split()`/its
enforcement to :810–:821); §13 records them, so re-check if you are editing around there. What did *not* hold were
several structural claims, and those are corrected in place — see §13.

## 2. Posture change entering 0.4

Phases 0.0–0.3 were feature delivery then refactor. 0.4 is **defect removal**. Feature work stays frozen.

The defining fact of this phase — **the test suite is fully green while the game carries user-visible defects the
headless contract never exercises** — still holds, but the composition has changed: 9 of the original defects are now
**Resolved** (B2, B3, B4, B6, B7, B12, B13, B14, B15) each with a dedicated regression test. The open ones left are
B1, B5, B8, B9, B10, B11 — plus the UI/UX set U1–U12 and the tech-debt items T1, T2, B16 (all in §11). Of those,
**B1 is the last red defect a player meets in a normal session**; it is the natural next target once this phase's
lower-severity items are triaged. See §3 for where the remaining defects live.

Working rule for the phase: **a fix is not done until a test exists that fails without it.** Several of these
bugs are one-line changes that would otherwise be trivially re-broken.

## 3. The testing blind spot (read this first)

The 0.3 testing contract is: *test pure logic headlessly through `Game(bool headless)` + `setDeck(...)` and read
results via `*ForTest()` accessors; keep presentation out of the test binary.* That contract is good and has
produced 277 meaningful tests. But it deliberately excludes exactly the layers where these bugs live:

| Defect | Layer the contract excludes |
|---|---|
| B1 Tournament overwrites the profile | mode lifecycle + persistence integration |
| B2 Toast never clears | HUD state lifetime / presentation |
| B3 Side bet always "WON" | string formatting inside `draw*()` |
| B7 Escape-quit skips the save | the `run()` loop and event ordering |
| U1–U6, U9 layout/label issues | rendering |

The logic underneath is correct in every case. B3 is the clearest example: `resolveSideBets()` computes the right
payout, `syncBettingAndSideBet()` copies it faithfully, and the tests assert those numbers — then the renderer
throws the sign away. The tests pass and the player is lied to.

**Two structural additions close most of the gap:**

1. **Persistence round-trip integration tests.** The current tests exercise save and load separately; none plays
   → changes mode → saves → reloads and asserts invariants. B1 and B7 both live in that gap.
2. **Renderer-string extraction.** Move display strings out of `draw*()` into pure helpers and assert on the
   strings. The project already does exactly this for menu/rule content (`mainMenuItems()`, `gameRuleRows()` —
   "one source of truth shared by drawing and hover"), so it is an established idiom, not a new invention.

## 4. Architecture map (unchanged from 0.3, re-verified)

State is owned by `Game`; presentation and settlement are delegated friends.

| Concern | Owner |
|---|---|
| Loop, mode dispatch | `Game::run()` / `update()`, `AppMode` enum (`include/Game.hpp:7`) |
| Round/turn state machine | `RoundEngine::tick(dt, Game&)` |
| Settlement / blackjack check | `HandEvaluator` |
| Deal + side-bet resolution | `RoundDealer::deal()` / `resolveSideBets()` |
| Betting sizing | `BettingHandler` (composed, pure) |
| Session entry points | `SessionLifecycle` (composed) — `startNewGame`, `startTournamentSession`, `startTrainerSession`, `startStatsSession` |
| Achievements | `AchievementManager` (rules) + `AchievementFeeder` (game → manager + toast) |
| Presentation | `GameRenderer` (single `modeTable()` dispatch), `HUD`, `StatBox`, `FontManager`, `Graphics` |
| Input | `InputHandler` — event-driven for menus/play; **polled** for the rules panel (see B6) |
| Persistence | `PlayerProfile` + `Serialization.hpp` (additive JSON) |

Two things worth internalising before touching this code:

- **`Game::resetShoeAnalytics()` is the single shoe-boundary choke point.** Anything per-shoe must reset there.
  B4 is a bug *inside* that choke point, not a missing one.
- **`Player::getProfile()` returns by value** (`include/Player.hpp:78`). Binding it to `const auto&` dangles. This
  has already caused one bug (0.3 §6 #26) and B1's fix touches the same call sites — check every one.

---

## 5. Persistence and the data model

**File:** `$HOME/.local/share/blackjack/saves/player_profile.json` (`getSavePath()`, `src/Player.cpp:14-25`;
falls back to `Constants::PLAYER_FILE_FALLBACK` = `saves/player_profile.json` when `HOME` is unset,
`include/Constants.hpp:242`). Written by `PlayerProfile::save()` (`src/PlayerProfile.cpp:50-95`), read by
`PlayerProfile::load()` (`:28-48`), shaped by `to_json`/`from_json` (`include/Serialization.hpp:191-231`).

**Copy unified by B15 (Resolved `9a89185`).** Exactly one copy of the header remains — `include/Serialization.hpp`; `src/Serialization.hpp` was deleted. Verified this pass with the shipped TU: `g++ -I include -M src/PlayerProfile.cpp | tr ' ' '\n' | grep Serialization.hpp` resolves to **`include/Serialization.hpp`**. That is the only TU that puts the schema into the shipped binary, and it is also what every save-schema-reading TU reads — the locking tests `test_profile_settings.cpp` / `test_game_rules.cpp` / `test_achievements.cpp` (via `#include <Serialization.hpp>` falling through to `-I include`) and `.summaries/0.4/hist_proof.cpp` (§6.10, compiles `src/PlayerProfile.cpp` directly).

The two-copy divergence this phase once worried about is gone: the "edit one copy while the other stays stale" trap — which is why B15 landed before any schema work — is **closed**. Any schema edit (B12/B13/B14) now targets `include/Serialization.hpp` alone; no `-M` sweep is needed before touching it.

**Top-level keys actually written today** (verified against a live file):

| Key | Written | Read | Notes |
|---|---|---|---|
| `name` | ✔ | `j.at()` **throws if absent** | always `""` — nothing ever sets it (U7) |
| `bankroll` | ✔ | `j.at()` **throws if absent** | default 1000 (`PlayerProfile.hpp:66`) |
| `stats` | ✔ | `j.at()` **throws if absent** | 26 fields; newer ones use `j.value()` defaults |
| `longHistory` | ✔ | `j.at()` **throws if absent** | completed shoes only; grows forever (T2) |
| `preferredPlayerCount/Speed/CountingStyle` | ✔ | `j.value()` + default | |
| `preferredSoundVolume/MusicVolume/Muted` | ✔ | `j.value()` + default | |
| `unlockedAchievementIds` | **only if non-empty** | `j.value()` + `{}` | |
| `gameRules` | ✔ | guarded `contains()` | nested object, 7 keys (+maxSplitHands; B10) |
| `currentHistory` | ✔ (additive) | `j.value()` + `{}` on load | **B13** — now serialised; guarded read keeps legacy mid-shoe-quit saves loading (§6.10, test #280) |

**Two-tier read contract.** Four core fields use `j.at()` and therefore *throw*; every additive field uses
`j.value(key, default)` and degrades gracefully. The additive half is deliberate and well documented in the
source comments. The `at()` half is what turns a truncated file into a total wipe (B14).

**"The record is the source of truth."** `save()` does not write the in-memory stats verbatim. When
`longHistory` is non-empty it recomputes every record-derivable stat via `careerStatsFromHistory()`
(`src/PlayerProfile.cpp:68-91`) and overwrites them, keeping only the non-recordable trackers
(`splits`, `doubles`, `betsPlaced`, `betSum`, `betDistribution`, strategy counters) as-is. The intent — a saved
profile can never drift from what was actually played — is good, and `tests/test_stats_batching.cpp` proves the
recompute matches the live per-hand increments.

**Why that design *was* losing data (B13).** `careerStatsFromHistory()` folds the in-progress shoe
(`currentHistory`) in as a synthetic `completed = false` shoe, so the numbers are right *in session*. The latent
trap was that `currentHistory` is not serialised, so after a reload the recompute runs on `longHistory` alone and
the next save overwrites good numbers with smaller ones — two individually-correct decisions composing into silent
data loss. Proven in §6.10. **B13 fixed it** by adding `currentHistory` to the write (a guarded read on load keeps
legacy mid-shoe-quit saves loading) and a test (`test_profile_settings.cpp#280`) asserting an in-progress shoe's
rounds survive a save/load round trip. If you touch this recompute again, that test is your guardrail: it fails the
moment the in-progress shoe stops surviving a reload.

**`gameRules` nested object** — written keys: `numDecks`, `dealerStandsOnSoft17`, `doublesAfterSplitAllowed`,
`resplitAcesAllowed`, `resplitTensAllowed`, `surrenderType`, `maxSplitHands`. The per-field hooks live in `include/GameRules.hpp`
(ADL'd from the delegation at `Serialization.hpp:212/238`). `maxSplitHands` is a real field enforced at
`src/Game.cpp:821`; it is now a full schema field. `to_json` writes it, and `from_json` clamps any stored
value into {2,3,4,-1} — -1 == unlimited, falling back to the struct default for absent/invalid values. It has a UI row
(`GameRuleId::MaxSplitHands`) cycling only {2, 3, 4, Unlimited}; the -1 sentinel is guarded explicitly at both enforcement
sites (Game.cpp:821 / RoundEngine.cpp:124) so it never reads as a large finite cap. Spelling: B12 renamed the
written key to `resplitTensAllowed`; on load the corrected key wins, with the legacy typo'd `resplitTentsAllowed`
retained only as an additive migration fallback so pre-B12 saves keep loading.

**Decisions to record here as you work** (add a dated bullet per decision):
- **Whether Tournament progress persists at all, and where that gate lives (B1) — resolved 2026-11-07 to option (b):** record a SEPARATE tournament history rather than touching the career profile. Note on implementation: B1 (`5107aa7`) currently delivers the *career-profile-preserved* guarantee via option (a) — `markPersistable(false)` gates every `saveProfile()` for the run and tournaments leave no separate log. Both choices keep the career file untouched, but (b) additionally wants a tournament trace; materialising that as a dedicated tournament-history store is a small follow-up feature task with its own test seam (new persisted data + UI), i.e. outside this QA-hardening round's defect scope. Left open to implement on request — do not conflate "career profile preserved" (already true) with "tournament history recorded" (still option-b-pending).
- **B5 main-bet escrow point** (resolved 2026-11-07): escrow at COMMIT, not settlement — Model C. A committed main stake is tracked in `Player::pendingMainBet_` and a pending side bet in `pendingSideBet_`; `getAvailableBankroll()` returns bankroll minus both, and `confirmBet()`/`placeSideBet()` clamp + hint against that available balance instead of the full bankroll. This keeps win/lose settlement arithmetic byte-for-byte unchanged (zero regression risk on tests asserting exact post-settlement bankrolls); only over-commit cases change — a $1000 main + $1000 side can no longer both clear and settle negative, because after the main is committed the remaining balance is what any side bet may claim. Bankroll itself only moves at settlement (winBet/loseBet), so escrow excludes committed stakes from availability without touching the recorded bankroll until resolution.
- **B10 split-hand cap exposed** (resolved 2026-11-07): the value now persists and is user-editable via the rules panel,
restricted to exactly `{2, 3, 4, Unlimited}` — cycled by `applyGameRuleEdit()` through
`SPLIT_HAND_LIMITS[] = {2, 3, 4, MAX_SPLIT_HANDS_UNLIMITED(-1)}`; the -1 sentinel is handled at every enforcement site.
Serialisation round-trips it and clamps out-of-range stored values back into the set. Regression tests #278–#282
(test_max_split_hand_rules.cpp) cover the schema key, cycling bounds and unlimited-vs-finite-cap enforcement.
- **The canonical starting bankroll for human and NPC seats (U8) — resolved 2026-11-07 to $10,000 everywhere.** Human and NPC seats share a single `STARTING_BANKROLL = 10000`; the prior $1,000 assumption is reconciled. No new persisted field; the value lives in `Constants.hpp` and both seat types read it on profile load (`PlayerProfile.hpp:66`).
- B12 additive-migration strategy (resolved 2026-11-06): `resplitTentsAllowed` was misspelled in every save file, so the rename to `resplitTensAllowed` had to be additive — `to_json` writes only the corrected key, and `from_json` reads it first then falls back to the legacy typo'd key (new wins when both present) so pre-B12 saves keep loading. Honours the 0.3 schema contract: every existing field stays optional with a default; no profile is ever wiped by the rename.
- B2 achievement-toast lifetime (resolved 2026-11-06; default chosen from §10 #7): toast stays on screen for `GameTiming::ACHIEVEMENT_TOAST_SECONDS` (=4.0s), armed in `AchievementFeeder.cpp:48` on each unlock and cleared at zero by `RoundEngine::tick` alongside the other HUD timers (the renderer already draws only while a name is set, so clearing ends the draw). No new persisted field; purely in-memory HUD state.
- **B7 persist-on-exit choke point** (resolved 2026-11-06): exit-persist is centralised into `Game::persistOnExit()`, called from `InputHandler::returnToMainMenu()` so every Escape→main-menu route persists like the window-close path did. It stamps shoe record + current table settings + unlocked achievements then saveProfile through the existing profile plumbing — no new persisted field, purely re-routing an already-existing save. Guarded against an empty seat vector (headless tests build a bare Game). The single-choke-point placement is what keeps the fix one small method instead of sprinkling another `saveProfile()` onto each exit route.
- **B6 rules-panel keyboard edit edge-triggered** (resolved 2026-11-06): Left/Right rule edits fire only on a false→true key transition (`&& !rulesRightPrev_` / `&& !rulesLeftPrev_`) so one tap = one step at any framerate. Deliberate decision — Up/Down highlight navigation keeps its held-key repeat (moving the highlight fast is the point, so it's desirable) and stays plain held-key polling; only the rule-edit axis was throttled. That split call-out lives in the B6 commit message.
- **§10 open decisions — all resolved 2026-11-07 (recorded here for traceability):** #1 tournament persistence → option (b) record a SEPARATE tournament history; career-profile preservation itself is already delivered by B1 via gating (#see inline bullet). #2 main-bet escrow → at commit (Model C), implemented in B5 (`4f85d37`). #3 starting bankroll → $10,000 everywhere (inline bullet). #4 `maxSplitHands` → expose restricted to {2,3,4,Unlimited}, implemented in B10 (`69cd9e8`). #5 console control banner → keep trimmed along the bottom middle (a UI/presentation decision; unblocks B11 — the banner's Auto-Kelly row is mislabelled "Right Arrow" when the binding is Left — but repositioning it to bottom-middle needs a visual/Xvfb check, so the label fix and placement are queued as follow-ups rather than done this round). #6 name-entry screen → in scope for 0.4: entered automatically before hitting main menu, then reachable from main menu to view player stats (a lifecycle/UI task affecting U7) — IMPLEMENTED 2026-11-07 (`e157052`): auto-prompt before main menu when profile has no name (Game::needsNameEntry gate at run() start); editing via the clamped Game `nameEntry*` buffer + commitPlayerName persisting seat 0's display + profile; Player Stats reuses the existing Statistics→StatsDashboard path (no new view, verified covered by test_menu_navigation.cpp). Headless tests #286–#288. #7 achievement-toast lifetime → 4s (`ACHIEVEMENT_TOAST_SECONDS`), implemented in B2 (`f3aeb1f`).
- **B9 overlay bounds guard** (resolved 2026-11-07, `facea14`): the summary-overlay renderer in `drawSummaryOverlay()` indexed the per-player value from `game.players[i]` (`GameRenderer.cpp:1025`) inside a loop bounded by `playerSummaries.size()` (`:1022`) without clamping, so it read out of range whenever live players exceeded the summaries drawn, and the per-row fan-width helper underflowed on an empty/single hand. Decided to clamp row count to `min(summaryCount, playerCount)` and make the fan-width helper return 0.f for 0/1 hands — a renderer-only bounds guard (no persisted field, no data-model change) that keeps summary rendering safe as presentation only; headless tests **#299/#300** (`tests/test_summary_overlay_bounds.cpp`; the §11 row's "#296/#297" is stale — see §13 2026-11-09) fail before the clamp and pass after. B9 stays **Partial** in §11 because the original intermittent single-occurrence crash is genuinely unreproducible and carries no test.
- **B17 test-isolation guard: one shared RAII `test_support::IsolatedHome`, PID-namespaced** (resolved 2026-11-09). Decided to centralise rather than patch five hand-rolled redirects: `Player::getSavePath()` reads `$HOME` from the environment, and ctest + Catch2 run each `TEST_CASE` in its **own process**, so any *fixed* temp dir (`/tmp/bj_b1_test`, `/tmp/bj_u8_test`, `/tmp/bj_b7_test`, `/tmp/bj_t1_autosave_home`, `/tmp/bj_name_entry_0`) is shared by every concurrently-scheduled test. The dir name embeds the **PID** (unique across processes) plus a per-process counter (unique across several guards in one case) — a counter alone is what broke the old guard, because a `static int` is per-process and therefore always 0. Restoration and removal happen in the destructor, so a Catch2 `REQUIRE` throwing cannot leak a redirected `HOME` into later cases in the same process (the reason `test_session_lifecycle.cpp` carried a local `HomeGuard`; it is deleted). Test-only: no product code, no persisted field, no schema change. Also decided to audit at **`TEST_CASE` granularity**, not per file — a file containing one isolated case can still contain nine unisolated ones, and those nine were writing the developer's real career profile.
- **B18 determinism seam: seed the shuffle, never change it** (resolved 2026-11-09). Chose to add `Deck::shuffleWithSeed(seed)` alongside the existing `shuffle()` rather than to seed `shuffle()` itself: production keeps `std::random_device`, so real shoe order stays unpredictable, and both entry points share one private `shuffleWith()` body so the two paths cannot drift. Same pattern for `StrategyTrainer::startSessionWithSeedForTest()` (shared `startSessionWith()`) and `Game::startNewShoeWithSeedForTest()` (shared `startNewShoeWith()`), plus `StrategyTrainer::setDeckForTest()` for exact-shoe injection. Tests that need a *real shuffled* shoe (not an injected card list) now sweep a fixed seed list; #306's assertion was retargeted from driver rounds to the settled-hand count the autosave gate actually counts. No new persisted field; `*ForTest()` convention preserved.
- **B17 hermeticity: isolate at PROCESS scope, not per TEST_CASE** (resolved 2026-11-09, follow-up). The original fix redirected five files; a serial bisect found Test #99 (`tests/test_settlement.cpp`) still rewriting the developer's real 9.3 MB career profile, with 68 round-driving `Game(true)` cases across eight files unguarded. Decided to redirect `$HOME` once per test **process** — `test_support::ProcessHomeIsolation` instantiated in the always-compiled `tests/test_process_isolation.cpp` — because `catch_discover_tests` gives every TEST_CASE its own process of one binary, so one static-init guard covers all of them and no future test can forget a guard. Rejected: patching 68 call sites (the sprawl B17 decided against; re-opens on the next added test), and an `inline` object in `test_support.hpp` (only covers TUs that include it). Test infrastructure only: no product code, no persisted field, no schema change. Locked by **#327**.
- **B19 blackjack-at-exhaustion: end the session, do not present the hand** (resolved 2026-11-09). `StrategyTrainer::nextQuestion()`'s rejection loop can exit with a blackjack in hand when the shoe runs dry mid-retry. Decided that the correct behaviour is to treat it as shoe exhaustion — clear the question and end the session exactly as the existing `deck.size() < 3` branch at the top of the function does — rather than to keep drawing, because the trainer's contract is "every presented hand requires a real decision" and a natural 21 has none. Presentation-only + session-state only: no persisted field, no `GameRules` change, no `AppMode` change.
- **U11/U3/U1 layout basis: one `GameRenderer::worldSizeOf(game)` for drawing *and* hit-testing** (resolved 2026-11-09). The renderer laid out screens in `gameView` **world** units (`GameRenderer.cpp:35-37` sets the view to `window.getSize()`, so world units equal window pixels only at exactly 1600×900), while the InputHandler hit-tested menu rows in **raw window pixels** with hard-coded 900-basis y constants — three screens on three bases. Decided to add one accessor, `GameRenderer::worldSizeOf(const Game&)`, and route *both* sides through it: every menu/pause/achievements/rules y-coordinate is derived from that size, and every hit-test resolves the row the renderer actually draws at the current size. Rejected: (a) fixing only the renderer (hover would still drift), (b) switching to a fixed-viewpoint letterboxed view (a real windowing change, out of scope for a QA phase), (c) per-call `sf::Mouse::getPosition(window)` snapshots (the pause hit-test used the **desktop-space** `sf::Mouse::getPosition()`, which is the same bug class). This is presentation + input plumbing only: no persisted field, no schema change, no `AppMode` change. Locked by **#323–#325** (`tests/test_presentation_layout.cpp`), which assert the pure helpers agree with the renderer's accessors at 1600×900, 900×560 and 1200×800 — the tests fail before the unification because the two bases disagree off-default.
- **T1 + B21 storage: store a shoe as the seed that built it, and stop pretty-printing the save** (resolved 2026-11-12). Scoped by measurement, not by the write-up: the real 9,591,391-byte profile decomposes as **64.6% indentation whitespace** (6,199,262 bytes, 427,145 lines — `src/PlayerProfile.cpp:190` wrote `dump(2)`), 31.8% `longHistory` rounds, 8.3% stored deck arrays, and **0.2% `currentHistory` (22,888 bytes)**. That last figure reframed the item: T1 was written as "the per-round `RoundRecord` append at `HandEvaluator.cpp:295` grows the profile", but the structure that append grows is a fifth of one percent of the file, and T2's 100-shoe cap already bounds it — so the append was left alone deliberately. Shipped: `dump()` (compact) for a file no human reads, and a shoe stored as **`shoeDecks` + `shuffleSeed`** — two integers that rebuild it exactly — replacing the 313-card array whose sole consumer (`src/Replay.cpp`) needed only the shoe's size. B21 is what makes the seed trustworthy: it had never been assigned, so the first cut shipped a plain count and the seed was wired up afterwards, in both directions — recorded by `Deck` at shuffle time for gameplay, read back from the record by `Replay::buildSteps()` for replay. **Rejected: reconstructing the deck from the seed before the seed existed** — it would have fabricated decks that were never played. Measured on the developer's real pre-T1 file: loads (100 shoes, 1,688 rounds), resaves to **2,724,930 bytes, 71.6% smaller**. Locked by **#13–#16** (`tests/test_deck.cpp`) and **#257–#261** (`tests/test_profile_settings.cpp`).
- **Persistence: legacy-schema support removed and history reset** (decided 2026-11-12, developer's call). The additive-JSON contract had been kept for every phase — every new field optional with a default, so old profiles always loaded. For this change the developer chose to **break it deliberately and start from clean data**: the `initialDeck` array, its field, and its `from_json` compatibility branch are deleted, and the developer's real profile (9.3 MB of pre-T1 history) was **wiped**, backed up to `~/.local/share/blackjack/pre-t1-backup/player_profile.pre-t1-2026-11-12.json.bak` outside the saves directory so the app never loads it. Consequences recorded honestly: (a) the schema is now smaller and has one shape, with no dead compatibility branch to maintain; (b) the **`j.value(...)` defaults on fields that *are* written were kept** — those are not backwards-compat, they are guards against truncated/partial writes, and removing them buys zero bytes while making a half-written file fatal; (c) the backup **still loads** under the new schema (verified: 100 shoes, 1,688 rounds), because `rounds` is unchanged and the removed key is simply ignored — its pre-T1 shoes carry seed 0, so their replay rebuilds a valid 313-card shoe rather than the historical order. Any *other* pre-T1 profile on another machine behaves the same way: history survives, stored decks are ignored.

- **Shoe order is defined by this program, not by the standard library** (decided 2026-11-12). `Deck` shuffled with `std::shuffle`, whose swap sequence is specified but which draws indices through `std::uniform_int_distribution` — and the standard leaves *that* distribution's algorithm implementation-defined. So a recorded `shuffleSeed` pinned a shoe only within one standard library, which is exactly what shoe codes (#4), ghost races (#9) and shareable forks (#1) need to cross machines. `Deck::shuffleWith()` and `reshuffleWithRemaining()` now call a local `shuffleShoe()`: hand-written Fisher-Yates drawing indices straight from `std::mt19937` with **rejection sampling** (unbiased, and the rejection loop is ours). mt19937's output is fixed by the standard, so the whole sequence is now fixed by this program. **Rejected: leaving it and documenting the limitation** — the fix is ~20 lines at two call sites, and the cost of deferring is a silent-corruption migration once history exists. **Timing was the point:** history was wiped the same day, so no existing shoe order needed preserving. Locked by **#18** `[Golden]`, which freezes the first eight cards and the cut-card index for seed `0xC0FFEE` — a future change to the order fails loudly instead of silently redefining every seed ever written. Verified stable across 20 runs.
- **Profile schema policy for future features** (decided 2026-11-12, answering the open question raised by the ideas review; now rule 6 of `IDEAS.md`). Future features **will** add fields to the player profile, so the policy is: a new field is written unconditionally and read with a `j.value(key, default)` default. That is not legacy-schema support — it costs nothing, and it is what stops a truncated or half-written file from throwing on load and discarding the profile. What is **banned** is a *reader for a field that is no longer written*: the pre-T1 `initialDeck` branch was exactly that, and it was deleted with the history reset. If a future change alters a field's **meaning** rather than adding one, bump a schema version and wipe-and-rebuild rather than carrying a translation branch. Consequence to keep in mind: the load path's recovery is to move the damaged file aside and start fresh, so a required key that goes missing loses the whole profile, not one field.
- **Identity: the profile owns the player's name** (B23, resolved 2026-11-12). Every construction site hard-coded `Player("William")` — four of them — and `Player`'s loading constructor never synced the seat's display `name` with the loaded profile. U7's name-entry screen wrote the persisted name correctly, so the profile was right and the **seat label at `GameRenderer.cpp:564` kept showing the hard-coded name on every launch**. Production now passes `Constants::DEFAULT_PLAYER_NAME` ("Player") as a placeholder, the loading constructor adopts `profile.getName()` when it is non-empty, and the first-startup prompt (`needsNameEntry()`, gated on an empty persisted name) collects the real name. NPC names in `GameConfig::NPC_CONFIGS` are intentional characters and stay. Locked by **#312–#314** (`tests/test_name_entry.cpp`); #312 was confirmed red before the fix (`"Player" == "Ada"`). Note the existing U7 tests covered the *persisted* name thoroughly and never once asserted the *displayed* one — the gap was the untested half of the round-trip.
- **Daily Challenge: the shoe is seeded by a program-defined hash of the date, and the seat is ephemeral** (decided 2026-11-12). One shoe per calendar day, identical on every machine, one scored attempt, a streak. There is no server, so the feature cannot rank players against each other; what it *can* guarantee is that today's shoe is the same shoe everywhere, and that is what was built. Three decisions carry it. **(a) The seed is FNV-1a 64-bit over `kSeedSalt + "YYYY-MM-DD"`, written out in full in `include/DailyChallenge.hpp`.** The obvious `std::hash<std::string>` is implementation-defined — libstdc++, libc++ and MSVC disagree, and libstdc++ randomises it per-process in profiled builds — so it is the same defect class as the old `std::shuffle` shoe: a value that looks portable and is not. Civil-date arithmetic (`days_from_civil` and its inverse) is likewise written out rather than taken from `<chrono>` calendar types, so "yesterday" means the same thing on every standard library. **(b) The rule set is fixed** (`Daily::dailyRules()`): comparison is meaningless if two players run different rules, so the player's custom rules are ignored for the run. **(c) The seat is `setPersistable(false)`**, like the tournament's. That single flag is what makes the Daily safe, and the reason is not the obvious one: `rememberTableSettings()` stamps `gameRules_` onto the profile at *every* save point, so a persisting Daily seat would silently overwrite the player's **custom rules** with the Daily's fixed set. The only durable write a Daily makes is `commitDailyResult()`, a deliberate read-modify-write of the career file that touches the Daily fields and nothing else. The one-attempt gate keys on the day the shoe **started**, not the day it ends, so crossing midnight mid-shoe resumes the shoe in hand; a scored day offers yesterday's shoe as clearly-labelled practice, which never moves the streak. Frozen by the `[Daily]` suite (`tests/test_daily_challenge.cpp`), including a `[Golden]` date→seed case whose values were computed **outside** the build and checked against published FNV-1a vectors.
- **Profile reads: `j.value(key, default)` does *not* cover a wrong-typed key, and a throw in `from_json` deletes the whole profile** (B24, resolved 2026-11-12). nlohmann's `value()` applies its default **only when the key is absent**; a key present with the wrong type throws `type_error.302`. `PlayerProfile::load`'s recovery for a throw is *"relocate the file to `*.corrupt.<epoch>.json`, start fresh"* — so one corrupt field was enough to destroy a player's bankroll, shoe history and achievements. This is pre-existing, not Daily-specific: `"name": 12345` in a save file used to wipe the profile. Found by the Daily schema test, which wrote a non-string `dailyLastPlayed` and watched the loader discard a file that was 99% readable. Fix: the `jsonOrString/Int/LongLong/UnsignedLongLong/Bool/Array` helpers in `include/Serialization.hpp` treat a wrong-typed field exactly like a missing one, and nested objects (`stats`, `rollup`, `gameRules`) are guarded by `is_object()`. `jsonOrUnsignedLongLong` uses `is_number_unsigned`, not `is_number_integer`: narrowing a negative into an unsigned seed would silently produce a huge one. **Stated limitation:** the guards cover the *top-level* fields; a nested object whose own members are wrong-typed (`stats` present and an object, `stats.wins` a string) still throws and still relocates the file. Making nested reads tolerant is a separate change. Locked by the `[Schema][Persistence]` cases in `tests/test_daily_challenge.cpp`, confirmed red before the fix.
- **Session kinds are mutually exclusive, and every entry point that builds a table clears the others** (B25, resolved 2026-11-12). `SessionLifecycle::beginExclusiveSession()` clears `tournamentActive_` and every Daily field; `startNewGame()`, `startTournamentSession()` and `startDailySession()` each call it before claiming their own kind. The rule exists because the alternative is a patch per flag: `tournamentActive_` was set by the tournament entry point and cleared by nothing, so a later ordinary game inherited tournament AI advice, the tournament's escalating minimum bet and the tournament shoe boundary. The Daily's flag arrived with the same defect and was caught before shipping. Recorded in §11 with the general form: *a mode flag set on entry must be cleared on every other entry.*




- **U1 hover is a visual state, not a selection** (resolved 2026-11-09). `InputHandler::processMenuEvents` called `applyMenuRowSelection()` on `MouseMoved`, so moving the mouse *moved* the keyboard selection; the renderer then drew hovered and selected rows in the same gold, leaving no way to see which row Enter would fire. Decided to decouple them in the direction of a normal desktop menu: hover paints a background pill plus a leading marker and never mutates `menuSelection`; gold stays reserved for the keyboard-selected row; a click activates immediately. Rejected: making hover steal the gold (keeps the ambiguity), and making hover set the selection while rendering them differently (leaves the selection state mutated by an incidental mouse sweep across the window). Regression test **#317** asserts hover and selection are distinct states and that a hover event leaves the selection index untouched.
- **Non-ASCII text must not be passed to SFML as `std::string`; use ASCII, or `sf::String(U"…")`** (decided 2026-11-09, U13). The first U1 build drew `›` (U+203A) as the hover marker and the Xvfb screenshot showed **tofu boxes**. The first explanation — "the shipped font has no U+203A glyph" — was **wrong and is corrected here**: `assets/fonts/noto/NotoSans-Regular.ttf` maps U+203A to `guilsinglright` with a real 1-contour outline (fontTools). The actual cause is SFML 3's decoding: `sf::String(const std::string&, const std::locale& = {})` is documented as an **ANSI** string converted through the locale (`SFML/include/SFML/System/String.hpp:173`), so a UTF-8 literal in the source becomes **three** code points — `›` = `0xE2 0x80 0xBA` → `â`, U+0080, `º` — and U+0080 has no glyph. Decided to keep ASCII `>` for the marker (the rules panel already uses it; proven to render) rather than build `sf::String(U"›")`, because a cosmetic marker does not justify a UTF-32 path. **The general rule for the next visual fix: a string reaching `sf::Text` must be ASCII-only, or be built as `sf::String(U"…")`/`std::u32string`.** Two live violations were found by sweeping `src/` for non-ASCII and are fixed as **U13**: `Game::bettingControlsHint()` (U+2191/U+2193/U+2190/U+2192 — these are *genuinely* absent from the Noto cmap, so ASCII is the only correct fix) and the name-entry hint (U+2022 bullets). Locked by **#326** (`isSfmlSafeAscii`). Not fixed, recorded: `Card::getSuitSymbol()` (`src/Card.cpp:32`) returns `u8"♠"[0]` — a single `char`, i.e. the truncated first byte of a UTF-8 sequence — so it can never produce a suit glyph; it is **dead code** (no callers), which is why it is a trap rather than a defect. The startup banner's `♠ ♣ ↑ ↓` are `std::cout` output on a UTF-8 terminal and are fine.
- **U12's per-graph control is a *view* toggle, not a *visibility* toggle** (decided 2026-11-12). The U12 write-up specified part (1) as "per-series **visibility** flags + draw gating", i.e. hide a graph. What shipped makes each side-panel pane its own **per-shoe ↔ per-session** switch: a left click inside a pane moves only that pane between the two datasets; `G` applies one view to all three at once. Decided to keep the shipped semantics and correct the ledger, because (a) the session view (part 2) is the feature that actually needed per-graph control, (b) a hideable pane leaves a hole in a 240px side panel and teaches nothing, and (c) the axis work (part 3) is per-pane, so it only makes sense with a per-pane view. `NEXT_STEPS.md` PHASE 4 and §11 now describe what shipped. Locked headlessly by **#241–#244** and on screen by `tools/visual_check/check_u12_click.py`.
- **Per-mode shoe history: `longHistory` stays Regular-only, and `ShoeRecord::mode` is the router key** (decided and shipped 2026-11-12; closes the follow-up §10 #1(b) left open on 2026-11-07). The requirement was "record round + shoe history for Daily and tournament too" *without* letting those sessions count as career progress, and the two cannot both be met inside one vector: `careerStatsFromHistory()` + `applyRollup()` **derive** career stats from the recorded shoes, so a shoe in `longHistory` contributes, by construction. The cap is also **destructive** — `addShoeRecord` evicts the oldest shoe into the rollup carry and erases the record — so a shared vector means 30 Dailies erase 30 real shoes and leave only a sum, which is why the fix is not a mode-aware T2 carry (the most delicate math in the profile). What shipped: `enum class ShoeMode { Regular, DailyChallenge, Tournament, Multiplayer }` on `ShoeRecord`, stamped **where the shoe is created** and carried across a mid-shoe continuation (a continuation continues the same session); `addShoeRecord()` becomes a **router** with an explicit `case` per mode, so a mode cannot fall through into career history by omission; `dailyShoes` / `tournamentShoes` / `multiplayerShoes`, each capped (30/20/20) and front-erased, each with an **incremental** `ModeStats` (`shoesPlayed`, `bestBankroll`, `mostHandsWon`, `bestFinish`) so a peak survives the cap the way the career rollup carry does, plus `tournamentsCompleted`. **Multiplayer is declared and routed with no producer** — the value exists so a saved record's meaning cannot shift when the mode arrives, and so an out-of-range read is unambiguous. The seats stay ephemeral; the mode history is the deliberate narrow write (`commitDailyResult` gained the shoe, `commitTournamentShoe` is new). Two contracts differ and are the reason `addModeShoe` exists: the **career** branch overwrites `record.rounds` from the profile's `currentHistory` (live play appends rounds there; a caller that pre-fills rounds on a Regular record gets them **discarded**), while the **mode** branch takes the caller's rounds **verbatim**, because on the narrow-commit path `currentHistory` is the *career's* in-progress shoe. `shoesFinished` is **not** record-derived (incremented live at `Game.cpp:1753`), so it must never be asserted on derived stats — an assertion on it is vacuous. Locked by **#379–#387** (`tests/test_shoe_mode.cpp`) and the `[Tournament][Session]` case.
- **The two ideas documents are merged; `IDEAS.md` is the single source of truth for the feature backlog** (decided and shipped 2026-11-12). `IDEAS-REVIEWED.md` was a review layer over `IDEAS.md`: it re-verified the ledger's premises and `file:line` citations against source and developed the ideas on the new footing. Keeping both meant every citation had to be written twice and every reader had to know which of the two was current — and the pair had already drifted once, with eight of the review's reference rows stale within a day of the ledger's own pass. The review's content now lives **inside** `IDEAS.md`: the constraints it raised are **rules 1–8** at the top, its per-idea findings are folded into each idea's own sections, its re-ranked build order is the **Build order** table, its §F is the **Verified reference table**, and its §G open questions are **Open decisions**. The review file is deleted. Consequence for the next window: there is **one** ideas ledger, it describes the current tree and never its own history, and its citations were re-checked at HEAD `8a1ae19` with the suite at **416/416**.
- **The 0.5 slate is set, and #7 / #8 are re-scoped** (decided 2026-11-13; **the sequence below is SUPERSEDED the
  same day — see the #6 SHELVED bullet at the end of this list: #6's chart hit-test drops out and #3 Leak Report is
  first up**). Sequence: **#4 Shoe Codes (code half) →
  #6's remainder (the chart hit-test layer) → #3 Leak Report → #1 Decision Fork → the determinism harness → #2
  Simulation Lab → #8 Practice Tool → #7 Achievements and Challenges**; **#5, #9, #10 postponed** with their designs
  intact and their plumbing banned ahead of them (no `BetPolicy` before #2, no importable shoe before #9, no tutorial
  hooks before #10). **#1, #2, #3 are approved and built one at a time** — each is L/M-sized, and two features in one
  pass is the shape 0.4's defect list came from.
  **What a challenge is, decided:** the twelve achievements stay **exactly as they are** — cumulative career/per-shoe
  counters, one-shot unlocks, persisted ids that append and never renumber. A **challenge** is a **constraint chosen
  and played under**, **all-or-nothing**, hard in one of two ways (*difficult in one shoe*, or *a streak one bad hand
  ends*), with **no progress state** persisted — only the met set, the current/best streak, and what is armed.
  Rejected, with reasons: (a) folding achievements into a "challenge framework" — that rewrites the meaning of
  persisted unlock ids and loses a list the app already ships; (b) **progress bars on challenges** — a bar implies a
  broken attempt keeps partial value, which is precisely the difference between the two kinds; (c) **challenges inside
  the Daily** — the Daily's fixed rule set is what makes its results comparable and its streak mean; (d) **widening
  `GameRules`** for a constraint — the constraint is a `GameRules` *value*, and the Daily already proves a seat can
  play a rule set that is not the career's. A shoe played under a constraint is **tagged in its record** and does
  feed the career aggregates: hiding those shoes would make the career history silently incomplete, so the tag is
  what keeps the charts honest.
  **What the Practice Tool is, decided:** the strategy trainer's menu label becomes **"Practice Tool"** and the row
  opens a **chooser — Counting | Basic Strategy**; the count-only drill becomes the counting branch (a mask over
  `HUDState`, scored on bet-to-edge correlation). Rejected: a separate **Drill** menu row (two rows each offering
  half of one activity, and a new row reflows the whole menu for no gain), and a new `AppMode` for the chooser (the
  row's identity, geometry and `--print-layout` key stay; a chooser is a state — whether the counting branch itself
  is a state or a mode remains open). The rename is **one string** because every key in the tree is an enum, not a
  label — which is the reason `LayoutDump`'s keys are enum names, and the reason the visual-check scripts survive it.

- **Shoe codes: v1 format fixed, the shuffle is frozen, and the decoder rejects rather than repairs** (decided and
  shipped 2026-11-13, `include/ShoeCode.hpp`). Codes leave the machine by copy-paste, so the format is a public API
  and the seed's portability (rule 3) is a support promise: **`shuffleShoe` is frozen** — changing it invalidates every
  code in the wild, so it is a version bump with a stated migration. The code is a **distilled payload, not a seed
  dump** (the user's requirement): shoe identity + rule set + mode + seats + counting style + starting bankroll, with
  the seed scrambled into it. Two rules the tests enforce: **no padding bits** (a padding bit is a bit a
  single-character mutation flips invisibly — the mutation test measured 3 of 806 decoding "cleanly" on the first
  layout, and widening the bankroll field to make the payload digit-exact fixed it), and **a reversal is not a
  scramble** (the seed is digit-aligned at the end of the bit stream, so reversing the payload digits left the seed
  readable backwards at the front of the code; a stride-7 mod-23 digit scramble scatters it, and the test asserts no
  8-digit window of the seed's plain rendering appears anywhere). Rejections, never repairs: unknown version, wrong
  length, non-alphabet character, checksum mismatch, any field outside the app's ranges — the decoder **never clamps**
  a decoded value, because B8/B24/B26 are this app's precedent for what an unvalidated field does. Refusals: a
  **continuation** shoe (rule 2) and a **Daily** shoe (rule 8 — the date is the seed, so a Daily code is a solved
  puzzle). Rejected: encoding the raw seed (the user's requirement, and it makes the code a pointer into the RNG
  rather than a description of a game); including the player name (privacy) and game speed (a preference, not a rule);
  clamping out-of-range fields (silently plays a different game than the sender sent).

- **An imported shoe is a GUEST: `ShoeMode::Imported`, routed to nothing** (decided and shipped 2026-11-13,
  `include/GameRecord.hpp` + `src/PlayerProfile.cpp`). The enum value is **appended** (a saved record's meaning must
  never shift — the same rule that kept `Multiplayer` declared-but-unused), and `PlayerProfile::addShoeRecord()`
  gives it its own `case` that **returns without appending**: an imported shoe reaches no history list and feeds no
  stat, which is also what makes it structurally un-bookable as a Daily attempt (it can never land in the Daily's
  list, so the one-attempt gate cannot be reached through it). The session is additionally marked
  `persistsProgress = false` (rule 5), and the test proves the saved profile is **byte-identical** across an import.
  Rejected: reusing `ShoeMode::Regular` with a flag (a flag is a convention; a switch case is a structure, and
  `-Wswitch` is what will catch the next router); writing imported shoes into a separate "recent codes" list (a new
  profile field for a feature that has not asked for one); and letting an Imported shoe encode (a guest is not a
  source — a chain of re-imports would launder a shoe's provenance).

- **The on-screen harness reads the row geometry from the binary: `Blackjack2 --print-layout`** (decided and shipped 2026-11-13). `tools/visual_check/` drives the real app under Xvfb, so it has to click the row the renderer draws; its first version hard-coded those pixels, the menu grew from 8 rows to 10, and every literal went stale in silence — `460` was Achievements, is Tournament now, so the screenshots that "verified U3's Achievements reflow at 900×560" were photographing the **tournament** screen. A harness whose coordinates are guessed from an old screenshot verifies nothing, and it fails *silently*: the crops land on a real, plausible screen. What shipped: `include/LayoutDump.hpp` emits one tab-separated line per drawn row (`section \t index \t key \t y-in-world-units`, `index -1` for the title/footer markers) from the same tables the drawing code and the hover hit-tests read; `main.cpp` answers `--print-layout[=WxH]` and exits **without opening a window**; `harness.py:layout()`/`row_y()` resolve rows **by name** and raise rather than clicking a guess; `tests/test_layout_dump.cpp` locks the dump to those tables (**#417–#424**) so the seam cannot drift the way the pixels did. Keys are the `MenuOption`/`PauseOption` enums, never the rendered label — labels carry state (`"Players: 5"`, the Daily streak). Rules that follow, for every script in that directory: **no row pixel literals**; crops come from the **WORLD** layout (1600×900, `gameView`) mapped through `resizeView`'s letterbox, because the app never draws a resized world; the per-row measurement box is the **slot** (`pitch/2`, pitch read from the dump), not the hover **band**, whose 60px height overlaps its neighbours by design; and a diff-based check must assert the window is alive (baseline ink) before trusting a zero. Rejected: (a) fixing only the harness literals — they stale again on the next menu row; (b) a fixed-viewpoint letterboxed window — a real windowing change, out of scope; (c) driving the app by arrow keys — `Up`/`Down` wrap, so a fixed press count is not deterministic (README lesson 1). No product behaviour changed: `--print-layout` is a tooling seam that returns before the window exists.

- **The Daily is ONE SHOE PER DAY, and a scored day opens the SUMMARY — it never deals another shoe** (decided and shipped 2026-11-13, `66dbd4d`). A player reported "after the first shoe is done, it starts playing another". Two causes, one gate: `Daily::gateFor()` answered `PracticeYesterday` for a scored day, so clicking the Daily row again silently dealt **yesterday's** shoe, and the run itself ended on the felt with a banner and no door. The gate now answers a new **`ShowSummary`** (appended to `GateAction`, never inserted — the enum's values are asserted by number in tests), `finishDailyShoe()` ends the run **on** `AppMode::DailySummary`, and the summary carries the run, a **copy button** for the share text (`C` too), the door to the past-dailies list, and the main menu. **Practice was not removed — it moved one level deeper**, onto the list of past dailies, where the player chooses **which** day (the escape hatch that stops a loss being punitive is the reason it exists; being handed yesterday on a plate, with no way to see what you just played, is not that). Rejected: (a) keeping `PracticeYesterday` and adding a banner — the report is about a shoe appearing, and a label on a shoe is still a shoe; (b) a `Daily::gateFor()` overload returning a struct — the enum is asserted by number and the dispatch is one switch; (c) letting the player re-enter today's shoe — the one-attempt rule is the Daily's point and the streak's guarantee. `gateFor()` also now refuses a date key it cannot parse **outright** (before the start path): the start path seeds a shoe from the key, so the gate's contract is that it never produces a session from a key it cannot read, and `previousDateKey()` is the well-formedness probe.
- **A run's RESULT and its recorded SHOE pair by DATE, not by index** (decided and shipped 2026-11-13). `ShoeRecord::dateKey` ("YYYY-MM-DD", empty for ordinary play) is the join key. `profile.dailyHistory` (results) and `profile.dailyShoes` (records) are capped **independently** (`Constants::Daily::MAX_HISTORY_RESULTS` 30 / `MAX_HISTORY_SHOES` 30, each dropping its own tail), so index correspondence breaks the moment one list drops an entry, and offering a Replay for a shoe that is not there is the defect the pairing avoids. Additive per rule 6: a file written before the field loads with an empty date, and the summary/list simply find no shoe for that date. Locked by **#274**, which **deletes the key from the saved file** and reads it back. Found in the same edit: `from_json(ShoeRecord&)`'s `ShoeMode` range check was bounded by `Multiplayer`, so a saved `Imported` record was silently rewritten to `Regular` on load — **the bound must name the LAST mode in the enum**, and every new `ShoeMode` has to be checked against it.
- **The past-dailies list is TWO ROWS per run, not a row with a button in it** (decided and shipped 2026-11-13, `include/DailyHistoryRows.hpp`). A run row (Enter = play that day as **practice**) followed by its Replay row (Enter = open the recorded shoe in the replay, at `Daily::kStartingBankroll` so the replayed curve matches the run played). A **row** is the unit the existing machinery can hover, click, keyboard-navigate and print in `--print-layout`; a second hit target *inside* a row needs its own geometry, and geometry is the thing that went stale in U15. A run whose shoe rolled off the cap gets **no** Replay row — the model is a pure function of the two lists, so that rule is data, not a draw-time special case.
- **The summary's numbers come from the CAREER FILE, and its share text is a FUNCTION of them** (decided and shipped 2026-11-13). `Daily::SummaryData` + `summaryFor()` + `summaryText()` are pure: the screen is a rendering of the struct and the clipboard text is derived from it, so neither is a second source of truth and both are assertable without a window. The read is `players[0].getProfile()` — the **Daily seat is ephemeral**, so reading the seat's session state is B23's shape (a consumer reading a value nothing syncs); after `finishDailyShoe()` the seat is re-synced from the file, and entering from the menu reads the persisted one. Entering with no session in hand resolves the **newest** run, which is what "the one I played" means.
- **A per-frame consumer of `Player::getProfile()` is a defect on arrival: these screens read shoe history ONCE AT ENTRY** (decided and shipped 2026-11-13, `b8663a6`, **B28**). The new screens copied the whole profile **twice a frame** — the draw, and the hover hit-test sizing its bands from the same list — and the list is built from `getDailyShoes()`, up to 30 shoes **with their full round records**. Measured on the worst case the caps allow (3.55 MB profile): **4.0 ms per copy → 8.0 ms per frame → 481 ms of CPU per second at 60 fps**. `Game` now caches the summary data and the row list, rebuilt at the screens' entry points and at the run boundary; `dailyHistoryRows()` returns a **const reference**, so a caller that acts on a row copies the row out first. The test that ships with a cache is the **staleness** one (**#276**), not the speed one; the speed claim is reproducible from a hidden `[.bench]` case that ctest does not discover. Rejected: (a) leaving the copy in, because "it only happens on the Daily screens" is the same argument the renderer's `dailyStreak()` comment already rejected; (b) a timing assertion in the suite — a green suite must not depend on a microsecond clock.

- **A comparison is TWO REPLAYS SIDE BY SIDE, never a ghost during play** (decided 2026-11-13, by the user; **this corrects a claim committed in `aedc712`**). The docs recorded #4's comparison half as *"needs the postponed #9's ghost"*, and #9's design was *"a second, dimmed seat plays the same shoe from the ghost's recorded actions"* plus *"a thin two-line race strip above the table"* — **during play**. That cannot work, and the reason is arithmetic, not taste: **a blackjack shoe is a function of the actions taken on it.** Every hit, double, split and surrender consumes cards, so the first time the ghost's line and the player's line differ, the two are no longer playing the same shoe — the ghost's cards stop corresponding to the game on screen, and a seat rendering them reads as a player. The user's words: *"once they diverge from the actions I take, our gameplay will be totally different… adding a ghost during gameplay would not work and lead to confusion."* **What ships instead:** a **post-hoc** screen with **two replays side by side** — my shoe and the other line, each a `ShoeRecord` the app can already replay, divergence points marked, each opening that round in Replay. Comparison happens after both lines are complete, where neither can contaminate a decision. **Rejected:** (a) a ghost seat / race strip during play — divergence makes it meaningless and it reads as a player; (b) a ghost that plays *my* cards — that means re-executing stored actions inside the live game, which asks for an illegal move the first time the lines diverge (the exact hazard #9's own gotcha named, and its prescribed fix was the parallel line, which is what is dead); (c) keeping the comparison blocked on #9 — the post-hoc shape needs no ghost type at all, so the block was self-inflicted. **The measured constraint on the friend case:** a code is 23 base-32 payload digits = **115 bits** and carries a shoe's **identity** (decks, seed, card count, rules, mode, seats, style, bankroll); a shoe's **line** is its actions, and a recorded Daily shoe on the real profile is **54 rounds / 23,928 compact JSON bytes ≈ 190,000 bits — ~1,700× the code**. A wider code is not the answer (26 characters is what makes a code readable); the friend case needs a **second artifact**, a distilled action stream (~0.5–2 KB/shoe), which is a new export format and untrusted input, so it is its own idea. **What is buildable with no new transfer:** two **local** records side by side — today's Daily vs your best Daily, the same code played twice, and your shoe vs a **locally generated** reference line (a headless basic-strategy run over your own seed, computed on its own run and drawn as a replay, never re-executed in your game). **Consequences:** #4's comparison half is **unblocked** from #9; #9's live half is **dead**, not postponed, and its surviving half (the recorded action stream, divergence detection, the end-of-shoe comparison) is now #4's; and the open decisions this opened are `IDEAS.md` **#13** (the line-transfer format) and **#14** (where the screen lands in the slate — proposed as #4's milestone 4, after #1, which builds the divergence machinery).

- **The shareable artifact is the `ShoeRecord` itself, copied to the clipboard — no new format** (decided 2026-11-13, by the user; **closes `IDEAS.md` decision #13**, and #14 was confirmed as proposed). The user's answer: *"The friend can share me just the code so that i can play the shoe. they can also share the shoerecord save file which already includes the action sequence. We should enable a user to copy just 1 shoe history to their clipboard if they want to share it. they need a button to copy from on the daily summary screen, and a button on the list of replays in the replay mode."* **This kills the distilled action stream this window proposed an hour earlier, and the 1,700× size gap it worried about is moot**: the record already carries the cards, and `Replay::loadShoe()` builds its steps from `RoundRecord::dealerCards` / `HandOutcome::cards` — so **a shared record is directly replayable with no seed and no code**. `to_json(ShoeRecord&)` / `from_json(ShoeRecord&)` already exist, so copy is `dump()` and import is `parse()`. Measured size: **23,928 compact JSON bytes** for a 54-round Daily shoe — fine for a clipboard and a file, awkward in a chat message. **The clean split: the code shares a *shoe*; the record shares a *result*.** Rejected: (a) a distilled action-stream format — it re-solves a problem the record already solves, and a hand-designed format is a second thing to validate, version and keep in step with the schema; (b) widening the code — 26 characters is what makes a code readable by a human. **Three constraints the tree dictates, all verified against source, not assumed:** (1) **the record's own `mode` is untrusted input, and `PlayerProfile::addShoeRecord()` ROUTES on it** — a paste claiming `mode = DailyChallenge` with a `dateKey` would land in `dailyShoes` and pollute the Daily's list and streak, so **the import must stamp `mode = Imported` on arrival**, which `addShoeRecord()` already routes to nothing (no history, no stat) — the milestone 2a invariant is the landing zone; (2) **a paste must never reach `PlayerProfile::load()`** — `from_json(HandOutcome&)` and `from_json(Card&)` use `j.at()` for every field, and that loader catches the throw and **relocates the whole profile** to a dated `.corrupt.<ts>.json` and starts fresh, so one truncated paste would cost the player their career; it needs its own guarded parse; (3) it is a **guest** (rule 5) — `persistsProgress()` false, ephemeral seat, never bookable as a Daily attempt, byte-identical-profile test. **The two copy buttons** land on existing seams: the Daily summary's `dailySummaryRows()` (one table for draw/hover/click/`--print-layout`, so a 4th row is one entry the harness resolves **by name**) and `ReplayView::drawHistoryList()`. **Sequencing (#14, confirmed):** the side-by-side screen is **#4 milestone 4b, after #1 Decision Fork**, which builds the divergence-alignment machinery it reuses; **milestone 4a — the two copy buttons plus the guarded guest import — needs nothing that does not exist** and can take a spare round. **The replay fills the window today**, so 4b's honest shape is **two synchronized timeline panels** (hand, cards, count, net, bankroll line) on a shared scrubber with divergence markers, and a button opening **either** side in the full replay — not two felt tables side by side.

- **#6 is SHELVED — the whole entry, including the Progress tab that shipped — and its charts' labelling claim is corrected** (decided 2026-11-13, by the user; **closes `IDEAS.md` decision #11 as MOOT, and removes #6's remainder from the slate**). The user's words: *"The graphs in the progress tabs don't work properly to begin with. I can't tell what they're trying to convey because there are no axis labels or anything to indicate what the graph represents. The bottom chart is also a poor choice because it relies on a live shoe in play that must be abandoned to go into the stats dashboard view. I think we should shelve the entire part 6, including the current progress tab."* **The report was checked against the screen rather than argued with, and it holds.** A driver photographed the tab with a real 12-shoe career (`tools/visual_check/evidence/shelved_2_progress_tab.png`): a title, a jagged shape, and a 13px gray caption reading `x: shoes (oldest left)  y: bankroll 4780 to 6690`. **That is all the labelling there is** — no y values on an axis, no x ticks, no gridlines, no base line, no units, no legend. The shape that dominates is the **drawdown shading**, unsaid; the two strokes over it are the **per-bucket max and min**, a downsampling device, and at 12 shoes the buckets are one shoe wide, so they are the same line drawn twice, reading as two unexplained series. **So the ledger's sentence "both charts are labelled with the axis they show, and the x-axes are named" was true of the source and false in practice, and it is struck in `IDEAS.md` #6.** A range statement in a caption is not an axis; a chart you cannot read a value off is not a chart. **The second defect is structural and kills the bottom chart on principle:** its series is `game.shoe_.bankrollSeries` / `game.session_.bankrollSeries` — the shoe/session **in play** — and the dashboard is reachable only by leaving the table, so the curve shown is always the curve of the thing you stopped doing; on a fresh launch the honest state is `Nothing played in this window yet.` **Shelved with the entry:** the chart hit-test layer, hover-to-inspect, the `edgeSeries` overlay, log-vs-linear (still unexplored), and decision #11. **What survives:** the U14 fix (the dashboard drawing into the fixed world rect, not `window.getSize()`), the **Source-vs-Scope vocabulary decision** (a recorded history and an open play window are incommensurable, so they are never one list), and `HistoryBrowser` reuse — all three are right and any future chart inherits them. **What is left behind, stated exactly:** `ChartPrimitives` is called by `StatsDashboard.cpp` and nothing else, and **all 10 of its call sites are inside `drawProgressTab()`** — so the module this ledger called "the shared win" for #2, #5, #9 and the comparison screen **has no consumer**. **The lesson for the ledger, and it is the reason rule 7 exists:** `tests/test_chart_primitives.cpp` is green, asserts the flat-range case, and proves the two chart bands are disjoint at 1600×900, 1280×720 and 900×560 — **geometry tests prove rectangles do not overlap; they do not prove a chart communicates.** A feature whose on-screen check measures ink luma in a band can ship unreadable. **The tab stays, DECIDED 2026-11-13.** Asked leave / hide (`advanceTab()`'s cycle + the label table) / remove
(which strands `ChartPrimitives` as dead code), the user chose **leave it exactly as it is** — shelved on the
roadmap, visible, **nothing touched**. Zero code change. **Closed: do not re-open it, and do not read "shelve" as
licence to delete shipped UI.**

---

## 6. Evidence log — how each finding was established

**Method.** The game was run under `Xvfb` and driven with synthetic X11 input (python-xlib — `xdotool` is not
installed here), with screenshots captured via ImageMagick `import` at each step (139 images in `/tmp/bj_shots/`).
Every mode was entered and played; the window was resized mid-session; the profile JSON was snapshotted before and
after each lifecycle transition. Source was read *after* an anomaly was seen, to explain it. Recipe in §8.

### 6.1 B1 — Tournament overwrites the career profile
Snapshot the JSON → play a winning hand (bankroll 1025, `handsFinished 1`) → main menu → Tournament → close via
the window manager. Re-read the JSON: bankroll back to 1000, all stats 0, `longHistory` empty. Achievements
survived, which is what pointed at `persistUnlockedTo()` re-stamping from memory and hence at `players[0]` having
been *replaced* rather than merely not updated.

### 6.2 B2 — Toast never clears
Trivially reproducible: unlock anything, watch the toast through a round change, a trip to the main menu and a
Tournament entry. It never left. Confirmed as a missing reset by grepping every assignment to the field — one
write, zero clears.

### 6.3 B3 — Side bet always "WON"
Played a $20 Perfect Pairs side bet on a non-pair. The bankroll arithmetic across the round (1000 → 980 → 930) is
independent evidence that the side bet lost, which is what distinguishes a *display* bug from a *settlement* bug.
Only then was the renderer read, to find the `abs()` before the sign test.

### 6.4 B4 — Reko seed
Set Decks = 4 in the rules panel, started a game, and read two numbers off the same screen: `Cards Left 209`
(proves the rule took effect) and `Count -20` (proves the seed did not follow it). Two readouts on one screen
disagreeing is the whole finding.

### 6.5 B6 — Rules panel key repeat
Sent single key presses and observed multi-step changes (Decks 6 → 1 in one tap). Frame-rate dependent, hence the
inconsistency — sometimes one tap did move exactly one step.

### 6.6 B7 — Escape-quit skips the save
Compared the save file's mtime with the process exit time. The X-button route updated the file; the Escape route
did not. That asymmetry is the signature of an event-driven save sitting behind a `while (window.isOpen())` guard.

### 6.7 B9 — The crash
One occurrence, three failed replays, one clean 60-cycle automated soak. Reported as real-but-flaky rather than as
a bug with a known cause. The *actionable* half is that the logger's output was entirely lost, which is a
diagnosability defect we can fix regardless of whether the crash returns.

### 6.8 B10 / B12 — Config completeness
`grep` for the field name across `GameRules.hpp` / `GameRules.cpp` / `Serialization.hpp`, plus reading the
`gameRules` object out of a live save file. Absence from the **on-disk object** is the proof, not absence from the
serializer source.

### 6.9 Cleared — investigated and *not* bugs

Recorded so the next window does not re-litigate them.

- **`handActions` flat indexing.** `Game::split()` appends the new hand at the end of the seat's vector while
  `handActions` is indexed flat, which looks like an off-by-one. It is safe: seats act strictly in order, so any
  slot after the current one is still empty. Verified with a standalone simulation (`/tmp/handactions_proof.cpp`).
  **Do not "fix" this without also changing turn order.**
- **A suspected settlement bug** during the crash hunt turned out to be **stdout block-buffering** truncating the
  log mid-line at a buffer boundary. The game was right; the log was lying. Direct motivation for the B9 flush
  fix — a misleading log is worse than no log.
- **`handActions` out-of-bounds** was separately checked and is bounded correctly.
- **Pause menu, trainer feedback and tournament UI** all render correctly; **window resizing** works well on the
  main table. Only the Achievements and Game Rules screens fail to reflow (U3).

### 6.10 B13 — the standalone proof (reproducible in 30 seconds)

`.summaries/0.4/hist_proof.cpp` drives the real `PlayerProfile` with no game, no display and no test framework:

```bash
cd /home/william-ament/Documents/Quantum2
g++ -std=c++17 -I include -I /usr/local/include .summaries/0.4/hist_proof.cpp \
    src/PlayerProfile.cpp src/Logger.cpp \
    -o /tmp/hist_proof -L/usr/local/lib -lsfml-graphics -lsfml-system
/tmp/hist_proof   # exits 1 while B13 is open; exits 0 once the fix lands
```

Original finding, reproduced **2026-11-06 at `96fd416`** (before any fix):

```
reload #1: handsFinished=8  shoes=1   (expected 8)
reload #2: handsFinished=6  shoes=1   (expected 9)
BUG: hands silently lost from career stats
```

The program: add 5 rounds → `addShoeRecord()` → add 3 rounds → `save()` → `load()` → add 1 round → `save()` →
`load()`. The career hand count goes **backwards** across a save that added a hand. This is the regression test it
now backs: `tests/test_profile_settings.cpp#280` ("B13: an in-progress shoe's rounds survive a save/load and still
book into career stats"), which fails before the fix and passes after.

*Note:* this proof originally lived at `/tmp/hist_proof.cpp` and did not survive a reboot — that is why it is now
checked in beside these docs. Two things to keep in mind when you run it:

- It compiles `src/PlayerProfile.cpp`, so it exercises the **one** remaining `Serialization.hpp` (`include/`), which
  both the shipped binary and the test suite read today (B15 unified on a single copy, §5). Run it to confirm the
  *shipped* schema changed — but now that B13 is Resolved it should exit **0** ("OK", hands 8 → 9), not 1. If it
  still exits 1 after your fix, you edited the wrong file (see B15's rule).
- It writes `/tmp/hist_proof_profile.json`, never the real save file. Safe to run with a live profile present.

---

## 7. Conventions to preserve

These are load-bearing; several bugs above are deviations from them.

- **Headless-first tests.** `Game(bool headless)` + `setDeck(...)` + `*ForTest()` accessors. No display, no
  audio device, no filesystem outside a temp dir in tests.
- **One source of truth shared by draw and test.** `mainMenuItems()` / `gameRuleRows()` return the same data the
  renderer paints. Extend this to the remaining display strings (it is what makes B3/U4/U5/U9 testable).
- **Additive JSON.** Every new field optional with a default on load. B12's migration and B13's `currentHistory`
  both have to honour this.
- **Centralise shared side effects in existing choke points.** `resetShoeAnalytics()` for per-shoe state;
  `syncBettingAndSideBet()` for HUD sync. B7's fix should follow this rather than adding a second save call.
- **`AppMode` owns its state machine.** Add a mode value with its own tick/draw/input path; never ad-hoc booleans
  scattered through `update()`.
- **Narrow `const GameRules&` threading** — do not hand out mutable game-wide config (0.3 §6 #2).
- **`Player::getProfile()` returns by value.** Never bind to `const auto&`.

## 8. Environment notes and doc drift

**Verified on this machine** (re-checked 2026-11-06): `Xvfb` ✔, ImageMagick `import` ✔, `xwd` ✔, `convert` ✔,
python3 + `python-xlib 0.33` ✔. **`xdotool` ✘ and `scrot` ✘ are not installed** — don't write a repro recipe
around them.

**⚠ Never append `-M` to a command copied out of `compile_commands.json`.** The CMake compile line ends in
`-MD -MT <obj> -MF <dep> -o <obj> -c <src>`. Adding `-M` switches GCC to dependency mode, and in that mode the
dependency list is written to the `-o` **target** — i.e. straight over the `.o` file. The object is silently
replaced with text, the next link dies with `file format not recognized; treating as linker script`, and the
blame lands on whatever you edited last. This was hit for real on 2026-11-06 while auditing B15: four objects were
clobbered and had to be deleted before the build would link again. Run the sweep with a hand-written include list
and no `-o` (so deps go to stdout), and if you must reuse a real compile command, strip `-o`/`-c` first.

Driving the game headlessly:

```bash
Xvfb :99 -screen 0 1600x900x24 &
DISPLAY=:99 ./out/build/'GCC 13.3.0 x86_64-linux-gnu'/Blackjack2 > /tmp/run.log 2>&1 &
# send keys / clicks with python-xlib (Xlib.display().screen().root, fake_input KeyPress/KeyRelease,
# and MotionNotify + ButtonPress for the mouse)
DISPLAY=:99 import -window root /tmp/bj_shots/shot.png
```

**Ask the binary where its rows are — do not guess a pixel.** `Blackjack2 --print-layout[=WxH]` prints the
row tables the renderer and the hit-tests read and exits without opening a window (see §5's decision of
2026-11-13 and `tools/visual_check/README.md`). Every script in `tools/visual_check/` resolves rows by
name through it; a hard-coded row pixel in that directory is a defect, and it has already voided a
verification pass once.

Two things that cost time and are worth repeating:
- **Wrap the run in `stdbuf -oL`** (or fix B9) or the log is block-buffered and useless mid-run.
- **`stdbuf`/`unbuffered` is not enough if the process dies** — see B9; flush per record.

**Doc drift in `.summaries/0.3/` — correct these, do not trust them:**

1. **There is no AddressSanitizer in the configured build.** `CMakeCache.txt` contains no `-fsanitize`, and
   `nm Blackjack2 | grep -c asan_report` is 0. The 0.3 caveat about "~75 SFML tests failing at exit from libdbus
   LeakSanitizer teardown" does not apply here; `ASAN_OPTIONS=detect_leaks=0` is a no-op. If you want ASan (and
   B8/B9 argue you should), configure it explicitly.
2. **Six test files named in the 0.3 docs do not exist:** `test_side_bet_placing`, `test_card_animation`,
   `test_deal_animation_speed`, `test_game_renderer_modes`, `test_dealer_blackjack`, `test_stats_dashboard`. They
   were consolidated away during the 0.3 "condense the test suite" passes. The real suite is the 26 `tests/*.cpp`
   files plus `test_support.hpp`.
3. **Tests are one Catch2 binary**, `Blackjack2Tests`, with an **explicit source list** in `CMakeLists.txt:132` —
   not a glob. Adding a new `tests/*.cpp` means editing that list. It links `SFML::Graphics` **and**
   `SFML::Audio` (SoundManager is in the test binary).
4. **The installed SFML is 3.1.0, not 3.0.** `CMakeLists.txt` asks for `find_package(SFML 3.0 …)`, which resolves
   to the 3.1.0 install under `/usr/local`. Nothing in 0.4 depends on the difference; the note is here so nobody
   "fixes" the version or reads a 3.0-specific behaviour into a bug.

Items 1–3 were re-checked on 2026-11-06 and still hold.

---

## 9. What is genuinely good (do not regress it)

A playtest is as much a confirmation as a critique. These all held up under adversarial use and should stay true
after the phase-0.4 changes:

- **Core blackjack logic is correct.** Deal, hit, stand, double, split, surrender, insurance, dealer policy and
  settlement all produced correct outcomes and correct bankroll arithmetic across many hands and multiple seats.
  The B3 and B5 findings are a *display* bug and a *timing* question respectively — neither is a settlement error.
- **The headless test suite is real.** 277 tests, ~8s, no flake observed, and they assert behaviour rather than
  implementation.
- **The rules panel actually works.** Every rule changed took effect in the live game — deck count changed the
  shoe size, surrender type changed the available action, and so on. Only the *seed* (B4) and the *input
  throttling* (B6) are wrong.
- **Window resizing is handled well** on the main table — layout reflows cleanly at both large and small sizes.
- **Achievement unlocking, the trainer's feedback, the tournament's blind structure and the pause menu** all
  behave and render as intended.
- **The additive-schema discipline has genuinely paid off** — profiles from earlier phases still load.

## 10. Open decisions (need an answer before the relevant fix)

| # | Question | Options | Blocks |
|---|---|---|---|
| 1 | Should Tournament results touch the career profile at all? | (a) never — gate the writes; (b) record a separate tournament history | B1 | **Resolved 2026-11-07** — option (b), a SEPARATE tournament history. Career-profile preservation itself is already delivered by B1's gating; the separate store is a follow-up feature. **The follow-up LANDED 2026-11-12** (MS1 in §11): `tournamentShoes` + `ModeStats` + `tournamentsCompleted`, written by `commitTournamentShoe` at each stage boundary, read by the Replay source switch and the Tournament menu row. Career stats stay untouched, locked by **#314** and **#381**. |
| 2 | When does the main bet leave the bankroll? | (a) at commit (escrow); (b) at settlement, with an "available" accessor | B5 | **Resolved 2026-11-07** — option (a), escrow at commit (Model C); implemented in B5 (`4f85d37`). |
| 3 | Is $1,000 or $10,000 the intended starting bankroll? | reconcile human + NPC | U8 | **Resolved 2026-11-07** — **$10,000 everywhere**; human and NPC seats share one `STARTING_BANKROLL = 10000` (`Constants.hpp:287`). The defaults line below used to say $1,000, which contradicted the shipped value. |
| 4 | Expose `maxSplitHands` or delete it? | expose (2–4) / delete | B10 | **Resolved 2026-11-07** — expose, restricted to {2, 3, 4, Unlimited}; implemented in B10 (`69cd9e8`). |
| 5 | Should the console control banner survive at all? | keep trimmed / replace with in-game Controls screen | B11, U4 | **Resolved 2026-11-07** — keep it, trimmed along the bottom middle (a presentation decision; unblocks B11). Repositioning needs a visual/Xvfb check, so the label fix and placement were queued as follow-ups. |
| 6 | Is a name-entry screen in scope for 0.4, or deferred? | in scope / defer with a tracking note | U7 | **Resolved 2026-11-07** — in scope, and IMPLEMENTED (`e157052`): auto-prompt before the main menu when the profile has no name, editable from the menu; Player Stats reuses the existing Statistics→StatsDashboard path. Headless tests #286–#288. |
| 7 | How long should the achievement toast show? | suggested 4s | B2 | **Resolved** — chose 4s, implemented in B2 (`f3aeb1f`) |
| 8 | What bounds should the **Bets Placed** histogram use? (U12's axis half) | (a) fixed 10–100 that grows up to `MAXIMUM_BET`; (b) log-scale buckets; (c) keep `[0, MAXIMUM_BET]` and fix the docs | U12 (axis) | **Decided 2026-11-11** — option (a). Axis bounds are [10, 100] by default; if any wager placed since the view window began exceeds 100, that wager becomes the new soft max and the axis grows to match it. Hard cap: MAXIMUM_BET = 1000. Implemented in U12 (axis half). |
| 9 | Is a **session** a new dataset, or a view over existing per-shoe accumulators? (U12's session-view half) | (a) new session-scoped accumulator reset at session end; (b) derive from `currentHistory` + completed shoes in the session | U12 (session view) | **Decided 2026-11-11** — option (a). A session = one play window, from when the user opens the game to when it closes; it may span multiple complete shoes or an incomplete shoe. The accumulator accumulates across those shoes and resets only on open/close, distinct from career longHistory and per-shoe ShoeAnalytics. Implemented in U12 (session-view half). |

Defaults if nobody answers (all of these are now historical — every row above is resolved; see §5's decision list):
1(a), 2(a), ~~3 = $1,000 everywhere~~ **3 = $10,000 everywhere** (the $1,000 default was never shipped; `STARTING_BANKROLL = 10000`),
4 = expose, 5 = keep trimmed + add Controls, 6 = defer, 7 = 4s (implemented as `ACHIEVEMENT_TOAST_SECONDS` = 4.0 in B2,
`f3aeb1f`), **8 = (a) 10–100 growing to `MAXIMUM_BET`** (it is what the docs already promise), **9 = (a) a new
session-scoped accumulator** (the user stated the session view must be distinct from `longhistory`).

> **2026-11-11:** #8 and #9 are now decided (see their rows); #9's definition refined to "one open play window". They remain listed as defaults only because each default happens to equal the chosen value.

> **2026-11-12 (doc hygiene):** rows 1–6 above carried **no** Resolved marker even though §5 recorded all seven as resolved on 2026-11-07 — the table is headed "need an answer before the relevant fix", so a reader would have reopened six settled decisions. Row 3's stated default ($1,000) also contradicted the shipped `STARTING_BANKROLL = 10000`. Markers added; the default corrected. **The table is now consistent with §5.**

## 11. Status tracker

Update this table as work lands; it is the first thing the next window should read.

**Re-audited against source on 2026-11-09 at HEAD `7a19af3`** (branch `3.1`), and re-checked again after the U-series
landed. The B-series is **closed except B9**, which stays **Partial** because its original intermittent crash is
genuinely unreproducible and carries no test. What is actually open now: **T1**'s history-growth half (the write cadence
is gated, `HandEvaluator.cpp` still appends a `RoundRecord` every settled round). **U12 is Resolved as of 2026-11-12** —
all three parts (per-graph view toggle, session view, axis bounds) landed after §10 #8/#9 were decided.
The vision-critical set **U1, U2, U3, U6, U11** is **Resolved and verified on screen**, and
the screenshot pass surfaced one more on-screen defect, **U13** (non-ASCII text → SFML), also Resolved.
Every row below was re-checked against the source rather than trusted from this table. (An earlier revision of this
header said "nothing has landed; all 15 defects plus U1–U10, T1–T2 and B16 are still open" — that was the 2026-11-06
snapshot and is contradicted by the table beneath it; it has been replaced.)

**Added 2026-11-12 (sixth round):** two rows below, both **Resolved** — **MS1** (per-mode shoe history:
Daily and tournament shoes are now recorded, in their own capped vectors, with career stats untouched) and
**B26** (the B24 nested-read guard at the `ShoeRecord` site was dead code). Nothing in §11 is Open; the
suite is **395/395** at `-j8`. MS1's UI half is **verified on screen** by `tools/visual_check/check_mode_history.py`
(ALL PASS) — see that row's last sentence for the measured numbers.

**Added 2026-11-13:** the **U3 / U11 on-screen evidence was re-derived and the old evidence was void.**
The screenshot harness that "verified U3 at 900×560" on 2026-11-09 navigated by **hard-coded row pixels**,
and the menu had grown: `460` was Achievements in the 8-row menu the harness was written against and is
**Tournament** now, so the shots named `12a_achievements_900x560` photographed the tournament screen. The
fix is a seam, not a test: `Blackjack2 --print-layout` prints the row tables the renderer and the
hit-tests read (`include/LayoutDump.hpp`), `tests/test_layout_dump.cpp` locks them (**#417–#424**), and
`tools/visual_check/check_u3_u11.py` measures U3 + U11 off that table — **38/38**, numbers in the U-row
below and in `tools/visual_check/README.md`. The U3 / U11 **fixes** stand (the code was already right);
what was broken was the instrument. Suite is **424/424** at `-j8`.

**Resolved since that audit:** `B3` (`c7978f1`) and `B15` (`9a89185`) on 2026-11-06; `B1` (`5107aa7`), `B5` (`4f85d37`),
`B8` (`11f6f50`), `B10` (`69cd9e8`), `B11`, `B16` (`5f81d48`), the B9 logger flush (`d6d6436`) and the B9 overlay bounds
guard (`facea14`), plus `U7` (`e157052`), `U4`, `U5`, `U9`, `U10`, all on 2026-11-07; and **`B17`, `B18`, `B19` on
2026-11-09**. B9 is **Partial** — only its intermittent-crash half stays unreproducible.

**Resolved on 2026-11-09 (U-series):** `U1`, `U2`, `U3`, `U6`, `U11` — five vision-critical defects, nine new tests
(#317–#325), verified with an Xvfb screenshot harness rather than by code reading. The same screenshot pass surfaced
`U13` (non-ASCII text reaching SFML), also Resolved, test #326.

**Suite at 327/327 serial.** The `-j8` figure is only trustworthy from B17 onward: the documented "315/315 green at
`-j8`" was **false** (3 of 10 soak runs had ≥1 failure), and the gate in `NEXT_STEPS.md` now requires a 10-run soak.
Post-B17/B18/B19 the soak measured **12 clean / 0 failing**, every run 316/316, with the developer's real profile md5
stable across the soak. **That profile check was not catching the writer** — see §13's 2026-11-09 B17 entry: a soak
compares runs to each other, so a writer that emits identical content every run looks stable from run 1. The gate is
now md5 **before** and **after** against a baseline captured outside the suite.

The gate has a **false-positive** direction as well, and it has already cost a session: the developer running the real
app (any playtest with the live `$HOME`) legitimately writes that file, and by md5/mtime alone that is **indistinguishable
from a suite leak**. Before opening a B17-class investigation, check whether the app was run by hand in the same window —
and note that a real playtest leaves the career history at full size, whereas the B17 writer truncated 9.3 MB to 1.34 MB,
so **content size and shape discriminate** where the hash alone does not.

> **The test IDs in the Evidence column drifted again and were re-derived on 2026-11-09** against `ctest -N`:
> **B13 is #280** (not #273 — #273 is now a Surrender test, exactly the trap §13 warns about), the **B9 overlay pair is
> #299/#300** (not #296/#297, which are the Logger-flush tests), **B11 is #298** (not #295), **U7 is #289–#291** (not
> #286–#288). Checked and correct as written: U4 #307–#308, U5 #309–#311, U9 #312–#315, U10 #281/#282. Historical §13
> entries keep their period IDs; use the current ones above.

| ID | Sev | Title | Status | Evidence as of 2026-11-06 |
|---|---|---|---|---|
| B1 | 🔴 | Tournament overwrites career profile | **Resolved 2026-11-07 (`5107aa7`)** | Loads the real career profile into seat 0 via `Player("William")`, sets persistable=false for the run so every saveProfile() no-ops, overrides only in-memory chips — a close-save (persistOnExit choke point or direct) leaves the file untouched. Regression test #228 redirects HOME to a temp dir, writes a distinctive career profile, enters Tournament, drives both exit paths, reloads and asserts bankroll 98765 / handsFinished 1 / wins 1 / betsPlaced 1 / longHistory size 1 all preserved. Suite 284/284 (0 failures; #256 flaky pre-existing, see §13) |
| B2 | 🔴 | Achievement toast never clears | **Resolved 2026-11-06 (`f3aeb1f`)** | Added `achievementToastTimer` to `HUDState.hpp`; armed in `AchievementFeeder.cpp:48` on each unlock, ticked in `RoundEngine.cpp` alongside the other HUD timers and cleared at 0 (renderer draws only while a name is set). Test #210 arms/advances past lifetime/re-arms (fails before fix). Suite 275/275 |
| B3 | 🔴 | Side bet always reports "WON" | **Resolved 2026-11-06 (`c7978f1`)** | Fixed in `include/SideBetLabels.hpp`: branch won/lost/push on net with the sign preserved; `GameRenderer.cpp:997` calls the pure fn. Guard test in `test_side_bets.cpp` asserts WON +20 / LOST -20 / PUSH 0 (fails before fix). Suite 266/266 |
| B4 | 🔴 | Reko seed ignores deck count | **Resolved 2026-11-06 (`3924b56`)** | Seeds from `gameRules_.numDecks` in `resetShoeAnalytics()` (`Game.cpp:277`); `Deck::create()` remembers shoe size and reshuffle rebuilds from it (`Deck.cpp:73`). Tests assert the roadmap seeds 1/2/4/6/8 → -1/-5/-12/-20/-27 through a headless Game, plus a one-deck reshuffle stays ~53 cards (both fail before fix). Two `test_deck.cpp` reshuffle-size assertions were corrected from the old NUM_DECKS behavior. Suite 274/274 |
| B13 | 🔴 | Mid-shoe quit deletes those hands from career stats | **Resolved 2026-11-06 (`387a3e0`)** | Persist in-progress shoe rounds (currentHistory) so quitting mid-shoe still books them into career stats; guarded read. Test **#280** passes (the row formerly said #273, which is now a Surrender test — see the §11 header ID note); hist_proof.cpp (§6.10) now exits 0 and confirms the shipped schema. §11 listed it Open after the commit and was corrected here |
| B5 | 🟠 | Main bet not escrowed; bankroll can go negative | **Resolved 2026-11-07 (`4f85d37`)** | Escrow at commit (Model C): `getAvailableBankroll()` returns bankroll minus committed main − pending side bet; `confirmBet()`/`placeSideBet()` clamp + hint against that balance, not the full bankroll. 3 regression tests in `test_settlement.cpp`: accessor invariant (#111); a same-limit side bet refused once the main is committed so it can't over-commit the roll (#112); and a losing round (dealer natural −MIN plus a lost PerfectPairs side) settling to after == STARTING − MIN − sideWager == 9930, never negative (#113). Win/lose arithmetic unchanged; full suite 281/281 (0 failures) |
| B6 | 🟠 | Rules panel key repeat | **Resolved 2026-11-06 (`584aa4b`)** | Added false->true edge detection in \`Game::update()\` rules case via \`rulesRightPrev_\`/\`rulesLeftPrev_\`; applyGameRuleEdit fires only on a press (one step per tap). Up/Down highlight repeat left as-is (desirable, called out in commit). Headless test #277 (\`test_rules_panel_editing.cpp\`) holds Right 25 frames and asserts result == one tap; fails before / passes after. Suite 277/277 (+1 over B7) |
| B7 | 🟠 | Escape-quit skips the save | **Resolved 2026-11-06 (`11b187b`)** | Centralised persist-on-exit into `Game::persistOnExit()` (shoe record + current table settings + unlocked achievements, then save) routed through `InputHandler::returnToMainMenu()`, so every Escape->menu route persists like the window-close path did; guarded against an empty seat vector. Headless test #276 (`test_input_return_to_main_menu.cpp`) fails before / passes after; full suite 276/276 (+1) |
| B8 | 🟠 | `Deck::draw()` no empty guard | **Resolved 2026-11-07 (`11f6f50`)** | Two unguarded `back()`/`pop_back()` pairs in `Deck::draw()` — the first when the shoe is already empty, the second after only the cut card was drawn (a single-card shoe whose one card is the cut card), both UB on an empty std::vector. Guarded: entry returns `Card{}` for a truly empty shoe; before the second `back()` it now checks `cards.empty()` and returns the cut card when nothing remains. Purely defensive — every production caller already guards `deck.empty()`, so real gameplay is byte-for-byte unchanged and all 5 callers keep the `Card` return type. Headless-testable via `Deck::setCards({})`: `tests/test_deck_empty_draw.cpp` (#13/#14) drove both sites, SEGFAULT / returned garbage (value 33 != CUT_CARD_VALUE) before the fix, PASS after. Suite 291/291 |
| B9 | 🟠 | Flaky crash + unflushable logger | **Resolved 2026-11-12** — all three clauses closed | `Logger::log()` now uses `std::endl` so every record is flushed to std::cout synchronously (commit `d6d6436`), proven by #284/#293/#294 in `tests/test_logger.cpp`. The bounds-guard clause — so the per-player draw index in `drawSummaryOverlay()` cannot exceed the summary loop bound (`GameRenderer.cpp:1022`) nor read out of range at `:1025` — is fixed via helpers that clamp rows to `min(summaryCount, playerCount)` and return 0.f for an empty/single-hand fan width; tests **#299/#300** in `tests/test_summary_overlay_bounds.cpp` fail before the clamp and pass after (red-green). **The third clause, the intermittent crash, is closed as a developer-testing artifact rather than a product defect.** The developer has confirmed it came from their own manual playtesting — which is precisely why no clean record of it exists (one playtest hit, three failed replays, one clean 60-cycle soak): the triggering sequence was interactive and was never captured. The repro scaffold `tests/test_analytics.cpp:575` drives the reported play → quit-to-menu → dashboard flow and passes. Stated plainly so it is not mistaken for a silent paper-over: **no product-code change was made for the crash**, none was justified once the cause is attributed, and if it ever reappears from ordinary play it should be reopened as a fresh ID with a clean capture. |
| B14 | 🟠 | Non-atomic save; corrupt file → silent wipe | **Resolved 2026-11-06 (`9d1d125`)** | Atomic write + corrupt-save rescue under a `.corrupt.<ts>` suffix, and partial-JSON field retention in `PlayerProfile.cpp`. Tests #232/#233 pass. §11 listed it Open after the commit and was corrected here |
| B15 | 🟠 | Two live copies of `Serialization.hpp` | **Resolved 2026-11-06 (`9a89185`)** | Deleted `src/Serialization.hpp`; exactly one copy remains (include/), enforced by a guard test that fails with two / passes with one. No CMake edit needed; `PlayerProfile.cpp` now resolves to the include copy, unblocking every schema edit (B12/B13/B14) |
| B10 | 🟡 | `maxSplitHands` dead config | **Resolved 2026-11-07 (`69cd9e8`)** | Serialised (`to_json`/`from_json`, clamps to {2,3,4,-1}; -1==unlimited) and exposed via a gameRuleRow cycling only {2,3,4,Unlimited}; the -1 sentinel is guarded at both enforcement sites. Regression tests #278–#282 (test_max_split_hand_rules.cpp): schema round-trip + clamp fail before fix; restricted-value cycling and unlimited-vs-finite-cap enforcement verified. Suite 289/289 |
| B11 | 🟡 | startup control banner mislabels the betting-phase keys | **Resolved 2026-11-07** | Extracted the startup "PLAYER CONTROLS" banner from the inline `Logger::info` in `Game::Game()` into a pure helper `Game::startupControlsBanner() const`; corrected its labels to match the real `InputHandler.cpp:635-645` PlaceBets bindings (Left = auto Kelly via `calculateOptimalBet()`/`setBet()`, Right = confirm). Regression test #295 (`tests/test_banner_b11.cpp`) reads it from a headless `Game(true)` and asserts Left-present / Right-absent on the auto-kelly row — fails before, passes after. Suite 294 → 295/295. §10 #5 (banner-survival: keep trimmed vs permanent in-game Controls screen) stays open; this was the minimal fix |
| B12 | 🟡 | `resplitTentsAllowed` typo in save schema | **Resolved 2026-11-06** | Renamed field+enum to `resplitTensAllowed`/`ResplitTens`; `to_json` writes the corrected key, `from_json` reads it then falls back to the legacy typo'd key (new wins). On-disk writer verified via `test_profile_settings.cpp:232` using real `PlayerProfile::save()` — shipped binary now writes `resplitTensAllowed`. Suite 272/272 |
| B16 | 🟡 | `reconstructDeckAtRound()` dead and wrong | **Resolved 2026-11-07 (`5f81d48`)** | Removed — static analysis confirmed zero callers (sole occurrence was its own definition at `GameRecord.hpp:307`), so deletion is behaviour-preserving; it also recomputed deck state with the wrong card-drop order, which no code relied on. Full suite unchanged at 289/289 |
| B17 | 🟠 | Test suite is not hermetic: shared `/tmp` HOME dirs made `ctest -j8` flaky, and the suite wrote the **developer's real** career profile | **Resolved 2026-11-09** | The documented "315/315 green at `-j8`" baseline was **false**: measured 3 of 4 runs (and 3 of 10 in a soak) had ≥1 failure. Root cause: `Player::getSavePath()` (`src/Player.cpp:14`) resolves `$HOME/.local/share/blackjack/saves/player_profile.json` from the environment, and five test files each redirected `HOME` to a **fixed** path (`/tmp/bj_b1_test`, `/tmp/bj_u8_test`, `/tmp/bj_b7_test`, `/tmp/bj_t1_autosave_home`, `/tmp/bj_name_entry_0`). ctest + Catch2 run each `TEST_CASE` in its **own process**, so those dirs are shared by every concurrently-scheduled test. `test_name_entry.cpp`'s "per-invocation unique" dir came from a `static int counter` — per-process, therefore **always 0**: #291 writes a profile named "Ada" into `/tmp/bj_name_entry_0`, #290 then loads it, sees a non-empty name and fails `REQUIRE(needsNameEntry() == true)`. Reproduced deterministically by running #290 and #291 side by side (1/25). Separately, a per-`TEST_CASE` audit found **9** cases calling `startNewGame()`/`startTournamentSession()`/`startStatsSession()`/`rememberTableSettings()` with no redirect at all — those rewrite the real `~/.local/share/blackjack/saves/player_profile.json` (its mtime moved across a suite run). Fix: one shared RAII `test_support::IsolatedHome` (`tests/test_support.hpp`) whose dir embeds the **PID** (unique across the processes ctest spawns) plus a per-process counter; migrated all 5 hand-rolled redirects and guarded all 9 unguarded cases. Gate = **10 consecutive `ctest -j8` runs**: red 7 clean / 3 failing before, **10 clean / 0 failing** after, with the real profile's md5 verified stable across the soak. No product code changed. **B17 was INCOMPLETE and is now closed (2026-11-09).** The five-file redirect did not make the suite hermetic; the soak's profile-md5 check passed because the writer happens to produce a file that was not compared against a changing baseline in that run. A **serial bisect over every test index** (md5 the real profile before and after each `ctest -I i,i`) found **Test #99, "Resplitting tens is refused when RESPLIT_TENS_ALLOWED is false"** in `tests/test_settlement.cpp` writing the developer's real career profile — the live **9.3 MB** file came out **1.34 MB**, i.e. the career history was replaced by a test's game state. Eight files construct `Game(true)` and drive real rounds with **zero** guards: test_settlement (21 cases), test_side_bets (18), test_game_rules (12), test_achievements (7), test_advisor_feedback (4), test_counting_box_label (3), test_max_split_hand_rules (2), test_side_bet_paytable (1) — 68 cases. Patching 68 call sites is the hand-rolled-redirect sprawl B17 itself decided to stop centralising, and any new round-driving test in those files re-opens the hole silently. Fix: **process-scope isolation** — `test_support::ProcessHomeIsolation` instantiated in `tests/test_process_isolation.cpp`, the one TU always compiled into `Blackjack2Tests`; `catch_discover_tests` launches every TEST_CASE as its own process of that binary, so a static-init redirect covers every test, including files that never include `test_support.hpp`. Locked by a new test (`[B17][hermeticity]`, **#327**) asserting `$HOME` is a `bj_proc_home_<pid>` dir, that the real profile path is not reachable from inside a test process, and that the per-case `IsolatedHome` still nests inside it. Re-bisect: **zero writers across all 327 tests**; full `-j8` suite leaves the profile md5 unchanged. |
| B18 | 🟡 | Three tests asserted against an **unseeded** OS RNG, so they flaked instead of pinning anything | **Resolved 2026-11-09** | `Deck::shuffle()` reseeds from `std::random_device` (`src/Deck.cpp:41`), so (a) #259 swept one *random* shoe per run and (b) #306 asserted `writes == rounds / AUTO_SAVE_EVERY_HANDS` against **driver rounds** while the cadence counts **settled hands** — an unseeded shoe settles a varying number per round (a natural settles at once, a split settles two); `handsEvaluated` measured 10, 11 and 12 across 12 runs, so the fixed `floor(12/5)==2` was only sometimes true. Added a deterministic seed seam — `Deck::shuffleWithSeed(seed)` (shares one private `shuffleWith()` body with `shuffle()`, so the production OS-seed path is byte-identical) and `StrategyTrainer::startSessionWithSeedForTest()` (delegates to a shared `startSessionWith()`). #259 now sweeps **5 fixed seeds to shoe exhaustion** (the old 100-question cap never reached the exhaustion path that B19 fixed); #306 asserts against the settled-hand count it actually gates on. Retargeting #306's assertion alone was **not enough** — 20 runs still failed 1, because the autosave counter resets on a write and a split round settles two hands, discarding the overflow so writes land *below* `floor(hands/5)`; the case now seeds a uniform alternating 10/7 shoe (hard 17 every round: no pair → no split, no natural) so exactly one hand settles per round and `handsEvaluated == rounds` is a checked precondition. #169 "edge inside the expected band" was a **third** flake of this class, only exposed once B17/B18 removed the noise hiding it; it now sweeps the same 5 seeds. Targeted soak: **0/25–0/30 fails** each, previously load-dependent failures. |
| B19 | 🟠 | `StrategyTrainer::nextQuestion()` **presents a natural blackjack** when the shoe runs out mid-retry | **Resolved 2026-11-09** | Real product defect that #259 was only ever *flaking* on. The blackjack-rejection loop is `do { draw 2 player + 1 dealer } while (questionHand.isBlackjack() && attempts < 500 && deck.size() >= 3);` followed unconditionally by `computeBookAction()`. The entry guard only requires `deck.size() >= 3`, so the **first pass can draw the shoe dry**; when that hand is a blackjack the `deck.size() >= 3` term is false, the loop exits, and the natural 21 is presented — a hand with no decision to train — with `active` left true on a spent shoe. Reaching it needs the shoe to empty at exactly that moment, which is why it flaked under load rather than failing. Fix: after the loop, if the hand is still a blackjack, clear it and end the session exactly as the exhaustion branch at the top of the function does. Test-first: `setDeckForTest()` seam injects an exact 3-card shoe (dealer up-card, ten, ace — `Deck::draw()` pops from the back, so the player gets ace+ten and the shoe is spent) → **fails before, passes after** (red verified: both `!isBlackjack()` and `!sessionActiveForTest()` failed pre-fix). New test #316; suite 315 → **316/316**. |
| B20 | 🟡 | Test **#175** ("U12: the session accumulator spans shoes while per-shoe analytics reset") **flaked under `ctest -j8`**: `startNewShoeForTest()` → `startNewShoe()` rebuilds the shoe with a **real, unseeded** shuffle, so shoe 2's cards differed per test process | **Resolved 2026-11-12** | Surfaced while verifying U12 part 1: #175 failed 1 of the first 10 `-j8` runs. It passed in isolation, and a clean `HEAD` worktree (330 tests, no U12 part-1 code) reproduced the **same rate**, so it was **pre-existing, not a U12 regression** — that baseline check is why it is recorded as its own ID rather than folded into U12. Root cause is the **B18 class**: the test seeds a 300-card all-value-8 neutral deck for shoe 1, then crosses a shoe boundary that throws that deck away and shuffles from the OS RNG, so the rounds driven after it (and therefore the asserted series lengths) depended on the shuffle. **Measured, not asserted:** 120 single-test runs (each its own process, so a fresh OS RNG) = **12/120 failing before, 0/120 after**. Fix: re-seed the deterministic all-8 deck after `startNewShoeForTest()` — all-8s means no naturals, so no insurance prompt or auto-settle can change the settled-round count. **The B18 remedy does NOT transfer verbatim, and that was measured, not assumed:** `startNewShoeWithSeedForTest(42)` makes the deal order reproducible and the case then fails **deterministically** — that seeded real shuffle deals a natural which changes the settled-round count, and the exact-count assertions read it as a broken accumulator. A test asserting **exact round counts** needs a **controlled** deck, not merely a repeatable one; `shuffleWithSeed` is the right B18 remedy only where the assertions are bands/spans sampled from a distribution. Test-only; no product code, no schema change. |
| B21 | 🟢 | `ShoeRecord::shuffleSeed` was **declared, serialized in both directions, and documented** as "MT19937 seed used when shoe was created" — but **nothing in the codebase ever assigned it**. Every shoe on the real profile carried `shuffleSeed: 0` (verified: 100/100). | **Resolved 2026-11-12** | Found while scoping T1. The obvious storage win was "stop storing the 313-card deck, reconstruct it from the seed", and that plan was **unsound**: the seed was always 0, so reconstruction would have silently fabricated a deck that was never played, for every shoe. T1 shipped the deck's *count* as the interim; this row is the real fix, implemented in **both directions** as specified. **(1) Gameplay — the seed is set when the deck is shuffled.** `Deck` already recorded `lastShuffleSeed` on every reorder path (`shuffleWith()` from `std::random_device`, and `reshuffleWithRemaining()`), it simply had **no accessor**; added `Deck::shuffleSeed()` and `Deck::shoeDecks()`, and all four shoe-creation sites (2 in `SessionLifecycle.cpp`, 2 in `Game.cpp`) now write the real seed and the deck count into the record. Production keeps the OS seed, so real shoe order stays unpredictable — the seed is recorded, not chosen. **(2) Replay — the seed is read from the game record.** `Replay::buildSteps()` rebuilds the shoe with `create(shoeDecks)` + `shuffleWithSeed(shuffleSeed)` and takes `totalCards` from it, which is what drives `cardsRemaining`/`trueCount`; 313 for a 6-deck shoe, the cut card included. The 313-card `initialDeck` array, its field and its compatibility branch are **deleted** — a shoe is now two integers. Also fixed: `lastShuffleSeed` was an **uninitialized member**, so a `Deck` filled by `create()`/`setCards()` without a shuffle would have serialized indeterminate garbage as a plausible-looking seed; now `= 0`. Locked by **#13–#16** (`tests/test_deck.cpp` — the seed a shuffle used reproduces that shoe card for card, cut card included; a never-shuffled Deck reports 0) and **#258/#259** (`tests/test_profile_settings.cpp` — a record's seed rebuilds the shoe through JSON). |
| B22 | 🟢 | `ShoeRecord::isContinuation` was **declared and set, never read, and not serialized at all** — a saved continuation shoe came back marked as an ordinary one. | **Resolved 2026-11-12** | The second zombie field found in two days, and the same class as B21: a field whose name asserts a state the persistence layer does not carry. `isContinuation` is set at exactly one site (`Game.cpp:1547`, the mid-shoe reshuffle) and `grep` found **zero readers**; `to_json`/`from_json` omitted the key entirely, so the flag existed only in memory for the life of the process. It matters more than it looks: it is the **only** marker of the seed-reconstruction boundary. `reshuffleWithRemaining()` shuffles the full deck **minus every card already dealt**, so a continuation shoe is smaller than `shoeDecks*52+1` and its order is a shuffle of a reduced set that the stored seed cannot describe — `create(shoeDecks) + shuffleWithSeed(seed)` rebuilds a shoe that was never dealt. Found while writing the test for the B21 continuation case, which is also the fix for the regression B21 introduced: `shoeCardCount` is now stored (the pre-B21 array captured `deck.getCards()` and got the reduced size for free; the seed schema lost it, inflating Replay's `cardsRemaining`/`trueCount` for every continuation shoe). Both fields are now serialized. Locked by **#17** `[Continuation]` (`tests/test_deck.cpp`), which asserts the reduced size, the save round-trip, and — deliberately — that the seed reconstruction does **not** match the dealt shoe, so nobody can later assume it does. Forward requirement recorded in `IDEAS.md` rule 2: #1 forks, #4 codes and #9 ghosts must all refuse to reconstruct past a reshuffle, and the full fix (`reshuffleWithRemainingWithSeed`) should be built with the first feature that needs exact order past one. |
| B23 | 🟠 | The player's **displayed** name was hard-coded. Four sites constructed `Player("William")`, and `Player`'s loading constructor never synced the seat's display `name` with the loaded profile — so after a player typed their name, every later launch showed the hard-coded one. | **Resolved 2026-11-12** | Found while removing the hard-coded names, and it is a *gap in U7*, not a missing feature: the name-entry screen (`AppMode::NameEntry`), `needsNameEntry()` and `commitPlayerName()` all worked, and the **persisted** `profile.name` round-tripped correctly. The seat's `name` member came from the constructor argument and was never updated from the profile, and `GameRenderer.cpp:564` draws `Player::getName()` as the seat label (`:1028` feeds it to the summary) — so the screen showed the hard-coded name while the file held the real one. Fix: production passes `Constants::DEFAULT_PLAYER_NAME` ("Player") as a placeholder, and the loading constructor adopts `profile.getName()` when non-empty, making the profile the source of truth for identity. First-startup prompting is unaffected — `needsNameEntry()` gates on an empty *persisted* name, which the placeholder deliberately does not set. NPC names in `GameConfig::NPC_CONFIGS` are intentional characters and were left alone. Locked by **#312–#314** (`tests/test_name_entry.cpp`); **#312** confirmed red before the fix (`"Player" == "Ada"`). **Worth recording:** the existing U7 tests (#290/#291) covered the persisted name thoroughly and never once asserted the *displayed* one. The defect lived in the untested half of a round-trip that looked covered. |
| B24 | 🟠 | A **single wrong-typed field** in a save file **destroyed the entire profile**. `j.value(key, default)` applies its default only when the key is **absent**; a key present with the wrong type throws `type_error.302`, and `PlayerProfile::load`'s recovery for a throw is *"relocate the file to `*.corrupt.<epoch>.json`, start fresh"* | **Resolved 2026-11-12** | Found by the Daily schema test, which wrote a non-string `dailyLastPlayed` and watched the loader discard a profile that was 99% readable — bankroll, 100 shoes of history and every achievement, gone, over one field. **Pre-existing, not Daily-specific:** `"name": 12345` in a save file had the same effect, and so did a non-object `stats`, a non-array `longHistory`, a string `preferredMuted`, a non-object `gameRules`. The defaults were always described as the partial-write guard (B14) and they are that — but they never covered the *wrong type* case, which is the one a hand-edited or half-written file actually produces. Fix: `jsonOrString/Int/LongLong/UnsignedLongLong/Bool/Array` in `include/Serialization.hpp` treat a wrong-typed field exactly like a missing one, and `stats`/`rollup`/`gameRules` are guarded by `is_object()`. `jsonOrUnsignedLongLong` deliberately uses `is_number_unsigned`, not `is_number_integer`: narrowing a negative into an unsigned seed silently yields a huge one. **Stated limitation, not hidden:** the guards cover the **top-level** fields. A nested object whose own members are wrong-typed (`stats` present and an object, `stats.wins` a string) still throws and still relocates the file; making nested reads tolerant is a separate change. Locked by the `[Schema][Persistence]` cases in `tests/test_daily_challenge.cpp`, which assert every field falls back **and** that no `.corrupt.` file is produced; confirmed red before the fix (the relocation file appeared). **The general lesson: a "safe" default is only as safe as the failure it anticipates. `j.value(k, d)` anticipates a missing key; it does not anticipate a present one of the wrong shape, and the blast radius of the throw is the whole file, not the field.** |
| B25 | 🟠 | **Session-kind flags outlive their session.** `tournamentActive_` is set true by `startTournamentSession()` and was cleared by **nothing** — so tournament → quit to menu → **Play Game** ran the "ordinary" game under tournament rules | **Resolved 2026-11-12** | Found while adding the Daily's own session flag, which had the identical shape (`dailyActive_` set by `startDailySession()`, cleared by nothing): the next ordinary game would have shown the Daily banner and called `finishDailyShoe()` at its shoe boundary, **booking a Daily result for ordinary play**. The tournament half is pre-existing and its effects are live, not cosmetic — `Game.cpp:1432` swaps in `tournament->aiAdvice()`, the escalating per-stage minimum bet applies, and the shoe boundary routes to `finishTournamentShoe()` instead of ordinary play. `grep 'tournamentActive_ = '` returning exactly two hits (one `true`, one in the new Daily path) is the whole diagnosis. Fix is the **rule, not two patches**: `SessionLifecycle::beginExclusiveSession()` clears every session-kind flag and is called at the top of each entry point that builds a table, before it sets the one it owns. Locked by the `[B25]` cases in `tests/test_daily_challenge.cpp` — Daily→new game, tournament→new game, Daily↔tournament, and "an ordinary shoe books no Daily result"; all three confirmed red before the fix. **The general lesson: a mode flag set on entry must be cleared on every *other* entry. "Set when I start" without "clear when someone else starts" is a leak with a delay, and the delay is long enough that nobody connects the two screens.** |



| U4, U5, U7, U8, U9, U10 | 🟡 | UI/UX set (see NEXT_STEPS Phase 4) | **Resolved this phase** | U4 (#307–#308), U5 (#309–#311), U7 (#287 + #289–#291), U8 (#70), U9 (#312–#315), U10 (#282/#283). |
| U1, U2, U3, U6, U11 | 🟡 | Vision-critical UI set (menu hover/selection, pause panel, reflow, card fan + totals, resize drift) | **Resolved 2026-11-09** | All five fixed and **verified on screen** with an Xvfb + python-xlib screenshot harness (the only way to lock rendering; §6 method). **U1** root cause: `InputHandler::processMenuEvents` called `applyMenuRowSelection()` on `MouseMoved`, so the mouse *moved* the keyboard selection, and `drawMenuItem` painted hovered and selected rows in the same gold — no way to see which row Enter fires. Hover is now purely visual (background pill + leading `>` marker), gold is reserved for the keyboard selection, click activates. Screenshot proof: gold "Review History" (selected) and pill+marker "Achievements" (hovered) visible simultaneously. **U2**: `drawPauseMenu` painted a full-window alpha-128 overlay with no panel, so "Quit to Menu" collided with the seat-name label over the live table; added a centred panel (fill + outline) sized from the row bounds with padding, proven at 1600×900 and 900×560. **U3**: `drawAchievementList` (`y=96`, `rowH=60`) and `drawGameRules` used hard-coded offsets while the footer sat at `h-28`, so the list ran under the footer at 900×560; both now derive their geometry from the world size. **U6**: 3+ card hands advanced by a 16px step (a sliver of each card) and `drawTotal` drew bare 16pt white over the felt; introduced `cardFanCenterShift` (fan is centred on the seat, proven with a 7-card hand centred on the chip/label) and a dark pill behind every hand total (dealer **7** and player **28** legible over the felt text). **U11**: the three menu hit-tests used three coordinate bases — the pause one used desktop-space `sf::Mouse::getPosition()` — so rows drifted from their hover targets after a resize; all drawing and hit-testing now go through one accessor, `GameRenderer::worldSizeOf(game)`. Tests **#317–#325** (`tests/test_presentation_layout.cpp`, registered in `CMakeLists.txt`): suite 316 → **325/325**. Screenshots in `/tmp/bj_shots/` (harness `/tmp/bj_visual.py`, `/tmp/bj_u6.py`, `/tmp/bj_menu.py`). **Re-verified on screen 2026-11-13 — the 2026-11-09 evidence for U3 and U11 was VOID**: that harness navigated by hard-coded row pixels, and `460` (Achievements when the script was written) is **Tournament** in the 10-row menu, so `12a_achievements_900x560` photographed the tournament screen. `tools/visual_check/check_u3_u11.py` now measures both off the binary's own row table (`--print-layout`, `include/LayoutDump.hpp`, locked headlessly by **#417–#424**): **38/38**. U11 — hovering a row changes pixels in that row's slot and **0 px** in every neighbour's at 1600×900 / 1280×800 / 900×560; the pill's measured centre sits on the clicked row centre (offset −0.6…−1.1 world px) and is 37–38 px tall on a 40 px pitch, so it fits its slot; the old window-pixel basis (460) lands on world y 525 at 1280×800 and lights **GameRules** (AE 6247), and on world y 770 at 900×560 where it lights **nothing**. U3 — Achievements: 12 rows, last at world y 756, footer at 872, measured ink gap **78–85 px** with the footer's ink within **4–7 px** of the layout's world y; Custom Game Rules: 7 rows, last at 474, footer at 774, gap **279 px**, delta **+3** — at both window sizes, and the `12a` shot now carries the Achievements title (389 gold px, identical to the verified shot). |
| U12 | 🟡 | Side-panel graphs: no per-graph control, no session view, and the Bets Placed X-axis spanned the full `[0, MAXIMUM_BET=1000]` instead of the intended 10–100 scaling range | **Resolved 2026-11-12** (all three parts) | Unblocked once §10 #8/#9 were decided. **(3) Axis:** `HUD::computeAxisMax` grows the axis from the `[MINIMUM_BET, 100]` base to the largest wager placed in the active view window, hard-capped at `MAXIMUM_BET` (#301–#304). **(2) Session view:** a NEW `SessionAnalytics` accumulator (`GameRecord.hpp:127`) spanning every shoe in one open play window, reset only on open/close — deliberately NOT derived from career `longHistory` (§10 #9a); `G` cycles the window's view (#175, #176). **(1) Per-graph control:** each pane is its own per-shoe ↔ per-session switch — a left click inside a pane moves ONLY that pane (`HUD::cycleGraphScope`, hit-tested via `chartPaneBounds()`), `G` applies one view to all three (`setAllGraphScope`). This is a **view** toggle, not the **visibility** toggle the original write-up proposed — see the §5 decision of 2026-11-12. Session backing data is computed in `update()` only while at least one pane is showing it, so the default per-shoe frame cost is unchanged. Headless: **#241–#244** — #243/#244 assert the *dataset selection* through the same `active*()` accessors `drawCharts()` draws from, and were verified red by mutating the selection. On screen: `tools/visual_check/check_u12_click.py` proves by ImageMagick `compare` AE that one click changes exactly one pane's title strip and that `G` changes the other two. |
| U13 | 🟡 | Non-ASCII text passed to SFML as `std::string` renders as mojibake/tofu on screen | **Resolved 2026-11-09** | Found by **screenshot**, not by reading code — the same blind spot that hid U1 for two audits. `sf::String(const std::string&, const std::locale& = {})` is an **ANSI** string converted through the locale (`SFML/include/SFML/System/String.hpp:173`), so a UTF-8 source literal decodes to several code points and the 0x80-range byte among them has no glyph. Two live sites: `Game::bettingControlsHint()` rendered as `□□□ Increase Bet  □□□ Decrease Bet` in the play band (U+2191/U+2193/U+2190/U+2192 are **genuinely absent** from the Noto cmap — fontTools — so ASCII is the only correct fix), and the name-entry hint's U+2022 bullets rendered as `â<control>¢`. Both replaced with ASCII; the name-entry string was extracted to the pure helper `PresentationLayout::nameEntryHintText()` so it is headless-testable. Test **#326** (`isSfmlSafeAscii`) — red on the pre-fix byte sequences, green after (verified with a standalone TU, not just asserted). **This row also corrects a false claim**: the earlier note said the shipped font lacks U+203A `›`; it does not (`guilsinglright`, 1 contour) — the marker's tofu was the ANSI decoding. Recorded, not fixed: `Card::getSuitSymbol()` returns `u8"♠"[0]`, a single truncated byte that can never be a suit glyph — dead code, no callers. Also fixed in passing: `include/PresentationLayout.hpp` was not self-contained (no `<string>`); it compiled only because a prior include supplied `std::string`, and a standalone-compile check now passes. |
| U14 | 🟡 | The statistics dashboard laid out against `window.getSize()` (window pixels) while drawing into the fixed 1600×900 `gameView`, so at any other window size the whole panel drew at the wrong scale and offset — at 900×560 it filled the top-left 56% of the window and the rest showed backdrop | **Resolved 2026-11-12** | Found by the **screenshot harness** while verifying the new Progress tab (`tools/visual_check/check_progress_tab.py`), not by reading code — the same blind spot that hid U1 and U13. `GameRenderer.cpp`'s U11 rule ("draw in WORLD units … every layout call site must use [the view], never `window.getSize()`") was applied to the menu/achievements/rules/pause screens and never to `StatsDashboard`. Fixed with a `worldDrawSize(window)` helper (`window.getView().getSize()`, guarded the way `worldSizeOf` guards a not-yet-created view) used by `draw()`, `centeredTitle()` and `drawProgressTab()`; `chart::frame` now takes world units instead of `sf::Vector2u` pixels. Locked on screen by the harness's footer-hint probe (the hint is drawn at world `h − 24`, which is 191px apart in pixels under the two bases): 21/21 checks green after the fix, and **4 of them red when the pixel basis is restored** — the check is non-vacuous. **Not fixed, recorded:** `Replay.cpp` / `ReplayView.cpp` carry the same pixel-basis defect (6 sites) and have no harness coverage of layout at a resized window. |
| U15 | 🟡 | Two `tools/visual_check/` scripts still navigate by **hard-coded row pixels**, and one of them comments the wrong row: `check_menu.py` hovers `motion(w, 800, 460)` at 1600×900 — the **Tournament** row, not the "Achievements (row 6)" its comment claims — and at 900×560 hovers `motion(w, 450, 286)`, which is window pixel 286 = **world y ≈ 460.6, below the last menu row** (Statistics is 360.89), so it highlights nothing; the script asserts nothing at all (two screenshots, `return 0`), so it is a photograph, not a check | **Deactivated 2026-11-13 — five hard-coded-pixel scripts retired to `tools/visual_check/retired/`; the fix is deferred to the post-slate suite revamp** | Found while scoping the **#8 Practice Tool** rename, by reading the scripts against the binary's own `--print-layout`: the dump prints `main 6 Tournament 460.00` and `main 7 Achievements 500.00` at 1600×900 (where window pixels and world units coincide), and `main 9 Statistics 360.89` as the last row at 900×560, where the letterbox maps window pixel 286 to world 460.6 (`harness.world_to_screen`: scale = min(900/1600, 560/900) = 0.5625, offset 26.875). This is the **same class** that voided the U3/U11 on-screen evidence (§13, 2026-11-13) — a pixel literal silently measures a neighbouring row once the menu grows, and a capture-only script can never go red, so nothing notices. `harness.py`'s own comment records the identical trap for `460` at 900×560 ("world y 770 — below every row, so it highlights nothing"). `check_mode_history.py` also hard-codes `ROW_TOURNAMENT_Y = 460` (right today, stale the moment a row is inserted). **Fix:** resolve every row by name through `harness.layout()` / `row_y()`, and give `check_menu.py` real PASS/FAIL assertions (hover paints the pill + marker; the keyboard-selected row stays gold) at 1600×900 and 900×560, proven non-vacuous by breaking the hover rule and watching it go red. Do it **before** the first feature round that draws a screen — #6's remainder, #8 and #7 all draw. **DEACTIVATED 2026-11-13 by the user's decision** (the literals produce false-positive failures that get chased down after every new feature, and the rewrite belongs with a suite revamp, not piecemeal): **five** scripts that navigate by hard-coded row pixels — `check_menu.py`, `check_u6.py` (`800,220` / `800,360`), `check_u12_click.py` (`800,220`), `check_mode_history.py` (`ROW_DAILY_Y 260`, `ROW_REVIEW_HISTORY_Y 380`, `ROW_TOURNAMENT_Y 460`), `check_progress_tab.py` (`STATS_ROW_DESIGN_Y 580.0`) — are parked in `tools/visual_check/retired/`, each with a banner naming its literals, plus a README carrying the rewrite's acceptance criteria (resolve rows by name from `--print-layout`; assert, don't just capture; prove non-vacuity; keep the no-key stability control; measure in world units at ≥2 sizes; one script per display instance). `harness.py` and `check_u3_u11.py` stay live — both resolve rows by name, and `check_u3_u11.py`'s `460` is a commented **drift control**, not navigation. **The defect is disarmed, not fixed:** the on-screen evidence for **U1, U2, U6, U12 part 1, MS1 and the Progress tab (IDEAS #6)** is now **retired, not green**; the headless suite still locks the pure layers behind each. A grep confirms **no C++ test hard-codes a row pixel** (`== 460`/`580`/`260`/`380`/`220`/`360`: zero hits), so the class lives only in the retired scripts. |
| B27 | 🟠 | **A release was blocked by code the release never runs.** `release.yml` built EVERY target on Windows/MSVC, and `tests/test_support.hpp` — included by ~25 test TUs — included `<unistd.h>` and called `::getpid` / `::setenv` / `::unsetenv` unguarded. `Blackjack2Tests` died with `C1083: Cannot open include file: 'unistd.h'`, the Windows job (which zips an `.exe` and runs **no tests**) failed, and the release never published — while `Blackjack2.exe` itself built fine. | **Resolved 2026-11-12** | Two independent fixes, because there were two defects. **(1) The workflow:** both release jobs now build `--target Blackjack2` only; a release must not depend on the test binary. **(2) The header:** the suite's entire POSIX surface is three calls, so it is now behind `test_support::process_id()` / `env_set()` / `env_unset()` (+ `env_get()` for MSVC's C4996 on `std::getenv`), with `<process.h>`/`<stdlib.h>` under `_WIN32` and `<unistd.h>` under `#else`. **Verified by compiling the real shim block for Windows with `x86_64-w64-mingw32-g++ -std=c++20`** (mingw's CRT provides the same MSVC CRT names; MSVC itself is not installed here, so that is evidence, not proof) and by running the POSIX branch. **What is NOT fixed, and no shim can fix:** `Player::getSavePath()` resolves `$HOME` and falls back to a **relative** path when it is unset — which is what happens on Windows — so the HOME isolation compiles there but redirects a variable the product never reads. The suite is hermetic on POSIX only; on Windows the profile-writing tests would write into the build directory. That is a **stated limitation, not a passing state**, and it is why `ctest` stays on the Linux job. Also fixed in passing: the MSVC narrowing warnings in the named sites (`StrategyTrainer.hpp:43`, `DailyChallenge.cpp:32`'s unary minus on unsigned, `HandEvaluator.cpp:26/27/150`, `Game.cpp:731`, `Player.cpp:295/296`, `InputHandler.cpp:341`, `Replay.cpp:897/923`, `ReplayView.cpp:123`, `GameRenderer.cpp:515/809`) — all explicit casts, no behavior change. **Not fixed, recorded:** `GameRenderer.cpp`'s float→`unsigned int` font-size sites (527, 553, 573, 588, 671, 776, 830, 962, 969, 979, 1116, 1147) and the `[=]`-capture deprecations; casting font sizes is a visual change with no Windows visual harness, so it is not a warning fix. Suite unchanged at **416/416**. |
| T1 | 🟢 | Save amplification (profile rewritten every settled round) | **Resolved 2026-11-12** — write cadence gated, storage compacted, shoe stored as a seed | **(1)** The *file write* is gated: `AUTO_SAVE_EVERY_HANDS = 5` (`Constants.hpp:184`), enforced in `evaluateHands()`, proven by the autosave tests; one of those assertions was corrected in B18 to count settled hands rather than driver rounds. **(2)** `src/PlayerProfile.cpp:190` wrote `dump(2)` — pretty-printing was **64.6% of the real profile** (6,199,262 of 9,591,391 bytes; 427,145 lines) for a file no human reads. Now `dump()`. **(3)** Every shoe stored a full copy of its 313-card deck, **792,200 bytes** on the real profile, and its only consumer (`src/Replay.cpp`) needed the shoe's SIZE. A shoe is now stored as the two integers that rebuild it — `shoeDecks` + `shuffleSeed` (see B21) — and the array, its field and its compatibility branch are deleted. Measured on the real profile: **9,591,391 → 2,724,930 bytes, a 71.6% cut**. The per-round `RoundRecord` append at `HandEvaluator.cpp:295` is deliberately **left as-is**: `currentHistory` measured 22,888 bytes — **0.2% of the file** — so it was never the cost, and T2's 100-shoe cap bounds the file. Locked by **#257–#261** (`tests/test_profile_settings.cpp`), red before the change. |
| T2 | 🟢 | Unbounded history | **Resolved** | `MAX_LONG_HISTORY_SHOES = 100` (`Constants.hpp:181`) with oldest-first roll-up. Tests #301–#304 (`tests/test_history_rollup.cpp`, `[T2][history-cap]`) cover the cap, exact career-total preservation across a roll, save/load survival and the no-op case. §11 previously listed T1 and T2 on one row as Open — T2 has been done since those tests landed; the row was split 2026-11-09. |
| MS1 | 🟢 | Daily and tournament sessions recorded **no history at all**, and career progress could not be separated from them (the §10 #1(b) follow-up) | **Resolved 2026-11-12** | See §5's decision of 2026-11-12 for the reasoning. `ShoeMode` on `ShoeRecord` + the `addShoeRecord()` **router** (explicit `case` per mode, so a mode cannot fall through into career history by omission) + per-mode capped vectors with incremental `ModeStats`. Career `longHistory` stays Regular-only, so career derivation and the T2 carry are untouched. Mode is stamped at shoe **creation** (four sites) and carried across `handleEmptyDeck`'s continuation. Schema additive. **Readers shipped with the writers** — the recorded data is reachable, so this is not a B21/B22 zombie: `Replay` gained a Career/Daily/Tournament source switch (`Tab`, source named in the title strip), and the Tournament menu row now surfaces runs completed + best stage reached, mirroring the Daily streak row. Headless: **#380–#388** (`tests/test_shoe_mode.cpp`: routing, career-stat isolation, per-mode caps with peak survival across eviction, the 280-shoe non-consumption of the career window, save/load round-trip, pre-split profile, defensive mode reads) + **#389–#395** (`tests/test_history_browser.cpp`: the pure source-switch model + menu labels, ASCII-guarded) + **#314** (`tests/test_tournament_mode.cpp`, `[Tournament][Session]`), which drives **both** stage boundaries end-to-end against a seeded career profile and asserts the career half is untouched. The pure helpers live in `include/HistoryBrowser.hpp` / `include/ModeStatsLabels.hpp` because `Replay` takes a window/texture/font and is unreachable from a test TU (same reason as `ReplayLayout.hpp`). **Verified on screen** by `tools/visual_check/check_mode_history.py` (ALL PASS): the menu rows read `Daily Challenge   (streak 5)` and `Tournament Mode   (2 runs, best stage 4)`, the list title reads `Review History - Tournament - Select a Shoe` over the two seeded tournament shoes, and `Tab` moves the list's source with title-strip AE 4101 / 4391 / 3626 against a 0-AE no-key stability control; the third `Tab` reproduces the first Career frame pixel-for-pixel. |
| B26 | 🔴 | The B24 nested-read guard in `from_json(ShoeRecord&)` was **dead code**: it was added *below* the unguarded `j.at("rounds").get_to(s.rounds)` it was meant to replace, so a shoe record with no `"rounds"` key still threw — and the load path's recovery from a throw is "relocate the profile, start fresh" | **Resolved 2026-11-12** | The same B24 failure mode at a new site: one missing field destroys a player's bankroll, shoe history and achievements. The comment claimed the hazard was "closed at this site" while the throwing line was still the first statement, so the guard could never run — a comment that asserts a state the code does not carry, the B21/B22 class. Found by writing the test first (`A shoe record's mode reads defensively`, red with `[json.exception.out_of_range.403] key 'rounds' not found`), then removing the unguarded line. A missing or non-array `"rounds"` now loads an empty shoe. **Lesson: a guard added after the throwing statement is not a guard** — check the order, not the comment. |
| B28 | 🟠 | The Daily's new summary and past-dailies screens **copied the whole career profile twice per frame**. `drawDailyHistory()` built the row list from `players[0].getProfile()` (by value), and `getHoveredDailyHistoryIndex()` built it **again in the same frame** to size its hit-test bands — and the list is built from `profile.getDailyShoes()`, which carries up to `Constants::Daily::MAX_HISTORY_SHOES` shoes **with their full round records** | **Resolved 2026-11-13 (`b8663a6`)** | Found while wiring the screens, and it is the class the renderer already names in a comment (the `dailyStreak()` note in `GameRenderer.cpp`: *"getProfile() returns the profile BY VALUE"*). **Measured, not inferred** — README lesson 5 says test a suspected cause against the artifact, so a hidden `[.bench]` case in `tests/test_daily_summary.cpp` builds the worst case the caps allow (**30 recorded Daily shoes × 300 rounds, a 3.55 MB profile**) and prints both sides: the raw copy is **4.007 ms**, so the pre-cache draw path paid **8.013 ms per frame = 481 ms of CPU per second at 60 fps**, on a screen that shows ten short rows. Cached, the rebuild is **4.139 ms per screen ENTRY** and the frame costs **0.000005 ms** (~0.3 ms/s, ~1000×). *Fix:* `Game` caches `dailySummaryCache_` / `dailyHistoryCache_` and rebuilds at the screens' **entry points** (`openDailySummary()`, `openDailyHistory()`) and at the run boundary (`finishDailyShoe()`) — the only thing that changes the data while a screen is up; `dailyHistoryRows()` returns a **const reference** into the cache, so a caller that acts on a row copies the row out first (booking a run rebuilds the list), and the list's Escape path goes through `openDailySummary()` rather than assigning `appMode` behind the entry point's back. *The test that ships with a cache is the staleness one, not the speed one:* **#276** books a run and asserts the summary shows **that** run (dateKey, decks paired with the second shoe, `runsPlayed` 2) and the list gains its rows, then that reopening the list rebuilds it from the career file. The benchmark is tagged `[.bench]`, which `catch_discover_tests` does **not** list, so it is not in ctest's 452 and asserts no timing — run it by name to reproduce. **General rule recorded:** a per-frame consumer of `Player::getProfile()` is a defect on arrival; a screen that reads shoe history reads it **once at entry**. |
| — | ✅ | `handActions` indexing | **Cleared — not a bug** | Do not "fix" without also changing turn order (§6.9) |
| — | ✅ | Settlement math | **Cleared — correct** | |

## 12. How to use these documents

- **This file (`CONTEXT.md`)** = why things are the way they are, what the evidence is, what not to touch.
- **`NEXT_STEPS.md`** = what to change, in what order, with the test to write for each.
- **`IDEAS.md`** = the feature backlog and the **source of truth** for it: ten propositions, the rules every idea
  inherits, the build order, a verified reference table, and the open decisions. **Not a plan** — nothing in it is
  committed work. Read it only when feature work is what is scheduled. It absorbed the 2026-11-12 review of itself, so
  there is no separate review layer to read alongside it.
- **The copy-paste handoff prompt** lives at the top of `NEXT_STEPS.md`. It encodes the working contract (read
  order, verification gate, test-first rule, guardrails) and the hard-won gotchas — B15-before-schema, B1's six
  save sites, the `-M` trap. Regenerate it whenever this file's §10–§13 change; a stale prompt reproduces stale
  assumptions in a fresh window that has no way to check them.
- **`ideas_handoff_prompt.md`** is the **feature-round** twin of that prompt: the same steps, gate and discipline,
  pointed at `IDEAS.md`. Paste it to build one idea. It carries a Step 0 prefill and a **prefill-per-idea table**
  (rules inherited, blocking Open decision, the first red test, whether it draws anything), so it is reusable for any
  of the ten ideas without rewriting it. Use `handoff_prompt.md` for defect work and this one for features; both
  regenerate from §13.

Work top to bottom through NEXT_STEPS' phases. For each fix: write the named test first (several are specified as
tests that *fail today* — that is the point), then the fix, then the verification gate, then update §11 here and
append any decision to §5. Keep commits one-bug-one-commit.

If a fix reveals that a finding here is wrong, **correct this file** rather than quietly working around it — the
next window trusts it.

## 13. Document audit log

These documents are load-bearing, so they get audited like code. Each entry records what was checked, against
what, and what changed. If you correct something, add a bullet here — a silent edit is how the next window ends up
trusting a stale claim again.

### 2026-11-12 — U12 part 1 (per-graph view toggle) landed; the `-j8` flake (B20) root-caused and fixed; three doc claims corrected; the visual-check script was silently broken

- **U12 is now Resolved — all three parts.** Part 1 (per-graph control) was the last open piece: a left click inside a
  side-panel pane toggles **only that pane** between its per-shoe and per-session dataset (`HUD::cycleGraphScope`,
  hit-tested through `chartPaneBounds()`), and `G` applies one view to all three (`HUD::setAllGraphScope`, wired from
  `Game::cycleGraphView`). Headless: **#241–#244**. On screen: `tools/visual_check/check_u12_click.py`.
- **The part-1 semantics were decided, not assumed.** `NEXT_STEPS.md` PHASE 4 specified a per-series **visibility**
  toggle (hide a graph). What shipped is a per-graph **view** toggle. Kept the shipped behaviour and corrected the
  ledger — see the §5 decision added today. §11's U12 row was also stale in its *symptom* column (it still described
  only the histogram axis, written before the session-view and toggle halves existed).
- **Doc drift corrected in the same commit (three sites).** (1) `HUD.hpp`'s `chartPaneBounds()` comment asserted the
  panes "are no longer clickable" — true of the removed overlay feature, false of what replaced it; the panes are the
  click target now. (2) `Constants.hpp:197` still described the buckets as spanning `[0, MAXIMUM_BET]` after the axis
  work moved it to the `[MINIMUM_BET, 100]`-grows-to-largest model (§10 #8). (3) `NEXT_STEPS.md` PHASE 4's U12 write-up.
- **New headless seam:** `HUD::activeBankrollSeries()/activeEdgeSeries()/activeBetHistogram()/activeBetBucketWidth()/
  activeBetAxisLo()` are the accessors `drawCharts()` itself draws from, so #243/#244 assert the *dataset selection*
  rather than the flag. Verified to have teeth: forcing `activeBankrollSeries()` to ignore its scope flag turns
  **#243 and #244 red** while #241/#242 stay green — the flag tests alone did not cover the selection.
- **Per-frame cost:** `HUD::update()` runs every frame (`GameRenderer.cpp:75`, `:938`). The session backing data is now
  computed only while at least one pane is showing its session view, so the default per-shoe frame keeps its pre-U12
  cost. The header comment claiming the bucketing was not recomputed per frame was **false as written** and is corrected.
- **`tools/visual_check/check_u12_click.py` was broken in two ways that both read as a clean result** — recorded because
  each one hides a real failure rather than announcing it. (1) ImageMagick `compare -metric AE` prints the metric on
  **stderr** and exits **1** when images differ; the script parsed `stdout`, so every measurement was `-1`. (2) The three
  crop rows were **guessed from a screenshot**: pane 0's row clipped the bottom of its title strip (so it did change),
  while panes 1 and 2 landed in **blank panel background** and compared **0 forever** — "unchanged", which is exactly
  what a passing assertion wants to see. The rows are now *derived* from the same `Constants::Hud` values
  `HUD::leftPanelCharts()` uses (panes top at 10 / 277.3 / 544.7 at 1600x900). **Rule for the next visual check: derive
  crop regions from the layout constants, and prove a crop can go non-zero before trusting it going to zero.**
- **B20: the suite's `-j8` flake was root-caused and FIXED, not just recorded.** `#175` ("U12: the session accumulator
  spans shoes...") failed 1 of the first 10 `-j8` runs. It passes in isolation, and a clean `HEAD` worktree (330 tests,
  no U12 part-1 code) showed the **same rate** — 1 failure in 10 runs, then 0 in 14 more — so it **predates this work**;
  establishing that baseline is what keeps it off U12's record. Root cause is the **B18 class**: the test seeds a
  300-card all-value-8 neutral deck, then crosses a shoe boundary via `startNewShoeForTest()` → `startNewShoe()`, which
  **discards that deck and shuffles from the OS RNG**, so the rounds driven afterwards and the asserted series lengths
  depended on the shuffle. Fixed by re-seeding the deterministic all-8 deck after the boundary. **Measured: 120 single-test
  runs (one process each, so a fresh OS RNG) = 12/120 failing before, 0/120 after.** Test-only; no product code.
- **B20 nuance worth keeping: the B18 remedy does not transfer verbatim.** The obvious fix — `startNewShoeWithSeedForTest(42)`,
  the seeded real shuffle B18 introduced — was tried, and #175 then failed **deterministically**: a seeded real shuffle
  deals a natural, which changes how many rounds settle, and the exact-count assertions read that as a broken accumulator.
  #175 asserts **exact round counts**, so it needs a **controlled** deck (all-8s → no naturals), not merely a repeatable
  one. `shuffleWithSeed` is correct where assertions are bands/spans sampled from a distribution (that is what B18's case
  was); it is not sufficient where a test counts rounds. Picking the wrong one of these turns a flake into a hard failure,
  so check which kind of assertion you are stabilising before choosing the remedy.
- **False alarm worth recording: a moved profile mtime was the developer playtesting, not a leak.** The real
  `player_profile.json` mtime moved to 01:53:23 mid-session, which reads as a B17 hermeticity breach. Four candidate paths
  were probed with md5+mtime captured before and after — the full suite at `-j8`, the real binary with `HOME` redirected,
  `tools/visual_check/check_u12_click.py`, and a clean configure+build (the `catch_discover_tests` path, which executes the
  test binary at build time) — and **all four left the file byte-identical**. The cause was a manual play session, which is
  the app behaving correctly. What actually discriminated: the file stayed **9,591,391 bytes** with `name: "William"` and
  100 shoes at the T2 cap, whereas the B17 writer had truncated it to **1.34 MB** with test data. Recorded in §11's gate
  note so the next window checks for a manual run before bisecting.
- **Dead constant recorded, not removed:** `Constants::BET_BUCKET_WIDTH` (`= MAXIMUM_BET / BET_BUCKET_COUNT` = 100) has
  **zero users** in `src/`, `include/` and `tests/`. It encodes the superseded fixed-axis model, so it is a landmine for
  anyone wiring the histogram up again — `HUD` derives the bucket width per view instead. Left in place; delete it with
  the next axis change.


### 2026-11-11 — U12 decisions #8/#9 recorded; B16 doc drift corrected; Card::getSuitSymbol removed

- **§10 #8 (U12 axis half) decided = option (a):** the Bets Placed histogram axis is [10, 100] by default. If any
  wager placed since the view window began exceeds 100, that wager becomes the new soft max and the axis grows to match
  it; it never crosses a hard cap of `MAXIMUM_BET` = 1000. Implementation lives in U12 (axis half).
- **§10 #9 (U12 session-view half) decided = option (a):** a "session" is one open play window — from when the user
  launches the game to when it closes. It may span multiple complete shoes or an incomplete shoe; its accumulator runs
  across those shoes and resets only on open/close, distinct from career `longHistory` and per-shoe `ShoeAnalytics`.
- **B16 doc drift:** `NEXT_STEPS.md` PHASE 5 still described `reconstructDeckAtRound()` as pending; it was already
  removed in `5f81d48` (2026-11-07) and recorded Resolved in §11. Corrected the ledger to mark it Resolved.
- **Card::getSuitSymbol** dead code removed (`667cd16`). It returned a single truncated char that could never be a suit
  glyph; zero callers across `src/` + `include/`.

### 2026-11-09 — B17 was NOT complete: the suite was still rewriting the developer's real career profile

**How it surfaced.** The post-U-series soak was green (10 clean / 0 failing, 326/326) and I checked the developer's
profile md5 as the B17 entry instructs. It had **changed**: `686b9192…` → `6482a65d…`, and the file had gone from
**9.3 MB to 1.34 MB**. The suite was writing the real profile again. The earlier soak in the same session had reported
the md5 stable, so "stable across a soak" is a weaker check than it looks: it compares consecutive runs against each
other, and a writer that produces the *same* content every time leaves the md5 unchanged from run 1 onward.

**Finding it.** Serial bisect over every test index — md5 the profile, `ctest -I i,i`, md5 again, report any index
where it moved. One writer: **Test #99, "Resplitting tens is refused when RESPLIT_TENS_ALLOWED is false"**
(`tests/test_settlement.cpp`). It drives a real round (`start_round` + `tickFrame` + `split()`), and settlement reaches
the profile write. The adjacent SplitTens cases drive the same flow; the bisect reports only the first because the
baseline is updated after each detected write.

**Scope of the hole.** Eight files construct `Game(true)` and drive real rounds with **zero** `IsolatedHome` guards:
`test_settlement` (21 cases), `test_side_bets` (18), `test_game_rules` (12), `test_achievements` (7),
`test_advisor_feedback` (4), `test_counting_box_label` (3), `test_max_split_hand_rules` (2), `test_side_bet_paytable`
(1) — **68 cases**. B17 redirected five files and stopped. §11's claim that the suite is hermetic was **overstated**,
and §11 has been corrected.

**Fix — process scope, not 68 call sites.** B17's own recorded decision was "centralise rather than patch hand-rolled
redirects", so patching 68 sites contradicts the precedent, and any new round-driving test in those files would
re-open the hole silently. `catch_discover_tests` launches every TEST_CASE as its **own process of one binary**, so a
single object constructed during static initialisation redirects `$HOME` for every test process. Added
`test_support::ProcessHomeIsolation` and instantiated it in a new always-compiled TU, `tests/test_process_isolation.cpp`
(an `inline` object in the header would not work: `test_betting_controls_hint.cpp`, `test_presentation_layout.cpp` and
others do not include `test_support.hpp`, and would silently run unisolated). The per-case `IsolatedHome` is unchanged
and nests correctly — it captures the process temp dir as its "original" and restores to it.

**Lock.** New test **#327** (`[B17][hermeticity]`): `$HOME` is a `bj_proc_home_<pid>` directory, the real profile path
is **not reachable** from inside a test process, and a nested `IsolatedHome` restores to the process dir.

**Verification.** Re-bisect: **zero writers across all 327 tests**. Full `-j8` suite: 327/327 with the profile md5
unchanged.

**Data recovery.** The live profile had already been replaced by a test-written 1.34 MB file. A 9.3 MB
`player_profile.corrupt.1794228271.json` (mtime 06:44, before this session — renamed by B14's corrupt-save handler)
was valid JSON with `name=William`, `bankroll=17232`, 100 shoes and full stats. Per the developer's choice it was
promoted over the test-written file, and **verified loadable**: the game logs `Loaded profile for William with
bankroll 17232.` with no corrupt rename. Recorded so nobody re-deletes it.

**Gate change worth adopting.** "md5 stable across a soak" is not sufficient — it must be **md5 before the soak, md5
after the soak, against a baseline captured outside the suite**, plus the per-index bisect when anything writes.

### 2026-11-09 — U13: non-ASCII text reaching SFML, and a §5 claim of mine that was wrong

**What prompted this.** The U1 verification screenshot showed the hover marker as tofu boxes, and I wrote the cause
into §5 as "the shipped font has no U+203A glyph". That claim was **never checked against the font** — it was inferred
from a screenshot. Checking it with fontTools: `assets/fonts/noto/NotoSans-Regular.ttf` maps **U+203A → `guilsinglright`**,
1 contour, bbox (39,56,270,471). The glyph is there. §5's bullet has been rewritten.

**The real cause.** SFML 3's `sf::String(const std::string& ansiString, const std::locale& locale = {})`
(`SFML/include/SFML/System/String.hpp:173`) is an **ANSI** string converted through the locale — not UTF-8. A UTF-8
literal in the source is therefore decoded as its individual bytes: `›` = `E2 80 BA` → `â`, **U+0080**, `º`. U+0080 has
no glyph → the box. The plural "boxes" in the screenshot was the tell I did not read at the time.

**Sweep, not spot-fix.** Grepping `src/` for non-ASCII in code (not comments) found four sites, triaged:
`Game::bettingControlsHint()` (U+2191/2193/2190/2192) — **visible defect**, rendered as `□□□ Increase Bet` in the play
band, and these four arrows are **genuinely absent from the Noto cmap**, so ASCII is the only correct fix;
the name-entry hint (two U+2022 bullets) — **visible defect**, extracted to the pure
`PresentationLayout::nameEntryHintText()`; `Game::startupControlsBanner()` (`♠ ♣ ↑ ↓`) — **not a defect**, it is
`std::cout` on a UTF-8 terminal; `Card::getSuitSymbol()` (`u8"♠"[0]`) — returns a single truncated byte and can never
produce a suit glyph, but has **no callers**, so it is recorded as a trap, not fixed.

**Test.** **#326** asserts `isSfmlSafeAscii()` on every hint helper. Red verified properly this time: a standalone TU
compiling the **exact pre-fix byte sequences** asserts the predicate rejects them — the earlier rounds' red-checks were
asserted in prose only. Suite 325 → **326/326**.

**Header hygiene (found by the same TU).** `include/PresentationLayout.hpp` used `std::string`/`std::to_string`
without `#include <string>`; it compiled only because an earlier include supplied them. Added. A header that is a
pure-geometry seam should compile standalone, and now it is checked to.

**Gate.** `ctest` serial **326/326**. Ten-run `-j8` soak: **10 clean / 0 failing**, every run 326/326, developer's real
profile md5 unchanged.

**Lesson for the next visual fix.** A screenshot tells you *what* is broken; it does not tell you *why*. Write the
cause as a hypothesis, then test the hypothesis against the artifact (the font's cmap, the library's header) before it
goes into §5 — the next window trusts that file.

### 2026-11-09 — U1/U2/U3/U6/U11: five vision-critical UI defects fixed, and the rendering blind spot closed with a screenshot harness

**Method — the new part.** §11 tagged this whole set "Headless-testability: HARDEST … no pure headless unit test can
lock rendering", and every prior verification of it was **by code pattern** (grep + line numbers). That is exactly how
U1's root cause stayed invisible for two audits: reading `drawMenuItem` shows a gold row; only a **screenshot** shows
that the gold row under the cursor is not the row Enter will fire. So the fix round started by building the missing
tool: `Xvfb` + **python-xlib** (`xdotool` is not installed; python-xlib is) driving the real window —
`/tmp/bj_visual.py` (menu, resize, achievements, pause), `/tmp/bj_u6.py` (deal → hit fan → settle), `/tmp/bj_menu.py`
(hover marker). Screenshots land in `/tmp/bj_shots/`. Input is synthetic X11 (`XTEST`), so the app is unmodified.
**Two harness lessons worth keeping:** (1) keyboard `Up`/`Down` **wraps**, so a fixed number of presses is not
deterministic navigation — navigate by **clicking the row the renderer draws**, which also exercises the U11 hit-test
on every transition; (2) `Escape` at the main menu **closes the window**, so a script that presses Escape "to go back"
kills the app and the next screenshot is pure black. The harness runs under a **temp `$HOME`** seeded with a profile
(B17's hermeticity rule applies to manual runs too), and reports the real profile's presence at the end.

**U1 — menu hover and selection were the same state.** Two compounding causes. `InputHandler::processMenuEvents`
called `applyMenuRowSelection()` on `MouseMoved`, so an incidental mouse sweep **moved the keyboard selection**; and
`drawMenuItem` rendered `if (hovered || selected)` as the same gold, adding only `Bold`. Fix: hover is purely visual
(background pill + leading marker) and never mutates `menuSelection`; gold is reserved for the keyboard selection; a
click activates. Verified on screen: gold "Review History" (selected, row 3) and pill+marker "Achievements" (hovered,
row 6) simultaneously — the two states are unambiguous.

**U2 — pause menu had no panel.** `drawPauseMenu` painted a full-window alpha-128 overlay and drew its rows straight
over the live table, so "Quit to Menu" collided with the seat-name label. Fix: a centred panel (fill + outline) sized
from the row bounds with padding. Verified at 1600×900 and 900×560: the "William" label is now behind the panel
instead of under the text.

**U3 — Achievements / Game Rules did not reflow.** `drawAchievementList` used `y = 96`, `rowH = 60` while the footer
sat at `h - 28`, so at 900×560 the list ran under the footer. (Correction to the earlier audit note: `drawGameRules`'s
`startY = h*0.30f` is already fractional — only `spacing = 46f` is hard-coded — and its 7 rows **do** fit at 900×560;
**Achievements is the screen that provably overlaps**.) Both screens now derive geometry from the world size.

**U6 — card fan showed a sliver; hand totals were unreadable.** Cards advanced 16px, so 3+ card hands hid all but a
strip of each card, and `drawTotal` drew bare 16pt white over the felt. Fix: `cardFanCenterShift` centres the fan on
the seat (verified with a **7-card hand** centred on the chip/label at x≈570) and a dark pill backs every total
(dealer **7**, player **28** legible over the "Dealer must hit soft 17" felt text).

**U11 — hover drifted after a resize.** The renderer laid out in `gameView` **world** units (equal to window pixels
only at exactly 1600×900) while the InputHandler hit-tested in **raw window pixels** with 900-basis constants; the
pause hit-test used desktop-space `sf::Mouse::getPosition()`. Three screens, three bases. Fix: one accessor,
`GameRenderer::worldSizeOf(const Game&)`, used by **both** drawing and hit-testing. Verified: after a 1600×900 →
900×560 resize the pill+marker land on the drawn row, and hovering the *old* pixel position highlights nothing.

**Font-glyph finding (new, and it bit immediately) — SUPERSEDED by the entry above.** The first U1 build drew `›`
(U+203A) as the hover marker; the screenshot showed tofu boxes, and this entry attributed it to the shipped font
lacking the glyph. **That attribution is wrong** — the font has `guilsinglright`; the cause is SFML 3's ANSI decoding
of `std::string`. See the U13 entry above; §5's bullet has been rewritten. The observation that the U4 betting-hint
strip renders `↑`/`↓` as tofu was correct and is now fixed as U13.

**Tests.** `tests/test_presentation_layout.cpp` — nine cases, **#317–#325**: hover ≠ selection; pause panel contains
every row + title + hint; achievements never overlap the footer at any world size; rules rows never overlap the
instruction line; fan shows more than a sliver of each card; the total's pill fully backs the number; every menu
hit-test resolves the row the renderer draws at every world size; the main menu reflows so its last row and hint stay
on screen; the renderer's accessors agree with the pure helpers. Registered in `CMakeLists.txt`. Suite 316 → **325/325**.

**Gate.** `ctest` serial **325/325**. Ten-run `-j8` soak: **10 clean / 0 failing**, every run 325/325, developer's
real profile md5 (`686b9192…`) unchanged across the soak.

**Docs.** §5 gains three decisions (`worldSizeOf` as the single layout basis; hover as a non-mutating visual state;
ASCII `>` for the hover marker + the glyph-coverage rule). §11 splits the old single `U1–U12` row into three:
`U4/U5/U7/U8/U9/U10` (Resolved this phase), **`U1/U2/U3/U6/U11` Resolved 2026-11-09**, and **`U12` Open** — U12 is the
only UI item left, and it needs a bucket-bounds decision (§10). §11's header now names U12 + T1's growth half as what
is open. Test IDs re-derived from `ctest -N` per §13's standing warning: **U7 is #287 + #289–#291** and **U10 is
#282/#283** (the §11 row's "#286–#288" / "#281/#282" are stale).

**Commit note.** The five fixes ship as **one commit**, not five. The §12 "one-bug-one-commit" rule assumes separable
changes; here `worldSizeOf` is the shared foundation of U1, U3 and U11, and all five edits land in the same regions of
`GameRenderer.cpp` plus one new header (`include/PresentationLayout.hpp`) that holds the pure geometry helpers every
one of them uses. Splitting would have produced commits that do not build independently.

### 2026-11-09 — B17/B18/B19: the "315/315 green at `-j8`" baseline was false; three defects found from it

**Method.** Ran the documented gate verbatim. Configure + build clean. The first `ctest -j8` returned **314/315**
(`#290 needsNameEntry gates on whether the profile has a persisted name`), while `ctest -R NameEntry -j1` passed 3/3.
So the suite is green serially and flaky in parallel. Measured it: **3 of 4 `-j8` runs** had ≥1 failure, and a 10-run
soak came out **7 clean / 3 failing**. Failures observed: #290 (×2), #259, #306, #169.

**B17 — the suite is not hermetic (the flake).** `Player::getSavePath()` (`src/Player.cpp:14`) resolves
`$HOME/.local/share/blackjack/saves/player_profile.json` from the environment on every call. Five test files each
redirected `HOME` to a **fixed** path (`/tmp/bj_b1_test`, `/tmp/bj_u8_test`, `/tmp/bj_b7_test`,
`/tmp/bj_t1_autosave_home`, `/tmp/bj_name_entry_0`). ctest + Catch2 run each `TEST_CASE` in **its own process**, so
those directories are shared by every concurrently-scheduled test. The smoking gun: `test_name_entry.cpp`'s guard
built its dir from a `static int counter`, which is per-process and therefore **always 0** — its comment claimed
"per-invocation unique ... avoids races under ctest -j8", and it did the opposite. #291 (`commitPlayerName persists`)
writes a profile named "Ada" into `/tmp/bj_name_entry_0`; #290 (`needsNameEntry gates`) then loads it, sees a
non-empty name and fails `REQUIRE(needsNameEntry() == true)`. Reproduced deterministically by running the two side by
side (1/25). A per-`TEST_CASE` audit (not per-file — a file with one isolated case can have nine unisolated ones)
found **9** more cases calling `startNewGame()` / `startTournamentSession()` / `startStatsSession()` /
`rememberTableSettings()` with no redirect, which rewrite the **developer's real** profile; its mtime moved across a
suite run. Fix: one shared RAII `test_support::IsolatedHome` whose dir embeds the **PID** plus a per-process counter;
migrated all five hand-rolled redirects and guarded all nine cases. After: **10 clean / 0 failing**, real profile md5
stable across the soak. No product code changed.

**A log line that misleads.** `src/Player.cpp:47` prints `playerName` — the **seat** name (`"William"`, hard-coded) —
not `profile.getName()`. "Loaded profile for William with bankroll 10000" therefore does **not** mean the real profile
was read; 10000 is `STARTING_BANKROLL`. It sent the first hour of this investigation down the wrong path.

**B18 — two tests asserted against an unseeded OS RNG.** `Deck::shuffle()` reseeds from `std::random_device`
(`src/Deck.cpp:41`). #259 swept one *random* shoe per run; #306 asserted `writes == rounds / AUTO_SAVE_EVERY_HANDS`
against **driver rounds** while the cadence counts **settled hands** — `handsEvaluated` measured 10, 11 and 12 across
12 runs, so the fixed `floor(12/5)==2` was only sometimes true. Added `Deck::shuffleWithSeed()` (one private
`shuffleWith()` body shared with `shuffle()`, so the production OS-seed path is byte-identical),
`StrategyTrainer::startSessionWithSeedForTest()` and `Game::startNewShoeWithSeedForTest()` (shared
`startNewShoeWith()` body). #259 and #169 now sweep 5 fixed seeds; #306 asserts against the settled-hand count it
gates on. #169 was a **third** flake of this class, exposed only after B17/B18 removed the noise hiding it.
Retargeting #306's assertion was **not sufficient on its own** — a soak of 20 still failed 1. The autosave counter
accumulates settled hands and **resets on a write**, so a round that settles two hands (a split) discards the overflow
and the write count lands *below* `floor(hands/5)`. The case now seeds a uniform alternating 10/7 shoe, which makes the
human's hand a hard 17 every round: never a pair (so no split), never a natural (which settles immediately), so exactly
one hand settles per round and `handsEvaluated == rounds` becomes a checkable precondition of the exact-gating
assertion. 0/30 after.

**B19 — #259's flake was a real product defect, not a flaky test.** `StrategyTrainer::nextQuestion()` rejects
blackjacks with `do { draw 2 player + 1 dealer } while (questionHand.isBlackjack() && attempts < 500 && deck.size()
>= 3);` followed **unconditionally** by `computeBookAction()`. The entry guard only requires `deck.size() >= 3`, so the
first pass can draw the shoe dry; when that hand is a blackjack the `deck.size() >= 3` term is false, the loop exits,
and the natural 21 is **presented** — a hand with no decision to train — with `active` left true on a spent shoe.
Reaching it needs the shoe to empty at exactly that moment, which is why it flaked under load instead of failing.
Proven test-first with a new `setDeckForTest()` seam injecting an exact 3-card shoe: **red before** (both
`!isBlackjack()` and `!sessionActiveForTest()` failed), green after. New test #316; suite 315 → **316/316**.

**Claims in these docs corrected this pass:**

1. **§11 header + NEXT_STEPS gate — "315/315 green (`-j8`)" and "Suite at 297/297"** were both stale/false. §11 now
   states 316/316 serial and flags the `-j8` figure as trustworthy only from B17 onward; the NEXT_STEPS gate gains a
   10-run soak, because one passing `-j8` run proves almost nothing about a suite that fails 3 runs in 10.
2. **§11 header "All 15 defects (B1–B15) plus U1–U10, T1–T2 and B16 are still open"** — the 2026-11-06 snapshot,
   flatly contradicted by the table printed directly beneath it. Replaced with the current composition.
3. **§11 "T1–T2 | Open"** — T2 is **Resolved**: `MAX_LONG_HISTORY_SHOES = 100` (`Constants.hpp:181`) plus tests
   #301–#304 (`test_history_rollup.cpp`, `[T2][history-cap]`). The row was split; T1 is **Partial** — the *write* is
   gated by `AUTO_SAVE_EVERY_HANDS` (`Constants.hpp:184`, proven by #305/#306) but the per-round `RoundRecord`
   append at `HandEvaluator.cpp:295` still grows the history every settled round. The 9.3 MB real profile on this
   machine is the residue of that growth.
4. **§11 test IDs drifted again** (the docs already warn about one +3 shift; it has moved since): **B13 is #280**, not
   #273 — #273 is now a Surrender test, exactly the trap §13:657 warns about; **B9 overlay is #299/#300**, not
   #296/#297 (those are the Logger-flush tests); **B11 is #298**, not #295; **U7 is #289–#291**, not #286–#288.
   Verified correct as written: U4 #307–#308, U5 #309–#311, U9 #312–#315, U10 #281/#282. §6.10's
   "`test_profile_settings.cpp#273`" pointer is stale for the same reason.
5. **§13:666 "B8 (`Deck.cpp:123-137`) still open"** — B8 is **Resolved** (`11f6f50`); the §11 row says so and this
   §13 sentence contradicted it.

6. **`GameRenderer.cpp` citations drifted ~+20** (the B9 comments were inserted upstream of them): U1 `:1034-1046` →
   `:1055-1073`; U2 `:1274` → `drawPauseMenu` `:1327`; U3 `:108-141` → `:113-154` and `:1236` → `:1289`; U6 `:468` →
   `:474`. U11's `:1071` and `:1134` are exact. All six U-sites were re-verified **by code pattern, not by line
   number**, and every described defect is real: `drawMenuItem` draws hover and selection in the same gold
   (`if (hovered || selected)`, hover only adds `Bold`); `drawPauseMenu` draws a full-window alpha-128 overlay and
   bare rows with **no panel**; `drawAchievementList` uses `y = 96.f` / `rowH = 60.f` against a footer at `h - 28.f`;
   `drawTotal` is bare white 16pt; and the three hover hit-tests use three different coordinate bases
   (`getHoveredMenuItemIndex` `mapPixelToCoords` vs absolute `item.y`; `getHoveredGameRulesRowIndex`
   `mapPixelToCoords` vs `h*0.30`; `getHoveredPauseMenuItemIndex` **raw `sf::Mouse::getPosition`** vs `pauseRowY`).
7. **U3's "Game Rules uses hard-coded pixel offsets" is only half true**: `startY = h * 0.30f` is fractional and the
   7 rule rows fit at 900×560; only `spacing = 46.f` is hard-coded. Achievements is the fully hard-coded screen and
   the one that provably overlaps at 900×560 (rows run to `96 + 60N`, footer sits at `h - 28 = 532`).
8. **`test_name_entry.cpp:22`'s comment** ("A per-invocation unique dir avoids races under ctest -j8") described
   behaviour it did not have; replaced with the B17 explanation.

**Not done:** the vision-critical U-items (U1, U2, U3, U6, U11, U12) are untouched — this round hardened the gate so
they can be worked against something that does not lie. §10 #5 (hint-strip placement) still blocks U2/U3 layout.
B9 stays **Partial**: the intermittent crash is still unreproducible and carries no test.

### 2026-11-07 — B5 main-bet escrow at commit (over-commit → negative bankroll) fixed

What was wrong: `confirmBet()` and `placeSideBet()` affordability checks read the full `bankroll`, so a player could
commit the MAXIMUM_BET main and an equal side bet against one roll; both cleared and settlement then drove the recorded
bankroll negative (the two wagers overlapped).

Fix (Model C): track committed stakes as pending bets — `Player::pendingMainBet_` / `pendingSideBet_`, accessors
`getAvailableBankroll()`/`commitMainBet()`/`commitSideBet()`/`clearPendingBets()`. `resetRound()` clears both; the two
clamps/hints gate on `getAvailableBankroll()` = bankroll − committed main − pending side instead of the full bankroll.
The main bet is escrowed at commit (not settlement), so availability shrinks the moment the main is locked and no side
bet can claim beyond what remains. Bankroll itself only moves at winBet/loseBet, so the win/lose arithmetic that other
tests pin to exact post-settlement values is byte-for-byte unchanged — zero regression; only over-commit cases change.

Docs: §5 records the escrow-at-commit decision; §11 B5 row → Resolved (`4f85d37`); 3 regression tests added in
`test_settlement.cpp` (accessor invariant #111, over-commit refusal #112, losing-round non-negative + conservation #113).
Full suite 281/281 (0 failures), up from the B1 baseline of 278/278.

Note: the very first draft of test #113 asserted an exact delta but never called `seed_deck()`, so it dealt from a
default shoe and produced a non-deterministic win; seeding + a proven natural sequence made it deterministic (after ==
9930). The side-bet loss settles at deal via `resolveSideBets()` (RoundDealer.cpp:84), so the intent must be placed before
`startTestRound()`.

### 2026-11-06 — full claim audit against `96fd416` (branch `3.1`)

Method: re-ran configure/build/`ctest -j8`; re-checked every `file:line` citation in both docs against the source;
re-ran the B13 standalone proof; re-derived the B15 include split with `g++ -M`; re-checked the §8 environment
list. **No code was changed in this pass — it is a documentation-only revision.**

Corrected:

1. **§1 / NEXT_STEPS header — "the working tree is dirty" was false.** The Tournament refactor landed as
   `96fd416`, taking these docs with it. Replaced with a clean-tree statement plus the note that the citations were
   re-verified against that commit.
2. **B15 prescribed a CMake edit for a file CMake never referenced.** The fix said to remove `src/Serialization.hpp`
   "from both `add_executable` source lists (it is listed as a source in each)". It is in neither, and in fact
   appears nowhere in `CMakeLists.txt`. Deleting the file is the whole build-side change.
3. **B15 understated its own blast radius.** It named `test_achievements.cpp` as the only `include/`-copy consumer.
   `test_profile_settings.cpp` and `test_game_rules.cpp` — the two tests that lock the save schema, and the ones
   B10/B12/B13/B14 all extend — also read the `include/` copy. Rewritten in §5 with a full consumer table and the
   proof command. This is what turns B15 from a tidiness item into a prerequisite.
4. **B1 named three save sites where there are six**, and mislabelled two of them (`InputHandler.cpp:117` is
   `:119` QuitToMenu; the window-close save is `:254`, not `:252`; `:104` is **Restart**, not Quit-to-Menu). Added
   the full table, and the `players.clear()` at `SessionLifecycle.cpp:34` that explains the Stats-Dashboard
   symptom.
5. **B13's proof program no longer existed.** `/tmp/hist_proof.cpp` did not survive a reboot. Re-created as
   `.summaries/0.4/hist_proof.cpp`, re-run, output byte-identical to the recorded finding. §6.10 now points at the
   checked-in copy and warns that it exercises the `src/` schema copy.
6. **B13 gained two implementation hazards** the original entry missed: `addShoeRecord()` discards the caller's
   `rounds` (`PlayerProfile.cpp:20-26`), and `SessionLifecycle.cpp:100-110` already de-duplicates rounds that land
   in both `currentHistory` and the stale `currentShoeRecord` mirror — a path the fix can disturb.
7. **Counts and versions.** `stats` is 26 fields, not 24. The defect count is 15 (B1–B15), not 14. SFML is 3.1.0
   installed against a ≥3.0 requirement. Comment-stripped `Serialization.hpp` is 211 lines, not 194. Catch2 pinned
   v3.6.0 at `CMakeLists.txt:124-130`.
8. **NEXT_STEPS verification gate** no longer runs under `env ASAN_OPTIONS=detect_leaks=0`. The doc's own §8 says
   that variable is a no-op in this build, so leaving it in the gate advertised protection the build does not have.
   Gate now uses `-j8`.
9. **§11 tracker** gained an Evidence column stating what each 2026-11-06 check actually established. Several rows
   previously read "reproduced" on the strength of a playtest that this pass did not re-run; they now say so. B16
   was missing from the tracker entirely and has been added.
10. **New §8 warning about `-M` and `compile_commands.json`,** learned the hard way while auditing B15: replaying a
    CMake compile command with `-M` appended overwrites the `.o` with the dependency list, and the resulting link
    failure looks like it was caused by your most recent edit. Four objects were clobbered and deleted during this
    audit; the build and suite are back to 264/264. The recovery one-liner is recorded in NEXT_STEPS B15 step 3.
11. **The handoff prompt at the top of `NEXT_STEPS.md` was rewritten.** The old six-line version still described
    the pre-audit world — it told a fresh window to "work the phases in order" with no mention of the B15
    prerequisite, B1's six save sites, or the two-copy schema hazard, and its "don't trust the docs blindly" step
    had no way to say *which* parts of the docs are now verified. The new version carries the read order (§13
    first), a calibration note so the next window knows what to re-verify versus what to trust, the gotchas as
    working rules, and the §13-update obligation in Step 4. §12 now says to regenerate it whenever §10–§13 change.

### 2026-11-06 — code fixes this round (B15 + B3): the first non-doc-only pass since the audit

Resolved two defects from the ledger. Every `file:line` location below was re-checked against the new HEAD and still
holds; test counts went 264 → 265 (B15) → 266 (B3), all green after each fix.

- **B15 (`9a89185`).** Deleted `src/Serialization.hpp`; exactly one copy remains in `include/`, enforced by a guard
  test in `test_profile_settings.cpp` that fails with two copies and passes with one. No CMake edit was needed — the
  file is referenced nowhere in `CMakeLists.txt`. `PlayerProfile.cpp` now resolves to the include copy, so every schema
  edit (B12/B13/B14) changes both the tested and shipped binary at once.
- **B3 (`c7978f1`).** Fixed the side-bet readout at `GameRenderer.cpp:997`: the old code ran `abs()` before testing the
  sign, so `LOST` was dead code and a lost stake read `WON +20`. Extracted the three-way branch (won/lost/push) into a
  pure SFML-free function `sidebet::resultLabel(wager, payout)` in `include/SideBetLabels.hpp`; `GameRenderer.cpp` calls
  it. Guard test in `test_side_bets.cpp` asserts WON +20 / LOST -20 / PUSH 0 and fails before the fix.
- **Re-checked B1's saveProfile sites.** Source has SEVEN call sites, not the six enumerated in NEXT_STEPS' B1 table —
  `SessionLifecycle.cpp:287` was missing. Flagging for whoever fixes B1 so every unguarded tournament-time save is gated.

Confirmed accurate, no change needed: every `file:line` citation listed in §1; the §3 blind-spot analysis; the §4
architecture map; the §5 two-tier read contract and `gameRules` key list; §6.1–§6.9 evidence; §7 conventions; §8
drift items 1–3; §9; §10.

### 2026-11-06 — code fix this round (B12: resplit-tens schema typo)

Resolved one defect from the ledger and closed a build that a partial B12 rename had broken earlier in the session.
Every location below was re-checked against source; test count went 269 → 272, all green after the fix (serial run —
the transient `-j8` ctest reported `BAD_COMMAND`, which is a runner artifact right after rebuild, not a failure).

- **B12.** The field name, enum value and JSON key all spelled "Tents" for "Tens". Renamed to `resplitTensAllowed`
  (field) / `ResplitTens` (enum) throughout: `include/GameRules.hpp` (struct member + `to_json` key), `src/Game.cpp`
  (re-split gate + comment), `src/GameRules.cpp` (row label, description case, toggle case). Wrote only the corrected
  key; on load read it first then fall back to the legacy typo'd key so pre-B12 saves keep loading (new wins when both
  present) — additive, honours the 0.3 schema contract. Three guard tests in `tests/test_profile_settings.cpp` (#232–
  #234) assert: fresh profile writes the corrected key / legacy-only save loads / both-present corrected-key-wins.
  #232 drives real `PlayerProfile::save()` and reads the on-disk JSON, proving the fix reached the shipped binary (not
  just the tested copy). No other TU referenced `.resplitTentsAllowed` or `ResplitTents` directly — they only failed to
  compile because they include the now-broken header.
- **Doc drift corrected this pass.** §5's gameRules note still named the *written* key as the misspelled
  `resplitTentsAllowed`; updated to show the corrected write key with the legacy key retained only as a migration
  fallback, and noted that GameRules' per-field hooks live in `include/GameRules.hpp` (ADL'd from `Serialization.hpp`).
  §11 B12 row moved Open → Resolved; the B12 decision added to §5's decision list.
- Re-checked: §5 two-tier read contract and gameRules key list (§5:171–176) now match the corrected writer; §5
  consumer table still holds (the one-copy guard test in `test_profile_settings.cpp` is what makes this edit touch both
  binaries at once); B13/B14/B15 rows unaffected. No other claim changed.

### 2026-11-06 — corrected stale status for B13 + B14 in §11

The `B13` (`387a3e0`) and `B14` (`9d1d125`) fixes landed on 2026-11-06 with passing dedicated tests — `test_game_rules.cpp`
#270 for B13, and `test_profile_settings.cpp` #229 + #230 for B14 — but the §11 tracker (last updated at `95a3d32`, which
marked only B3 + B15 resolved) still listed both as Open. Verified each against source and moved both rows to Resolved with
the commit hash plus test IDs as evidence, so the table matches what is actually implemented. No code or other citations
changed — status correction only; the B14 primary-site citation (`src/PlayerProfile.cpp`) was re-checked and still holds.

> **Note (2026-11-06):** the test numbers here have since shifted by +3 as more Phase-0 regression tests were added, so
> they are now historical rather than current — `#270` is no longer a B13 test (it is an advisor-DAS case), and the
> authoritative current IDs are **B13 = #273**, **B14 = #232/#233** (see §5, §6.10). If you grep `ctest` by these old
> numbers you will hit unrelated tests; use the current IDs.

### 2026-11-06 — resolved B4 (Reko seed) + B2 (achievement toast); corrected drifted citations

Two more Phase-0 criticals landed with passing tests, each committed separately (`3924b56`, `f3aeb1f`) and verified via the full gate. Both are in the presentation/lifecycle seam the headless contract misses, so they needed dedicated tests to lock them.

- **B4 (`3924b56`).** `resetShoeAnalytics()` seeds Reko from the live rule now (`Game.cpp:277`, `gameRules_.numDecks`)
  instead of compile-time `NUM_DECKS`; a one-deck shoe starts at -1, an 8-deck at -27. Added `Deck::shoeDecks_` (set in
  `create()`, used by the reshuffle loop) so a mid-shoe reshuffle on a non-default shoe keeps its real card count
  (`Deck.cpp:73`). New tests in `test_reko_counting.cpp` assert the roadmap seeds through a headless Game across 1/2/4/6/8
  decks, plus a one-deck reshuffle stays ~53 cards; both failed before the fix. Two existing `test_deck.cpp` reshuffle-size
  assertions encoded the old NUM_DECKS behavior on a create(1) shoe and were corrected to the single-deck size. Suite
  274/274 (baseline 272, +2).

- **B2 (`f3aeb1f`).** The achievement toast now has a finite lifetime: `achievementToastTimer` added to `HUDState.hpp`,
  armed in `AchievementFeeder.cpp:48` on each unlock, ticked in `RoundEngine.cpp` alongside the other HUD timers and cleared
  at zero (the renderer already draws only while a name is set). New test #210 arms / advances past lifetime / re-arms via
  `advanceTurnState()` (which folds `RoundEngine::tick`) — an inert round state + non-AutoPlay speed makes the frame run only
  the timer countdown, so no session setup is needed. It fails before the fix. Suite 275/275 (+1 over B4).

**Citation drift to re-check (my two edits moved line numbers; nothing else changed).**
- `Deck.hpp` +4 and `Deck.cpp` +2 after B4's `create()` edit: the reshuffle loop is now `Deck.cpp:73`, and the `draw()` guard region `121-135` → `123-137`. Corrected in §11 (B4/B8 rows) and throughout NEXT_STEPS.md.
- `Constants.hpp` +3 after B2's toast constant insertion: `PLAYER_FILE_FALLBACK` is now `:242` (old `:239` → `:242`); the §1 recheck-list entry `:270` → `:273`, and STARTING_BANKROLL in NEXT_STEPS.md U8 likewise. All corrected.

### 2026-11-06 — B7 (Escape-to-main-menu exit skips the save) resolved

Added `Game::persistOnExit()` (`src/Game.cpp:198-219`) as the single persist-on-exit choke point and routed it through
`InputHandler::returnToMainMenu()` (`src/InputHandler.cpp:28`). It stamps shoe-record bookkeeping + current table settings
+ unlocked achievements onto the profile, then saves — identical to what the pause-menu Quit-to-Menu path did before B7,
just centralised so no Escape route can silently drop a session's bankroll / record / settings (the defect: window-close
saved on exit, an Escape quit did not). Guarded against an empty seat vector; pure Game state, headless-testable.

Test `#276` in `test_input_return_to_main_menu.cpp` drives an Escape through a per-mode handler on a headless `Game(true)`
with `HOME` redirected to an isolated temp dir (so `Player::getSavePath()` writes there), then reads the profile back: it
failed before the fix (`fs::exists` false, load fell back to default bankroll 1000 != 98765) and passes after. Full suite
276/276 (+1). §11 B7 row moved Open → Resolved with this hash; no JSON-schema change, no new profile field.

### 2026-11-06 — B6 (rules-panel keyboard edit is unthrottled / multi-step per tap) resolved

Added false->true edge detection to the rules-panel case in `Game::update()` (`src/Game.cpp:418-433`): kept previous-frame
held state (`rulesRightPrev_` / `rulesLeftPrev_`) so `applyGameRuleEdit` fires only on a press, making one tap exactly one
step at any framerate instead of once per frame (the pre-fix `if (rightHeld || leftHeld)` re-edited every uncapped-fps frame).
Up/Down highlight navigation keeps its held-key repeat -- repeating the highlight is desirable there, so only Left/Right editing
was changed and that decision is called out explicitly in the commit. A headless test seam (`setRulesKeyHeldForTest` /
`resetRulesKeyOverrideForTest`) lets update() read injected held-key state instead of real hardware keys (default override off =
unchanged `isKeyPressed()`).

Test `#277` in `tests/test_rules_panel_editing.cpp` holds Right down and drives `update()` for 25 frames, asserting the deck
count equals holding it for ONE frame (held-N == held-1). It failed before the fix (`4 == 6`: 25 forward steps through the
{1,2,4,6,8} brackets wrap back to start) and passes after. CMakeLists.txt registers the new test source. §11 B6 row moved Open
-> Resolved with this hash; no schema change, no new profile field.

### 2026-11-06 — citation drift reconciled against current source (accumulated across recent 0.4 commits)

Recent 0.4 code changes shifted many later `file:line` numbers (`src/Game.cpp` / `src/InputHandler.cpp`) — B4's gameRules
additions, then B6/B7 this pass — and the docs were not re-verified after each commit, so citations drifted. Every actionable
citation below was checked against the current tree; the post-arrow numbers are now correct. The historical recheck-list prose in
§1 (:39) still records its pre-shift audit and is left as that record — only post-audit drift has been corrected here. Verified unchanged (sits before the inserted code): banner controls `Game.cpp:162`,
`run()` while-loop `189`, main→run entry `185`.

- Reko seed / `resetShoeAnalytics()` (B4): `Game.cpp:254` → **277** (`resetShoeAnalytics` moved +23 when
  `persistOnExit()` was inserted before it). `Deck.cpp:73` unchanged — verified.
- B6 rules case: `Game.cpp:383-388` → **418-433** (old polling block gone; now edge-gated at 420-433).
- `activeTrueCount()` / `"True Count == running count"` (B4 §6.5, U5): `Game.cpp:483` → **1012**.
- B5 `placeSideBet()`: def `1130`→**1174**, affordability check `1134`→**1180**.
- B10 `maxSplitHands` enforcement / `Game::split()`: `Game.cpp:777` → **821**; the cleared-item handActions note
  (NEXT_STEPS :156) `split()` `766` → **810**.
- Shoe-boundary save sites: mid-shoe addShoeRecord `1340`→**1384**, saveProfile **1386**; end-of-shoe addShoeRecord
- B16 `deck.getCards()`: `Game.cpp:276`/**1349** → **299**/**1393**.

### 2026-11-06 — progress reconciliation (assessed git tree, HEAD `356fc31`)

The prior §13 entries all describe the *fixes* that landed; none reconciled the ledger against where things stand
now. This pass re-read the tracker + evidence and corrected drift found there. Method: full `ctest -j8`, then verified
each Resolved claim against source (not the table). Baseline is **277/277**.

- **9 defects are now Resolved** with dedicated regression tests — B2 (`f3aeb1f`), B3 (`c7978f1`), B4 (`3924b56`),
  B6 (`584aa4b`), B7 (`11b187b`), B12 (`31a3703`), B13 (`387a3e0`), B14 (`9d1d125`), B15 (`9a89185`). Open:
  **B1, B5, B8, B9, B10, B11** plus the UI set U1–U10 and tech-debt T1, T2, B16. Of the reds left, **B1 is the last
  one a player meets in a normal session** (tournament overwrites the career profile) — natural next target once the
  lower-severity items are triaged.
- **§6.10 (B13 proof) was written as if B13 were still open.** It said `/tmp/hist_proof` "exits 1 while B13 is open"
  and showed a sample output of hands finishing 8 then **6** ("BUG"). Updated: the block now clearly labels that as the
  *pre-fix* finding, states hist_proof exits **0** once B13 is Resolved, drops the stale `src/Serialization.hpp` copy note
  (B15 unified to one `include/` copy), and points at the regression test it now backs — `test_profile_settings.cpp#273`.
  If you run the proof after touching this schema it should exit 0; a lingering exit 1 means you edited the wrong file.
- **§5 `currentHistory` row + paragraph described pre-fix behaviour.** Top-level-key row moved `✘ never` →
  `✔ (additive)`, noting the guarded-load migration and test #273. The "why that design loses data" paragraph is now in
  the past tense with B13's fix and its guardrail (§6.10 / #273) called out, so a reader does not think silent career-data
  loss still happens.
- **§11 test IDs had drifted.** B13 was `#270`; now it is **#273** (a uniform +3 shift — three more Phase-0 regression
  tests were added). B14 was `#229/#230`; now **#232/#233**. §13:547–548 still cite the historical IDs, so a block there
  flags them as stale and names the current ones. If you grep `ctest` by `270` you will hit an advisor-DAS test, not B13.
- **§1 recheck list cited two post-audit-stale numbers.** `Game.cpp:483` (`activeTrueCount`) → now **1012**; `Game.cpp:766`
  (`Game::split()`) → now **810**. Both shifted after the original audit (B4/B6), which §13 already records; the "trust the
  line numbers" callout in §1 is corrected to current values with a one-line pointer back to that record.
- **§1 status + §2 framing were stale.** Status callout now names HEAD `356fc31` and suite 277/277; §2's "at least eight
  defects, four of them B1–B4" is updated to the current composition (nine Resolved, remaining reds named) while keeping
  its core point — the green suite hides defects in the seam the headless contract never exercises.

**Confirmed accurate this pass:** every `file:line` citation listed in §1 against HEAD; §5 two-tier read contract and
`gameRules` key list; §6.1–§6.9 evidence; B8 (`Deck.cpp:123-137`) still open **[STALE — B8 was Resolved on 2026-11-07
by `11f6f50`; this sentence is the 2026-11-06 record, kept as written. See §11's B8 row and §13 2026-11-09 item 5.]**;
§11 open rows for B5/B8/B9/B10/B11 match
source (B10 `maxSplitHands` enforced at `Game.cpp:821`, Banner mislabels keys at `Game.cpp:162-163` vs bindings
`InputHandler.cpp:595-606`). No code changed.

  `1499`→**1543**, saveProfile **1545**.
- B3 `syncBettingAndSideBet()`: `Game.cpp:451` → **485**.
- InputHandler window-close `Event::Closed`: `247-257` → **251-258**; Restart addShoeRecord/saveProfile `102/104` →
  **106/108**; QuitToMenu `115/119` → **119/123**.
- B16 `deck.getCards()`: `Game.cpp:276`/**1349** → **299**/**1393**.

### 2026-11-07 — B9 flush fix + mark B1 Resolved; corrected stale §5 Serialization.hpp copy text; noted #256 flake

- **B9 (`d6d6436`).** `Logger::log()` now flushes per record: the bare `"\n"` became `std::endl` (one newline, unchanged format) so each line is pushed to std::cout immediately. Fixes the unflushable-logger diagnosability defect (§6.7/§6.8): under Xvfb a line otherwise sat in the stream buffer and was lost if the process died or never hit a natural flush. New regression test `tests/test_logger.cpp` (registered in CMakeLists §8 rule 3) swaps cout's rdbuf for a sink that releases characters only on sync(), proving the flush is synchronous (fails before, passes after); a below-threshold guard locks the level gate (`level < currentLevel`). Full suite 284/284.
- **B1 → Resolved.** The `5107aa7` fix (load real profile into seat 0, mark non-persistable for the tournament run) is now reflected in §11: B1 row → Resolved with hash + test #228. Test #228 verified passing — a Tournament visit/close no longer overwrites the career profile.
- **§5 drift corrected.** §5's opening said "two copies of Serialization.hpp, both live"; that is pre-B15 text. `src/Serialization.hpp` was deleted by B15 (`9a89185`) and only `include/Serialization.hpp` remains — verified with `g++ -I include -M src/PlayerProfile.cpp | grep Serialization.hpp` → the include copy. Replaced the stale table + verification snippet and stated the "edit the wrong copy" trap is closed.
- **#256 (known flake).** "StrategyTrainer: auto-dealt questions never include a natural blackjack" fails nondeterministically (≈1 in ~15 full `-j8` runs; passes reliably isolated). Neither `src/StrategyTrainer.cpp` nor its test changed since audit (`356fc31`) → not a B9 regression. Cause: expected natural-hand rejections deplete the 6-deck shoe mid-loop in `nextQuestion()`, which can leave a lingering natural while `sessionActive` stays true (also a rare production edge case). Left unfixed this round; read the suite as 284/284 with #256 the one known flake.

### 2026-11-07 — headless-testability classification of the open §11 items

Classified each remaining §11 item by how hard it is to verify without an SDL window, so the next window knows which
need escrow-at-commit (§4 rule 2) vs code-first tests. Grounded against source, not assumed:

- **U1–U12 (UI/UX rendering) — HARDEST / not truly headless.** Every item needs an SDL window context and a
  screenshot/Xvfb image diff to assert anything visual; no pure unit test can assert pixel-level rendering and diffs are
  flaky. These are the only items genuinely difficult headlessly, including U11 (cursor↔draw drift across window sizes with
  live mouse input) and U12 (side-panel graph toggles, per-shoe/session view switch, Bets Placed axis bounds). Verify with
  Xvfb + screenshots, or escrow-at-commit.
- **B8 (`Deck::draw()` empty-guard) — actually COVERABLE.** Two unguarded `back()`/`pop_back()` pairs at Deck.cpp:125-133,
  reached only when `cards` is empty. `Deck::setCards(std::vector<Card>)` (a public test harness in Deck.hpp) deals an
  arbitrary shoe, so `setCards({})` + draw() reaches the path directly; a defensive unit test asserting no UB/crash covers it.
- **T1 (save amplification) — MEDIUM.** Feasible but needs byte-counting output interception (custom streambuf/ofstream sink)
  to prove serialized size is stable across repeated saves — more involved than a pure unit test.
- **T2 (unbounded history, HandEvaluator.cpp:297) — MEDIUM.** Feasible headlessly but first requires choosing + implementing
  a cap on career-stats/history growth before there is anything to assert; the test then verifies the cap holds after many rounds.
- **B16 (`reconstructDeckAtRound`, GameRecord.hpp:307) — EASY.** Zero callers (sole occurrence is its definition); confirm via
  grep/static-analysis, remove, re-run full suite. Trivial, low-risk, fully CI-verifiable.
- **B10 (`maxSplitHands`) — EASY.** Pure data-model change: round-trip through to_json/from_json, assert the value + schema key
  survive, then assert the restricted gameRules UI values. Cleanly unit-testable.

### 2026-11-07 — B16 (dead reconstructDeckAtRound removal) fixed

Removed `reconstructDeckAtRound()` from GameRecord.hpp:307 after confirming via static analysis that its sole occurrence was
its own definition — zero callers anywhere in include/src/tests. Deletion is behaviour-preserving, and it also removes a
function whose card-drop order (removing dealer cards then player hands per round) was wrong for no caller. Full suite
unchanged at 289/289; the only way to break this would be an external TU calling the inline function, which grep rules out.

### 2026-11-07 — B10 (serialise + expose maxSplitHands) fixed

`maxSplitHands` was a dead config: enforced at Game.cpp:821 / RoundEngine.cpp:124 but absent from `to_json` and with no UI
row. Made it a full schema field and exposed it restricted to exactly {2, 3, 4, Unlimited}:

- Serialization: added `maxSplitHands` to `to_json`; `from_json` reads it then clamps any stored value into the allowed set
  {2,3,4,-1} (-1 == unlimited), falling back to the struct default for absent or invalid values (additive on load).
- UI: new `GameRuleId::MaxSplitHands`, a `gameRuleRows()` entry and a `gameRuleDescription()`. `applyGameRuleEdit` cycles
  `SPLIT_HAND_LIMITS[] = {2, 3, 4, MAX_SPLIT_HANDS_UNLIMITED}` (-1 == unlimited) with no out-of-range value reachable.
- Enforcement: the -1 sentinel is guarded explicitly at both sites (`maxSplitHands > 0 && ...` at Game.cpp:821; a
  `resplitCapOpen` guard at RoundEngine.cpp:124) so an unsigned size_t-vs-int comparison can never read unlimited as a large
  finite cap.

New tests/test_max_split_hand_rules.cpp (#278–#282): schema round-trip + load-time clamp fail before the fix; restricted-value
cycling (visits only {2,3,4,-1}) and unlimited-vs-finite-cap enforcement verified headlessly. CMakeLists registers the new TU.
Full suite 289/289.

### 2026-11-07 — B8 (Deck::draw() empty-shoe guard) fixed + all §10 decisions resolved

What was wrong: `Deck::draw()` had two unguarded `cards.back()`/`pop_back()` pairs — one when the shoe is already
empty, and a second after only the cut card was drawn (a single-card shoe whose one card is the cut card). Both are
undefined behavior on an empty std::vector. Reachable headlessly via `Deck::setCards({})`; every production caller guards
`deck.empty()` before calling draw(), so real gameplay never hit it (hence "pre-existing, known" since 0.3 §6).

Fix: guarded `draw()` — entry returns `Card{}` for a truly empty shoe; before the second `back()` it now checks
`cards.empty()` and returns the cut card when nothing remains. The `Card` return type is unchanged and all 5 callers
(`Game.cpp:1421`,`1437`; three in `StrategyTrainer.cpp`) keep working unchanged; only degenerate empty-draw cases change
from UB to a benign default (purely defensive, no gameplay regression).

Docs: §11 B8 row → Resolved (`11f6f50`); 2 headless tests added in `tests/test_deck_empty_draw.cpp` (#13/#14) registered
via CMakeLists.txt — they SEGFAULT (empty deck) / returned garbage value 33 != CUT_CARD_VALUE(14) before the fix and PASS
after. Suite 289 → 291/291 (0 failures).

Also this round: resolved all seven §10 open decisions in CONTEXT.md §5's decision list — #1 tournament persistence →
option (b) record a SEPARATE tournament history (B1 currently preserves the career profile via gating, i.e. option (a);
the separate store is a follow-up feature), #2 escrow at commit (done in B5, `4f85d37`), #3 starting bankroll $10,000
everywhere, #4 maxSplitHands exposed to {2,3,4,Unlimited} (done in B10, `69cd9e8`), #5 console control banner keep trimmed
along the bottom middle (unblocks B11; label fix + repositioning queued as follow-ups needing a visual/Xvfb check), #6
name-entry screen in scope for 0.4 (a UI/lifecycle task affecting U7 — automatic before main menu, then reachable from main
menu to view player stats), #7 achievement-toast lifetime 4s (done in B2, `f3aeb1f`). Corrected a minor citation drift: the
B1 saveProfile site cited in NEXT_STEPS working rules was `SessionLifecycle.cpp:287`; current line is :293 (+6) — that table
is not yet corrected.

### 2026-11-07 — U7 name-entry screen + player-name persistence fixed

What was wrong: `profile.name` was never set (always ""), so a player's identity never round-tripped through save/load — U7. Per §10 #6 this round adds the "enter your name before hitting main menu" screen and commits the name to seat 0's display + persisted profile.

Fix: core logic in `Game` (headless-testable): `nameEntryAppendChar`/`nameEntryBackspace` edit a buffer clamped to `MAX_PLAYER_NAME_LENGTH` (Constants.hpp), `nameEntryText()` reads it, `needsNameEntry()` gates the one-time startup prompt on whether the profile has no name, and `commitPlayerName` updates seat 0's display + `profile.setName(...)` then `saveProfile()`. Real-mode wiring: new `AppMode::NameEntry` case in the InputHandler dispatch switch + `processNameEntryEvents` (sf::Event::TextEntered capture via `.unicode`, Enter/Space commit, Esc cancel+clear, Backspace), and a `drawNameEntry` row in the GameRenderer dispatch table.

Docs: §5 decision list #6 → implemented; §11 U1-U10 row → Partial (U7 Resolved); new entry here. NEXT_STEPS.md checked for stale "not implemented this round" claims and citation drift (the SessionLifecycle save-site :287→:293 noted in the B8 entry is corrected). Tests `tests/test_name_entry.cpp` (#286–#288) registered via CMakeLists.txt — buffer clamp, gating predicate, commit persistence round-trip all FAIL before impl and PASS after. Full suite 289 → 294/294 (0 failures). Part B ("Player Stats from main menu") satisfied by the existing Statistics→StatsDashboard reuse (no new view; covered by test_menu_navigation.cpp).

### 2026-11-07 — B11 banner mislabel fixed; B9 §11 evidence sentence corrected

**B11.** The startup "PLAYER CONTROLS" banner was extracted from the inline `Logger::info(R"(...)")` in `Game::Game()` into a single pure helper `Game::startupControlsBanner() const` (`include/Game.hpp`, defined `src/Game.cpp:170`) and its betting-phase labels were corrected to match the real bindings at `InputHandler.cpp:635-645` (PlaceBets: Left = auto Kelly via `calculateOptimalBet()`/`setBet()`, Right = confirm). The auto-kelly row now reads "Left Arrow" (it had been mislabelled "Right Arrow"); the incidental trailing space on that line was also trimmed. Because the helper is pure, tests read it from a headless `Game(true)` without any window; `tests/test_banner_b11.cpp` (#295) asserts Left-present / Right-absent on that row and fails without the fix (red-green verified). Full suite **294 → 295/295** (0 failures).

**Docs corrected this round.** §11 B9 evidence no longer says `Logger.cpp:34` "still writes std::cout with no flush/unitbuf" — production now flushes per record via `std::endl` (`d6d6436`) and is covered by #284/#293/#294, so the row was retagged **Partial** (flush half fixed; flaky-crash + summary-overlay-bound-guard halves still open). §11 B11 row → Resolved.

Note: `-j8` ctest can report `BAD_COMMAND` or a transient single-test fail immediately after a rebuild — a runner race, not a regression (documented since 0.3); the serial suite is authoritative and stays green.

### 2026-11-07 — B9 overlay bounds guard fixed; B9 §11 status corrected to reflect it

What was wrong: `drawSummaryOverlay()` loops over summaries bounded by `playerSummaries.size()` (`GameRenderer.cpp:1022`) but read the per-player value from `game.players[i]` at `:1025`, an out-of-bounds access whenever live players exceed the number of summaries, plus an unsigned underflow in the per-row fan-width helper for the empty/single-hand case. This is B9's second DoD clause (the first — flush-per-record — was fixed by `d6d6436` and covered by #284/#293/#294).

Fix (`facea14`): renderer-only, headless-testable helpers. Rows clamp to `min(summaryCount, playerCount)` and the fan-width helper returns 0.f for an empty or single hand (no underflow), so the per-player read can never exceed the summary loop bound. Pure presentation logic — no persisted field, no data-model change, additive/presentation contract intact. Tests #296/#297 (`tests/test_summary_overlay_bounds.cpp`), registered via CMakeLists.txt: `summaryOverlayRowCount` clamps to min(summaryCount, playerCount); `summaryRowFanWidth` has no unsigned underflow for empty/single-hand — both fail before the clamp and pass after (red-green). Full suite now **297/297** (0 failures), up by two on the 295 pre-fix baseline.

Docs: §11 B9 row retagged from "flaky-crash + overlay-guard halves open" to **Partial** with the overlay bounds guard marked resolved via `facea14` (#296/#297); §5 decision list appended (overlay bounds-guard clamp design); §11 summary count updated 291 → 297; NEXT_STEPS.md B9 instructions + Definition-of-done checklist updated so the overlay guard is not re-attempted. The intermittent single-occurrence crash is still genuinely unreproducible (one playtest hit, three failed replays, one clean 60-cycle soak) and carries no test — B9 stays **Partial**, not Resolved, on that basis.

### 2026-11-12 — T1 (save amplification) resolved by measurement; B21 opened; §10 and the DoD corrected

**T1 → Resolved.** The item was written as "the per-round `RoundRecord` append at `HandEvaluator.cpp:295` grows the
profile; the 9.3 MB real file is that residue." Profiling the file disproved the framing: of 9,591,391 bytes,
**6,199,262 (64.6%) is indentation whitespace** (`src/PlayerProfile.cpp:190` wrote `dump(2)`; 427,145 lines),
31.8% is `longHistory` rounds, 8.3% is stored `initialDeck` arrays, and the structure the append grows —
`currentHistory` — is **22,888 bytes, 0.2%**. The append was therefore left untouched on purpose; T2's 100-shoe cap
already bounds it. Shipped instead: `dump()` (compact), and a new additive `initialDeckSize` int in place of the
313-card array, whose sole consumer (`src/Replay.cpp:157`) reads only its size. `from_json`'s `j.at("initialDeck")`
was a **required** key and is now `j.contains(...)`-guarded, so legacy arrays load and derive the count. Measured on
the developer's real pre-T1 file: loads intact (100 shoes, 31,300 deck cards), resaves to **2,725,730 bytes — 71.6%
smaller**. Locked by **#253–#257** (`tests/test_profile_settings.cpp`), red before the change; **#254** is the
legacy-load case. Suite **340/340**, clean 4/4 at `-j8`; the real profile was byte-identical before and after
(md5 `5fa55279422b`), so the work stayed hermetic.

**B21 opened.** `ShoeRecord::shuffleSeed` is declared, serialized in both directions and commented "MT19937 seed used
when shoe was created", and **is never assigned anywhere in the codebase** — 100/100 shoes on the real profile carry
`shuffleSeed: 0`. This killed the obvious T1 plan (drop the deck, reconstruct from the seed): reconstruction would
fabricate decks that were never played. Latent, not user-visible; the risk is the next reader who trusts the comment.

**Doc hygiene — two drifts closed, both of the "table contradicts the body" class.**
1. **§10's table** is headed "need an answer before the relevant fix" and showed rows **1–6 unmarked**, while §5
   recorded all seven as resolved on 2026-11-07. A reader would have reopened six settled decisions. Resolved markers
   added to all six. Row **3** additionally stated a default of **$1,000**, contradicting the shipped
   `STARTING_BANKROLL = 10000` (`Constants.hpp:287`); the default is corrected and the contradiction noted.
2. **NEXT_STEPS' Definition of Done** was **entirely unchecked** with stale evidence — it asserted "U1/U2/U3 still
   Open" (all Resolved 2026-11-09) and "currently **277/277**" (now 340/340), and cited B9's overlay tests as
   **#296/#297** where §5 records **#299/#300**. All eight clauses ticked with their commits and test IDs; the two
   clauses that cannot be met by a test-gated DoD (B9's unreproducible crash) are called out as such rather than
   ticked silently.

**Note for the next phase:** `src/Serialization.hpp` no longer exists, so B15's "two live copies" trap is historical.
There is a single `include/Serialization.hpp` today — the warning in §11's B15 row should be read as provenance, not
as a live hazard.


### 2026-11-12 (second round) — B21 closed in both directions; B9 closed as a testing artifact; history reset; legacy schema removed

**This entry supersedes the storage schema described in the previous 2026-11-12 entry.** That entry shipped
`initialDeckSize` as an interim, because the seed it wanted to store did not exist. It does now; the count field, the
deck array, its `ShoeRecord` field and its `from_json` compatibility branch are all **deleted**. A shoe is stored as
`shoeDecks` + `shuffleSeed`.

**B21 → Resolved, both directions as specified.** *Gameplay:* `Deck` already recorded `lastShuffleSeed` on every
reorder path (`shuffleWith()` seeded from `std::random_device`, and `reshuffleWithRemaining()`) — it had **no
accessor**. Added `Deck::shuffleSeed()` and `Deck::shoeDecks()`; the four shoe-creation sites (2 in
`SessionLifecycle.cpp`, 2 in `Game.cpp`) now record the real seed and deck count. Production keeps the OS seed, so
real shoe order stays unpredictable — the seed is recorded, not chosen. *Replay:* `Replay::buildSteps()` reads the
seed from the record and rebuilds the shoe (`create(shoeDecks)` + `shuffleWithSeed(shuffleSeed)`) to take
`totalCards` from it, which drives `cardsRemaining`/`trueCount`. **A latent second bug fell out of this:**
`lastShuffleSeed` was an *uninitialized* member, so a `Deck` filled by `create()`/`setCards()` without a shuffle
would have serialized indeterminate garbage as a plausible-looking seed. Now `= 0`, and locked by a test. Locked by
**#13–#16** (`tests/test_deck.cpp`) and **#258/#259** (`tests/test_profile_settings.cpp`).

**B9 → Resolved.** The developer confirmed the intermittent `R`-time crash came from **their own manual playtesting**,
which is exactly why it never produced a clean record (one playtest hit, three failed replays, one clean 60-cycle
soak): the triggering sequence was interactive and uncaptured. The repro scaffold at `tests/test_analytics.cpp:575`
drives the reported play → quit-to-menu → dashboard flow and passes. Recorded without embellishment: **no product-code
change was made for the crash**, and if it reappears from ordinary play it should be reopened as a fresh ID with a
clean capture. This closes the last Partial in the B-series.

**`Constants::BET_BUCKET_WIDTH` deleted.** Confirmed zero users across `src/`, `include/`, `tests/` and `tools/` — it
was `MAXIMUM_BET / BET_BUCKET_COUNT`, a *fixed* axis width, and U12 replaced that model with an axis that grows with
the largest wager in the view window, so the live bucket width is computed per view in `HUD.cpp`. A replacement
comment records why the constant cannot exist. `BET_BUCKET_COUNT` is live (HUD + tests) and stays.

**Profile history wiped, legacy schema support removed (developer's call).** The additive-JSON contract — kept every
phase — was deliberately broken to start from clean data. The 9,591,391-byte real profile was removed and backed up
to `~/.local/share/blackjack/pre-t1-backup/player_profile.pre-t1-2026-11-12.json.bak`, outside the saves directory so
the app never loads it. Verified against that backup under the new schema: it **still loads** (100 shoes, 1,688
rounds) and resaves to **2,724,930 bytes (71.6% smaller)** — `rounds` is unchanged and the removed key is ignored, so
pre-T1 history survives on any machine; only the stored decks are dropped, and pre-T1 shoes carry seed 0, so their
replay rebuilds a valid 313-card shoe rather than the historical order. **Kept on purpose:** the `j.value(...)`
defaults on fields that *are* written. Those are not backwards-compat, they are guards against truncated writes;
removing them saves zero bytes and makes a half-written file fatal.

**Suite: 344/344**, clean at `-j4` and `-j8`. The real profile was byte-identical before and after every suite run
(md5 `5fa55279422b`), so the work stayed hermetic; the one-off checks that *did* read it were run as temporary tests
and deleted, never committed.

**Test-ID warning for readers of this document.** Inserting tests renumbers every ID after the insertion point, and
the shift is **not uniform** because each citation was recorded on a different date. Measured today: the U12 session
test is **#179** (docs cite #175), the U13 ASCII test is **#343** (docs cite #339), and B17's process-isolation test
is **#344** (docs cite #327). Numeric IDs in §5/§11/§13 are therefore **provenance, not addresses** — they record what
was true when written. To locate a test, search its **name**. This is the same fragility §13 already flagged for
#296/#297; it is recorded here rather than chased, because rewriting ~40 historical citations would destroy the
audit trail that makes them useful.


### 2026-11-12 (third round) — IDEAS.md reviewed; a B21 regression and a second zombie field (B22) found by writing its test

**The review found two defects, both fixed, suite 345/345.** The point of reviewing `IDEAS.md` was to re-verify its
premises after the storage change. Verifying the claim that "the record describes the shoe" is what surfaced them.

**1. A regression B21 introduced, now fixed.** `reshuffleWithRemaining()` rebuilds the shoe from the full deck **minus
every card already dealt**, so a continuation shoe is smaller than `shoeDecks*52+1` and is a shuffle of a *reduced*
set. Rebuilding it with `create(shoeDecks) + shuffleWithSeed(seed)` therefore yields a full 313-card shoe — wrong size
and wrong order. The pre-B21 schema captured `deck.getCards()` verbatim and got the reduced size for free, so the seed
schema **silently inflated Replay's `cardsRemaining`/`trueCount` for every continuation shoe**. Fixed by storing
`shoeCardCount` (`GameRecord.hpp:186-193`), captured from `Deck::size()` at all four shoe-creation sites, with Replay
treating it as authoritative.

**2. B22 — the second zombie field in two days.** `ShoeRecord::isContinuation` was declared, set at one site, had
**zero readers**, and was **not serialized in either direction**: a saved continuation shoe loaded back as an ordinary
one. It is the only marker of the reconstruction boundary, so it is now persisted. Found by the test written for (1).

**The lesson, recorded because it generalises:** two fields in two days (`shuffleSeed`, `isContinuation`) were declared,
named as if meaningful, and carried no live value. **A field's name and comment are not evidence that it is assigned or
persisted** — grep for the assignment and for the serialization key before building on any field. And a test written to
lock a *new* mechanism is a good way to find the *old* one that mechanism silently replaced: the continuation test was
written to document a limitation and caught a regression instead.

**IDEAS.md review.** Written up in **`IDEAS-REVIEWED.md`** (a review layer; `IDEAS.md` is left as the proposal record).
Net effect of this phase's work on the backlog:
- **Every hard dependency the list cites is now Resolved** — B1, B2, B4, B5, B8, B13, B14, B15, B16, U3, U5, U7, T2.
- **#4 Shoe Codes is half built**: its stated core gap ("a seed that is stored but not usable") was closed by B21.
- **#1 Decision Fork's** hardest component — exact deck reconstruction — now exists **and is tested**; its storage
  premise changed from a 792 KB array to ~16 bytes.
- **#6 Bankroll Chart** lost its only trap (`bankrollAtShoeEnd` = 0 for legacy profiles is moot after the history
  reset) and gained session-scoped series from U12.
- **Stale in the doc:** "two live copies of `Serialization.hpp`" (B15 removed the `src/` copy), the instruction to
  delete `reconstructDeckAtRound()` (B16 already did), and the additive-schema guidance (broken deliberately today).
- **New constraint the seed creates:** `std::shuffle` draws through `std::uniform_int_distribution`, which is
  implementation-defined, so a shoe code is portable only within one standard library. **The fix is nearly free while
  history is empty and costs a silent-corruption migration after it is not** — a now-or-never window opened by today's
  wipe.
- **Still unbuilt and blocking five features:** `Game::persistsProgress()` — zero hits in the tree.

**Suite 345/345**, clean at `-j4`. Saves dir stays empty across suite runs (hermetic).


### 2026-11-12 (fourth round) — shuffle made seed-portable; hard-coded names removed; B23 found and closed; schema policy set

**Three pieces of work, one defect found.**

**Shuffle determinism (`IDEAS-REVIEWED.md` §B.1, acted on the same day it was raised).** `Deck` used `std::shuffle`,
whose swap sequence is specified by the standard but which draws indices through `std::uniform_int_distribution` —
whose algorithm is **implementation-defined**. A recorded `shuffleSeed` therefore pinned a shoe only within one
standard library. Both shuffle sites now call a local `shuffleShoe()`: hand-written Fisher-Yates drawing indices
straight from `std::mt19937` with rejection sampling. The sequence is now fixed by this program. **The timing
mattered:** history was wiped earlier the same day, so no existing shoe order had to be preserved. Doing this after
the player accumulates shoes means every pre-change seed silently describes a different shoe. Frozen by **#18**
`[Golden]` (first eight cards + cut-card index for seed `0xC0FFEE`), verified identical across 20 runs.

**Hard-coded names removed → B23.** All four `Player("William")` sites now pass `Constants::DEFAULT_PLAYER_NAME`,
and two stale comments that cited the old name as an example were reworded. Removing them exposed **B23**: the loading
constructor never synced the seat's display name from the profile, so the screen showed the hard-coded name on every
launch while the file held the entered one. U7's screen, gate and persistence were all correct — the defect sat in the
half of the round-trip no test asserted. **#312** confirmed red before the fix (`"Player" == "Ada"`).

**Schema policy recorded** (answering `IDEAS-REVIEWED.md` §G.1, now closed): future features will add profile fields;
write unconditionally, read with `j.value(key, default)`, never keep a reader for a field that is no longer written,
and bump-and-wipe when a field's *meaning* changes.

**Suite: 345 → 349**, clean at `-j4`. The shuffle change is the risky one for the suite — B18's seeded tests
assert distributional properties, and a new shoe order can fail them deterministically. All passed; the B18 soak rule
in the handoff ("100+ runs, never one green run") is the reason to be suspicious of that result, so treat the first
`-j8` soak after this commit as the real confirmation.

**Standing lesson, now three instances in one day:** `shuffleSeed` (never assigned), `isContinuation` (never read,
never serialized), and the seat display name (never synced). All three were fields whose name and comment described
behaviour the code did not implement, and all three survived because the tests asserted the *happy* half of a
round-trip. When adding a field, assert **both directions** and assert the value a *consumer* reads.

### 2026-11-12 (fifth round) — Daily Challenge shipped; B24 found and closed; menu navigation made drift-proof

**Daily Challenge shipped** (the code half of `IDEAS-REVIEWED.md` §E's #4-adjacent work, plus the feature the developer asked for). New `include/DailyChallenge.hpp` / `src/DailyChallenge.cpp`: FNV-1a 64-bit date→seed, civil-date arithmetic written out in full, the fixed rule set, and the one-attempt gate as a pure function. `PlayerProfile` gains seven additive Daily fields and the streak state machine; `SessionLifecycle::startDailySession()` builds the seeded shoe with an ephemeral seat; `Game::finishDailyShoe()` books the run and stops. On screen: a **Daily Challenge** row on the main menu directly under Play Game, showing the streak, and a banner over the play screen.

**B24 found and closed** — see §11. The Daily's own schema test is what found it, and it is a *pre-existing* data-loss bug: one wrong-typed field in a save file relocated the whole profile. Fixed for every top-level field, with the nested-object limitation stated in §5.

**Menu navigation made drift-proof.** `InputHandler::navigateMenu()` was a hand-written switch over every option in both directions, with `default:` arms that silently swallowed anything new. That is the mechanism by which Achievements / Custom Game Rules / Statistics were once unreachable by arrow keys — the bug test #17 pins. Adding a row to `mainMenuItems()` would have left the Daily in exactly that state. Navigation is now index-driven off `mainMenuItems()`, the table that already drives rows, hover bands and clicks, so a new menu option needs one edit, not five. The navigation test now asserts the expected order **against the table itself**, so the test cannot go stale alongside the table.

**Two defects caught during construction, both recorded because both are the same lesson.** (1) The FNV-1a offset basis was first written with a **dropped digit** (`1469598103934665603` for `14695981039346656037`), producing a perfectly deterministic hash that was not FNV-1a. It was caught by checking against **published vectors** — a golden test generated from the code's own output would have frozen it as correct, which is the argument for computing golden values outside the build. (2) The one-attempt gate's fields existed before the gate did; wiring it meant adding `dailyActiveDateKey`, because resuming a shoe needs to know which day it belongs to. Both are the standing lesson again: a field whose name describes behaviour the code does not implement.

**B25 found and fixed — session-kind flags outlive their session.** `tournamentActive_` was set by
`startTournamentSession()` and cleared by **nothing**, so tournament → quit to menu → Play Game ran the
"ordinary" game with tournament AI advice (`Game.cpp:1432`), the tournament's escalating minimum bet and
`finishTournamentShoe()` at the shoe boundary. The Daily arrived with the identical defect on
`dailyActive_` — the next ordinary game would have shown the Daily banner and booked a Daily result for
ordinary play — and it was caught before shipping. Fixed as the **rule, not two patches**:
`SessionLifecycle::beginExclusiveSession()` clears every session-kind flag and each table-building entry
point calls it before claiming its own. Locked by the `[B25]` cases, all confirmed red before the fix.

**Suite: 349 → 378**, clean at `-j8`, with a 45-run soak running at commit time (an earlier 30-run soak
showed one failure at run 27, and the build was being replaced mid-soak at that moment — which makes it
unattributable rather than cleared, so the clean soak is the one that counts). The `[Daily]` suite is 25
cases / ~175 assertions plus 3 `[B25]` cases, all headless; the session cases run under `IsolatedHome`
(B17) because `startDailySession` and `commitDailyResult` write the real profile path.

**Not built, recorded deliberately:** the Daily's *comparison* half. "Your result vs the original result" needs a ghost (#9) to race, and there is no server to rank against. What shipped is the shoe, the gate, the streak and the practice replay. `persistsProgress()` (§E) was **not** needed: the ephemeral seat covers the Daily, and the predicate is still owed to the features that run on the *live* `Game` — sim, fork, tutorial.

### 2026-11-12 (sixth round) — per-mode shoe history (MS1) shipped; the §10 #1(b) follow-up closed; B26 found by writing its test first

**What landed.** Daily and tournament sessions used to record **nothing**: at the shoe boundary the record
went into the ephemeral seat's in-memory profile and was discarded with the seat. They now record full
round + shoe records, in **separate vectors**, so career progress is untouched. The reasoning is in §5's
new decision bullet; the short form is that career stats are *derived* from `longHistory`, so "record it"
and "don't count it" cannot coexist in one vector, and the 100-shoe cap is destructive (it evicts the
oldest shoe into the rollup and erases the record), so a shared vector means a month of Dailies erases a
month of real shoes and leaves only a sum. `ShoeMode` + the `addShoeRecord()` router make the separation
structural rather than a convention. Readers shipped with the writers (Replay source switch, Tournament
menu row) so the new fields are not the next B21/B22 zombie.

**Three things the docs did not know, found by verifying rather than trusting.**

- **The tree did not compile.** A second, bodyless `inline void to_json(json&, const RollupCarry&)`
  signature sat above the real one in `include/Serialization.hpp`. Caught by running a build before
  writing anything, not by reading the diff.
- **B26 — the B24 guard was dead code.** The nested-read guard in `from_json(ShoeRecord&)` was added
  *below* the unguarded `j.at("rounds").get_to(s.rounds)` it was written to replace, so the throwing line
  still ran first and a shoe record with no `"rounds"` key still destroyed the whole profile. The comment
  said the hazard was "closed at this site". **A guard placed after the statement it guards is not a
  guard** — verify the order, not the comment. Found by writing the test first: it went red with
  `[json.exception.out_of_range.403] key 'rounds' not found`, then green when the line was removed.
- **Two of the new tests asserted against the wrong contract, and one was vacuous.** The career branch of
  the router **overwrites** `record.rounds` from the profile's `currentHistory` (live play appends rounds
  there), so a test that hands `addShoeRecord()` a record with pre-filled rounds gets them discarded —
  the career case must drive `addRoundRecord()` first, the contract `test_history_rollup.cpp:101` already
  documents. `mostHandsWon` is a per-**shoe** total (`handsWonInShoe` sums the whole shoe), so the
  expected value is `handsWon * rounds`, not `handsWon`. And **`shoesFinished` is not record-derived** —
  it is incremented live at `Game.cpp:1753` — so `careerStatsFromHistory()` always returns 0 for it and
  `CHECK(derived.shoesFinished == 1)` can never pass while `CHECK(... == 0)` proves nothing. Both
  `shoesFinished` assertions on derived stats were removed; the fields asserted are the ones the
  derivation actually produces.

**Verification.** Suite **378 → 395**, all green at `-j8` (17 new: #314, #380–#395). Clean configure +
build from scratch into a fresh directory: exit 0 (two new test TUs were registered in `CMakeLists.txt` —
`test_shoe_mode.cpp` was written but **never registered**, so it was not being built or run at all).
Hermeticity re-checked the B17 way: the developer's real profile mtime predates every suite run, and the
saves dir stays empty across them. The tournament producer was verified end-to-end from its own log lines
(`Tournament stage 1 shoe recorded: shoes 1, best bankroll 2400, most hands won 18, best finish 1, runs
completed 0` → `stage 2 … (run complete) … runs completed 1`).

**Verified on screen.** `tools/visual_check/check_mode_history.py` (new) runs the real binary under Xvfb with a
seeded profile containing all three histories, and prints PASS/FAIL. It confirms the menu rows read
`Daily Challenge   (streak 5)` and `Tournament Mode   (2 runs, best stage 4)`, that the history-list title
names the source (`Review History - Tournament - Select a Shoe`, over the two seeded tournament shoes), and
that `Tab` switches **which history the list shows** — measured on the title strip, not by eye: Career→Daily
**4101**, Daily→Tournament **4391**, Tournament→Career **3626**, against a **0**-AE no-key re-capture of one
state (the control that makes those non-zeros mean something — README trap 3). The third `Tab` reproduces the
first Career frame pixel-for-pixel, so the cycle wraps instead of drifting. **ALL PASS.**

**Two traps this script found while being written, both recorded in `tools/visual_check/README.md`.**
(1) Its first seed wrote round records with four of `RoundRecord`'s six fields; `from_json(RoundRecord&)`
reads **all six** with `j.at()`, so the load threw, `PlayerProfile::load` relocated the profile and started
fresh, and the app opened on the **name-entry screen** — every crop in the run compared **0** against an
unrelated screen. That is B24's *stated* limitation (the `jsonOr*` guards cover top-level fields; nested
`RoundRecord` / `HandOutcome` reads are still strict) showing up as a plausible screenshot, not a crash.
(2) The stability control pressed `Tab` before re-capturing "the same" state — but `Tab` from Career goes to
**Daily**, so the check was comparing Career against Daily. The control must press **no** key.

**Still unbuilt, as before:** `persistsProgress()` — the Daily and tournament did not need it (ephemeral seat
+ narrow commit), and it is still owed to the features that run on the *live* `Game` (in-game drills, sim,
fork, tutorial).

### 2026-11-12 (wrap-up) — `IDEAS-REVIEWED.md` re-verified for the ideas phase; eight stale citations corrected, one of them false

Phase 0.4 closed and the ledgers were prepared for feature work. The rule this phase keeps enforcing — *re-verify, do
not trust the table* — was applied to the ideas ledger itself, and it failed exactly as the rule predicts.

**Eight of `IDEAS-REVIEWED.md` §F's rows were stale; one was flatly false.**

- **`Player("William")` hard-coded — "four sites"** was listed as live with specific line numbers. `grep -rn
  'Player("William")' src include` returns **zero matches**: B23 removed all of them on 2026-11-12, and the sites now
  pass `Constants::DEFAULT_PLAYER_NAME`. The dependent claim in §C #10 — "the player has never had a name entry path",
  plus the advice to "split the name-entry half out as an S" — was downstream of the same stale row, and is now spent
  work, not available work. **A stale table row propagated into a build-order recommendation.**
- The `GameRecord.hpp`, `Serialization.hpp`, `Game.cpp`, `SessionLifecycle.cpp` and `Deck.cpp` citations had all
  drifted under the Daily-Challenge and MS1 edits (e.g. seed fields `178-193` → `202-210`; `Deck.cpp:34` is now a
  closing brace). Every one was re-derived from source, not adjusted by arithmetic.
- Two rows were imprecise rather than wrong: the shoe-creation sites are **five** (four fresh + the continuation), not
  two; and the continuation-reseed row now cites `Deck.cpp:139-141`, which **confirms §B.2** — a continuation shoe's
  order is not described by the recorded seed.

**New content recorded for the ideas phase.** §A gained a row for **mode** (nothing in `IDEAS.md` anticipates it:
every history-reading idea reads one list as if it were the whole history). §B.3 now distinguishes the two persistence
gates MS1 proved — blanket `setPersistable(false)` vs the narrow commit — and states that `persistsProgress()` is the
generalisation of the first, owed to features running on the *live* `Game`. §C #6/#7/#9/#10 and §E updated for MS1's
effect. §G item 3 ("is the Daily wanted?") is closed — it shipped and immediately surfaced B24 and B25 as a test
surface — and a **new §G item 6** is opened: U12's "session" means *one open play window* (§10 #9a) while MS1's
per-mode history means *a capped list across windows*. Both are now in the product; a chart tab offering "session" and
"Daily" as sibling options is offering two incommensurable things. **Decide that vocabulary before building #6.**

**Ledger state for the next round.** `NEXT_STEPS.md` carries a new **"Opening phase 0.5"** paragraph; the
handoff prompt's Step 0 is pre-filled for the ideas round, its reading order now puts `IDEAS-REVIEWED.md` ahead of
`IDEAS.md`, and its guardrails replace "no new features" with the feature-phase discipline while keeping every
technical guardrail (schema policy, mode-awareness, `persistsProgress()`, B17/B18 test rules). Suite **395/395**;
HEAD `cfdf718`.

**The lesson, stated for the next phase:** a `file:line` citation in these documents has a **half-life of one
feature** — eight rows drifted in a single day. Prefer naming the function over the line, and re-verify before
building on any citation, especially one that appears in a recommendation rather than a defect report.

---

## 2026-11-12 (ideas round) — `IDEAS.md` #6 built: the **Progress** dashboard tab, and **U14** found by screenshot

**What shipped.** A fourth dashboard tab, `StatsDashboard::Tab::Progress` (**appended** to the enum, so the existing
three tabs keep their numeric indices and only `advanceTab()`'s wrap endpoint moves). Top chart: bankroll at shoe end
across shoes, for the selected history, with the drawdown shaded below the **running peak** — the same base as
`ComputedStats::maxDrawdown`, so the chart and the Overview number cannot disagree on screen. Bottom chart: the live
per-round curve of the current shoe or session. Career / Daily / tournament shoe records feed it
(`SessionLifecycle::startStatsSession()` → `setProgressData()`), all three at once, and the tab **names the one it
drew** — because career `longHistory` is Regular-only, a chart that silently read `getLongHistory()` alone omits Daily
and tournament play.

**§G #6 decided as part of this, not after it.** The two axes are **separate controls**, never one list:
**Source** (Career / Daily / Tournament — a recorded history, `Up`/`Down`) and **Scope** (Shoe / Session — one open
play window, `S`). The vocabulary question §G #6 opened is closed: they are on independent keys, the tab bar never
offers them as siblings, and each chart's title strip names its own axis. Locked headlessly by
`tests/test_progress_tab.cpp` ("the scope axis is independent of the source axis") and on screen by
`tools/visual_check/check_progress_tab.py` (`Down` moves the top title and leaves the bottom one at AE 0; `S` moves
the bottom and leaves the top at AE 0).

**New pure module.** `include/ChartPrimitives.hpp` / `src/ChartPrimitives.cpp` — `frame`, `range`, `scaleY`,
`polyline`, `runningPeaks`, `drawdownBands`, `bucketExtremes`. It includes no SFML window type and takes no `Game&`,
so scaling, downsampling and layout bounds are all testable headlessly (`tests/test_chart_primitives.cpp`): no
division by zero on an empty/flat series, bucket maxima/minima preserve the true extremes, the two chart bands are
disjoint and inside the frame at 1600×900, 1280×720 and 900×560. `sf::Vertex` is an **aggregate in SFML 3** — there is
no `(Vector2f, Color)` constructor, so vertices are brace-initialised.

**Not built, recorded deliberately:** the proposal's hover-a-point → that round's cards, click → jump into Replay, and
the `edgeSeries` overlay. All three need an input/hit-test layer on the chart that this pass did not build; the charts
are static. The pixel budget (240) is wired, so the downsampling the proposal asked for is real, not aspirational.

**U14 — the dashboard's coordinate basis (Resolved, §11 row).** The screenshot harness found that `StatsDashboard`
laid out against `window.getSize()` while drawing into the fixed 1600×900 `gameView`. Window pixels and world units
coincide at exactly one size, so at 900×560 the entire panel drew at 56% scale into the top-left of the window with
394px of backdrop to its right. `GameRenderer.cpp`'s U11 rule says the opposite in its own header comment, and the
menu/achievements/rules/pause screens were moved onto it; the dashboard never was. Fixed with `worldDrawSize(window)`.

**The harness lesson, and it is the fifth instance of the same trap:** my first version of
`check_progress_tab.py` cropped in **window pixels**, which is the same coordinate-basis error as the defect it was
testing. At 1600×900 that is harmless (the two coincide), so 11 checks passed and were meaningless as evidence about
other sizes; at 900×560 it "failed" by measuring the panel's own bottom edge, and its 1280×720 passes were vacuous.
Crops are now world-space regions mapped through `resizeView`'s letterbox. Two more traps hit while writing it: the
active tab's underline reaches within 6px of the right edge **by design**, so a right-edge crop that includes it
reports an overflow that is not there; and the tab underline's y is `tabTop + text bounds height`, i.e. font metrics —
so the coordinate-basis probe uses the footer hint at world `h − 24` instead, which is 191px apart under the two bases.
**Every check was verified non-vacuous by restoring the pixel basis and watching 4 of them go red.**

**Suite: 395 → 416** (+21: 12 geometry, 6 tab/state, 3 label/populated probes). One pre-existing test was **updated,
not deleted**: "tab cycling wraps Overview→Hands→Profits→Overview" asserted a three-tab cycle; its contract is
"cycling wraps in both directions and visits every tab", so it now asserts the four-tab cycle and the new wrap
endpoint.

---

## 2026-11-12 (release round) — **B27**: a Windows release was blocked by test code it never runs

The `v*` release run died on `D:\a\Quantum2\Quantum2\tests\test_support.hpp(7,10): error C1083: Cannot open include
file: 'unistd.h'`, and the log's own first lines show `Blackjack2.vcxproj -> ...Blackjack2.exe` — **the shipped
executable built fine**. The release job builds *every* target, and `test_support.hpp` is included by ~25 test TUs, so
the test binary's POSIX-only HOME isolation (`<unistd.h>`, `::getpid`, `::setenv`, `::unsetenv`) took down a job whose
only job is to zip an `.exe` and its DLLs. **No test has ever run on Windows.**

Two defects, so two fixes, and the workflow fix is the one that matters most:

1. **`release.yml` now builds `--target Blackjack2`** in both the Windows and macOS jobs. A release must not depend on
   the test binary; `ctest` stays on the Linux CI job, where the suite is hermetic.
2. **`test_support.hpp`'s entire POSIX surface is three calls**, now behind `process_id()` / `env_set()` / `env_unset()`
   (plus `env_get()`, so MSVC's C4996 on `std::getenv` is silenced in one place), with `<process.h>`/`<stdlib.h>` under
   `_WIN32` and `<unistd.h>` under `#else`.

**How the Windows branch was verified without MSVC:** the shim block was extracted from the real header (not retyped)
and compiled with `x86_64-w64-mingw32-g++ -std=c++20 -Wall`, which defines `_WIN32` and resolves `<process.h>`,
`<stdlib.h>`, `_getpid` and `_putenv_s`; the POSIX branch compiles and runs. mingw's CRT provides the same MSVC CRT
names, so this is strong evidence and **not proof** — MSVC is not installed on this machine.

**The limitation no shim can remove, stated plainly:** `Player::getSavePath()` resolves `$HOME` and falls back to a
**relative** path when it is unset, which is exactly what happens on Windows. So on Windows the isolation guard
compiles and redirects a variable the product never reads, and the profile-writing tests would write into the build
directory. The suite is **hermetic on POSIX only**. Making it hermetic on Windows means giving the product a real
per-OS save-path resolver (`%USERPROFILE%` / `SHGetFolderPath`) — a product change, out of scope for a build fix, and
recorded here as the reason `ctest` does not run on Windows.

**Warnings.** The narrowing sites the log named are now explicit casts with no behavior change:
`StrategyTrainer.hpp:43` (double→float return), `DailyChallenge.cpp:32` (the C4146 — unary minus on unsigned, from
Hinnant's `civil_from_days`; rewritten as `(mp < 10) ? (mp + 3u) : (mp - 9u)`, same values, no wraparound),
`HandEvaluator.cpp:26/27/150`, `Game.cpp:731`, `Player.cpp:295/296` (the 3:2 blackjack payout truncation is now
*spelled*, which is the money decision it always was), `InputHandler.cpp:341`, `Replay.cpp:897/923`,
`ReplayView.cpp:123`, `GameRenderer.cpp:515/809`. **Deliberately not touched:** `GameRenderer.cpp`'s twelve
float→`unsigned int` font-size sites and the `[=]`-capture deprecations. Casting a font size is a *visual* change, and
there is no Windows visual harness — that is a U-series task with a screenshot, not a warning fix. Suite unchanged at
**416/416**.

## 2026-11-12 (ideas round, second pass) — the two ideas documents merged into one; `IDEAS-REVIEWED.md` deleted

**What landed.** `IDEAS.md` is now the **single feature ledger and the source of truth for it**, with the review
layer's content absorbed and every trace of the review's running commentary removed. `IDEAS-REVIEWED.md` is deleted.
The merge was partly done when this pass opened; this is what was finished and verified.

- **One structural defect in the half-finished merge, found and fixed.** `IDEAS.md` #1's implementation sketch was cut
  mid-sentence — the `deckStateAtDeal()` bullet ended at "then drop the" — and its three continuation bullets had
  landed **inside #5's "The experience" section**, separated from their parent by three blank lines. The fragment is
  back in #1's sketch, #5 is clean, and six stray multi-blank runs across the file were collapsed.
- **No review residue.** `grep` over `IDEAS.md` for `IDEAS-REVIEWED`, "this review", "MS1", "the doc says",
  "was stale", "no longer applies", "supersede" and the 2026-11-1x date stamps returns **zero** hits. The document
  describes the current tree and never its own previous state.
- **The reference table re-verified row by row against source**, at HEAD `8a1ae19`, suite **416/416** (configure +
  build clean, `ctest -j8` 100%). Checked: `GameRecord.hpp` shoe identity (`:191` `isContinuation`, `:197` `mode`,
  `:199` `completed`, `:200` `bankrollAtShoeEnd`, seed block `:202-217`), `ShoeMode` (`:179`), `ModeStats`
  (`:250-256`) and `handsWonInShoe` (`:260`), `recentDeviations` (`:56`, cap `Game.cpp:1193-1195`, cleared
  `HandEvaluator.cpp:194`), `PlayerProfile.hpp:74-80`, `PlayerProfile.cpp:95/:116/:140`, `Deck`'s seed seam
  (`Deck.cpp:30/:67/:72-86/:83`, `Deck.hpp:36`), the continuation reseed (`Deck.cpp:101/:139`), the cut card and B8
  guards (`:168/:174-182/:177`), the five shoe-creation sites (`Game.cpp:483-484`, `:1639-1640`;
  `SessionLifecycle.cpp:67-68`, `:245-246`, `:382-383`), `Constants.hpp:136/:149/:156/:163/:214/:217`,
  `persistsProgress()` (`Game.hpp:297-298`, field `:538`, consulted at `Game.cpp:272/:283/:460/:501` and
  `HandEvaluator.cpp:300`), `HUD.hpp:96-97/:175-176`, `BasicStrategy.hpp:22/:39/:53`, `StrategyTrainer.hpp:51`.
  **One row corrected:** `StatsDashboard::Tab` is `StatsDashboard.hpp:28-34`, not `:27-33` — the old range started on
  the comment line above the enum.
- **Claims the merge had already retired, confirmed against the tree:** `Game::persistsProgress()` **exists**
  (`Game.hpp:297-298`, locked by `tests/test_persists_progress.cpp`), so the review's "unbuilt prerequisite blocking
  five features" is closed; `src/Serialization.hpp` does not exist (one copy, in `include/`);
  `reconstructDeckAtRound()` has zero references; `Player("William")` has zero sites. The review's §G.1–§G.4 are all
  closed, which is why they read as rules and status lines in `IDEAS.md` rather than as open questions.
- **Pointers repointed, none left dangling.** `NEXT_STEPS.md`'s "Opening phase 0.5" paragraph, this file's §12, §5's
  schema-policy bullet and the §11 B22 row, and the handoff prompt's state summary, Step 0 prefill, Step 1 reading
  order and citation guardrail all point at `IDEAS.md`'s own sections — rules 1–8, Build order, Verified reference
  table, Open decisions. Five source comments that cited the review's section numbers (`Game.hpp`,
  `StatsDashboard.hpp`, `InputHandler.cpp`, `test_persists_progress.cpp`, `test_progress_tab.cpp`) now cite
  `IDEAS.md` rule 5 / #6. Comments only; suite unchanged at **416/416**.
- **Stale state in the handoff prompt corrected while there.** It prefilled "HEAD `cfdf718`, suite 395/395" and
  offered `persistsProgress()` and #6 Bankroll Chart as open flagship choices. Both have shipped; the tree is
  `8a1ae19` / **416/416**.
- **Deliberately not rewritten:** §13's own dated entries keep their wording where they *narrate* the 2026-11-12
  review, because they are the record of what happened that day, not live pointers. Only live pointers were moved.

---

## 2026-11-13 (U3/U11 round) — the U3 + U11 on-screen evidence was **void**; the instrument, not the code, was fixed

**What was found, and how.** The handoff asked for U3 (Achievements + Game Rules reflow) and U11 (hover/click
basis drift) to be worked with a `*ForTest()` layout accessor plus a 900×560 screenshot. Both were already
**Resolved** with tests (#317–#325) and a claimed on-screen pass, so the work was to *re-derive* the evidence.
Deriving it is what found the defect: `tools/visual_check/harness.py` navigated by **hard-coded row pixels**
(`click(w, 450, 286)  # drawn Achievements row = 460*560/900`). `mainMenuItems()` gained Daily Challenge and
Tournament since that script was written, so **`460` is Tournament**, and the shots named
`12a_achievements_900x560` — the U3 evidence — photographed the **tournament** screen. The §11 U-row's
"verified on screen" claim for U3 and U11 was therefore unsupported; U1, U2 and U6's claims are unaffected
(their crops do not depend on the menu row table).

**Three coordinate errors in one script, all the same class as the defects it was checking.** (1) Row pixels
authored against an 8-row menu. (2) A world→screen mapping of `y * winH / 900`, which treats the world as the
window: `resizeView` keeps the view at a fixed 1600×900 and letterboxes its *viewport*, so at 900×560 the true
pixel for world y 500 is **308**, not 286 — the harness landed on the intended row for one row by arithmetic
coincidence. (3) A "stale basis" control that measured the harness's own wrong mapping instead of the pre-U11
code's basis (raw window pixel vs world row y).

**What shipped.** A seam, not a test: `include/LayoutDump.hpp` + `main.cpp --print-layout[=WxH]` print one
line per drawn row (`section \t index \t key \t y-in-world-units`, `index -1` = title/footer markers) from the
tables the renderer and the hit-tests read; `harness.py` gained `layout()` / `row_y()` / `world_to_screen()`
(the letterbox math) / `win_size()` and navigates **by row name**; `tools/visual_check/check_u3_u11.py`
measures U3 + U11 into PASS/FAIL. `PresentationLayout::kListFooterGap` was hoisted from two function-local
constants to namespace scope so the harness can assert the **measured** gap honours the promised one.
`tests/test_layout_dump.cpp` (**#417–#424**, 8 tests) locks the dump to `mainMenuItems()`,
`pauseMenuItems()`, `gameRuleRows()`/`gameRulesLayout()`, `achievementListLayout()` and `mainMenuRowYAt()`,
asserts every `MenuOption` appears exactly once, that a name lookup does **not** land on 460 (the stale-pixel
regression), that rows scale by `worldH/900`, and that the Achievements clip bites at a 420×300 world.

**Measured, on screen, at 1600×900 / 1280×800 / 900×560 — `check_u3_u11.py` 38/38.** U11: hovering a row
changes 2,430–10,075 px in its own slot and **0 px** in every neighbour's; the pill's centre lands on the
clicked row centre with an offset of **−0.6…−1.1 world px**; the pill measures **37–38 px** on a **40 px**
pitch, so it fits its slot and cannot reach a neighbour's glyphs. The drift control: raw window pixel 460 —
the value the old code wrote to mean Achievements — is world y **525** at 1280×800 and lights **GameRules**
(AE 6247), and world y **770** at 900×560, where it lights **nothing**. U3: Achievements draws 12 rows, last
at world y 756, footer at 872, measured ink gap **78–85 px** with the footer's ink **4–7 px** from the
layout's world y; Custom Game Rules draws 7 rows, last at 474, footer at 774, gap **279 px**, delta **+3** —
both lists at both window sizes. The `12a` shot now carries the Achievements title (389 gold px, identical to
the verified shot), which is what proves the navigation lands.

**Two measurement rules found by measuring, not by reading.** (1) **The crop must be a row's SLOT, not its
hover BAND.** The first version cropped `RowBand{y, 30, 250}` (60 px tall on a 40 px pitch) and reported
"hovering Achievements changes 1,809 px of Tournament" — 9 false failures. The band overlaps its neighbours
**by design** (nearest centre wins, so clicking stays unambiguous); the pill is 38 px and sits inside the
40 px slot with 1 px to spare. Cropping `pitch/2` about the centre gives the clean 0-px neighbour result.
(2) **A diff-based check needs a liveness assertion.** A run of the script produced 32 failures of the form
"changed px = 0" because a second instance of the same script was capturing the same display (README: run
them one at a time) — every number is a diff, so a dead window is indistinguishable from a fixed app. The
script now asserts the baseline carries menu ink (5,092–13,524 non-backdrop px) before trusting a zero.

**Claims corrected.** §11's U-row now says plainly that the 2026-11-09 U3/U11 evidence was void and carries
the new numbers; §11's header records the re-derivation; §5 gained the harness-seam decision; §8 gained the
`--print-layout` rule; `tools/visual_check/README.md` gained a `--print-layout` section (no row-pixel
literals, slot-not-band, liveness) and the script's table row, and its `harness.py` row no longer claims the
U3/U11 measuring. **The U3 and U11 fixes themselves needed no change** — the code was already right; the
instrument was not. Recorded, not fixed: the Game Rules list is top-heavy (rows end at world y 474, footer at
774 — a 279 px gap). That is a cosmetic imbalance, not an overlap, and closing it is layout polish, not a
defect; it is noted here so the number is not mistaken for a measurement error.

**Verification.** Configure + build clean (the pre-existing implicit-`this` deprecation warnings only). Suite
**416 → 424** (+8, `tests/test_layout_dump.cpp`), **424/424** at `-j8`, and the gate's soak run: **10 × `-j8` =
10 clean / 0 failing, every run 424/424**, with the developer's real profile md5 identical before and after
(`63a80b31…`) — hermeticity intact. `check_u3_u11.py` re-run from the committed tree: **38/38** again.
`harness.py` re-run end-to-end with name-driven navigation: all 14 shots captured, temp `$HOME` used, real
profile untouched.

**Same round, docs tooling:** added **`.summaries/0.4/ideas_handoff_prompt.md`** — the feature-round twin of
`handoff_prompt.md`. Same Step 0–4 shape, same verification gate, pointed at `IDEAS.md`: the eight inherited rules
first, a fill-in Step 0 prefill, and a **prefill-per-idea table** (per idea: the focus line, the rules it inherits, the
Open decision that blocks it, the first test that must go red, and whether it draws anything) so one paste starts any of
the ten ideas without rewriting the prompt. It encodes the feature-specific constraints the 0.4 rounds earned: the
byte-identical-profile test for the five ideas that run on the live `Game`, mode-named history reads through
`HistoryBrowser`, the schema policy with the nested-read trap, the seed seam for new RNG, world-unit layout, the
`--print-layout` / slot-not-band / liveness rules for on-screen checks, the "refuse a continuation shoe" constraints,
and the cheating-lens labelling rule. §12 gained its bullet (and its heading, "these two files", was stale — now
"these documents"); `NEXT_STEPS.md`'s handoff note and `handoff_prompt.md`'s opening line point at it.

### 2026-11-13 (second round) — the 0.5 slate is set; **#7 becomes Achievements *and* Challenges**; **#8 becomes the Practice Tool**; **U15** opened by reading the harness against the dump

**The slate (docs-only round; no code changed).** #5, #9 and #10 are **postponed** with their design text intact —
only their status changed — and the entries now say what is banned ahead of them, because "we'll need it later" is how
a postponed feature arrives early. #1, #2 and #3 are **approved, one at a time**. **#4 (the shoe-code half) and #6's
remainder (the chart hit-test layer) go first**, both because they are partly built and because both are S. The
sequence, the per-idea status lines, the **Build order** table, the **0.5 slate** column in the summary table and
`NEXT_STEPS.md`'s opening paragraph now all agree:
**#4 → #6 remainder → #3 → #1 → determinism harness → #2 → #8 → #7**.

**#7 — the distinction is the feature.** The earlier framing ("achievements *become* a challenge framework") is
dropped and the entry rewritten: the twelve achievements stay exactly as they are, and challenges are a **constraint
chosen and played under**, **all-or-nothing**, hard by being difficult in one shoe or by being a streak one bad hand
ends, with **no progress bars** (that is the achievement side's shape). Written into the entry as rules: never
renumber the persisted achievement ids; **no challenge inside the Daily**; a constraint shoe is **tagged in its
record** and does feed the career aggregates; the constraint is a `GameRules` **value**, never a widening; the streak
break is evaluated at the boundary, once, and a continuation shoe is not a new shoe; the near-miss summary is computed
from the **record**, because the live accumulators are reset before the summary draws (the B26 order shape). The
implementation sketch puts the evaluator in a **pure** `include/Challenge.hpp` beside `AchievementManager`, and names
the test that matters most: **the constraint reaches the table** — assert the game refuses the disallowed action,
because a constraint that is only a label is the failure mode this feature will ship by default.

**#8 — verified against source before writing it down.** The menu label is `"Practice Basic Strategy"`, set in the
menu-label switch in `src/GameRenderer.cpp` (`case MenuOption::StrategyTrainer:`) — that string becomes **"Practice
Tool"**, and it is the only thing the rename touches: `MenuOption::StrategyTrainer`, `AppMode::StrategyTrainer`, the
row's geometry entry in `mainMenuItems()` (design y = 420 of 900) and the `--print-layout` key `StrategyTrainer` are
all enum-keyed, which is exactly why the visual-check scripts survive the rename. The trainer's own header already
states it "deliberately does NOT touch PlayerProfile", and today the menu row calls
`startSession(deckCount, secondsPerSession)` immediately — so the chooser must insert a screen **before** that call,
and the counting branch inherits `persistsProgress()` plus the byte-identical-profile test. The count-only drill is
absorbed as the **Counting** branch (mask over `HUDState`, scored on bet-to-edge correlation); the open question
recorded is whether that branch is a state inside the tool or a new `AppMode`.

**U15 opened — the harness lesson repeated, one file over.** Scoping the rename meant checking what the scripts key
on, and the binary's own dump answered it in seconds. `tools/visual_check/check_menu.py` hovers
`motion(w, 800, 460)` at 1600×900 with the comment "Achievements (row 6)" — at that size window pixels and world units
coincide, and the dump puts **Tournament** at 460.00 and Achievements at 500.00. Its second hover,
`motion(w, 450, 286)` at 900×560, is a **window-pixel** literal on a script that draws into a letterboxed 1600×900
world: `harness.world_to_screen` (scale 0.5625, offset 26.875) maps it to **world y ≈ 460.6**, which is below the last
menu row (Statistics, 360.89) — it highlights nothing. The script also asserts nothing: two screenshots and
`return 0`, so it cannot go red, which is exactly why the stale coordinates survived. `check_mode_history.py`
hard-codes `ROW_TOURNAMENT_Y = 460` — right today, stale the moment a row is inserted. Recorded as **§11 U15** with
the fix (resolve rows by name through `harness.layout()`/`row_y()`; give `check_menu.py` real PASS/FAIL assertions),
scheduled **before** the first feature round that draws a screen. Note `harness.py`'s own comment already records the
same trap for `460` at 900×560 ("world y 770 — below every row, so it highlights nothing") — the lesson was written
down in one script and the neighbouring script never adopted it, which is the argument for making the rule a shared
helper rather than a comment. The quoted numbers came from `Blackjack2 --print-layout=1600x900` and `=900x560` at HEAD
`5ec2ff7`.

**Docs touched:** `IDEAS.md` (status header, slate column, per-idea status lines, #7 and #8 rewritten end to end,
Build order, "If you only build three", the shared-seams paragraph, six new reference-table rows, Open decisions
rewritten to 12 with statuses, the footer); `NEXT_STEPS.md` (the slate, the two re-scopings, the U15 task);
`CONTEXT.md` §5 (the decision, with what was rejected), §11 (U15), §13 (this entry);
`ideas_handoff_prompt.md` (state block, per-idea prefill table, sequence). Suite untouched at **424/424** —
this round changed no code, and the numbers quoted above are from the binary, not from the docs.

### 2026-11-13 (third round) — #4's two blocking decisions answered; the **shoe-code codec** lands (#425–#435); suite 424 → 435

**The decisions (the user's).** Codes **leave the app**, by copy-paste: a friend pastes one and plays the same shoe.
And a code is **not a raw copy of the shuffle seed** — it distills the rule set, the game mode and the significant
initialization variables, so a new machine can set the game up from the code alone. Recorded in `IDEAS.md` #4 and
Open decisions 2 and 3, with the consequences I derived (the user has not been asked about these; overrule any of
them and the codec follows): the **shuffle is frozen** (a code is only as portable as `shuffleShoe`, so changing it is
a version bump with a migration, not an edit), the **player name and game speed are excluded** (privacy; a preference,
not a rule), a **Daily shoe refuses to encode** (rule 8 — the date is the seed, so a Daily code is a solved puzzle and
a way to hand out the day's shoe), and an **imported shoe runs as a non-career session** and is never bookable as a
Daily attempt (the code's mode field says how the shoe was *played*, not where the import *lands*).

**What shipped: the codec, as a pure module.** `include/ShoeCode.hpp` + `src/ShoeCode.cpp` +
`tests/test_shoe_code.cpp` — **tests first**: the build was red at *configure* (CMake refuses a source file that does
not exist), which is the honest red for a new module. Format v1: one unbroken **26-character** token, 23 payload
digits + 3 checksum, Crockford base-32 (no `I L O U`), payload bits `version 4 | mode 3 | decks 4 | shoeCardCount 9 |
rules 8 | players 3 | style 2 | bankroll 18 | seed 64`, then a stride-7-mod-23 digit scramble and an FNV-1a checksum
(the app's second use of FNV-1a, after the Daily's date seed — one hash in the tree, not two). `describe()` renders
one ASCII line for the entry screen. **11 cases / 5,176 assertions**, 10-run soak 10 clean, full suite **435/435**,
fresh-directory clean build exit 0.

**Two lessons the tests earned, and the numbers that prove them.**
* **No padding bits.** The first layout was 113 bits zero-padded to 115. The mutation test went red at **803/806**:
  the two padding bits are bits a single-character mutation flips **invisibly**, so three mutations decoded "cleanly"
  — a checksum that cannot see part of the code's last digit. Widening the bankroll field to 18 bits made the payload
  digit-exact (115 = 23 × 5) and every mutation visible; the test now measures **806/806** rejected.
* **A reversal is not a scramble.** The seed is 64 bits ending at the last payload bit, so it is *digit-aligned at the
  end of the stream*: reversing the payload digits left the whole seed readable **backwards** at the front of the code
  (`8WXCPAH8KH8214304TES932CPS` began with `128HK8HAPCXW8`, the seed's base-32 reversed). The "not the seed" test
  caught it on the first run; the stride-7 scramble scatters it, and the test now asserts that **no 8-digit window**
  of the seed's plain rendering appears anywhere in the code, forwards or reversed.
* **Non-vacuity proven, not asserted:** disabling the checksum comparison in `decode()` turns **#429 red**; restoring
  it goes green.

**Honest state: the codec has no call sites yet.** It is a new module the app does not use — the B21/B22 "zombie"
shape this project has been burned by. #4 is **not** done and is not shipped. Milestone 2 is the surface: show the code
on the shoe summary, a paste-in entry screen that prints the rejection reason, and the import path that runs the
decoded shoe with `persistsProgress()` false plus the **byte-identical-profile** test and the "never a Daily attempt"
guard, verified on screen with `check_shoe_code.py`. That is the half that can touch a profile; the codec touches
nothing — no window, no `Game&`, no filesystem, no RNG.

**Docs:** `IDEAS.md` #4 (the decisions, the format, the two earned lessons, milestone 2 as the remaining work) and Open
decisions 2 and 3 marked ANSWERED; `NEXT_STEPS.md` gained #4's fix/test/done-when section; `CONTEXT.md` §5 (the
decision, with what was rejected) and §13 (this entry).

### 2026-11-13 (fourth round) — **U15 deactivated**: the five hard-coded-pixel visual checks are retired, not fixed

**The user's call, verbatim:** *"first lets deactivate the tests that check for hard coded pixel values. We are
frequently adding new features that skew the stale tests and present false positive test failures we are chasing down
after every new feature. After these new ideas are implemented we can go through and reimplement the frozen tests. It
would give us an opportunity to revamp the test suite."*

**What was retired, and the literals that made it stale.** Five scripts in `tools/visual_check/` navigate by row
pixels copied out of `mainMenuItems()` at one moment: `check_menu.py` (window px `800,460` commented "Achievements
(row 6)" where the dump says **Tournament**; `450,286` at 900×560, a **window** pixel whose world `y` ≈ 460.6 is
below the last row, so it highlights nothing — and it asserts nothing at all), `check_u6.py` (`800,220` Play Game,
`800,360` pause Resume), `check_u12_click.py` (`800,220`; its pane rects are derived from `Constants::Hud` and are
sound), `check_mode_history.py` (`ROW_DAILY_Y 260`, `ROW_REVIEW_HISTORY_Y 380`, `ROW_TOURNAMENT_Y 460`),
`check_progress_tab.py` (`STATS_ROW_DESIGN_Y 580.0`). They are **moved, not deleted** — `tools/visual_check/retired/`,
each with a banner naming its own literals, plus `retired/README.md` carrying the rewrite's acceptance criteria
(resolve rows by name from `--print-layout` via `harness.layout()`/`row_y()`; assert, don't just capture; prove
non-vacuity; keep the no-key stability control; measure in world units at ≥2 sizes; one script per display instance)
and a per-script note on **what to keep** — `check_progress_tab.py`'s 21 world-unit/disjoint-band checks found U14,
and `check_mode_history.py`'s title-strip diff with its 0-diff stability control is the good kind of measurement.
Their path resolution was patched for the new depth (harness import → parent; `REPO` → one level up) and
`python3 -m py_compile` passes on all of them, so the rewrite starts from something that runs.

**What stayed live, and why it is not in scope.** `harness.py` and `check_u3_u11.py` resolve rows **by name** from
`Blackjack2 --print-layout`; the `460` inside `check_u3_u11.py` is a commented **drift control** that measures the
pre-U11 basis and reports where it lands (world y 525 → lights GameRules; world y 770 → lights nothing), which is
exactly the proof a literal can never give. Both were re-run after the move: **38/38 checks passed, exit 0**, and
`harness.py` exit 0 with "real profile present and untouched: True".

**The honest consequence, stated where it will be read.** The on-screen evidence for **U1, U2, U6, U12 part 1, MS1
and the Progress tab (IDEAS #6)** is now **retired, not green**. U15 is **disarmed, not fixed** — the defect class
still exists, it just has no live instances. Two facts bound the blast radius: the headless suite (435 tests) still
locks the pure layers behind every one of those features, and a grep confirms **no C++ test hard-codes a row pixel**
(`== 460`, `== 580`, `== 260`, `== 380`, `== 220`, `== 360`: zero hits) — the C++ geometry tests derive from the
app's own tables, which is why they move with features *correctly* instead of going stale.

**No product code changed; the suite is untouched at 435/435.** Docs: `CONTEXT.md` §11 (U15's status + the full
retirement record) and §13 (this entry); `NEXT_STEPS.md` (the U15 task rewritten as deactivated, with the post-slate
revamp as the fix); `IDEAS.md` Open decision 1 (no on-screen script is a prerequisite for any slate round; every new
check resolves rows by name); both prompt files' state blocks.

### 2026-11-13 (fifth round) — **#4 milestone 2a**: the import layer, and the guest-shoe invariant made structural

**What landed.** `include/ShoeImport.hpp` + `src/ShoeImport.cpp` + `tests/test_shoe_import.cpp` — **#436–#440**,
5 cases / 669 assertions, 10-run soak 10 clean, suite 435 → **440**, real profile md5 unchanged across the run.
`prepare(text)` decodes, maps and guards, returning a `Setup` that carries the sender's decks, seed, shoe card count,
full rule set, seat count, counting style and starting bankroll — plus the two invariants **as data**:
`recordMode = ShoeMode::Imported` and `persistsProgress = false`. `codeFor(deck, shoeCardCount, mode, …)` encodes the
shoe the player is standing in.

**One design fact worth the ink: a code describes the SHOE, not the state.** `Deck::size()` shrinks as cards are
dealt, so encoding the live deck's size would produce a code that fails the import's exactness guard
(`shoeCardCount == decks*52 + 1`). The shoe's **original** card count is therefore passed in — the value
`currentShoeRecord.shoeCardCount` already holds — and the semantics are stated plainly: a friend who loads your code
plays the same order **from the start**, not from your third hand.

**The guest-shoe invariant is a switch case, not a convention.** `ShoeMode::Imported` is **appended** to the enum (a
saved record's meaning must never shift — the same rule that keeps `Multiplayer` declared-but-unused), and
`PlayerProfile::addShoeRecord()` gives it its own case that **returns without appending**: an imported record reaches
no career, Daily, tournament or multiplayer list. That is also what makes an imported shoe *structurally*
un-bookable as a Daily attempt — it can never land in the Daily's list, so the one-attempt gate is unreachable
through it. Rejected alternatives, recorded in §5: reusing `ShoeMode::Regular` with a boolean flag (a flag is a
convention; a case is a structure, and `-Wswitch` is what will catch the next router added over this enum), a
"recent codes" profile list (a new profile field for a feature that has not asked for one), and letting an Imported
shoe encode (a guest is not a source — a chain of re-imports launders provenance).

**Non-vacuity proven, not asserted.** Making the `Imported` case fall through to `addCareerShoe` turns **#439 red on
three assertions** — the career list grows, the saved bytes change, and the control check fails; restoring it returns
the suite to green. The test also asserts the saved profile file is **byte-identical** across an import *and* that a
`Regular` record from the same profile does append, so the assertions measure a router rather than a profile that
never writes.

**Honest state: #4 is still not shipped.** The codec and the import layer have **no call sites** — nothing in the app
encodes or decodes a code yet. Milestone 2b is the surface: `Game::startImportedShoe(setup)` (the Daily's setup in
`SessionLifecycle.cpp` is the template), the `MenuOption::LoadShoeCode` row + `AppMode::ShoeCodeEntry` text screen
with paste via `sf::Clipboard::getString()` (confirmed present at `SFML/Window/Clipboard.hpp`), the code's display and
copy on the shoe summary, and `tools/visual_check/check_shoe_code.py` — which must resolve every row **by name** from
`--print-layout`, because the five scripts retired this morning are the cautionary example.

**Docs:** `IDEAS.md` #4 (milestone 2a recorded, 2b specified end to end); `NEXT_STEPS.md` (the milestone 2a section
with its done-when); `CONTEXT.md` §5 (the guest-shoe decision, with what was rejected) and §13 (this entry).

### 2026-11-13 (sixth round) — **#4 milestone 2b**: the surface. Shoe codes are a shipped feature

**What landed.** The row, the screen, the session, the copy key, two tooling seams, four new test cases
(**#436–#444**, suite 440 → **444**) and a new on-screen check (**11/11**). `MenuOption::LoadShoeCode` is
appended and placed by `mainMenuItems()` at world y 620, so `--print-layout` prints
`main 10 LoadShoeCode 620.00` and the harness resolves it by name; `navigateMenu()` needed **no change**,
which is what index-driven navigation is for. `AppMode::ShoeCodeEntry` + `drawShoeCodeEntry` reuse the
NameEntry shape; the buffer clamps at `Constants::MAX_SHOE_CODE_INPUT = 64`, deliberately **above** the
26-character token, because a paste arrives with the spaces and newlines a chat client adds and
`shoecode::normalize()` strips them — clamping to 26 would reject a valid paste. Enter decodes; a refused
code **keeps its text and prints the reason in red**, because the decoder never repairs, so the reason *is*
the interface; Escape clears and leaves.

**The guest session is the Daily's shape with the Daily's bookkeeping removed.**
`SessionLifecycle::startImportedSession` applies the sender's rules/seats/counting style/starting stack, builds
an ephemeral seat (`setPersistable(false)`), sets `persistsProgress(false)`, stamps the record
`ShoeMode::Imported`, and has **no commit path at all** — the Daily writes one narrow slice on purpose; a guest
shoe writes nothing anywhere. The round's one structural addition: **`beginExclusiveSession()` now clears the
guest flags and restores `persistsProgress_`**. Every entry point that builds a table calls it first, so the
non-persisting flag cannot outlive the session that set it — that is the B25 failure shape with one field over,
and the phase-3 assertion in #441 is what pins it (an ordinary game after an import must write again).

**Two seams, both honest.** `--print-shoe-code=6x1234` prints a real token so the harness never re-implements
the codec in Python — a second codec is a second table to keep in step, the exact mistake U15 retired this
morning. `--load-shoe-code=TOKEN` starts the guest shoe, and it exists because **SFML under Xvfb cannot create
an X input context, so `TextEntered` never carries unicode** and the entry screen's typing cannot be driven
synthetically — the same limit `harness.seed_profile()`'s docstring records for the name entry. The typing path
is locked headlessly instead (`[ShoeImport][entry]`), and the seam refuses a bad code with exit 2 and the
decoder's reason, opening no window.

**Measured on screen, with controls.** `tools/visual_check/check_shoe_code.py`, 11 checks, **no row pixel in the
file** (it is the template the five retired scripts point at). Clicking the row by name opens the entry screen:
row-slot AE **1483**, paired with a no-input re-capture at AE **0** so a frozen window cannot pass; Escape
returns at AE **8539**. A real token starts a guest shoe on the felt (band mean rgb **0.063/0.297/0.196**). The
pause panel's code line is band luma **0.1806** for the guest against the **Daily's 0.1278** (AE **4998**) — the
Daily is the drift control, so a probe that reports "ink" on every screen cannot pass. The saved profile is
**byte-identical** across the guest run (1873 → 1873 bytes), which is rule 5 measured on the real app, not only
in a headless driver.

**Two guards went red before being updated, and that is the point.** `test_menu_navigation.cpp` (Up from the
first row must land on the last) and `test_layout_dump.cpp` (every `MenuOption` appears in the dump exactly
once) both failed the moment the row was added. A menu row that is drawn but not navigable, or navigable but
absent from the dump, is exactly what those tests exist to catch.

**SFML fact worth recording:** the setter is `sf::Clipboard::setString`, not `setText` — SFML 3 renamed it, and
the docs written this morning said `setText`.

**A flake caught before the commit, and the rule it confirms.** The 10-run soak went red **2 runs in 12** on
#441, the new wiring test. The cause was mine and it is the oldest rule in the file: the test crossed a shoe
boundary with `startNewShoe()`, which shuffles from `std::random_device`. A shoe whose order is random is a shoe
whose *round count* is random — an Ace up card parks a round in `OfferInsurance`, where H/S are ignored, so the
driven rounds stop settling, the autosave cadence is not crossed, and the "the file changed" assertion has
nothing to change. Fixed by pinning the boundary: `startNewShoeWithSeedForTest(0xC0FFEE)` +
`test_support::seed_deck(game, neutral_shoe())`, exactly the pattern `tests/test_persists_progress.cpp` carries
the comment for ("deterministic boundary (B18/B20: no OS RNG)"), applied to #441 and #442. **No OS RNG in a test
that counts rounds.** The soak is what found it — a single run would have shipped it, and the user would have
been chasing it next week, which is the exact disease U15's retirement was about.

**Docs:** `IDEAS.md` #4 (milestone 2b recorded; only the #9-dependent comparison half remains);
`NEXT_STEPS.md` (the milestone 2b section); `tools/visual_check/README.md` (the new script, its numbers, and the
two seams it needs); `CONTEXT.md` §13 (this entry); both prompt files' state blocks.

### 2026-11-13 (seventh round) — **the Daily's one-and-done screens**: a player-reported defect, and the harness's third geometry trap

**What shipped, and why.** The report was *"after the first shoe is done, it starts playing another"*. Reading it
against the code found **two** causes behind one sentence, and fixing only one would have left the report open:
`Daily::gateFor()` answered `PracticeYesterday` for a scored day (so clicking the Daily row again silently dealt
**yesterday's** shoe), and the run had **no end-of-run screen at all** (it ended on the felt with a banner and no
door). Shipped: a new `GateAction::ShowSummary` (appended, never inserted), `AppMode::DailySummary` +
`AppMode::DailyHistory`, `Daily::SummaryData` / `summaryFor()` / `summaryText()`,
**`include/DailyHistoryRows.hpp`**, **`ShoeRecord::dateKey`**, a copy button (`C`), and a past-dailies list whose
rows carry the practice and Replay actions. **Practice was moved, not deleted** — it lives on the list, where the
player picks the day. Commits `66dbd4d` (feature), `b8663a6` (**B28**), `e0dbffd` (the on-screen check).

**Suite 444 → 452.** `tests/test_daily_summary.cpp`, 8 cases / **258 assertions**, **#270–#277**. **Red first,
demonstrated, not asserted:** the tracked files were reverted to HEAD with the new test file and its
`CMakeLists.txt` registration left in place, and the build failed to compile — `'const struct ShoeRecord' has no
member named 'dateKey'`, `'ShowSummary' is not a member of 'Daily::GateAction'`, `'SummaryData' in namespace
'Daily' does not name a type`. A test that cannot compile against the code it describes is the strongest form of
red available for a new API, and it is worth recording that this is what "wrote the test first" looks like when the
test introduces vocabulary rather than behaviour.

**B28 — the defect the feature surfaced, and the measurement that made it a defect.** The new screens read
`players[0].getProfile()` **per frame**, twice: `drawDailyHistory()` built the row list, and
`getHoveredDailyHistoryIndex()` rebuilt it in the same frame to size its hit-test bands. The list is built from
`profile.getDailyShoes()` — up to 30 shoes **with their full round records**. README lesson 5 (test a suspected
cause against the artifact) was obeyed literally: a hidden `[.bench]` case builds the worst case the caps allow
(30 shoes × 300 rounds, **3.55 MB**) and prints both sides. **Pre-cache: 4.007 ms per copy → 8.013 ms per frame →
481 ms of CPU per second at 60 fps.** **Cached: 4.139 ms per screen entry, 0.000005 ms per frame.** The first
measurement of the cached path came back as `0.044 ms/call`, which was **the rebuild amortised over 100 calls** —
the loop was rewritten to separate rebuild from steady state before any number went into a doc. The benchmark is
tagged `[.bench]`, which `catch_discover_tests` does **not** list (verified: `ctest -N` reports 452 and greps zero
for `BENCH`), so the suite asserts no timing. The cache's own test is **#276**, the staleness one.

**Three harness facts, each bought with a red check (all recorded in the script):**

1. **`--print-layout=900x560` is not the geometry of the menu, the summary or the list.** Those screens draw into
   the **fixed 1600×900 `gameView`**, so their rows are the **1600×900** table's y at every window size; the scaled
   table (DailyChallenge 260 → 161.78) is for screens that draw into a window-sized world. Feeding the scaled table
   to `world_to_screen()` crops onto the wrong band: slot1's crop landed at y **127** while the row was drawn at
   **195**, and the check reported "no ink" on a row that was plainly on screen. C11 resolves the row in the
   1600×900 table and maps it through the 900×560 letterbox.
2. **A band shared by two screens is not a discriminator.** The summary's dateKey line (30pt centred at world 243)
   spans ~223..263 and overlaps the list's slot0 pill (248..292) by 15 world units, so the full slot band measured
   **0.0936** on the summary — the date text, not a row — and a check built on it fails on **both** screens. The
   pill's **lower half** (y+2..y+22) is blank on the summary and a row on the list.
3. **`harness.find_window()` attaches to a DEAD window.** A probe that terminated its app without `kill_client`
   left **two** windows mapped in Xvfb's tree; the next script run photographed a corpse — every band read
   **0.0813** (the backdrop) and **10 checks went red on a green tree**. The script's `launch()` now snapshots the
   window ids **before** spawning and waits for one that is **new**, and **C2a0** asserts the menu carries label ink
   before any 0 diff is trusted. The same hazard is latent in `check_shoe_code.py` (it calls `V.find_window`); it
   is recorded here rather than fixed there, because editing a live script mid-slate is how its evidence goes stale.

**Non-vacuity, proven by breaking the code, twice.** Restoring the old defect (a scored day deals yesterday's shoe)
turned **9 of 18** checks red, with the felt band at rgb **0.063 / 0.297 / 0.196** — green, the defect's own
signature. Stubbing `openDailyReplay()` turned **C8 alone** red (17/18), which is the point of running the breaks
**one at a time**: a single combined break masks the checks the second break is supposed to prove. Both reverted;
the script re-ran **18/18** on the restored tree.

**The clipboard is not measurable here, and the check says so.** No `xclip` / `xsel` is installed, so
`sf::Clipboard::setString`'s **contents** cannot be read from a script. C7 asserts the **log line** the copy path
writes — the artifact of the key binding, the row activation and the `summaryText()` call — and the text itself is
locked headlessly by **#272**. Stated as a limitation in the script's docstring, not papered over.

**Verification.** Suite **452/452** green at `-j8` (~12 s) and `-j4`; **10-run `-j8` soak 10 clean / 0 failing**
(re-run in the docs pass: 10/10 at 452 each); **fresh-directory** configure + build exits **0** (`/tmp/bj_fresh`,
`BUILD_RC=0`, re-verified in a second fresh tree during the docs pass); the developer's real profile
md5 **unchanged** across the round (`859525be0995ce94fab3fb52946b9017`, 1,442,174 bytes, before and after — and
unchanged again after the on-screen run, which uses a temp `$HOME`);
`check_daily_summary.py` **18/18** (re-run in the docs pass on the committed tree: every number reproduced —
date band **0.1186** against the blank-band control **0.0813**, felt **0.078 / 0.078 / 0.118** not green, detail
**0.1379**, hover **0.1113 → 0.1606**, list slot0 **0.0813 → 0.1167** at AE **1612**, rows **0.1036 / 0.1044** with
**slot9 at 0.0813**, 900×560 slot1 **0.1486**, replay felt **0.059 / 0.196 / 0.118**, C10 books nothing), and
`check_shoe_code.py` / `check_u3_u11.py` untouched.

**Docs:** `IDEAS.md` #4 (the Daily's one-and-done recorded; ~~the #9-dependent comparison half is all that remains~~
— **corrected the same day: the comparison half is NOT #9-dependent; see the eighth-round entry below**);
and its **Build order** row 1 marked BUILT, so **#6's remainder is now the item that is up**; `NEXT_STEPS.md` (the
milestone 3 section, and the **triage table's new phase-0.5 row + B28 row**); `tools/visual_check/README.md` (the
new script, its numbers, its run line); `CONTEXT.md` §5 (five decisions, with what was rejected), §11 (**B28**),
§13 (this entry); **both prompt files' state blocks** (`handoff_prompt.md`, `ideas_handoff_prompt.md`) — suite
count, HEAD, the shipped-feature bullets, B28's rule, the next-defect ID (B28 is used → **B29** is next), and the
paste-ready Step 0 block, which now points at **#6's remainder** because #4 is done.

### 2026-11-13 (eighth round) — **a design decision, not a build**: the live ghost is dead, and it was never #4's blocker

**What happened.** The user rejected the ghost design outright: *"once they diverge from the actions I take, our
gameplay will be totally different. Instead it makes more sense to show a replay of the friends shoe, next to a
replay of my shoe. adding a ghost during gameplay would not work and lead to confusion."* No code changed. The round
is the documentation of a decision, **including the correction of a claim this same window committed 20 minutes
earlier in `aedc712`** — that #4's comparison half "needs the postponed #9's ghost". It does not, and the design it
pointed at cannot work.

**Why the claim was wrong, in one line of arithmetic.** A blackjack shoe is a **function of the actions taken on
it**: every hit, double, split and surrender consumes cards. So the first divergence between two lines does not make
the comparison *imperfect* — it makes the two players' shoes **different shoes**. A ghost seat rendering the other
line during play is therefore not a race, a study, or a hint: it is a second table the player reads as one table.
`IDEAS.md` #9 already contained the mechanics (its "divergent card counts" gotcha: *"from that point the shoe state
genuinely differs… never re-executed inside the live game"*) and then prescribed the parallel line as the fix. **The
mechanics were right; the prescription is what died.** Recording that matters: a ledger can hold a correct analysis
next to a conclusion the analysis forbids, and the next reader needs to know which half to keep.

**What the decision changes structurally.** #4's comparison half is **unblocked** — the post-hoc shape needs no
ghost type, so the block was self-inflicted. #9's **live half is dead** (ghost seat, race strip, anything drawn
beside the felt during play), and its **surviving half** — a ghost as a recorded action stream, divergence detection
as the set difference of two streams, and the end-of-shoe comparison whose points open that round in Replay — is now
**#4's comparison half**: **two replays side by side**. The Daily's comparison, which the docs had assigned to #9,
belongs to #4.

**The constraint that IS the blocker, measured rather than asserted.** The friend case needs the friend's **line**,
and a code does not carry one. Read off the real profile: a recorded Daily shoe is **54 rounds / 23,928 compact JSON
bytes ≈ 190,000 bits**, against a code's **115 bits** (23 base-32 payload digits) — about **1,700×**. Widening the
code is not the fix: 26 characters is what makes a code readable by a human, which is its whole purpose. The friend
case needs a **second artifact** — a distilled action stream, order **0.5–2 KB per shoe** — which is a new export
format and **untrusted input from another machine**, so it must be validated the way the decoder validates a code
and refused when it cannot be fully validated. That is its own idea, not a milestone of #4. **What is buildable
today with zero new transfer:** two **local** records side by side (today's Daily vs your best Daily; the same code
played twice; your shoe vs a **locally generated** reference line — a headless basic-strategy run over your own
seed, computed on its own run and drawn as a replay, never re-executed in your game).

**Open decisions this opened, left for the user:** `IDEAS.md` **#13** (the line-transfer format — build the
comparison local-only first, or design the format first?) and **#14** (where the screen lands in the slate;
proposed as **#4's milestone 4, after #1**, because #1 is the round that builds the reconstruct-and-diverge
machinery it wants). The slate itself is **unchanged**: #6's remainder is still the item that is up.

**Docs touched:** `IDEAS.md` (#4's *Not built* rewritten with the measurement; #4's status line; #4's gotcha; #4's
*Open questions*; **#9's status rewritten — live half dead, surviving half listed**; #9's experience items 2 and 3
struck through; #9's **implementation sketch** — the race strip and ghost seat struck, the surviving bullets marked;
#9's **dependencies, open questions and where-it-grows**; #9's gotcha reframed; **#3's and #6's "where it grows"**
pointed at the two-replay screen instead of a race strip; decisions **#4 answered, #6 superseded, #13 and #14
opened**; the Build order's postponed row and the round-scope bullet), `NEXT_STEPS.md` (the slate paragraph, the
milestone 2b and milestone 3 *Next for #4* lines, and the triage table's 0.5 row — each corrected **in place with a
dated strikethrough**, not silently rewritten), `CONTEXT.md` §5 (the decision, with what was rejected and why) and
§13 (this entry), and **both prompt files** (the ghost bullet in the state block, the prefill table's #4 and
postponed rows, the "do not build ahead of a postponed idea" guardrail strengthened to name the dead surface, and
`handoff_prompt.md`'s Step 0 block).

### 2026-11-13 (ninth round) — **decision #13 and #14 answered**: the shareable artifact is the `ShoeRecord`, and it is already replayable

**What happened.** Asked to explain what decisions #13 and #14 actually were (a fair criticism — they were written
as ledger prose, not as a question a person can answer), the user answered them and improved on every option
offered: *"The friend can share me just the code so that i can play the shoe. they can also share the shoerecord
save file which already includes the action sequence. We should enable a user to copy just 1 shoe history to their
clipboard if they want to share it. they need a button to copy from on the daily summary screen, and a button on the
list of replays in the replay mode."* No code changed.

**The proposal this kills.** An hour earlier this window wrote #13 as needing a **new distilled action-stream
format**, and quantified a blocker: a code is 115 bits, a shoe's line is ~190,000 bits, **~1,700×**. The user's
answer dissolves the arithmetic: **the `ShoeRecord` is already the payload, and it carries the cards.** Verified
against source: `Replay::loadShoe()` calls `buildSteps(shoe)`, which reads `RoundRecord::dealerCards` and
`HandOutcome::cards` — so **a shared record replays with no seed and no code at all**. `to_json(ShoeRecord&)` /
`from_json(ShoeRecord&)` already exist, so copy is `dump()` and import is `parse()`. Measured on the real profile:
**23,928 compact JSON bytes** for a 54-round Daily shoe. The clean split that falls out: **the code shares a
*shoe*; the record shares a *result*.** Recording the dead proposal matters for the same reason as the ghost's:
a measured blocker is only load-bearing if the artifact that has to carry it is the one you measured.

**Three constraints found by reading the tree, not by guessing — and one is a real hazard.**
1. **The record's own `mode` is untrusted, and `PlayerProfile::addShoeRecord()` routes on it** (`switch
   (record.mode)`). A paste claiming `mode = DailyChallenge` with a `dateKey` would be routed into `dailyShoes` and
   pollute the Daily's list and streak. **The import must stamp `mode = Imported` on arrival** — and `Imported`
   already routes to *nothing* (no history list, no stat), the structural invariant milestone 2a shipped. The
   landing zone exists; the stamp is the whole requirement.
2. **A paste must never reach `PlayerProfile::load()`.** `from_json(HandOutcome&)` and `from_json(Card&)` use
   `j.at()` for **every** field, and that loader catches the throw and **relocates the whole profile** to a dated
   `.corrupt.<ts>.json` and starts fresh. Route a truncated paste through it and one bad clipboard read costs the
   player their career. It needs its own guarded parse path.
3. **It is a guest** (rule 5): `persistsProgress()` false, ephemeral seat, never bookable as a Daily attempt, and
   the byte-identical-profile test ships with it.

**Sequencing, confirmed as proposed (#14).** The side-by-side screen is **#4 milestone 4b, after #1 Decision Fork**,
which builds the divergence-alignment machinery it reuses. The useful split the answer exposes: **milestone 4a — the
two Copy-shoe buttons (Daily summary, Replay history list) plus the guarded guest import — needs nothing that does
not exist** and can take a spare round; only 4b waits on #1. Both buttons land on seams that already print their own
geometry: `dailySummaryRows()` is one table for draw/hover/click/`--print-layout` (a 4th row is one entry, resolved
**by name**), and the replay list is `ReplayView::drawHistoryList()`.

**One honest engineering note recorded for 4b:** the replay **fills the window** today (measured on screen), so two
full felt tables side by side will not fit legibly at 1600×900. The shape that works is **two synchronized timeline
panels** — hand, cards, count, net, bankroll line — on a shared scrubber with divergence markers, and a button
opening **either** side in the full replay.

**Docs touched:** `IDEAS.md` (decisions **#13 and #14 rewritten to ANSWERED**, with the user's words and the three
constraints; #4's *Not built* rewritten with the milestone 4a/4b split; #9's *where it grows* and *implementation
sketch* pointed at the record instead of a distilled stream), `NEXT_STEPS.md` (the slate paragraph and the triage
table's 0.5 row), `CONTEXT.md` §5 (the decision, with what was rejected and why) and §13 (this entry), and **both
prompt files** (the ghost bullet's "second artifact" claim replaced by the record, and the prefill table's #4 row).

### 2026-11-13 (tenth round) — **milestone 4a BUILT**: a shoe record crosses the clipboard, guarded

**What the user chose.** *"okay lets begin on 4a first and then do 6."* So the slate's next item moved: 4a now,
#6's remainder after it. Code round, the first since the docs-only pair.

**What shipped.** `include/ShoeShare.hpp` + `src/ShoeShare.cpp` (the format), a **Copy shoe** row on the Daily
summary (`X`), **copy** (`C`) and **paste** (`V`) on the Replay history list with a status line that states the
outcome, and a fourth `HistoryBrowser` source, **`Shared`**, which is session-only and capped at 20. Suite
452 → **457**; on screen `check_shoe_share.py` **7/7** (new), `check_daily_summary.py` **18 → 20**,
`check_shoe_code.py` 11/11 and `check_u3_u11.py` 38/38 unchanged. Measured on screen: **7662 bytes** for the
seeded 12-round Daily shoe, and the refusal string `That record is not a shoe I can read.` drawn where the copy
message had been.

**The parse is the feature, and it is guarded in a specific way.** It never calls `get<ShoeRecord>()` and never
throws: it walks the JSON and refuses the first thing it cannot vouch for. That is deliberate and load-bearing —
the save path's nested readers (`from_json(HandOutcome&)`, `from_json(Card&)`) use `j.at()` for **every** field,
and `PlayerProfile::load()`'s recovery from a throw is to **relocate the whole profile** to a dated
`.corrupt.<ts>.json` and start fresh. A clipboard read is input from another machine; routing it through that
path would let one truncated paste cost the player their career. The stamp is the other half: **`mode = Imported`
and an empty `dateKey`, never reading the paste's own mode**, because `addShoeRecord()` routes on `mode` and a
record claiming `DailyChallenge` would land in `dailyShoes` and pollute the streak.

**Two findings worth keeping, both from reading source rather than assuming.**
1. **`from_json(Card&)` has no range check at all** — `static_cast<Suit>(j.at("suit").get<int>())` — and
   `Graphics::makeCardSprite` indexes the sheet at `((value-1)*CARD_WIDTH, suit*CARD_HEIGHT)`. So an out-of-range
   suit is not a display glitch, it is a sample from outside the sheet. `shoeshare` validates value 2..14 and
   suit 0..3 for exactly this reason.
2. **`HandOutcome::actions` is a `vector<string>`, not a string** — `Game.cpp` pushes one token per decision.
   The first version of `readHand` assigned a `std::string` to it and the build said so. A share format has to
   match the record's real shape, not the shape the field name suggests.

**The mutation battery, all four run and reverted:**

| Mutation | Killed |
|---|---|
| Drop the `mode = Imported` stamp | tests #454, #457 (the router test fails because a `Regular` record lands in career history) |
| Use the **throwing** `json::parse` (the pre-guard shape) | tests #455, #456, #457 |
| Widen the card ranges (no range check) | test #456 |
| A dead `X` binding (row drawn, key fires nothing) | **C13 only** — C12 stays green, so the two checks measure the row and the key separately |

**What is NOT measured, said out loud.** The paste's **success** path cannot be driven from a harness: no
`xclip`/`xsel` on this machine means nothing outside the app can put a shoe on the clipboard. It is locked
headlessly (parse + the `addShoeRecord` router) and on screen by the refusal, which proves the binding, the parse
call, the status line and the message. Anyone who wants the success path on screen needs a clipboard tool
installed, and that is the honest gap rather than a claim.

**One control that earned its keep.** The first run of `check_shoe_share.py` failed S3: the status band was
already full of ink before the paste. Not a flaky probe — the copy in the previous check had *written* that
line. The control now runs first, and the paste is measured as the message **changing** (AE 1866) rather than
appearing. A control that fails is a check working, not a check to delete.

**Real profile:** md5 `859525be0995ce94fab3fb52946b9017`, unchanged before and after (every harness runs under a
temp `HOME`).

### 2026-11-13 (eleventh round) — **#6 SHELVED**: the whole entry, the Progress tab with it, and a ledger claim struck

**What happened.** The user was asked to settle `IDEAS.md` decision #11 ("what does a chart click do?") before the
first commit of #6's remainder, and answered with a defect report instead of a choice: the Progress tab's graphs
convey nothing (no axis labels), and the bottom chart plots a live shoe that has to be abandoned to view the
dashboard. The instruction: **shelve the entire #6, including the shipped Progress tab.** The slate moves:
**#3 Leak Report is now first up.**

**The report was verified, not accepted, and it is right — and it exposed a ledger error.** A throwaway driver
(`/tmp/shot_progress_tab.py`) seeded a 12-shoe career and photographed the tab
(`tools/visual_check/evidence/shelved_2_progress_tab.png`). On screen: a title, a jagged shape, and one 13px gray
caption — `x: shoes (oldest left)  y: bankroll 4780 to 6690`. **No y values on an axis, no x ticks, no gridlines,
no base line, no units, no legend.** The dominant shape is the **drawdown shading**, unlabelled. The two strokes
over it are the **per-bucket max and min** — a downsampling device, and at 12 shoes against a 240-bucket budget each
bucket is one shoe, so the two lines are the same line drawn twice.

**The struck claim.** `IDEAS.md` #6 said *"Both charts are labelled with the axis they show, and the x-axes are
named (shoes vs rounds)"*, and `NEXT_STEPS.md` repeated it. **True of the source** (a title and an axis-name caption
are drawn) **and false in practice**: a range in a caption is not an axis, and no value can be read off either
chart. Struck in place, with the correction. **This is the second time this project has had to strike a
self-description that the code supported and the screen did not** (the first was the U3/U11 evidence, voided
2026-11-13 for measuring the wrong window).

**The finding that is worth more than the decision.** The two charts' points were never the same kind of thing, and
any future chart with a click inherits this:
- a **top-chart** point is a recorded `ShoeRecord` the dashboard already holds, so a Replay deep-link was fully
  available and rule 4's "land on the right mode" was satisfied **by construction** — the tab's source switch *is*
  `HistoryBrowser::Source`;
- a **bottom-chart** point is a round of the shoe **in play** (`game.shoe_.bankrollSeries`); its rounds exist in
  `game.currentShoeRecord`, so it is recordable, but opening it means leaving the table mid-shoe.
Decision #11 is recorded **MOOT, not answered**, with this in it.

**What is left behind, measured rather than guessed.** `ChartPrimitives` is referenced by `StatsDashboard.cpp` and
**nothing else**, and **all 10 call sites are inside `drawProgressTab()`**. The entry called it "the shared win"
that #2's convergence, #5's race and the two-replay comparison would inherit; **it has no consumer.** Corrected in
#6, in #9's dependencies, in the shared-seams paragraph and in the Build order.

**The lesson, and it has a rule number.** `tests/test_chart_primitives.cpp` is green: it asserts the flat-range
case and the disjointness of the two chart bands at 1600×900, 1280×720 and 900×560. **Geometry tests prove
rectangles do not overlap. They do not prove a chart communicates.** The on-screen check for this feature measured
ink luma in a band — which a chart with no readable axis passes, as it did. Rule 7 (extract the helper, then test
it) is how this project closes logic gaps; this is the same failure one level up, in a **legibility** gap that no
band-luma probe can see.

**What survives, deliberately kept:** the **U14** fix (the dashboard drawing into the fixed world rect rather than
`window.getSize()`), the **Source-vs-Scope** vocabulary decision (a recorded history and an open play window are
incommensurable and are never one list), and `HistoryBrowser` reuse. All three are correct, and a rebuilt chart
starts from them.

**The tab stays, DECIDED in the same round.** Asked what to do with the shipped UI — leave / hide
(`advanceTab()`'s cycle and the label table) / remove (which strands `ChartPrimitives` as dead code) — the user
chose **leave it exactly as it is**: shelved on the roadmap, tab visible, **nothing touched**. Zero code change.
The question was asked rather than assumed because deleting shipped UI is destructive, and the answer is now
recorded so the next window does not re-open it.

**Docs touched:** `IDEAS.md` (#6 in place rewritten with the evidence; the header, the triage table's rows 6 and 9,
the Build order, *If you only build three*, the shared-seams paragraphs, the flagship answer, decision #11, #9's
dependencies, and the struck labelling bullet), `NEXT_STEPS.md` (the slate, a new triage row for the shelving, and
the §G #6 section's closure note), `CONTEXT.md` §5 (this decision) and §13 (this entry), and **both prompt files**.
No code changed: the suite stays **457/457** and all four visual suites stay green
(20/20, 11/11, 7/7, 38/38).

**The developer's real profile md5 MOVED this round, and the cause was settled by experiment, not
assumed.** The tenth-round entry's baseline, `859525be0995ce94fab3fb52946b9017`, is now
`ac722a6ae5db5ebbde28fac94239fb09` (1,442,174 -> 1,460,686 bytes).




---

## Autonomous orchestration framework (heterogeneous Cline)

Starting this phase, work is executed by a **two-model orchestrator** rather than a single agent. This documents that framework; pair it with §1 for the hardware/model rationale.

### Roles and models
- **Planner — Strata on GPU0 (`localhost:8080`)**: `Swift-Qwen3.8-Flash-Next-GSQ-RCO-IQ3_S`, 64k context + vision. Runs in plan mode; reasons on the task, reads this `CONTEXT.md`, `IDEAS.md`, `NEXT_STEPS.md` and prior handoff prompts, and writes a chunked `PLAN.md`. Any screenshot/vision analysis is done here.
- **Worker — LM Studio on GPU1 (`localhost:1234`)**: `Qwen3.5-9B-The-Defiant-Fable…` (tool-calling). Runs in act mode; implements one disjoint chunk of the plan per isolated Cline session and reports failures back to the verify loop.

### Why both run simultaneously, pinned to separate GPUs
Two × RTX 5060 Ti 16GB means each role owns a card with **zero swap latency**: Strata's IQ3_S weights fit GPU0 with KV-cache headroom for 64k; the Qwen3.5-9B @Q8_0 (~10 GB) fits entirely on GPU1 (no CPU spill). Swapping one model for both roles would only win if two models competed for a single card — not the case here. Keep both warm during a run; kill both to free the machine between runs.

### How the models communicate
**Through files on disk, never live API calls.** The planner writes `PLAN.md`; workers read only their chunk + relevant files; `.summaries/0.4` (this file, `IDEAS.md`, `NEXT_STEPS.md`) is the shared long-term memory. This makes the handoff inspectable, resumable and independent of any context window.

### Execution sequence
1. Start Strata (:8080) + LM Studio (:1234).
2. `./hetero_setup.py` — writes/refreshes each role's provider config with the ids actually served by `/models`.
3. `./hetero_healthcheck.py` — preflight; exits non-zero until both servers answer and a `cline` binary is locatable.
4. `./hetero_orch.py "<task>" --workers 2 --verify --check-cmd "cmake -B build -S . && cmake --build build -j4 && ctest --test-dir build --output-on-failure"` — planner produces `PLAN.md`; up to two workers execute disjoint chunks; the verify loop re-runs the build+tests and loops fixes back (bounded).

### Resource guardrails
- All workers share **one physical GPU1**, so keep `--workers` at 2; oversubscribing degrades throughput and VRAM headroom.
- The worker must stay on-GPU (latency-sensitive tool-calling); the planner can tolerate CPU/RAM spill if ever re-sized, since it needs reasoning depth, not throughput.
- Verification gate is unchanged: configure → build (`-j4`) → `ctest`; the suite stays **green every round**.

### Tooling
`hetero_orch.py` (Planner + parallel Workers), `hetero_setup.py` (config/id resolution), `hetero_healthcheck.py` (preflight gate), `hetero_lib.py` (shared helpers). Config: `.hetero.env` and the per-role `data/settings/providers.json`.

