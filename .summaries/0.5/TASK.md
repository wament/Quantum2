# TASK: B6a — `include/Challenge.hpp` + `ChallengeManager` beside `AchievementManager`: the constraint as a `GameRules` **value**, the streak settled at booking time, the constrained shoe tagged in its record — zero achievement code touched

## Files in scope
- include/Challenge.hpp
- src/Challenge.cpp
- include/ChallengeManager.hpp
- src/ChallengeManager.cpp
- include/PlayerProfile.hpp
- include/GameRecord.hpp
- include/Serialization.hpp
- tests/test_challenge.cpp
- tests/test_challenge_streak.cpp
- CMakeLists.txt
<!-- The block's nine files, all of which WILL be written, plus `include/PlayerProfile.hpp`, which the block omitted and the round discovers it must write: A9 #8's answer needs a place to persist `challengesMet` and the per-challenge current/best streak, and profile fields live in that header (mirroring `unlockedAchievementIds` / `dailyStreak`). `scope_complete` FAILS a declared literal file that is never changed, so nothing above is optional: Challenge.hpp/ChallengeManager.hpp/both .cpp = the module; PlayerProfile.hpp = the two new fields; GameRecord.hpp = the shoe tag; Serialization.hpp = the tag + the two fields; CMakeLists.txt = registering two .cpp files in two lists and two test TUs. Everything not listed is off-limits. -->

## Read first
- include/Achievement.hpp lines 1-137 — READ ONLY, never edited: the evaluator shape to mirror (the 12-value `Id` enum, `toInt`/`fromInt`, `struct HandEvent` — **the same feed the challenge predicate consumes**, `recordHand()`, `onNewShoe()`, `CareerProgress`/`ShoeProgress`/`resetPerShoe()`, `persistUnlockedTo`/`loadUnlockedFrom`)
- src/Achievement.cpp lines 1-175 — READ ONLY: how the static table is built in the constructor, how `unlock()` appends to a return vector, how per-shoe resolve-then-reset is ordered at the boundary
- include/GameRules.hpp lines 1-112 — READ ONLY, **never edited** (rule 2): the seven fields a constraint may set, `SurrenderType`, `surrenderEnabled()`, and the `Constants::` defaults each field mirrors
- include/GameRecord.hpp lines 130-230 — `HandOutcome` / `RoundRecord` / `ShoeRecord` (the record the near-miss is computed from), `isContinuation`, `mode`, `dateKey` (the additive-field comment to copy), and where the new tag goes
- include/GameRecord.hpp lines 254-320 — `ModeStats`, `handsWonInShoe()`, `RoundRecord::netProfit()` / `overallWin()`: the record-derived measures a predicate reads at booking time
- include/Serialization.hpp lines 160-245 — `to_json`/`from_json(ShoeRecord&)`: the additive write + `j.value()` read pattern, and the B26/B24 rule that a guard must **replace** the throwing line, not follow it
- include/Serialization.hpp lines 290-345 — `jsonOrString/Int/Bool/Array`: the helpers a new field's read uses
- include/Serialization.hpp lines 344-395 — `to_json(PlayerProfile&)`: where `unlockedAchievementIds` is written (the pattern for `challengesMet` / `challengeProgress`)
- include/PlayerProfile.hpp lines 40-115 — the public-field style to follow (`dailyStreak`, `dailyBest`, `unlockedAchievementIds`): where the two new challenge fields go
- src/PlayerProfile.cpp lines 355-395 — `commitDailyResult()`'s streak body: the working streak (advance / restart / never-extend-on-rollback) to model a multi-shoe streak on. **Read only — this file is NOT edited**
- include/DailyChallenge.hpp lines 90-115 — `dailyRules()`: the precedent that a seat plays a rule set that is not the career's, and that the Daily's set is fixed (rule 4)
- tests/test_support.hpp lines 1-130 — `make_card`, `seed_deck`, `IsolatedHome`, `temp_path`: what a test TU may use
- tests/test_shoe_mode.cpp lines 1-110 — `makeShoe(...)`: the fixture for building a `ShoeRecord` by hand, and the two contracts about who fills `rounds`
- tests/test_shoe_mode.cpp lines 214-296 — the save/load round-trip and "a profile saved before per-mode history loads unchanged" cases: the exact shape of the schema tests to copy
- tests/test_achievements.cpp lines 1-60 — the TU header/includes and the `AchievementManager defines all 12 achievements` lock test (it must stay green untouched)
- tests/test_daily_challenge.cpp lines 130-180 — the streak test prose style: first / extend / lapse / rollback cases named in the title
- tests/test_daily_challenge.cpp lines 265-291 — "A profile saved before the Daily existed loads unchanged": the old-profile test to copy
- include/Constants.hpp lines 145-175 — the per-mode caps (30 / 20 / 20): why evaluation happens at booking, not by scanning later
- include/Constants.hpp lines 205-242 — `NUM_DECKS`, `MAX_SPLIT_HANDS(_UNLIMITED)`, `DOUBLE_AFTER_SPLIT_ALLOWED`, `RESPLIT_*_ALLOWED`, `MINIMUM_BET`/`MAXIMUM_BET`, `MAX_LONG_HISTORY_SHOES`
- include/Constants.hpp lines 320-335 — `STARTING_BANKROLL` (the base a net-based predicate measures from)
- CMakeLists.txt lines 100-124 — the `Blackjack2` production list: append `src/Challenge.cpp` and `src/ChallengeManager.cpp` after `src/DecisionFork.cpp` (line 120)
- CMakeLists.txt lines 144-186 — the `Blackjack2Tests` production list: append the same two .cpp files after `src/DecisionFork.cpp` (line 181)
- CMakeLists.txt lines 240-253 — the test source list (explicit, **not a glob**): register `tests/test_challenge.cpp` and `tests/test_challenge_streak.cpp` after `tests/test_practice_chooser.cpp` (line 250)
- .summaries/0.5/ideas/07-achievements-and-challenges.md lines 74-150 — the design detail + implementation sketch + headless test surface + gotchas for this module (the near-miss-from-the-record trap, the farmable streak, the continuation rule)
- .summaries/0.5/ideas/_rules.md lines 1-81 — the eight rules every change inherits (rule 6 schema, rule 7 pure module, rule 8 cheating lens)
- .summaries/0.5/NEXT_STEPS.md lines 744-818 — B6's architecture table, the eight hard rules in priority order, and done-when
- .summaries/0.5/context_concise.md lines 196-265 — §5, the rules every change inherits, in the project's own words
<!-- Budget: ~98k chars (~24.5k tokens) of ranged reading. NEVER open: include/nlohmann/json.hpp (919,975 chars), src/Game.cpp, src/GameRenderer.cpp, include/Game.hpp, .summaries/0.4/IDEAS.md whole, .summaries/0.5/NEXT_STEPS.md whole, .summaries/0.4/CONTEXT.md whole, .summaries/0.4/LEDGER.md, .summaries/0.5/LEDGER.md. -->

