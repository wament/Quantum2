# TASK: D4a — restore the preserved special-tier work, land the menu label, and put the CHALLENGE-TABLE: block on the record
## Files in scope
- src/GameRenderer.cpp
- src/Challenge.cpp
- include/Challenge.hpp
- tests/test_challenge_special.cpp
- CMakeLists.txt
- .summaries/0.7/RESULT_D4a.md

**DROPPED from the manifest's SCOPE**
- include/PresentationLayout.hpp — the menu pill is sized from the row's own text bounds (`menuRowPill`, :132), so the longer label needs no layout change; the prior attempt did not touch it and no postcheck demands it.
- src/ChallengeManager.cpp — `arm()`/`onShoeBooked()` are id-generic (`Challenge::find(def->id)`, `def->target`); the eight appended defs need no manager change. The prior attempt did not touch it and the suite passed.
- tests/test_challenge.cpp — the special-tier cases live in their own TU (`tests/test_challenge_special.cpp`); the shipped B6a cases must stay untouched (they are the byte-identical-defs proof).
- tests/test_challenge_screen.cpp — its `Achievements:room:` cases already drive `Challenge::table().size()` through `achievementsLayout`, so 12 rows are covered by the existing pitch-floor assertions.
- tools/visual_check/check_challenges.py — no postcheck touches it; it navigates by the harness key `"Achievements"`, which does not change, so the row still resolves.
## Read first
- /home/william-ament/.cache/hetero_phase/halted/D4a-20261129-172552/MANIFEST.txt lines 1-16 (whole) — the preserved attempt, its failure reasons, and the exact restore commands
- src/Challenge.cpp whole file (290 lines now, ~415 after the restore) — the table (ids 0-3 shipped, 4-11 appended), `requiredAffordance`, `completable`, `predicateUnit`, `recordRequirement`, `factsFromRecord`, `predicate`, `margin`, `feed`
- include/Challenge.hpp whole file (199 lines now, ~238 after the restore) — `ChallengeDef`, `Constraint::FieldMask`, `ShoeAttempt`, `RecordFacts`, the predicate/unit contract
- tests/test_challenge_special.cpp whole file (~640 lines) — the restored `Challenges:special:` TU: its fixtures, the per-def Met/Missed cases, and the ampersand-glyph case
- include/GameRecord.hpp lines 140-235 — `HandOutcome` (cards/actions/won/surrendered/playerIndex), `RoundRecord` (dealerCards/trueCount/netProfit), `ShoeRecord` (completed/shoeDecks)
- include/Hand.hpp lines 1-83 (whole) — `getValue/isBlackjack/isBust/isSoft/canSplit/size/getCard`, the only place a natural/bust is decided
- include/BasicStrategy.hpp lines 1-62 (whole) — `getRecommendedAction(rules, value, dealerUp, hasAce, isPair, pairValue)`, the one chart the surrender/double measures ask
- include/Achievement.hpp lines 45-65 — `HandEvent` fields, incl. `kellyFull` and `positiveTrueCount` (one feed, two evaluators)
- src/GameRenderer.cpp lines 1890-1905 — the `MenuOption::Achievements` label literal (the one line this round edits)
- src/GameRenderer.cpp lines 236-330 — the challenges section draws `Challenge::table().size()` rows clipped to `L.visibleRows`; proves 12 rows need no renderer change
- include/PresentationLayout.hpp lines 105-140 — `isSfmlSafeAscii` (the U13 ASCII predicate the ampersand case asserts) and `menuRowPill` (pill sized from text bounds)
- include/PresentationLayout.hpp lines 300-315 — `achievementsSectionLabel`: the in-screen section labels stay "Achievements" / "Challenges"
- include/LayoutDump.hpp lines 40-60 — `menuOptionName(MenuOption::Achievements)` returns "Achievements": the harness key, which must NOT change
- tests/test_challenge_screen.cpp lines 370-455 — the `Achievements:room:` cases that drive the challenges layout off `table().size()` at 1280x720 and 1024x640
- CMakeLists.txt lines 300-330 — the explicit test source list (not a glob); the restore already inserts `tests/test_challenge_special.cpp` at :314
- Estimated read: ~85,000 chars ≈ 21,300 tokens. Read NOTHING outside this list.
## Do exactly
1. **Confirm the red state FIRST and name the test id.** Run `ctest --test-dir build -R "Challenges:special:" 2>&1 | tail -4` — it prints `No tests were found!!!`, so the case **`Challenges:special: the table carries 12 appended rare one-shoe feats`** cannot pass today; also record that `grep -c "def.name =" src/Challenge.cpp` is 4 and `grep -q "Achievements & Challenges" src/GameRenderer.cpp` fails. Paste that red output verbatim into `.summaries/0.7/RESULT_D4a.md` before touching anything. Do not "fix" the red by writing a new test — the test already exists in the preserved cache.
2. **Restore the preserved attempt verbatim** (milestone 1: the test is red, then green, and it prints the 4-entry table). Run exactly the two restore commands from that MANIFEST.txt:
   - `cd /home/william-ament/Documents/Quantum2 && git apply /home/william-ament/.cache/hetero_phase/halted/D4a-20261129-172552/work.patch` (verified to apply cleanly against the current blobs of CMakeLists.txt, include/Challenge.hpp, src/Challenge.cpp, src/GameRenderer.cpp)
   - `cp -a /home/william-ament/.cache/hetero_phase/halted/D4a-20261129-172552/untracked/tests/test_challenge_special.cpp tests/test_challenge_special.cpp`
   Then `rm -rf /home/william-ament/.cache/hetero_phase/halted/D4a-20261129-172552`. **Do not rewrite, reformat, rename, renumber, re-order or "tidy" any restored line** — 2 of the 5 post-round checks are already green and are satisfied by exactly this content; rebuilding them is the failure mode this round is here to avoid.
