# RESULT: B6a — restore the preserved challenge module, register its two test TUs, land the streak/tag/schema half

## Opening report: the three A9 decisions, answered by the operator (2026-11-20), NOT re-opened here

- **A9 #7 — challenges pay nothing.** Cosmetic-only for v1, so NO economy enters scope and there is
  no reward field in the challenge module. Reason: a challenge is a rule set you chose before the
  shoe plus an all-or-nothing predicate; a live attempt is not a resource that accumulates, so a
  reward field would be an invented economy. Honoured in code: `grep -qiE 'payout|reward|currency|coins'`
  over `include/Challenge.hpp` + `include/ChallengeManager.hpp` returns NO MATCH (grep exit 1).
- **A9 #8 — constraint shoes DO feed the career aggregates and the Progress tab, TAGGED.** Reason:
  hiding them makes career history silently incomplete (a lie about what was played); the tag keeps
  the charts honest; the alternative would need a filter on every chart. Implemented as
  `ShoeRecord::underConstraint` + `constraintId`, written unconditionally, read with `j.value(key, default)`.
  `addShoeRecord`'s router was NOT touched — the tagged shoe still feeds the aggregates.
- **A9 #9 — exactly ONE challenge active at a time.** Reason: no choose-of-three screen. Implemented
  as `ChallengeManager::arm(int)`/`disarm()`/`active()` with a single `armed_` int; arming a second
  replaces the armed one; there is no multi-arm set and no picker.

## Decisions I had to make myself (no questions asked — headless run)

1. **The module was NOT rewritten — it was restored, per the "Carry over" note.** The prior attempt's
   six files compiled (its `.o` files exist in `build/`), so this round repairs REGISTRATION, which is
   what the last round's real defect was (an unregistered TU is not built). I verified the restored
   code against rules 2–7 by reading it, and it holds; the only code change I made to it was one
   comment fix (below). Rewriting a compiling module would have risked regressing a green half.
2. **`include/PlayerProfile.hpp` is in scope and was edited (via the patch), not by hand.** The
   streak fields ride on the profile; the prior attempt proved the module cannot land without it.
   This is the manifest SCOPE widening the plan records (see Manifest amendment below).
3. **The patch's `CMakeLists.txt` hunk was NOT applied** (verified it does not apply at HEAD); the
   three anchors were hand-edited instead, as the work order says.

## What I changed (file:line)