## Do exactly
0. **Opening report first, before any code** (in `RESULT.md`, and restate at the end): the measured baseline — `git rev-parse --short HEAD`, `ctest --test-dir build -N | tail -1` (measured **553** at `bd491e9`; the postcheck floor is **508**), the profile md5 before the suite — and the three A9 answers **as given, verbatim, not re-opened**:
   - **#7** challenges do **NOT** pay out; cosmetic-only for v1, so **no economy enters scope and no reward field exists in the challenge module**.
   - **#8** constraint shoes **DO** feed the career aggregates and the Progress tab, **TAGGED** — hiding them makes career history silently incomplete; the tag keeps the charts honest (the alternative needs a filter on every chart).
   - **#9** exactly **ONE** challenge active at a time, so there is no choose-of-three screen.
   State the pure module's shape and the red test, then code.
1. **Write the failing tests FIRST and confirm they are red.** Create `tests/test_challenge.cpp` and `tests/test_challenge_streak.cpp` (empty module API named in the includes) and register both in `CMakeLists.txt` (lines 240-253 block). Build, and **confirm red** — the four named cases from the block, by these exact test-case names:
   - `ChallengeManager: rulesForShoe returns a COPY with the constraint applied and the base rules unchanged` `[Challenge][Rules]` — in `tests/test_challenge.cpp`
   - `ChallengeManager: onShoeBooked returns MET / MISSED(byHowMuch) exactly, and a streak advances only on MET` `[Challenge][Streak]` — in `tests/test_challenge.cpp`
   - `ChallengeManager: an un-completable (constraint, predicate) pair is rejected at construction` `[Challenge][Validation]` — in `tests/test_challenge.cpp` (a def whose predicate needs surrender must not be selectable under a constraint with `surrenderType = None`)
   - `Challenge streak: a continuation shoe advances nothing and breaks nothing` `[Challenge][Streak][Continuation]` — in `tests/test_challenge_streak.cpp`
   Red reason: `include/Challenge.hpp` and `include/ChallengeManager.hpp` do not exist, so the TUs do not compile and `catch_discover_tests` registers nothing. **Record the red output (the compile failure naming the missing headers) in `RESULT.md` before writing the module.**
