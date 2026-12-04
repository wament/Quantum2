# PHASE D4a -- "Achievements & Challenges" on the menu, and special challenges (critiques.md:12)

PHASE: D4a. GOAL: the menu row reads "Achievements & Challenges"; the challenge table gains several NEW, special challenges. DEPENDS_ON: none. Exemplar: `.summaries/0.5/PHASE_B4.md`.
THE GROUND TRUTH: the menu row's label is the literal `label = "Achievements"` at `src/GameRenderer.cpp:1898`. The harness key is separate and must NOT change: `menuOptionName(MenuOption::Achievements)` (`include/LayoutDump.hpp:47`) returns "Achievements"; a harness key must never be built from rendered text. The in-screen section labels come from `include/PresentationLayout.hpp:308` ("Achievements" / "Challenges"). The challenge table is `src/Challenge.cpp:15-95`: four defs -- "Tight Shoe" target 8, "Give Up The Free Hand" target 3, "Clean Shoe, Kept" target 3, "Double Split" target 1. `ChallengeDef` is `include/Challenge.hpp:88-102`; `Challenge::completable()` (:161) validates each (constraint, predicate) pair, `predicate()` (:174) scores it, `margin()` (:178) says how far a miss fell short, `unit()` (:185) labels the unit. A new challenge is only real when its predicate is reachable under its own constraints -- an unreachable target is what that validator catches. The tree ALREADY draws the challenges/achievements line the operator drew: `src/Challenge.cpp:18-19` -- "A handful of genuinely hard shoes, not a grind list: every entry names which kind of hard it is, and a 'do it N times' entry would be an achievement wearing a costume."
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. never count tests as the gate.
- Point-in-time claims: `git cat-file -e <sha>:<path>`, never `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: new `ChallengeDef` entries APPEND to `Challenge::table()` with new ids -- never renumber an existing id, because saved progress is keyed by id. `MenuOption`'s and `AppMode`'s last values key the renderer's dispatch: append only, and this item needs NO new mode.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`; `persistsProgress()` is the ONE write predicate.
- WORLD UNITS, never window pixels; the menu row must stay legible at 1280x720 and 1024x640 -- a longer label is a longer string in a fixed row. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (at c815905). The floor is the harness's, not the coder's; it COUNTS tests, the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 12
ITEM: D4a
TITLE: Menu reads "Achievements & Challenges"; append special challenges to the table
GOAL: Rename the main-menu row to "Achievements & Challenges" (the two sections stay on ONE screen, as C2b built them), and APPEND several new defs that are measurably RARER than the four shipped. Every new def must be completable under its own constraints; every existing id, target and predicate stays byte-identical -- saved progress is keyed by id.
SCOPE:
  - src/GameRenderer.cpp
  - include/PresentationLayout.hpp
  - src/Challenge.cpp
  - include/Challenge.hpp
  - src/ChallengeManager.cpp
  - tests/test_challenge.cpp
  - tests/test_challenge_screen.cpp
  - tools/visual_check/check_challenges.py
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D4a.md
DO_NOT_TOUCH:
  - src/Game.cpp
  - src/InputHandler.cpp
  - src/StatsDashboard.cpp
  - include/LayoutDump.hpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 4200  # medium round: table + validator + menu row
