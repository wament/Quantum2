# TASK: B6a — restore the preserved challenge module, register its two test TUs, and land the streak/tag/schema half (touch NO achievement code)

## Files in scope
- `include/Challenge.hpp`
- `src/Challenge.cpp`
- `include/ChallengeManager.hpp`
- `src/ChallengeManager.cpp`
- `include/GameRecord.hpp`
- `include/Serialization.hpp`
- `include/PlayerProfile.hpp`
- `tests/test_challenge.cpp`
- `tests/test_challenge_streak.cpp`
- `CMakeLists.txt`

## Read first
Read ONLY these, with the line ranges given. Ranged reads only — never open a whole file that is listed with a range. `.summaries/0.5/TASK.md` (this file) is read first, whole.
- `include/Challenge.hpp` whole -- the prior attempt's value types: `ChallengeDef`, `Constraint` + `FieldMask`, `Scope`, `Kind`, `ShoeAttempt`, `RecordFacts`, the predicate/validator API. It is the file the RED postcheck demands exist.
- `include/ChallengeManager.hpp` whole -- the prior attempt's manager: `arm`/`disarm`/`active`, `rulesForShoe`, `recordHand`, `onShoeBooked` → `ShoeVerdict{Met,Missed,NotShoe}`, `met`/`currentStreak`/`bestStreak`, `persistProgressTo`/`loadProgressFrom`/`markMet`/`loadMetIds`.
- `src/Challenge.cpp` whole -- the table (ids 0..3), `requiredAffordance`, `completable`, `factsFromRecord`, `predicate`, `margin`, `feed`, `resetPerShoe`.
- `src/ChallengeManager.cpp` whole -- the overlay onto a COPY, the boundary that advances/breaks the streak, the continuation refusal.
- `tests/test_challenge.cpp` whole -- the four named cases (rulesForShoe copy, MET/MISSED + streak, un-completable pair, feed-never-moves-a-streak, the record tag).
- `tests/test_challenge_streak.cpp` whole -- the continuation case, the mid-run save/reload case, the pre-field profile case.
- `include/Achievement.hpp` lines 17-80 -- READ ONLY, the evaluator shape to mirror: the 12 `Id` values and `HandEvent`'s exact field names.
- `src/Achievement.cpp` lines 118-160 -- READ ONLY, `onNewShoe()` resolve-then-`resetPerShoe()` ordering, the boundary shape to mirror.
- `include/GameRecord.hpp` lines 130-235, 260-310, 320-360 -- `HandOutcome`/`RoundRecord`/`ShoeRecord` fields, `handsWonInShoe`, `netProfit`, `computeCareerStatsHistory` (what the tag must not disturb).
- `include/Serialization.hpp` lines 170-235, 300-345, 345-441 -- the `to_json`/`from_json` hooks for `ShoeRecord`/`ModeStats`/`PlayerProfile` and the `jsonOr*` helpers: the schema pattern to follow.
- `include/PlayerProfile.hpp` lines 1-148 -- the profile fields and the additive-field precedent (`unlockedAchievementIds`), the streak model (`dailyStreak`).
- `include/GameRules.hpp` lines 19-45 -- READ ONLY, the seven fields a constraint may set. This file is NOT edited.
- `include/Hand.hpp` lines 1-25 -- `Hand(cards)`, `isBlackjack()`, `isBust()`, the record-derived predicates the boundary reads.
- `tests/test_support.hpp` lines 120-190 -- `IsolatedHome` and `temp_path`, the only sanctioned filesystem in a test.
- `CMakeLists.txt` lines 110-131, 175-196, 240-275 -- the three anchors to edit: the app source list, the tests source list, the test-file list.
- `.summaries/0.5/ideas/07-achievements-and-challenges.md` lines 113-175 -- this idea's implementation sketch, headless test surface, and gotchas.
- `.summaries/0.5/ideas/_rules.md` lines 1-80 -- the eight inherited rules (2, 5, 6, 7 bind this round).

## Do exactly
1. **Write the failing test FIRST and confirm it is red.** The two test TUs already exist in the preserved attempt; put them in the tree and register them, and nothing else:
   - `P=/home/william-ament/.cache/hetero_phase/halted/B6a-20261121-034856`
   - `cp -a $P/untracked/tests/test_challenge.cpp tests/test_challenge.cpp`
   - `cp -a $P/untracked/tests/test_challenge_streak.cpp tests/test_challenge_streak.cpp`
   - Register BOTH in the tests list of `CMakeLists.txt` (insert after `tests/test_sim_lab_surface.cpp`, line ~272, before the closing `)`).
   - Run `cmake --build build -j4 2>&1 | tail -40`. **It MUST exit non-zero.** The named red test ids are `ChallengeManager: rulesForShoe returns a COPY with the constraint applied and the base rules unchanged` `[Challenge][Rules]`, `ChallengeManager: onShoeBooked returns MET / MISSED(byHowMuch) exactly, and a streak advances only on MET` `[Challenge][Streak]`, `ChallengeManager: an un-completable (constraint, predicate) pair is rejected at construction` `[Challenge][Validation]`, and `Challenge streak: a continuation shoe advances nothing and breaks nothing` `[Challenge][Streak][Continuation]`. Capture the compiler lines ("'Challenge.hpp' file not found" / "no such file") — quote them in RESULT.md as the red proof. A red that is only asserted in prose is not a red.
