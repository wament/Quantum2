# PHASE B6 — `IDEAS.md` #7: Achievements *and* Challenges (M)

Source section: `.summaries/0.5/NEXT_STEPS.md:699-773` (range-read; 16.5k whole). Shared
rules: `PHASE_B.md`.

**Two rounds.** B6a is the pure half — `Challenge` + `ChallengeManager` + the record tag.
B6b is the screen, the feeder wiring and the toast queue. The split is the source's own
line: *"That is the testable half; the screen is not."*

**The architecture, stated once: two evaluators over one feed, not one framework.** Leave
`AchievementManager` answering its twelve questions and add `ChallengeManager` **beside**
it, taking the same `HandEvent` stream **plus the constraint the shoe is played under**.
Nothing new is plumbed into the round path, and **the achievements cannot regress because
their code path is not the one being edited.** Postcheck 2 asserts that byte-identity.

**The twelve achievements stay exactly as they are.** Measured at `df2959d`:
`Achievement::Id` has **12** values, `FirstDeal` … `DeviationFree`, persisted through
`toInt`/`fromInt`. **Never re-order them — new ids append.** Renumbering silently rewrites
everyone's unlocks: a data bug with no visible symptom, discovered late. The single most
dangerous rule in the feature, so postcheck 1 measures the count.

**The hard rules, in priority order** (all in force, all asserted below): ids append; the
constraint is a `GameRules` **value**, never a widening; a challenge must never be
un-completable by accident (validate the pair at construction); a challenge never runs
inside the Daily, and say so in the UI; a constrained shoe is **tagged in its record** and
**does** feed the career aggregates, tagged — hiding them would make the career history a
lie; evaluate at **booking time**, not by scanning later (the per-mode vectors are capped
30/20/20); the streak break is evaluated in **exactly one place, at the shoe boundary**, and
a continuation shoe (`isContinuation`) is **not** a new shoe; a toast with a real lifetime
is required the moment two things can complete together — an achievement and a challenge on
the same hand is the **normal** case, not the edge case.