READ_BUDGET: src/Challenge.cpp whole (6,284 tok) -- the table at :15-95. include/Challenge.hpp whole (3,451 tok) -- ChallengeDef :88-102, completable :161, predicate :174, margin :178, unit :185. src/ChallengeManager.cpp whole (1,827 tok). include/PresentationLayout.hpp RANGE (13,936 tok): grep -n 'AchievementsSection|achievementsLayout' +/-35 x2 ~= 800 (anchor :308). src/GameRenderer.cpp RANGE (28,825 tok): grep -n 'Achievements' +/-30 x2 ~= 700 (anchor :1898). tests/test_challenge.cpp RANGE (3,628 tok): grep -n 'TEST_CASE' +/-20 x2. tools/visual_check/check_challenges.py RANGE (4,778 tok): grep -n '1280|1024' +/-20 x1. NEVER open src/GameRenderer.cpp, src/Game.cpp (27,522), src/InputHandler.cpp (20,641), include/nlohmann/json.hpp (~229,993 tok -- BIGGER THAN THE CODER'S WHOLE WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl Estimated read 11,562 tok.
FIRST_RED_TEST: tests/test_challenge.cpp, red first, tagged `Challenges:special:`. Assert: (a) `Challenge::table()` has at least 12 entries, every id unique, and every NEW id >= the count of existing ids -- ids are APPENDED, never renumbered; (b) every new def passes `Challenge::completable()`, i.e. its predicate is reachable under its own constraints; (c) for each new def a seeded shoe that SATISFIES it books it COMPLETE, and a seeded shoe that misses it reports `margin()` > 0 in the def's own `unit()`; (d) each new def is a NAMED RARE ONE-SHOE FEAT, not a count of wins -- assert its target is reachable only under a stated rare condition, and record one line per def saying WHY it is hard; print the (name, unit, target, why-hard) table for old and new into RESULT_D4a.md. The old "every new target <= 2" floor is REMOVED by the operator: that is the achievements bar (D4b), and applying it here mandates the simplicity this item rejects.
MILESTONES:
  - 1. The test is red and prints the 4-entry table.
  - 2. RESULT_D4a.md carries a `CHALLENGE-TABLE:` block listing every def with its unit and target, old and new, so the rarity claim is a measured comparison, not a claim.
  - 3. The label change does NOT change `menuOptionName`'s key, and the row resolves by name from `--print-layout` at 1024x640 -- the longer string must fit.
  - 4. No existing challenge id, target, predicate or constraint is edited.
  - 5. POSTCHECK 1 greps GameRenderer.cpp for the label and POSTCHECK 2 counts `def.name =` in Challenge.cpp: do not write those tokens in a comment.
OPEN_DECISIONS: Record in RESULT_D4a.md (a) the exact new challenges with their targets, (b) whether "easier" means lower targets on the existing kinds or NEW kinds that need no surrender and no rare shoe, and (c) the exact label string -- confirm the ampersand renders through the ASCII path. OPERATOR DECISION (2026-11-28): D4a-1: the simple tier is REJECTED for challenges -- 'the challenges should be something unique, and somewhat difficult to pull off. Not necessarily winning a lot, but doing something special.' The manifest's 'every new target <= 2 in its unit' assertion is REMOVED: that bar belongs to D4b's achievements. Each new challenge is a named rare ONE-SHOE FEAT that passes completable(), books COMPLETE on a seeded shoe, and states in one line why it is hard. D4a-3 = (a) 'Achievements & Challenges', with the ampersand PROVEN: assert its glyph advance width is non-zero in the real font (precedent tests/test_hud_layout.cpp:20-29). The harness key stays 'Achievements' (include/LayoutDump.hpp:47). The simple candidates go to D4b. R2-1 (2026-11-28): ALL EIGHT adopted -- Four-Handed Shoe, Counter's Comeback, Full Kelly No Bust, Negative-Count Hat Trick, The Standing Sixteen, Surrender Perfect, Clean Shoe At Eight, Double On The Ten. Full text + why-hard per def: DECISIONS_07.md ROUND 2 (R2-1). Table 4 + 8 = 12; each def carries its why-hard line in RESULT_D4a.md.
POSTCHECK:
  # RED TODAY: grep -c 'Achievements & Challenges' src/GameRenderer.cpp is 0
  - bash -c 'grep -q "Achievements & Challenges" src/GameRenderer.cpp && echo "the menu row names both sections"'
  # RED TODAY: the table ships 4 defs, not 7
  - bash -c 'test "$(grep -c "def.name =" src/Challenge.cpp)" -ge 12 && echo "the challenge table has at least 12 entries"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Challenges:special:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the new-challenge cases are GREEN, not merely registered"'
  # RED TODAY: RESULT.md carries no CHALLENGE-TABLE: block
  - bash -c 'grep -q "^CHALLENGE-TABLE:" RESULT.md && echo "the before/after table is on the record"'
  # FLOOR, not the gate: it counts tests, green at baseline (trap 32). Floor measured at c815905, never by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first, printed the 4-entry table, and are green; the table has >= 12 defs with unique appended ids; every new def is completable and books COMPLETE on a satisfying seeded shoe; every new def states in one line WHY it is hard and is a named rare one-shoe feat, NOT a count of wins (the "<= 2" floor is the achievements bar, D4b, and is NOT applied here); the menu row reads "Achievements & Challenges" and resolves by name at 1024x640; no existing def changed; suite >= floor. Write the report at `.summaries/0.7/RESULT_D4a.md`; the harness folds it into root RESULT.md before the postchecks. Do NOT rewrite root RESULT.md.
COMMIT: feat(D4a): menu reads Achievements & Challenges; special challenges appended
DRIVER: verify
```

