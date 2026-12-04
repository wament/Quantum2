# PHASE C2b -- Achievements: challenges room + in-screen switcher (critiques.MD:9)

PHASE: C2b. GOAL: give challenges room and larger text, plus a switcher inside the screen. DEPENDS_ON: B5b landed. Exemplar: `.summaries/0.5/PHASE_B4.md`.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. Never count tests as the gate.
- Point-in-time claims are `git cat-file -e <sha>:<path>`, NEVER `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4. Coder window 131,072 tok (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: AppMode's last value is the one the dispatch table at src/GameRenderer.cpp:123-145 keys off; the switcher is STATE INSIDE AppMode::Achievements, NOT a new AppMode -- do not append a mode for it.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`. A session that must not touch the profile uses the ONE predicate `persistsProgress()`.
- WORLD UNITS, never window pixels: assert legibility at a size OTHER than 1600x900.
- ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No per-test $HOME guard.
- A POSTCHECK that greps a file for a token: that token must NOT be written in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 608` (measured by the harness at af48711). The floor is the harness's, NOT a number the coder writes -- a coder that picks its own floor has no floor. The floor COUNTS tests; the `-R "<tag>"` check is what RUNS them (trap 32).

```step0
ORDER: 6
ITEM: C2b
TITLE: Achievements -- give the challenges section room, larger text, and an in-screen switcher
GOAL: The challenges block is squished at the bottom of the Achievements screen. Give it a real band with a larger floor on the line height, and add a switcher INSIDE the screen that moves between Achievements and Challenges while keeping the two together (both reachable, one screen, no new AppMode).
SCOPE:
  - src/GameRenderer.cpp
  - include/PresentationLayout.hpp
  - include/Challenge.hpp
  - include/ChallengeManager.hpp
  - src/ChallengeManager.cpp
  - src/InputHandler.cpp
  - tests/test_challenge_screen.cpp
  - tools/visual_check/check_challenges.py
  - CMakeLists.txt
  - .summaries/0.6/RESULT_C2b.md
DO_NOT_TOUCH:
  - include/Achievement.hpp
  - src/Achievement.cpp
  - include/AchievementFeeder.hpp
  - src/AchievementFeeder.cpp
  - src/StatsDashboard.cpp
  - include/Game.hpp
  - src/PlayerProfile.cpp
  - include/Serialization.hpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.5/NEXT_STEPS.md
  - .summaries/0.5/LEDGER.md
TIMEOUT: 4800  # medium-large round
READ_BUDGET: include/PresentationLayout.hpp whole (12,335 tok) -- the achievements list comment at :214 records the old fixed-pitch bug; copy the ListLayout shape from gameRulesLayout :247. src/GameRenderer.cpp BY RANGE ONLY (file 27,599 tok): grep -n 'drawAchievementList|kMinChallengeLine|sectionH' then +/-60 (anchors :180 :256-281 :345) ~= 1,100 tok. include/Challenge.hpp whole (2,719) -- Challenge::table() is the row source. include/ChallengeManager.hpp whole (1,268). src/ChallengeManager.cpp whole (1,826). src/InputHandler.cpp BY RANGE ONLY (file 17,697 tok): grep -n 'processAchievementEvents' then +/-40 (note at :179) ~= 400 tok. tests/test_challenge_screen.cpp BY RANGE ONLY (file 7,054 tok): grep -n 'Challenge' then +/-30, twice ~= 700 tok. NEVER open src/GameRenderer.cpp whole, src/InputHandler.cpp whole, include/Game.hpp (16,703), include/nlohmann/json.hpp (230,000 tok -- LARGER THAN THE CODER'S WHOLE 131,072-tok WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md. Estimated read 19,749 tok.
FIRST_RED_TEST: tests/test_challenge_screen.cpp, red first, two tagged groups. `Achievements:room:` -- a pure PresentationLayout achievementsLayout(worldW,worldH,rowCount,section) returns bands whose pitch is >= a stated minimum line height (larger than today's 13 px floor) with NO overlap between the achievements band, the challenges band and the footer, asserted at 1280x720 AND 1024x640 (not 1600x900); the challenges band is >= half the list height. `Achievements:switcher:` -- a pure section state (Achievements | Challenges) cycles with the documented key, is remembered while inside the screen, and the two sections stay on ONE screen: assert no new AppMode value is added.
MILESTONES:
  - 1. Both groups are red and name the missing layout symbol.
  - 2. Geometry is a fraction of worldW/worldH; no window pixels; the 13 px floor is replaced by a measured minimum.
  - 3. Draw and test read the SAME layout function -- one source of truth.
  - 4. The switcher is state inside AppMode::Achievements; AppMode is APPENDED-ONLY and untouched here.
  - 5. The on-screen check resolves rows BY NAME from --print-layout at a non-1600x900 size.
  - 6. POSTCHECK 1 greps PresentationLayout.hpp for `achievementsLayout`: do not write that token in a comment there.
OPEN_DECISIONS: Record in .summaries/0.6/RESULT_C2b.md the switcher key chosen (Tab / Left-Right / Enter) and the minimum line height in world units -- the operator asked for "larger text" without a number. Keep challenges and achievements together per critiques.MD:9; do not split them into two modes.
POSTCHECK:
  # RED TODAY: PresentationLayout.hpp has no achievementsLayout symbol
  - bash -c 'grep -q achievementsLayout include/PresentationLayout.hpp && echo "achievements/challenges layout is a pure testable symbol"'
  # RED TODAY: the tagged groups do not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Achievements:room:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "room/legibility cases GREEN"'
  # RED TODAY: there is no section state inside AppMode::Achievements, so the switcher cases cannot exist
  - bash -c 'ctest --test-dir build -R "Achievements:switcher:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "in-screen switcher cases GREEN"'
  # RED TODAY: the shipped challenges check measures only 1600x900
  - bash -c 'grep -qE "1280|1024" tools/visual_check/check_challenges.py && echo "the challenges check measures a size other than 1600x900"'
  # FLOOR, NOT THE FEATURE GATE: this counts tests and is green at baseline by design; the feature gate is the `-R "<tag>"` check above, which RUNS the cases (trap 32). The floor is the harness's, measured at af48711, never written by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 608 at af48711)"; test "$n" -ge 608'
DONE_WHEN: Both tagged groups went red first and are green; the challenges band has a measured pitch above the new floor with no overlap at 1280x720 and 1024x640; the switcher cycles inside one screen with no new AppMode; the on-screen check resolves rows by name at a non-1600x900 size; suite >= baseline. Proof in .summaries/0.6/RESULT_C2b.md -- run no harness command. Write the report at `.summaries/0.6/RESULT_C2b.md` -- the harness folds that file into the repo-root RESULT.md after the leg and BEFORE the postchecks, so every POSTCHECK grepping root RESULT.md for this item's token sees it. Do NOT rewrite the repo-root RESULT.md: it is one shared file, and a round that rewrites it can erase its predecessors' reports (on this slate C4a's round destroyed C2a's and C3b's).
COMMIT: feat(C2b): Achievements -- challenges room, larger text, in-screen Achievements/Challenges switcher
DRIVER: verify
```