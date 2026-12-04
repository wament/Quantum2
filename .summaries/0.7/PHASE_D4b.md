# PHASE D4b -- the achievements tier: append the simple feats the operator moved out of challenges (DECISIONS_07.md D4a-1)

PHASE: D4b. GOAL: the "win 1 hand / 2 in a row / first split / first double" tier the operator rejected for CHALLENGES lands where it belongs -- the ACHIEVEMENTS table, which already carries 12. Append ids, never renumber. DEPENDS_ON: none. Exemplar: `.summaries/0.6/PHASE_C1a.md`.
THE GROUND TRUTH: achievements are a SEPARATE, built system -- the right home. `include/Achievement.hpp:17-31` is `enum class Id : int` with 12 values (0..11); the table is `Achievement.cpp:19-33`; thresholds are named constants `:5-10` (`kTextbookStreak` 50, `kCountStreak` 10, `kStreakBjs` 3, `kSplitTotal` 5, `kComebackThreshold` 500.0, `kBigBetRatio` 0.10); per-shoe counters reset in `resetPerShoe()` (`:53-59`). Unlocking is `recordHand(const HandEvent&)` (`include/Achievement.hpp:67`) and `onNewShoe()` (`:72`), fed by `AchievementFeeder::recordHandAchievements(const RoundRecord&)` (`include/AchievementFeeder.hpp:32`) and surfaced by `surfaceNewlyUnlocked()` (`:38`). Persistence is by INT (`toInt/fromInt`, `include/Achievement.hpp:38-41` -- "the profile stores no enum-name dependency"), so appending ids is safe and renumbering is a data-loss event. TWO of the operator's rejected candidates ALREADY EXIST: `DeviationFree` "zero strategy deviations (shoe)" (`:30`, `src/Achievement.cpp:32`) and `TextbookPlayer` "50 consecutive hands per basic strategy" (`:29`, `:31`) -- so the new set is duplicate-checked, not just appended. The section is drawn from `achievementListLayout()` (`PresentationLayout.hpp:308`), emitted by `--print-layout`, read by `tools/visual_check/harness.py:150 layout()`.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`; never count tests as the gate.
- Point-in-time claims: `git cat-file -e <sha>:<path>`, never `! test -f <path>` (trap 31).
- READ_BUDGET is wc -c / 4. Coder window 131,072 tok (~126,241 usable); never past ~25,000 tok.
- APPEND, never INSERT: `Achievement::Id`'s LAST value is the append point (12, 13, ...). Renumbering an id silently re-keys every saved unlock (`toInt/fromInt`, `:38-41`). `AppMode`'s last value keys the renderer's dispatch; NO new mode here.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`; `persistsProgress()` is the ONE write predicate. A drill, Lab, fork, guest or replay session unlocks NOTHING -- an achievement is a career-play record.
- WORLD UNITS, never window pixels; asserted at 1280x720 and 1024x640. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (at c815905). The floor is the harness's; it COUNTS tests, the -R check RUNS them (trap 32).