3. **Build and run the tagged group** (milestone 1, continued): `cmake --build build -j4` then `ctest --test-dir build -R "Challenges:special:" 2>&1 | tail -4` → must read `100% tests passed`. Capture the `CHALLENGE-TABLE (name | unit | target | why-hard)` block the suite prints, and the printed ampersand line (`ampersand at 24pt: hasGlyph=1 advance=...`).
4. **Write the report** at `.summaries/0.7/RESULT_D4a.md` (milestone 2). Its FIRST non-blank line must be exactly `CHALLENGE-TABLE:` at column 0 (no leading space, no `#`, no code fence) — the harness folds this fragment into the repo-root `RESULT.md` after the leg and before the postchecks, and the postcheck greps for `^CHALLENGE-TABLE:`. Under it, 12 rows, 4 shipped (ids 0-3) then 8 appended (ids 4-11), each `id | name | unit | target | why-hard`, the why-hard line copied from DECISIONS_07.md R2-1 (Four-Handed Shoe, Counter's Comeback, Full Kelly No Bust, Negative-Count Hat Trick, The Standing Sixteen, Surrender Perfect, Clean Shoe At Eight, Double On The Ten). Then answer the three open decisions in the report: (a) the exact new defs with their targets; (b) "easier" = **NEW kinds that need no surrender and no rare shoe, NOT lower targets on the shipped kinds** — the operator rejected the simple tier for challenges (D4a-1) and the "<= 2" bar belongs to D4b; (c) the exact label string `"Achievements & Challenges"` with the **measured** ampersand advance from step 3's output, plus `isSfmlSafeAscii` = true. Also paste step 1's red output. **Write only this file — never the repo-root `RESULT.md`.**
5. **Milestone 3 — the label is a rendered string, not a key.** Confirm `include/LayoutDump.hpp:47` still returns `"Achievements"` (do not edit it), and that the row resolves by name at 1024x640: `./build/Blackjack2 --print-layout=1024x640 | grep -i achiev` prints the `Achievements` key. Record the line in the report.
6. **Milestone 4 — nothing shipped moved.** Run `git diff -- src/Challenge.cpp include/Challenge.hpp` and confirm every hunk is an APPEND: ids 0-3 keep their name, description, target, scope, constraint and predicate byte-identical; the new ids are 4..11, unique, and greater than the shipped count; the new `ShoeAttempt`/`RecordFacts` fields are appended after the shipped ones. Paste the diffstat into the report.
7. **Milestone 5 — token hygiene.** Postcheck 1 greps `src/GameRenderer.cpp` for `Achievements & Challenges` and Postcheck 2 counts `def.name =` in `src/Challenge.cpp`: do not write either token in a comment in those files. Postcheck 4 greps root `RESULT.md` for `^CHALLENGE-TABLE:` — it is satisfied only by the fragment from step 4.
8. **Full suite, once, in the background** (the full leg does not fit a foreground tool call): `ctest --test-dir build -j8 --output=none > /tmp/d4a_suite.log 2>&1` then read only the verdict lines (`grep -c 'Test *#' /tmp/d4a_suite.log`, `grep -c 'Passed' /tmp/d4a_suite.log`, `grep -i 'failed' /tmp/d4a_suite.log`). Record the count in the report (baseline 741; the restored TU takes it to ~751; floor 686).
9. **Finish clean.** `git status --porcelain` must list ONLY the six declared files. No commit, no temp file in the repo, no harness command, no doc edits. Report what landed and what is carried.
## Acceptance
- The `Challenges:special:` cases went red first (0 tests found, recorded), and after the restore are green: `ctest --test-dir build -R "Challenges:special:" 2>&1 | tail -4` prints `100% tests passed`.
- `grep -q "Achievements & Challenges" src/GameRenderer.cpp` succeeds — the menu row names both sections, and the harness key `menuOptionName(MenuOption::Achievements)` == "Achievements" is unchanged; the row resolves by name at 1024x640.
- `grep -c "def.name =" src/Challenge.cpp` is >= 12; ids are unique and appended (4..11); every new def passes `Challenge::completable()`, books `Met` through `ChallengeManager::onShoeBooked` on a satisfying hand-built record, and books `Missed` with `byHowMuch > 0` in its own `predicateUnit` on a near-miss.
- Each new def is a named rare ONE-SHOE FEAT (a conjunction with a rare condition beside the count), not a count of wins; the "<= 2 target" bar is NOT applied here (that is D4b's achievements bar).
- `.summaries/0.7/RESULT_D4a.md` exists, its first non-blank line is `CHALLENGE-TABLE:` at column 0, it carries all 12 rows with unit/target/why-hard, the red-first output, the measured ampersand advance, and the three open-decision answers.
- No existing challenge id, target, predicate, constraint, description or name is edited; the suite is >= 741 and >= the 686 floor; `git status --porcelain` shows only the six declared files.
## Guardrails
- APPEND, never INSERT: new `ChallengeDef` entries append with new ids; saved progress is keyed by id, so renumbering silently rewrites every saved run. `MenuOption`/`AppMode` need NO new value this round.
- Do NOT widen `GameRules`; the constraint stays a `GameRules` value + `FieldMask`. One engine, one RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`; `persistsProgress()` is the one write predicate. No new currency, no payout field (A9 #7: challenges are cosmetic-only for v1).
- ASCII only into `sf::Text`; the label is one contiguous ASCII literal. Layout is world units, never window pixels. NEVER touch `~/.local/share/blackjack/saves/`.
- READ BUDGET: the last round failed `read_budget`. Read only the ranged list above. NEVER open `src/GameRenderer.cpp` whole, `src/Game.cpp`, `src/InputHandler.cpp`, `src/StatsDashboard.cpp`, `include/nlohmann/json.hpp`, root `RESULT.md` (196 KB), `/home/william-ament/.cache/hetero_phase/halted/D4a-20261129-172552/work.patch` (apply it, do not read it), `.summaries/0.4/CONTEXT.md`, `.summaries/0.7/LEDGER.md`, any `METRICS.jsonl`, `DECISIONS_07.md`.
- The report goes in `.summaries/0.7/RESULT_D4a.md` ONLY. Root `RESULT.md` is one shared file; a round that rewrites it erases its predecessors.
- Do not start any other Part A / Part B item, and write nothing outside the six declared files. Do not commit; the driver commits a round it has measured.
- Amendment recorded (planner, 2026-11-29): **TIMEOUT 4200 → 7200** — the prior leg ran 5,817 s and failed `coder_finished_clean`; the full-suite leg is the long pole, so run it once, in the background, per step 8. **Added POSTCHECK** (additive, nothing narrowed): `bash -c 'test -f .summaries/0.7/RESULT_D4a.md && grep -q "^CHALLENGE-TABLE:" .summaries/0.7/RESULT_D4a.md && echo "the fragment carries the table before the fold"'` — RED TODAY: `.summaries/0.7/RESULT_D4a.md` does not exist.
## Do NOT touch
- src/Game.cpp
- src/InputHandler.cpp
- src/StatsDashboard.cpp
- include/LayoutDump.hpp
- include/nlohmann/json.hpp
- .summaries/0.4/CONTEXT.md
- .summaries/0.6/LEDGER.md
- .summaries/0.6/METRICS.jsonl
- (also off-limits, added by this round): RESULT.md (repo root), tests/test_challenge.cpp, tests/test_challenge_streak.cpp, tests/test_challenge_screen.cpp, include/ChallengeManager.hpp, tools/visual_check/check_challenges.py
## Carry over
- The prior attempt is now IN the tree and the cache copy is deleted; if this round is halted, the harness takes a fresh snapshot — the old one is consumed by the `rm -rf` in step 2.
- The label is rendered text; the harness key stays `"Achievements"` (`include/LayoutDump.hpp:47`), so every visual script that navigates by row name keeps working — do not "fix" them.
- The challenges screen draws `Challenge::table().size()` rows clipped to `L.visibleRows`; at 1024x640 the 12 rows rely on C2b's 26-unit pitch floor, asserted by `tests/test_challenge_screen.cpp:370-455` — if a future round changes the row count, that is the case to watch.
- The new `RecordFacts` fields (`shoeDecks`, `netProfitLow`, `recovery`, `naturalsAtNegativeCount`, `standsOnSixteenVsTen`, `surrenderOpportunities`, `doubledHardTenVsTen`) are filled ONLY by `Challenge::factsFromRecord`; `src/StatsDashboard.cpp` fills the nine shipped fields only and stays byte-identical.
- D4b inherits the seven simple candidates from DECISIONS_07.md R2-2 (First Win, Two In A Row, First Split, First Double, No Free Money, Eight-Deck Debut, Patience Pays) and the "<= 2" bar; Count Checked / History Keeper / Speed Reader are feature-gated to D6c / D2c / D6b.
- `factsFromRecord` now asks `BasicStrategy::getRecommendedAction(GameRules{}, ...)` for the surrender row — a future `GameRules` change to surrender rules must re-check that the chart's 'R' row still matches the challenge's own constraint.
- The manifest's SCOPE listed five files this round does not write; they are in the labelled DROPPED block above so `scope_complete` does not demand them (the C4b lesson: inline drops score as unmet demands).