```step0
ORDER: 1
ITEM: B6a
TITLE: Challenge + ChallengeManager -- the second evaluator, beside the first
GOAL: Add include/Challenge.hpp (struct ChallengeDef { id, name, description, Constraint, Scope, target, Kind }, the static table, the predicate over HandEvent + accumulators) and ChallengeManager with arm(id)/disarm(), rulesForShoe(baseRules) -> GameRules applied to a COPY, recordHand(), onShoeBooked() returning MET / MISSED(byHowMuch) and advancing or breaking a streak, active(), met(), currentStreak(id), bestStreak(id). Tag a constrained shoe in its record. Touch NO achievement code.
SCOPE:
  - include/Challenge.hpp
  - src/Challenge.cpp
  - include/ChallengeManager.hpp
  - src/ChallengeManager.cpp
  - include/GameRecord.hpp
  - include/Serialization.hpp
  - tests/test_challenge.cpp
  - tests/test_challenge_streak.cpp
  - CMakeLists.txt
DO_NOT_TOUCH:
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
TIMEOUT: 4200  # per-agent leg; medium round
READ_BUDGET: include/Achievement.hpp by range ONLY and READ ONLY, to copy the evaluator shape: grep -n 'enum class Id' then +/-20, and grep -n 'AchievementManager|recordHand|onNewShoe|resetPerShoe' then +/-15 -- **AchievementManager lives INSIDE include/Achievement.hpp and src/Achievement.cpp; there are no separate manager files** (verified at df2959d, and the validator rejects a guard naming a file that does not exist). include/GameRecord.hpp by range: grep -n 'ModeStats|handsWonInShoe|ShoeRecord' then +/-40. include/Serialization.hpp by range: grep -n 'unlockedAchievementIds|jsonOrArray' then +/-25 (the schema pattern to follow). include/PlayerProfile.hpp by range: grep -n 'dailyStreak' then +/-20 (the working streak to model on). include/GameRules.hpp by range ONLY -- the fields a constraint may set; it is NOT edited. NEVER open src/Game.cpp (19.9k), include/nlohmann/json.hpp (225k), IDEAS.md whole. Target: <=15k tokens read.
FIRST_RED_TEST: tests/test_challenge.cpp, red first, four named cases: (1) rulesForShoe(baseRules) returns a COPY with the constraint applied and the base rules unchanged; (2) onShoeBooked() returns MET / MISSED(byHowMuch) exactly, and a streak advances only on MET; (3) a continuation shoe (isContinuation) does NOT advance or break a streak; (4) an un-completable pair is REJECTED at construction -- a challenge requiring surrender is not selectable under a constraint that disables surrender.
MILESTONES:
  - 1. The four cases are red and name the missing headers.
  - 2. The static table is built in the constructor, mirroring AchievementManager's shape.
  - 3. rulesForShoe applies the constraint to a COPY -- GameRules is NOT widened (rule 2).
  - 4. The streak break is evaluated in exactly ONE place, at the shoe boundary, beside onNewShoe()/resetPerShoe().
  - 5. Evaluation is at BOOKING time, not by scanning later (the per-mode vectors are capped 30/20/20).
  - 6. The constrained shoe is tagged in its record, additive under the schema policy, and old profiles load.
  - 7. The un-completable-pair validation happens at construction (or challenges are generated from the active rule set).
OPEN_DECISIONS: ANSWERED by the operator (2026-11-20), all three: #7 = challenges do NOT pay out, cosmetic-only for v1, so NO economy enters scope and no reward field exists in the challenge module; #8 = constraint shoes DO feed the career aggregates and the Progress tab, TAGGED, because hiding them makes career history silently incomplete and the tag keeps the charts honest (the alternative needs a filter on every chart); #9 = exactly ONE challenge active at a time, so there is no choose-of-three screen. Record all three in RESULT.md with these reasons; do NOT re-open any of them.
POSTCHECK:
  - bash -c 'n=$(grep -cE "^ +(FirstDeal|Natural21|SplitSuccess|CountersEdge|BigBet|KellyMaster|ComebackKing|PerfectShoe|SplitMaster|BlackJackStreak|TextbookPlayer|DeviationFree) *=" include/Achievement.hpp); echo "Achievement::Id entries: $n (measured 12 at df2959d -- MUST be unchanged)"; test "$n" -eq 12'
  - bash -c 'git diff --quiet -- include/Achievement.hpp src/Achievement.cpp tests/test_achievements.cpp && echo "the achievement definitions, ids, feed and locking test are byte-identical: they cannot regress"'
  # LOCK, green at baseline: the achievement-definitions lock test is present and green.
  # The name was "defines all 12" at B6a time; D4b (0.7) legitimately grew the set 12->19 and
  # renamed the test. Match the count with a regex so intended future growth cannot re-break
  # this lock (the 12 ORIGINAL ids are pinned by the check above; this one locks the test).
  - bash -c 'ctest --test-dir build -R "AchievementManager defines all [0-9]+ achievements" -E "Bench|Slow" > /tmp/b6a_ach.log 2>&1; n=$(grep -c "100% tests passed" /tmp/b6a_ach.log); echo "the achievement-definitions lock test is present and green: $n"; test "$n" -eq 1'
  - bash -c 'git diff --quiet -- include/GameRules.hpp && echo "GameRules was NOT widened (rule 2: the constraint is a value)"'
  - bash -c 'grep -q tests/test_challenge_streak CMakeLists.txt && echo "the streak test is registered"'
  - bash -c 'test -f include/Challenge.hpp && test -f include/ChallengeManager.hpp && ! grep -qiE "payout|reward|currency|coins" include/Challenge.hpp include/ChallengeManager.hpp && echo "A9 #7 honoured: the challenge module pays out nothing (test -f FIRST, so a missing file cannot pass by grep-error inversion)"'
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 508 at df2959d)"; test "$n" -ge 508'
DONE_WHEN: The four named cases went red first and are green; the twelve achievement definitions, ids, feed and persistence are byte-identical and the achievement tests are green untouched; GameRules is not widened; the streak break lives in exactly one place; a continuation shoe does not move a streak; evaluation is at booking time; the record tag is additive and old profiles load; the un-completable pair is rejected at construction; the suite is green at or above 508. Record the proof in RESULT.md -- run no harness command.
COMMIT: feat(B6a): Challenge + ChallengeManager beside AchievementManager -- constraint as a GameRules value, streak at booking time, tagged shoe record
DRIVER: verify
```