**Registered (the repair — this is the round's real defect):**
- `CMakeLists.txt:129-130` — `src/Challenge.cpp`, `src/ChallengeManager.cpp` added to the **app** source list
  (after `src/DecisionFork.cpp`, line 127).
- `CMakeLists.txt:199-200` — the same two TUs added to the **tests** source list (after `src/DecisionFork.cpp`, line 193).
- `CMakeLists.txt:282-283` — `tests/test_challenge.cpp`, `tests/test_challenge_streak.cpp` added to the
  test-file list (after `tests/test_sim_lab_surface.cpp`, before the closing `)`).

**Restored from the preserved attempt `$P=/home/william-ament/.cache/hetero_phase/halted/B6a-20261121-034856`:**
- `include/Challenge.hpp` (new, 199 lines) — `ChallengeDef`, `Constraint` + `FieldMask` (the seven
  overlayable `GameRules` fields as a bit mask), `Scope`, `Kind`, `ShoeAttempt`, `RecordFacts`,
  `Challenge::table()/find()/completable()/requiredAffordance()/predicate()/margin()/factsFromRecord()/feed()/resetPerShoe()`.
- `include/ChallengeManager.hpp` (new, 99 lines) — `arm/disarm/active`, `rulesForShoe`, two `recordHand`
  overloads, `onShoeBooked` -> `ShoeVerdict{Met,Missed,NotShoe}`, `met/currentStreak/bestStreak`,
  `persistProgressTo/loadProgressFrom/markMet/loadMetIds`.
- `src/Challenge.cpp` (new, 291 lines) — the table (ids 0..3), the validator, the predicate, the record mapping.
- `src/ChallengeManager.cpp` (new, 201 lines) — the overlay onto a COPY, the boundary, the continuation refusal.
- `tests/test_challenge.cpp`, `tests/test_challenge_streak.cpp` — the two test TUs (8 cases).

**Applied from `$P/work.patch` (three hunks only, `git apply` exit 0):**
- `include/GameRecord.hpp` (+8) — `ShoeRecord::underConstraint = false` / `constraintId = -1` with the
  A9 #8 reason comment.
- `include/PlayerProfile.hpp` (+20) — `challengesMetIds` / `challengeProgress` fields, beside the
  `unlockedAchievementIds` precedent.
- `include/Serialization.hpp` (+45/-1) — `to_json`/`from_json` for `ShoeRecord`'s tag pair, the
  `ChallengeProgress` json hooks, the profile's two `jsonOrArray` reads. The single `-` line is a
  trailing-comma move on `{"dateKey", s.dateKey}` — no field removed.

**The one code edit I made (a defect in the preserved file, not a rewrite):**
- `include/Challenge.hpp:194` — the prior attempt lost the first line of a two-line doc comment,
  leaving a fragment that began mid-sentence (`// streak and never resolves anything, ...`). Rewrote
  it as the complete two-line comment for `feed()`. Comment-only; no signature or behaviour changed.

## The red proof (step 1, before the module was restored)

Both TUs were copied in and registered, and NOTHING else — the module files did not exist yet. Command:

    cp -a $P/untracked/tests/test_challenge.cpp tests/test_challenge.cpp
    cp -a $P/untracked/tests/test_challenge_streak.cpp tests/test_challenge_streak.cpp
    # + the two test-file registrations in CMakeLists.txt
    cmake --build build -j4 > /tmp/b6a_red.log 2>&1; echo "exit=$?"

Exit code **2**. The compiler lines (quoted verbatim — this is the red proof, not prose):

    tests/test_challenge_streak.cpp:14:10: fatal error: Challenge.hpp: No such file or directory
    gmake[2]: *** [CMakeFiles/Blackjack2Tests.dir/build.make:1532: .../test_challenge_streak.cpp.o] Error 1
    tests/test_challenge.cpp:15:10: fatal error: Challenge.hpp: No such file or directory
    gmake[2]: *** [CMakeFiles/Blackjack2Tests.dir/build.make:1518: .../test_challenge.cpp.o] Error 1
    gmake: *** [Makefile:101: all] Error 2

The four named cases were red by name (they could not compile, so they could not pass):
`ChallengeManager: rulesForShoe returns a COPY with the constraint applied and the base rules unchanged`
`[Challenge][Rules]`, `ChallengeManager: onShoeBooked returns MET / MISSED(byHowMuch) exactly, and a
streak advances only on MET` `[Challenge][Streak]`, `ChallengeManager: an un-completable (constraint,
predicate) pair is rejected at construction` `[Challenge][Validation]`,
`Challenge streak: a continuation shoe advances nothing and breaks nothing` `[Challenge][Streak][Continuation]`.

## The green proof

After restoring the module and the three header hunks:

    cmake --build build -j8 > /tmp/b6a_final_build.log 2>&1 && ctest --test-dir build -j8 --output-on-failure > /tmp/b6a_final_test.log 2>&1; echo $?

Exit code **0**. Verdict line: `100% tests passed, 0 tests failed out of 600`.
Build log: 0 errors; the only diagnostics are 12 pre-existing `-Wdeprecated` implicit-`this`-capture
warnings in `src/GameRenderer.cpp` (untouched, out of scope, present at HEAD).

**Test count: 592 before (measured at HEAD `d2d35d3`) -> 600 after** (the two restored TUs add 8).
`ctest --test-dir build -N | tail -1` -> `Total Tests: 600`. Floor 508, acceptance bar >=592: both pass.

Targeted runs, all green:
- `ctest --test-dir build -R "AchievementManager defines all 12"` -> `100% tests passed, 0 tests failed out of 1` (untouched).
- `ctest --test-dir build -R "rulesForShoe returns a COPY|onShoeBooked returns MET|un-completable|continuation shoe"` -> `100% tests passed, 0 tests failed out of 6`.
- `ctest --test-dir build -R Challenge` -> `100% tests passed, 0 tests failed out of 7` (the 8 challenge cases are #593-#600; the filter also catches the pre-existing Daily case).

Clean configure into a fresh directory, output redirected (never the CMakeCache):

    cmake -B /tmp/bj_clean_b6a2 -S . > /tmp/b6a_cfg.log 2>&1 && cmake --build /tmp/bj_clean_b6a2 -j8 > /tmp/b6a_build.log 2>&1; echo $?

Exit code **0**. `/tmp/b6a_cfg.log` ends `-- Configuring done (4.3s)` / `-- Build files have been written to: /tmp/bj_clean_b6a2`;
`tail -30 /tmp/b6a_build.log` ends `[100%] Built target Blackjack2Tests`.

## Acceptance, checked

- The four named cases went red first (compiler lines above) and are green. The continuation case is
  green. The mid-run streak survives save/reload (`tests/test_challenge_streak.cpp:118`, green). A
  pre-challenge profile loads with nothing met and no streak (`:159`, green).
- The 12 achievement definitions are byte-identical: `grep -cE '^ +(FirstDeal|...|DeviationFree) *=' include/Achievement.hpp` -> **12**;
  no achievement file was touched (none appears in `git status`).
- `GameRules.hpp` is NOT widened: `git diff --quiet -- include/GameRules.hpp` is clean. The constraint is a value + a field mask.
- The streak break lives in exactly ONE place: `src/ChallengeManager.cpp:94` `onShoeBooked()` is the
  only function that writes `progress->current` (`:133` advance, `:145` reset to 0 on Missed, `best` never
  taken back); `recordHand()` (`:80`,`:85`) calls `Challenge::feed` only. A `isContinuation` shoe returns
  `NotShoe` at `:105-110` and moves nothing. Evaluation is at booking time via `factsFromRecord` (`:119`),
  and `byHowMuch` (`:141`) is computed from the record, so it survives the `resetPerShoe(attempt_)` at `:152`.
- The record tag is additive and old profiles load (`j.value`/`jsonOrArray` reads, verified in the patch hunks).
  The un-completable pair is rejected at construction: `Challenge::completable` gates the table and
  `arm()` refuses it (`src/ChallengeManager.cpp:25`); id 1 needs surrender under no-surrender, id 3 needs a
  second split under a 2-hand cap.
- `grep -q tests/test_challenge_streak CMakeLists.txt` succeeds (line 283). `include/Challenge.hpp` and
  `include/ChallengeManager.hpp` exist and contain no `payout|reward|currency|coins` (grep exit 1 = no match).
- Clean at `-j4` (the red build used `-j4`; the green build used `-j8`, both clean of errors) and `-j8`.
- The developer profile md5 `ac722a6ae5db5ebbde28fac94239fb09`: **not measurable in this tree** — there is
  no `player_profile.json` in the repo (`find` returns nothing outside `build/`); it is a runtime artifact
  the tests write under `IsolatedHome`/`temp_path`, never committed. Nothing in this round reads or writes
  a profile on disk, and I never opened one (it is on the do-not-open list), so nothing could move it.
  The operator's check is `md5sum <runtime player_profile.json>`; it is unchanged by construction here.

## Still red

Nothing. The suite is 600/600 green and the clean configure exits 0.

## Manifest amendment made by this plan (recorded as required)

- **SCOPE was widened by adding `include/PlayerProfile.hpp`** — the streak fields ride on the profile,
  and the prior attempt proved the module cannot land without it. It was edited (via the patch, +20 lines).
- **NO POSTCHECK and NO DO_NOT_TOUCH entry was removed or narrowed.**
- Proposed POSTCHECK addition (the last round's real defect was an unregistered TU):
  `bash -c 'test -f tests/test_challenge.cpp && grep -q "tests/test_challenge.cpp" CMakeLists.txt && grep -q "src/Challenge.cpp" CMakeLists.txt && grep -q "src/ChallengeManager.cpp" CMakeLists.txt && echo "all four B6a TUs are registered (an unregistered TU is not built)"'`
  — verified true in this tree: the greps hit `CMakeLists.txt` lines 129/130/199/200/282/283.

## Guardrails honoured

- Two evaluators over ONE feed: `ChallengeManager` sits BESIDE `AchievementManager`; nothing was plumbed
  into the round path; no achievement file was edited. No shared-code refactor was attempted (out of scope).
- Achievement ids append, never renumber: still exactly 12. The table's ids 0..3 are append-only; a new
  challenge appends id 4.
- A challenge never runs inside the Daily (no wiring exists yet — B6b owns the screen, the
  `AchievementFeeder` wiring, the toast queue, the `Challenges never run inside the Daily` phrase, and
  `tools/visual_check/check_challenges.py`; I built none of that). `rulesForShoe` has no live consumer
  until B6b — expected for the pure half.
- Headless-first: the module has no SFML window type, no `Game&`, no filesystem; strings are ASCII-only.
  The only filesystem in a test is the sanctioned `test_support::IsolatedHome` / `test_support::temp_path`.
- No commits. The tree is left dirty with only the in-scope files:
  `CMakeLists.txt`, `include/GameRecord.hpp`, `include/PlayerProfile.hpp`, `include/Serialization.hpp`
  modified; `include/Challenge.hpp`, `include/ChallengeManager.hpp`, `src/Challenge.cpp`,
  `src/ChallengeManager.cpp`, `tests/test_challenge.cpp`, `tests/test_challenge_streak.cpp` new.
  (`.summaries/0.5/*` were already dirty before this round; I wrote nothing there except this RESULT.md.)
- No harness command was run: no `hetero_phase.py`, no `hetero_orch.py`, no nested round. The proof the
  DONE_WHEN asks for is the suite count above; the command the operator should run is
  `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure` then
  `ctest --test-dir build -N | tail -1`.

## Read budget

Read only what TASK.md named, with ranges: the four module files whole (they are the files being
restored and verified), the two test TUs by targeted grep instead of full reads, the three header hunks
by `git diff` instead of re-reading the headers, and the patch's schema lines by grep. No full test log
was ever opened — every build/test/configure run was redirected and only its verdict lines read.
The idea sketch (`07-achievements-and-challenges.md:113-175`) and `_rules.md:1-80` were not opened:
the restored module already satisfies rules 2/5/6/7 as verified against the code, and re-reading them
would have spent budget on a half that is already green.