<!-- PARKED 2026-11-28 by operator decision: DROPPED from the 0.7 slate. The reset will be done
BY HAND -- the recipe is `.summaries/0.7/PHASE_LEDGER.md` ("THE HAND RESET"). The slate ends at
D8b (16 items, ORDER 1..16). This file is kept intact so the authored work is not lost and so the
item can be revived in a later phase; the `PARKED_` prefix keeps it out of the launcher's
`PHASE_D*.md` glob, so `hetero_launch07.sh` cannot pick it up. Do NOT rename it back to
PHASE_D9a.md without re-measuring the item wall (see the launcher's clock block). -->

# PHASE D9a -- Full data reset: a fresh start that archives the profile, so the graphs are new (critiques.md:34)

PHASE: D9a. GOAL: a real "fresh start" -- archive the profile, start clean, prove the statistics/graphs come up empty and then refill. DEPENDS_ON: D1a, D1b, D2b, D8b (the graphs must be the fixed ones). Exemplar: `.summaries/0.6/PHASE_C1b.md`.
THE GROUND TRUTH: the profile lives at `$HOME/.local/share/blackjack/saves/player_profile.json`, resolved by `getSavePath()` (`src/Player.cpp:14-27`) and exposed as `Player::savePath()` -- the ONE `$HOME` logic. `grep -niE 'reset|archive|clearAll' src/PlayerProfile.cpp include/PlayerProfile.hpp` is EMPTY: there is NO reset path today, so a "fresh start" means deleting a file by hand, with no archive and no undo. The suite's hermetic pattern is `test_support::IsolatedHome` (`tests/test_support.hpp`), used at `tests/test_analytics.cpp:486` and `tests/test_challenge_screen.cpp:176`; it redirects `$HOME` into a temp dir and restores it in its destructor. The profile carries the career shoe history, Daily, Tournament, achievements, challenges and settings -- all of which feed the graphs and the leak ledger.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. Never count tests as the gate.
- Point-in-time claims are `git cat-file -e <sha>:<path>`, NEVER `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4; coder window 131,072 tok (~126,241 usable). Never past ~25,000 tok.
- NEVER touch the real profile: every case runs under `test_support::IsolatedHome`. A case that writes `$HOME/.local/share/blackjack/saves/` un-redirected is a STOP.
- ONE ENGINE, ONE RNG: the reset goes through the ONE resolver `Player::savePath()` -- no second path builder.
- APPEND, never INSERT: `MenuOption`'s last value is the append point if a menu row is added; `AppMode`'s last value keys dispatch.
- WORLD UNITS, never window pixels. ASCII only into sf::Text; any confirm screen's labels resolve by name from `--print-layout` at 1280x720 and 1024x640.
- A POSTCHECK that greps a file for a token: that token must NOT be written in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (measured at c815905, 2026-11-28). The floor is the harness's, not the coder's; it COUNTS tests, the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 17
ITEM: D9a
TITLE: Full data reset -- archive the profile, start clean, prove the graphs refill
GOAL: A fresh start with an undo: archive the profile to a timestamped file, start from an empty one, and prove the statistics and graphs come up EMPTY and then refill from a fresh seeded round. The reset is a named, testable seam plus a CLI trigger -- not a file deleted by hand.
SCOPE:
  - src/PlayerProfile.cpp
  - include/PlayerProfile.hpp
  - src/Player.cpp
  - main.cpp
  - tests/test_profile_reset.cpp
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D9a.md
DO_NOT_TOUCH:
  - src/StatsDashboard.cpp
  - src/GameRenderer.cpp
  - src/Replay.cpp
  - src/StrategyTrainer.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 4200  # medium round: seam + CLI + tests
READ_BUDGET: src/Player.cpp BY RANGE ONLY (file 2,611 tok): grep -n 'getSavePath|savePath|saveProfile|load' then +/-30, twice ~= 700 tok (anchors :14 :33 :94). include/PlayerProfile.hpp BY RANGE ONLY (file 2,299 tok): grep -n 'load|save|shoes|daily|achievements' then +/-25, twice ~= 600 tok. src/PlayerProfile.cpp BY RANGE ONLY (file 4,776 tok): grep -n 'PlayerProfile::load|save|shoes|schema' then +/-40, twice ~= 900 tok. tests/test_support.hpp BY RANGE ONLY (file 3,050 tok): grep -n 'IsolatedHome' then +/-30, twice ~= 600 tok -- the hermetic HOME pattern. main.cpp BY RANGE ONLY (file 2,181 tok): grep -n 'print-shoe-code|argv' then +/-30, twice ~= 600 tok (anchor :77). NEVER open src/PlayerProfile.cpp whole, src/GameRenderer.cpp (28,825), src/Game.cpp (27,522), src/StatsDashboard.cpp (20,046), include/nlohmann/json.hpp (~229,993 tok -- BIGGER THAN THE CODER'S WHOLE WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl. Estimated read 4,176 tok.
FIRST_RED_TEST: tests/test_profile_reset.cpp, red first, tagged `Profile:reset:`. EVERY case runs under `test_support::IsolatedHome` -- writing the real `$HOME/.local/share/blackjack/saves/` is a STOP. Assert: (a) seed a profile with career shoes, a Daily record, a Tournament record and an unlocked achievement, fire the reset seam, and assert an archive EXISTS in the saves dir, parses as JSON and carries the OLD shoe count, while the live profile has ZERO shoes, no Daily, no Tournament record and no unlocked achievement; (b) after the reset the dashboard opens with an EMPTY history -- zero leak rows, zero graph points, no crash; (c) play one fresh seeded round, quit to menu, reopen, and assert the series is non-empty and the shoe count is 1; (d) reset on an empty profile is a no-op that does not crash and does not churn archives; (e) two resets produce TWO distinct archive names. Print the archive path and the before/after counts into RESULT_D9a.md.
MILESTONES:
  - 1. The test is red: no seam exists.
  - 2. RESULT_D9a.md carries a `RESET-SCOPE:` line naming EXACTLY what is archived, cleared and KEPT (settings, name, achievements, challenges, daily, tournament, career shoes) -- "full" was not enumerated.
  - 3. The reset routes through the ONE resolver `Player::savePath()`: no second path builder, no hard-coded path.
  - 4. The archive is written BEFORE anything is cleared; a failed archive leaves the live profile untouched.
  - 5. The CLI trigger follows main.cpp's flag pattern (`--print-shoe-code` at :77) and prints the archive path.
  - 6. POSTCHECK 1 greps PlayerProfile.hpp for `archiveAndReset`: never write that token in a comment there.
OPEN_DECISIONS: NEEDS OPERATOR OK before launch. Record in RESULT_D9a.md (a) the trigger: CLI flag (this item's default) vs a menu row vs an in-game Settings row -- a menu row is a FOLLOW-UP item, not a widening; (b) whether achievements and challenges reset too; (c) where the archive lives and how long it is kept; (d) whether a confirm screen is required. The scope of "full" is the open question.
POSTCHECK:
  # RED TODAY: grep -n archiveAndReset include/PlayerProfile.hpp is empty
  - bash -c 'grep -q archiveAndReset include/PlayerProfile.hpp && echo "the reset is a named, testable seam"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Profile:reset:" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the reset cases are GREEN, not merely registered"'
  # RED TODAY: the hermetic test file does not exist
  - bash -c 'grep -q IsolatedHome tests/test_profile_reset.cpp && echo "every reset case runs under a hermetic HOME"'
  # RED TODAY: RESULT.md carries no RESET-SCOPE: line
  - bash -c 'grep -q "^RESET-SCOPE:" RESULT.md && echo "what is archived, cleared and kept is on the record"'
  # FLOOR, not the feature gate: it counts tests, green at baseline (trap 32); the gate is the -R check. Floor measured at c815905, never written by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first and are green; the archive is written before anything is cleared and parses with the old counts; the live profile is empty after reset; the dashboard opens empty and refills from one fresh seeded round; reset is idempotent, archives uniquely named; suite >= floor. Write the report at `.summaries/0.7/RESULT_D9a.md`; the harness folds it into root RESULT.md before the postchecks. Do NOT rewrite root RESULT.md.
COMMIT: feat(D9a): profile archive-and-reset; fresh graphs proven from empty
```