2. **`include/Challenge.hpp` + `src/Challenge.cpp` — the pure module, no SFML, no `Game&`, no window type** (rule 7). Define:
   - `enum class Kind { Difficult, Streak }` — every challenge names **which kind of hard it is**; a "do it 20 times" grind is an achievement in a costume and must not be added.
   - `enum class Scope { OneShoe, StreakOfShoes }`.
   - `struct Constraint { GameRules rules; std::uint32_t applies = 0; }` with one named bit per `GameRules` field (`kNumDecks`, `kDealerStandsOnSoft17`, `kDoublesAfterSplit`, `kResplitAces`, `kResplitTens`, `kSurrenderType`, `kMaxSplitHands`). **`GameRules` is NOT widened** — the constraint is a value plus a mask of which existing fields it overlays.
   - `struct ChallengeDef { int id; const char* name; const char* description; Constraint constraint; Scope scope; int target; Kind kind; }` — **no reward/payout field** (A9 #7).
   - `class Challenge` with the static table (a small set of genuinely hard ones — a handful, not a grind list), `static const std::vector<ChallengeDef>& table()`, `static const ChallengeDef* find(int id)`, and the predicate over `AchievementManager::HandEvent` + a per-shoe accumulator struct (reuse the **same** `HandEvent` the achievements consume — one feed, two evaluators; `#include "Achievement.hpp"` is a read-only include, it does not edit that file).
   - `static bool completable(const ChallengeDef&)` — the (constraint, predicate) pair validator: a predicate that requires surrender is not completable under a constraint that sets `surrenderType = None`; likewise a predicate requiring a second split under `maxSplitHands` 2, etc.
3. **`include/ChallengeManager.hpp` + `src/ChallengeManager.cpp` — the second evaluator, mirroring `AchievementManager`'s shape** (constructor-built table, per-shoe accumulators, a boundary hook, `resetPerShoe()`):
   - `arm(int id)` / `disarm()`; `arm` **refuses** an id that is not in the table and **refuses** a def that fails `completable()` (milestone 7). Exactly one armed at a time (A9 #9): arming a second replaces the armed one; `active()` reports it.
   - `GameRules rulesForShoe(const GameRules& baseRules) const` — **returns a COPY** of `baseRules` with only the flagged constraint fields overlaid; the argument is `const&` and is never mutated (milestone 3).
   - `recordHand(const AchievementManager::HandEvent&)` — updates per-shoe accumulators **only**; it never touches a streak and never resolves anything.
   - `ShoeVerdict onShoeBooked(const ShoeRecord&)` — the **one and only** place a streak advances or breaks (milestone 4) and the **only** place the predicate is resolved (milestone 5). `struct ShoeVerdict { enum class Outcome { Met, Missed, NotShoe } outcome; int byHowMuch; int streakAfter; }`. Compute `byHowMuch` from the **record** (`RoundRecord::netProfit()`, `handsWonInShoe()`), never from the live accumulators, so the summary stays correct after `resetPerShoe()` has run. When `shoe.isContinuation` is true, return `NotShoe` and move **nothing** — a continuation is not a new shoe.
   - `met(int id)`, `currentStreak(int id)`, `bestStreak(int id)`, `active()`.
   - Streak semantics modelled on `commitDailyResult()`: MET advances, a miss resets to 0, and the near-miss names the margin.
4. **The tag, additive under the schema policy** (milestone 6): add to `ShoeRecord` (`include/GameRecord.hpp`, near `dateKey`, with the same additive comment) `bool underConstraint = false;` and `int constraintId = -1;`. In `include/Serialization.hpp`, write both **unconditionally** in `to_json(ShoeRecord&)` and read both with `j.value(key, default)` in `from_json(ShoeRecord&)` — a profile written before the tag loads with `false` / `-1`. Per A9 #8 the tagged shoe **still routes to career history**: do **not** touch `PlayerProfile::addShoeRecord()`'s router.
5. **The two profile fields** in `include/PlayerProfile.hpp` (public, matching `unlockedAchievementIds` / `dailyStreak` style): `std::vector<int> challengesMetIds;` and a `std::vector<ChallengeProgress>` (`struct ChallengeProgress { int id; int current; int best; };` in `Challenge.hpp`) so a streak survives a save/reload mid-run. Serialise both in `include/Serialization.hpp`: written unconditionally (or non-empty, mirroring `unlockedAchievementIds`), read with `jsonOrArray<T>` / `j.value` defaults.
6. **Register everything**: the two new .cpp files in **both** the `Blackjack2` list (after line 120) and the `Blackjack2Tests` list (after line 181); the two test TUs in the test list (after line 250). An unregistered TU looks like coverage and is nothing.
7. **Re-run the FULL suite**: `cmake --build build -j4 && ctest --test-dir build --output-on-failure`, then `ctest --test-dir build -N | tail -1`. Then prove non-vacuity: break each of the four behaviours in turn (return the base rules by reference-effect, advance the streak on a miss, let a continuation advance, drop the pair validation) and record each red, then restore. Also run the clean-configure check into a fresh directory (`cmake -B /tmp/bj_clean_b6a -S . && cmake --build /tmp/bj_clean_b6a -j4`) — an incremental build hides a non-compiling header.
8. **Record the proof in `RESULT.md`** — the red output, the green suite count, the md5 before/after, the four non-vacuity breaks, the three A9 answers with their reasons. **Run no harness command** (`hetero_*.py`), write no `TASK.md`, and make no git mutation.

## Acceptance
- The four named cases went **red first** (compile failure naming the missing headers, recorded) and are **green**.
- The twelve achievement definitions, ids, feed and persistence are **byte-identical** (`git diff --quiet -- include/Achievement.hpp src/Achievement.cpp tests/test_achievements.cpp` clean), `Achievement::Id` still has **12** entries `FirstDeal`…`DeviationFree`, and `ctest -R "AchievementManager defines all 12"` passes **untouched**.
- `include/GameRules.hpp` is **not widened** (`git diff --quiet -- include/GameRules.hpp` clean) — the constraint is a value.
- `rulesForShoe(baseRules)` returns a copy with the constraint applied and the caller's `baseRules` unchanged.
- The streak break lives in **exactly one place** (`onShoeBooked`); `recordHand()` never moves a streak; a streak advances **only** on MET; a continuation shoe advances and breaks nothing.
- Evaluation is at **booking time**, and the near-miss `byHowMuch` is computed from the **record**, so it is correct after `resetPerShoe()`.
- The un-completable (constraint, predicate) pair is **rejected at construction** (and `arm()` refuses it).
- The record tag is **additive**: a profile saved before the tag loads unchanged, and the tagged shoe still feeds the career aggregates (router untouched).
- `tests/test_challenge_streak.cpp` is registered in `CMakeLists.txt`; the suite is green at **≥ 508** (measured 553 at `bd491e9` — never finish below the count you started).
- `include/Challenge.hpp` and `include/ChallengeManager.hpp` exist and contain **none** of the strings `payout`, `reward`, `currency`, `coins` (case-insensitive) — **including in comments**.
- The developer's real profile md5 is unchanged across the suite; the tree is left with only the ten scope files changed.

## Guardrails
- **One item.** B6a is the pure half. No screen, no feeder wiring, no toast queue, no `Game`/`GameRenderer`/`AchievementFeeder` edit — that is B6b. Do not "while I'm here" anything.
- **Never re-order, renumber, insert into, or rename an `Achievement::Id`.** Twelve entries, append-only, persisted through `toInt`/`fromInt`. This is the single most dangerous rule in the feature: renumbering silently rewrites every player's unlocks and has no visible symptom.
- **Do not widen `GameRules`** (rule 2). Every modifier worth using is already a field; the constraint is a `GameRules` **value** plus a field mask, applied to a **copy**.
- **A challenge must never be un-completable by accident** — validate the (constraint, predicate) pair at construction.
- **A challenge never runs inside the Daily** (rule 4). B6a enforces it structurally by never being reachable from the Daily's fixed `dailyRules()`; the UI sentence is B6b's, not this round's.
- **The streak break is evaluated in exactly one place, at the shoe boundary**, and `isContinuation` is not a new shoe. Do not redefine the continuation.
- **Evaluate at booking time**, not by scanning history later — the per-mode vectors are capped 30/20/20.
- **Schema policy (rule 6):** write new fields unconditionally, read with `j.value(key, default)` / `jsonOr*`. A guard must **replace** the throwing line, never follow it (B26). No reader for a field that is not written.
- **A9 #7 is law this round:** the challenge module pays out nothing. The words `payout`, `reward`, `currency`, `coins` must not appear in `include/Challenge.hpp` or `include/ChallengeManager.hpp` **in any comment** — write "cosmetic-only for v1", never "no reward field".
- **A9 #9 is law:** exactly ONE active challenge. Build no picker, no choose-of-three, no multi-arm set.
- **A9 #8 is law:** tagged shoes feed the career aggregates. Do not add a filter, do not route them away, do not touch `addShoeRecord()`.
- Pure module: no SFML type, no `Game&`, no window, no filesystem. ASCII-only strings (U13) — every `name`/`description` in the table.
- Headless-first: no display, no audio device, `test_support::IsolatedHome` for anything touching a real profile; never add a per-test HOME guard.
- No new `AppMode` / `ShoeMode` / `MenuOption` / `Tab` value this round. No second currency, no networking, no second RNG, no parallel engine.
- Do not write `TASK.md`, do not run the harness, no mutating git (`git status`/`diff`/`log` are fine). Do not touch the developer's real profile. Do not invent a number — measure it.

## Do NOT touch
- include/Achievement.hpp
- src/Achievement.cpp
- tests/test_achievements.cpp
- include/AchievementFeeder.hpp
- src/AchievementFeeder.cpp
- include/GameRules.hpp
- src/DailyChallenge.cpp
- include/DailyChallenge.hpp
- src/HandEvaluator.cpp
- include/nlohmann/json.hpp
- .summaries/0.4/CONTEXT.md
- .summaries/0.4/first_handoff.md
- .summaries/0.4/LEDGER.md
<!-- verbatim from the block; the guards below are added because B6a's surface sits directly beside B6b's wiring and the persistence router -->
- src/PlayerProfile.cpp — the `addShoeRecord()` router and `commitDailyResult()`'s streak body are not this round's (A9 #8: a tagged shoe routes to career history exactly as it does today)
- include/Game.hpp
- src/Game.cpp
- src/GameRenderer.cpp
- include/HUDState.hpp
- src/RoundEngine.cpp
- src/SessionLifecycle.cpp
- include/InputHandler.hpp
- src/InputHandler.cpp
- .summaries/0.4/IDEAS.md
- .summaries/0.5/NEXT_STEPS.md
- tools/visual_check/README.md

## Carry over
- B6b owns: the Achievements-screen second list, the shoe-boundary arming, the feeder wiring that feeds **both** evaluators from the one `HandEvent` stream, the toast queue (queue + timer in one change), `tools/visual_check/check_challenges.py`, and the doc strike + marking `IDEAS.md` #7 **Built** — B6a deliberately left both docs untouched.
- The UI phrase B6b must emit **exactly**: `Challenges never run inside the Daily` (its postcheck greps those words).
- B6b consumes this API: `arm(int)/disarm()`, `rulesForShoe(const GameRules&) -> GameRules`, `recordHand(const AchievementManager::HandEvent&)`, `onShoeBooked(const ShoeRecord&) -> ShoeVerdict{Met|Missed|NotShoe, byHowMuch, streakAfter}`, `active()`, `met(id)`, `currentStreak(id)`, `bestStreak(id)`, `Challenge::table()/find(id)/completable(def)`.
- Persistence contract B6b inherits: `ShoeRecord::underConstraint` + `ShoeRecord::constraintId`; `PlayerProfile::challengesMetIds` + `PlayerProfile::challengeProgress` (`{id, current, best}`) — the streak survives save/reload mid-run and survives the 30/20/20 eviction because it was settled at booking.
- The near-miss readout ("finished +$40, needed +$100") is drawn **after** the shoe boundary: read `ShoeVerdict::byHowMuch`, never a live accumulator (the B26 shape).
- A constraint must reach the table: B6b's screen test asserts the game **refuses the disallowed action** under `rulesForShoe` (surrender off → not offered; `maxSplitHands` 2 → a second split rejected). A constraint that is only a label is this feature's most likely failure mode.
- No payout exists anywhere in the challenge module (A9 #7); if anyone later wants one, that is a new decision, not a field to fill in.
- Suite floor for the postchecks is **508**; the tree measured **553** at `bd491e9` — report the number you measured, not the floor.