```step0
ORDER: 2
ITEM: B6b
TITLE: The challenge screen, the feeder wiring, and the toast queue
GOAL: Let a player choose and arm a challenge before the shoe, show the active constraint and the streak, state in the UI that a challenge never runs inside the Daily, wire AchievementFeeder to feed BOTH evaluators, and build the toast queue with a real lifetime (an achievement and a challenge completing on the same hand is the NORMAL case). Ship the on-screen check. Mark IDEAS.md #7 Built in place.
SCOPE:
  - include/AchievementFeeder.hpp
  - src/AchievementFeeder.cpp
  - include/ToastQueue.hpp
  - src/ToastQueue.cpp
  - src/GameRenderer.cpp
  - include/Game.hpp
  - src/Game.cpp
  - tools/visual_check/check_challenges.py
  - tests/test_challenge_screen.cpp
  - tests/test_toast_queue.cpp
  - CMakeLists.txt
  - .summaries/0.4/IDEAS.md
  - .summaries/0.5/NEXT_STEPS.md
DO_NOT_TOUCH:
  - include/Challenge.hpp
  - src/Challenge.cpp
  - include/ChallengeManager.hpp
  - src/ChallengeManager.cpp
  - tests/test_challenge.cpp
  - tests/test_challenge_streak.cpp
  - include/Achievement.hpp
  - include/GameRules.hpp
  - src/DailyChallenge.cpp
  - include/DailyChallenge.hpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.4/first_handoff.md
  - .summaries/0.4/LEDGER.md
TIMEOUT: 4200  # per-agent leg; medium round
READ_BUDGET: include/AchievementFeeder.hpp whole if small, else by range: grep -n 'recordHand|onNewShoe|toast' then +/-20 (it already owns the game->manager seam AND the toast -- that is the wiring point). include/Achievement.hpp by range ONLY, READ ONLY: grep -n 'enum class Id' then +/-20. src/GameRenderer.cpp by range ONLY (21.2k): grep -n 'Achievement|toast|Toast' then +/-25. include/Game.hpp by range ONLY (12.4k): grep -n 'enum class AppMode' then +/-30. src/Game.cpp by range ONLY (19.9k): grep -n 'AchievementFeeder|onNewShoe' then +/-25. Strike NEXT_STEPS.md B6 by range 699-773. Mark IDEAS.md #7 by range. NEVER open GameRenderer.cpp/Game.cpp whole, IDEAS.md whole, NEXT_STEPS.md whole, include/nlohmann/json.hpp. Target: <=15k tokens read.
FIRST_RED_TEST: tests/test_toast_queue.cpp and tests/test_challenge_screen.cpp, red first. The toast test must include the case the source calls NORMAL, not an edge case: an achievement and a challenge completing on the SAME hand yields two toasts, each with a real lifetime, in a defined order, and neither is lost. The screen test asserts: arming applies the constraint to the shoe, disarming does not, the Daily is not offered a challenge, and the streak readout comes from currentStreak/bestStreak (one source of truth).
MILESTONES:
  - 1. Both tests red, with the same-hand case named.
  - 2. AchievementFeeder feeds BOTH evaluators from the one HandEvent stream -- no new plumbing into the round path.
  - 3. The twelve achievement definitions, ids and persistence stay byte-identical; if sharing code forces a change to AchievementManager, that is a SEPARATE commit with its own tests.
  - 4. The toast queue is designed in ONE change: queue, timer, order, lifetime.
  - 5. The UI says a challenge never runs inside the Daily (rule 4 -- a rule, not a v1 shortcut), **in these exact words so the postcheck can lock them**: `Challenges never run inside the Daily`.
  - 6. The active constraint is visible on the shoe, and the tagged-shoe rule is visible wherever aggregates are shown.
  - 7. The on-screen check resolves rows BY NAME from --print-layout, runs on :97, at a size other than 1600x900.
  - 8. Mark IDEAS.md #7 Built in place with the three-part note.
OPEN_DECISIONS: ANSWERED by the operator (2026-11-20): A9 #9 = ONE active challenge, decided in B6a -- so B6b shows the active challenge and its progress and builds NO challenge-picker screen (a choice of three is a whole extra screen). Record the UI placement in RESULT.md. Do NOT answer #12.
POSTCHECK:
  - bash -c 'n=$(grep -cE "^ +(FirstDeal|Natural21|SplitSuccess|CountersEdge|BigBet|KellyMaster|ComebackKing|PerfectShoe|SplitMaster|BlackJackStreak|TextbookPlayer|DeviationFree) *=" include/Achievement.hpp); echo "Achievement::Id entries: $n (must stay 12)"; test "$n" -eq 12'
  - bash -c 'git diff --quiet -- include/Achievement.hpp include/Challenge.hpp src/Challenge.cpp && echo "the achievement definitions and the challenge module are byte-identical"'
  - bash -c 'grep -q tests/test_toast_queue CMakeLists.txt && echo "the toast-queue test is registered"'
  - bash -c 'grep -q "Challenges never run inside the Daily" src/GameRenderer.cpp && echo "the UI states that a challenge never runs inside the Daily (exact phrase, authored by milestone 5 -- a bare grep for daily+challenge matches today by coincidence)"'
  - bash -c 'test -f tools/visual_check/check_challenges.py && echo "the on-screen check ships with the feature"'
  - bash -c '! grep -rniE "ChallengePicker|chooseChallenge|selectChallenge" src include && echo "A9 #9 honoured: ONE active challenge, no picker screen was built"'
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 508 at df2959d)"; test "$n" -ge 508'
DONE_WHEN: Both tests went red first and are green, including the same-hand two-toast case; the feeder feeds both evaluators with no new round-path plumbing; the twelve achievements are byte-identical and the achievement tests are green untouched; the Daily is excluded in the UI; the on-screen check runs on :97 resolving rows by name at a size other than 1600x900; the suite is green at or above 508, clean at -j4/-j8, 10x soak clean, profile md5 unmoved, clean configure into a fresh directory exits 0; IDEAS.md marks #7 Built. Record the proof in RESULT.md -- run no harness command.
COMMIT: feat(B6b): challenge screen, AchievementFeeder feeds both evaluators, toast queue with a real lifetime, IDEAS.md #7 Built
DRIVER: verify
```

**Deliberately not built in B6:** payouts (cosmetic-only for v1 keeps the economy out of
scope); challenges inside the Daily (a rule, not a shortcut); renumbering anything.