2. **Restore the module and the record/profile/schema hunks** (this is the repair the last round never got scored, not a rewrite):
   - `cp -a $P/untracked/include/Challenge.hpp include/Challenge.hpp`
   - `cp -a $P/untracked/include/ChallengeManager.hpp include/ChallengeManager.hpp`
   - `cp -a $P/untracked/src/Challenge.cpp src/Challenge.cpp`
   - `cp -a $P/untracked/src/ChallengeManager.cpp src/ChallengeManager.cpp`
   - `git apply --include=include/GameRecord.hpp --include=include/PlayerProfile.hpp --include=include/Serialization.hpp $P/work.patch` (verified to apply cleanly at HEAD `d2d35d3`; it adds `underConstraint`/`constraintId` to `ShoeRecord`, their `to_json`/`from_json` pair, the `ChallengeProgress` json hooks, and `challengesMetIds`/`challengeProgress` on the profile).
   - **Do NOT apply the patch's `CMakeLists.txt` hunk** — it does not apply at HEAD (verified). Hand-edit the three anchors instead: `src/Challenge.cpp` + `src/ChallengeManager.cpp` in BOTH source lists (after `src/DecisionFork.cpp` at line 127 and line 193), and the two test TUs in the tests list (step 1 already did that one).
3. **The static table is built once, mirroring `AchievementManager`'s shape** — `Challenge::table()` builds ids 0..3 on first use and never mutates them; ids are append-only, never renumbered.
4. **`rulesForShoe` applies the constraint to a COPY** — only the fields flagged in `Constraint::applies` are overlaid; the caller's `GameRules` is `const&` and is never mutated. `GameRules` is NOT widened (rule 2).
5. **The streak break lives in exactly ONE place: `onShoeBooked()`.** `recordHand()` updates accumulators only. Resolve from the booked `ShoeRecord` (`factsFromRecord`), advance on Met, reset `current` to 0 on Missed (never `best`), then `resetPerShoe(attempt_)`. A `isContinuation` shoe returns `NotShoe` and moves nothing.
6. **Evaluation is at BOOKING time, not by scanning history** — the per-mode vectors are capped 30/20/20, so a later scan silently reads a window. The near-miss `byHowMuch` is computed from the record, so it stays correct after the reset that follows it (the B26 shape).
7. **The constrained shoe is tagged in its record** — `underConstraint` + `constraintId`, written unconditionally, read with `j.value(key, default)`; a profile written before the tag loads untagged and is otherwise byte-identical. The tagged shoe still feeds the career aggregates (A9 #8) — do not touch `addShoeRecord`'s router.
8. **The un-completable pair is rejected at construction** — `Challenge::completable(requiredAffordance(id), constraint)` gates the table and `arm()` refuses a failing pair (id 1: needs surrender under a no-surrender constraint; id 3: needs a second split under a 2-hand cap).
9. **Re-run the FULL suite**: `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure`, then `ctest --test-dir build -N | tail -1`. Then `ctest --test-dir build -R "AchievementManager defines all 12"` → must print `100% tests passed`. Then a clean configure into a fresh dir with output redirected: `cmake -B /tmp/bj_clean_b6a2 -S . > /tmp/b6a_cfg.log 2>&1 && cmake --build /tmp/bj_clean_b6a2 -j8 > /tmp/b6a_build.log 2>&1; echo $?` — read the log with `tail -30 /tmp/b6a_build.log`, never the CMakeCache.
10. Write `.summaries/0.5/RESULT.md`: the red proof, the green proof, the suite count, and **all three A9 decisions with the operator's reasons** — #7 challenges pay nothing (cosmetic-only for v1, so no economy and no reward field), #8 constraint shoes DO feed the career aggregates and Progress tab, TAGGED (hiding them makes career history silently incomplete; the tag keeps the charts honest; the alternative needs a filter on every chart), #9 exactly ONE challenge active at a time (so no choose-of-three screen). Do not re-open any of them. Run no harness command.

## Acceptance
- The four named cases went red first (compiler lines quoted) and are green; the continuation case is green; the mid-run streak survives save/reload; a pre-challenge profile loads with nothing met and no streak.
- The twelve achievement definitions, ids, feed and persistence are byte-identical and `AchievementManager defines all 12 achievements, none unlocked initially` is green untouched.
- `GameRules.hpp` is not widened; the constraint is a value.
- The streak break lives in exactly one place; a continuation shoe moves nothing; evaluation is at booking time.
- The record tag is additive and old profiles load; the un-completable pair is rejected at construction.
- `grep -q tests/test_challenge_streak CMakeLists.txt` succeeds; `include/Challenge.hpp` and `include/ChallengeManager.hpp` exist and contain no `payout|reward|currency|coins` (case-insensitive).
- The suite is green at **≥ 592** (measured 592 at HEAD `d2d35d3`; the manifest floor is 508; the restored TUs add 8 → expect ~600), clean at `-j4` and `-j8`, clean configure into a fresh directory exits 0, the developer profile md5 `ac722a6ae5db5ebbde28fac94239fb09` unmoved.

## Guardrails
- **Two evaluators over ONE feed.** `ChallengeManager` sits BESIDE `AchievementManager`; nothing is plumbed into the round path, and no achievement file is edited. If sharing code would force a change to `AchievementManager`, that is out of scope for this round — do not do it.
- **Achievement ids append, never renumber.** The 12 `Achievement::Id` entries must stay exactly 12.
- **The constraint is a `GameRules` value + a field mask.** Widening `GameRules` is a hard no.
- **A9 #7 is law in this module:** no payout, no reward, no currency, no coins — not in a comment, not in an identifier. The RED postcheck greps those words case-insensitively across both headers.
- **A challenge never runs inside the Daily**, and a challenge is never un-completable by accident.
- **Schema policy (rule 6):** write new fields unconditionally, read with `j.value(key, default)` / `jsonOr*`; nested readers stay guarded — a throw in `from_json` relocates the whole profile.
- **Headless-first (rule 7):** the module has no SFML window type, no `Game&`, no filesystem. ASCII-only strings.
- **Read discipline (this is what killed the last round, 127,907 tokens = 101% of the window):** read ONLY the list above, with ranges. NEVER open `include/nlohmann/json.hpp` (920 KB), `src/Game.cpp`, `src/GameRenderer.cpp`, `include/Game.hpp`, `src/SessionLifecycle.cpp`, `src/PlayerProfile.cpp`, `include/Player.hpp`, any `hetero_*.py`, any `CMakeCache.txt`, any `player_profile.json`, `.summaries/0.4/CONTEXT.md`, `NEXT_STEPS.md`, `IDEAS.md`. Redirect build/configure output to a file and `tail` it.
- **No commits.** The driver commits. Leave the tree dirty with only the in-scope files.
- **Manifest amendment made by this plan (record it in RESULT.md):** SCOPE was widened by adding `include/PlayerProfile.hpp` (the streak fields ride on the profile; the prior attempt proved the module cannot land without it). NO POSTCHECK and NO DO_NOT_TOUCH entry was removed or narrowed. Proposed POSTCHECK addition (the last round's real defect was an unregistered TU): `bash -c 'test -f tests/test_challenge.cpp && grep -q "tests/test_challenge.cpp" CMakeLists.txt && grep -q "src/Challenge.cpp" CMakeLists.txt && grep -q "src/ChallengeManager.cpp" CMakeLists.txt && echo "all four B6a TUs are registered (an unregistered TU is not built)"'`.

## Do NOT touch
- `include/Achievement.hpp`
- `src/Achievement.cpp`
- `tests/test_achievements.cpp`
- `include/AchievementFeeder.hpp`
- `src/AchievementFeeder.cpp`
- `include/GameRules.hpp`
- `src/DailyChallenge.cpp`
- `include/DailyChallenge.hpp`
- `src/HandEvaluator.cpp`
- `include/nlohmann/json.hpp`
- `.summaries/0.4/CONTEXT.md`
- `.summaries/0.4/first_handoff.md`
- `.summaries/0.4/LEDGER.md`

## Carry over
- The prior attempt is at `/home/william-ament/.cache/hetero_phase/halted/B6a-20261121-034856`; its six files COMPILED (the `.o` files exist in `build/`), so this round repairs registration, it does not rewrite the module.
- The last round scored FAIL on `scope_respected` only because its TASK.md's scope section parsed to 0 patterns; every postcheck was green and the gate died mid-round. Do not delete or reword any gate.
- The patch's `CMakeLists.txt` hunk does NOT apply at HEAD — hand-edit the three anchors; the other three hunks apply cleanly.
- B6b owns the screen, the `AchievementFeeder` wiring, the toast queue, the Daily-exclusion UI phrase `Challenges never run inside the Daily`, and `tools/visual_check/check_challenges.py`. Build none of that here.
- No wiring exists yet: nothing in `Game`/`GameRenderer` calls `ChallengeManager`. `rulesForShoe` has no live consumer until B6b — that is expected for the pure half.
- The table's ids 0..3 are append-only from here; a new challenge appends id 4.