```step0
ORDER: 26
ITEM: D4b
TITLE: Achievements tier -- append the simple feats, with a negative test each
GOAL: The simple tier the operator refused for challenges belongs in the achievements table, which already carries 12. Append ids ABOVE 11, each with a named threshold, a real feeder signal, and a NEAR-MISS test proving it does not unlock on everything. Check every new entry against the table for duplicates first -- two candidates are already shipped.
SCOPE:
  - include/Achievement.hpp
  - src/Achievement.cpp
  - include/AchievementFeeder.hpp
  - src/AchievementFeeder.cpp
  - include/PresentationLayout.hpp
  - src/GameRenderer.cpp
  - tests/test_achievements.cpp
  - tests/test_achievements_tier.cpp
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D4b.md
DO_NOT_TOUCH:
  - src/Challenge.cpp
  - include/Challenge.hpp
  - src/StatsDashboard.cpp
  - src/StrategyTrainer.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
TIMEOUT: 3600  # table + feeder signals + persistence
READ_BUDGET: include/Achievement.hpp whole (2,544 tok) -- Id :17-31, toInt :38-41, recordHand :67, onNewShoe :72. src/Achievement.cpp whole (3,482 tok) -- thresholds :5-10, table :19-33, reset :53-59. include/AchievementFeeder.hpp whole (911). src/AchievementFeeder.cpp RANGE (5,120 tok): grep 'recordHandAchievements|onNewShoe|surfaceNewlyUnlocked' +/-40 x2. include/PresentationLayout.hpp RANGE (13,936 tok): grep 'achievementListLayout|AchievementsSection' +/-35 x2. src/GameRenderer.cpp RANGE (28,825 tok): grep 'Achievement' +/-30 x2. tests/test_achievements.cpp RANGE (4,900 tok): grep 'TEST_CASE' +/-20 x2. tests/test_achievements_tier.cpp is NEW (0 tok). NEVER open src/GameRenderer.cpp (28,825), src/Game.cpp (27,522), src/InputHandler.cpp (20,641), src/StatsDashboard.cpp (28,055), include/nlohmann/json.hpp (~229,993: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl. Estimated read 12,000 tok.

FIRST_RED_TEST: tests/test_achievements_tier.cpp, red first, tagged `Achievements:tier:`. Headless, seeded, no window: (a) `AchievementManager::all()` has at least 19 defs, every id unique, and every NEW id >= 12 -- ids are APPENDED, never renumbered; (b) each new achievement UNLOCKS on a seeded event sequence that satisfies it, and does NOT unlock on a stated NEAR MISS -- an achievement that fires on everything is a bug, and today no near-miss case exists for any of the 12; (c) a new unlock round-trips: unlock, save, reload, `isUnlocked(id)` still true, through the INT encoding at `include/Achievement.hpp:38-41`; (d) NO new entry duplicates the table: assert no new description matches `DeviationFree`'s "zero strategy deviations" (`:30`) or `TextbookPlayer`'s "50 consecutive hands" (`:29`) -- print the full (id, name, description, threshold) table for old and new into RESULT_D4b.md; (e) a drill, Lab, fork, guest and replay session unlock NOTHING, via `persistsProgress()`; (f) the section lists every new achievement BY NAME from `--print-layout` at 1280x720 and 1024x640.
MILESTONES:
  - 1. Red, printing the 12-entry table.
  - 2. RESULT_D4b.md carries an `ACHIEVEMENT-TABLE:` block: every def with its threshold and near-miss case, old and new.
  - 3. No existing id, name, description or threshold is edited -- appends only.
  - 4. Every new signal is fed by an EXISTING seam (`recordHand` / `onNewShoe` / `recordHandAchievements`); no new event is invented, and no per-shoe counter is added without a reset in `resetPerShoe()` (`:53-59`).
  - 5. POSTCHECK 1 counts the numbered ids in the `Achievement::Id` enum body (`include/Achievement.hpp:17-31`): do not write that grep in a comment there.
OPEN_DECISIONS: Record in RESULT_D4b.md (a) the exact new achievements and thresholds, (b) which candidates are DROPPED as duplicates of `DeviationFree` / `TextbookPlayer`, (c) the three needing a 0.7 feature (Count Checked = D6c, History Keeper = D2c, Speed Reader = D6b) -- those land with their feature, NOT here. OPERATOR DECISION (2026-11-28): the simple tier IS the achievements tier -- "The challenges your proposed could be good additions to the achievments tab, but are two simple for a challenge." The exact list is R2-2 on the sheet: record the operator's picks, do not invent feats. R2-2 (2026-11-28): ALL SEVEN detectable-today achievements are adopted -- First Win, Two In A Row, First Split, First Double, No Free Money (a shoe with zero surrenders), Eight-Deck Debut, Patience Pays (stand 16 vs 10 once and win). The table is 12 shipped + 7 = 19, ids 12..18. Count Checked, History Keeper and Speed Reader are DEFERRED to D6c / D2c / D6b and must NOT be booked here.
POSTCHECK:
  # RED TODAY: the enum body carries 12 ids (measured 2026-11-28: the grep prints 12), not 19
  - bash -c 'test "$(grep -cE "^ +[A-Za-z0-9_]+ = [0-9]+" include/Achievement.hpp)" -ge 19 && echo "the achievements enum has at least 19 ids (12 shipped + 7 appended)"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Achievements:tier:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the tier cases are GREEN, not merely registered"'
  # RED TODAY: no test file carries the tag
  - bash -c 'grep -q "Achievements:tier:" tests/test_achievements_tier.cpp && echo "the cases are tagged and named"'
  # RED TODAY: RESULT.md carries no ACHIEVEMENT-TABLE: block
  - bash -c 'grep -q "^ACHIEVEMENT-TABLE:" RESULT.md && echo "the before/after table is on the record"'
  # FLOOR, not the feature gate: it counts tests, green at baseline (trap 32); the gate is the -R check. Floor is the harness's, measured at c815905.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the table, and are green; >= 19 defs with unique appended ids; each unlocks on a satisfying seeded sequence AND refuses a stated near miss; a new unlock survives save/reload as an int; no duplicate of `DeviationFree` / `TextbookPlayer`; no non-career session unlocks anything; the new names resolve at 1280x720 and 1024x640; suite >= floor. Write the report at `.summaries/0.7/RESULT_D4b.md`; the harness folds it into root RESULT.md before the postchecks. Do NOT rewrite root RESULT.md: a round that rewrites it erases its predecessors.
COMMIT: feat(D4b): achievements tier appended with near-miss tests and int round-trip
DRIVER: verify
```

