# PHASE B2 — `IDEAS.md` #1: Decision Fork (L) — the flagship

Source section: `.summaries/0.5/NEXT_STEPS.md:492-553` (range-read; 16.5k whole). Shared
rules and measured thresholds: `PHASE_B.md`.

**Three rounds, one commit series.** The largest item in the slate: the pure module (B2a),
the mode and state machine (B2b), the drawing and on-screen proof (B2c). Each is a commit;
each has its own red test. The split is of the *layers*, not the feature.

**A3 has landed** (`dbdaf85`), so the Replay pane can be verified at sizes other than
1600×900 — B2's stated prerequisite, now satisfied. Postcheck 5 re-asserts it rather than
trusting the ledger.

**Design constraints, settled — do not re-open** (verbatim in force): fork scope is **this
round only** for v1; forks are **never authoritative** (never touch `PlayerStats`,
`longHistory`, achievements or the bankroll — run on a throwaway headless `Game` with
`setPersistsProgress(false)`, the shared predicate, not a fork-specific conditional);
unlimited forks per view, cap **stored concurrent forks per shoe (8)**; legal fork points
are **player decisions only** (hit/stand/double/split/surrender/insurance — betting what-ifs
belong to the postponed #5); **label it study** (rule 8) because a fork reveals the dealer's
hole card, and keep it out of the Daily and out of any race; forks live **in memory only**,
keyed by `(shoeIndex, roundIndex, handIndex)`.

**Do not write `reshuffleWithRemainingWithSeed(played, seed)` speculatively.** Detect
`ShoeRecord::isContinuation` and **refuse to fork past a reshuffle** rather than inventing
an answer. Postcheck 4 asserts the speculative function was not written.

**The reconstruction inputs are SUPPLIED as data — match them, do not derive them.**
`tests/fixtures/fork_shoe_seed42.txt` (committed by the planner from the real `Deck` code:
`create(6) + shuffleWithSeed(42)`) is the exact reconstruction target — the full 313-card
shoe order, the 288-`draw()` sequence, and the 24-card remaining state (shoe indices 0–23).
The 288th drawn card is `4,1` (index 24), **not** `14,0` (the cut card at index 25):
`Deck::draw()` pops the cut card, then pops the next card and returns *that*, so 288 draws
remove 289 cards — the double-pop, pinned as data. The coder implements `deckStateAtDeal`
to reproduce the fixture's `remaining` section. **Do not run the game to discover card
orders.** The first Part B night (2026-11-20) died when a coder tried to *derive* an
exhaustive table in `/tmp` scratch and exhausted its 131k window — do not re-run that
failure mode.

```step0
ORDER: 1
ITEM: B2a
TITLE: DecisionFork -- the pure module, exact reconstruction, byte-identical profile
DRIVER: verify  # landed 2026-11-20 (ae176b0), postchecks replayed green 6/6 that day. The driver RUNS the POSTCHECK block below and scores the result; no planner leg, no coder leg, no commit. Do NOT add STATUS: -- STATUS is tested FIRST and scores DONE without measuring.
GOAL: Add include/DecisionFork.hpp and src/DecisionFork.cpp: owns a headless Game, a restored Deck and the resulting RoundRecord; plus deckStateAtDeal(shoe, cardsDealtSoFar), which reconstructs from the seed and drops the first n dealt cards FROM THE BACK (the back is right because Deck::draw() pops cards.back()). No SFML beyond types. Register the files and the test in CMakeLists.txt.
SCOPE:
  - include/DecisionFork.hpp
  - src/DecisionFork.cpp
  - tests/test_decision_fork.cpp
  - CMakeLists.txt
DO_NOT_TOUCH:
  - src/Deck.cpp
  - include/Deck.hpp
  - src/GameRenderer.cpp
  - src/ReplayView.cpp
  - src/Replay.cpp
  - include/Serialization.hpp
  - src/PlayerProfile.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.4/first_handoff.md
  - .summaries/0.4/LEDGER.md
TIMEOUT: 4200  # per-agent leg; medium round
READ_BUDGET: include/Deck.hpp whole (3,449) and src/Deck.cpp whole (6,310) -- the reconstruction seam is the subject and the cut-card double-pop lives in Deck::draw(). tests/fixtures/fork_shoe_seed42.txt whole (~3.2k chars, ~800 tokens) -- THE RECONSTRUCTION TARGET, supplied as data (seed 42, decks 6, the full shoe, the 288-draw sequence, the 24-card remaining state); the coder MATCHES it, never derives it. include/GameRecord.hpp by range: grep -n 'ShoeRecord|RoundRecord|HandOutcome|isContinuation' then +/-40 lines. include/Game.hpp by range ONLY (12.4k): grep -n 'persistsProgress' then +/-20 lines. NEVER open src/Game.cpp (19.9k), src/GameRenderer.cpp (21.2k), include/nlohmann/json.hpp (225k), IDEAS.md whole. Target: <=15k tokens read.
FIRST_RED_TEST: tests/test_decision_fork.cpp, red before the module exists, four named cases, all asserted against the SUPPLIED fixture tests/fixtures/fork_shoe_seed42.txt (not a derived order): (1) deckStateAtDeal(seed=42, decks=6, dealt=288) reproduces the fixture's `remaining` section EXACTLY -- the 24 cards, shoe indices 0-23; (2) the fork-marker set for the fixture shoe equals EXACTLY the set of rounds where the human had a choice -- no more, no less; (3) a fork leaves the saved profile BYTE-IDENTICAL (the never-authoritative rule as a test); (4) the cut-card double-pop: the fixture's 288th drawn card is `4,1` (index 24), NOT `14,0` (the cut card at index 25) -- assert deckStateAtDeal models the double-pop (289 cards removed by 288 draws), name this case after the bug.
MILESTONES:
  - 0. Read tests/fixtures/fork_shoe_seed42.txt: the reconstruction target is GIVEN data (seed 42, decks 6, the full shoe, the 288-draw sequence, the 24-card remaining state). Do NOT run the game to discover card orders -- the first Part B night died deriving a table in /tmp scratch. Resolve the path the established way: fs::path(__FILE__).parent_path() / "fixtures" / "fork_shoe_seed42.txt" (the pattern in tests/test_profile_settings.cpp:161) -- the test binary runs from build/, so a bare repo-relative path will not resolve.
  - 1. The four cases are red and name the missing header.
  - 2. deckStateAtDeal drops dealt cards from the BACK and case 1 is exact.
  - 3. The cut-card double-pop is modelled explicitly and case 4 is green.
  - 4. Surrender and insurance are modelled explicitly -- they change the card count.
  - 5. The fork-marker set equals the human-choice set exactly, asserted by size AND membership.
  - 6. isContinuation is detected and forking past a reshuffle REFUSES with a named refusal, inventing nothing.
  - 7. The headless Game runs with setPersistsProgress(false) and case 3 (byte-identical profile) is green.
OPEN_DECISIONS: A9 answers, recorded in RESULT.md before coding: fork depth (one decision, or a walk) and the cut-card question. v1 is this-round-only per the settled constraints -- record the answer, do not re-open the scope.
POSTCHECK:
  - bash -c 'test -f include/DecisionFork.hpp && test -f src/DecisionFork.cpp && grep -q DecisionFork CMakeLists.txt && grep -q test_decision_fork CMakeLists.txt && echo "module and test registered"'
  - bash -c 'grep -q tests/test_decision_fork CMakeLists.txt && echo "the fork test is registered in CMakeLists.txt"'
  - bash -c 'test -f tests/fixtures/fork_shoe_seed42.txt && grep -q fork_shoe_seed42 tests/test_decision_fork.cpp && echo "the test reads the supplied fixture, not a derived order"'
  - bash -c '! grep -rn "SFML" include/DecisionFork.hpp && echo "the module is pure: no SFML in the header"'
  - bash -c '! grep -rn "reshuffleWithRemainingWithSeed" src include && echo "no speculative reshuffle-with-seed was written (the source forbids it)"'
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 508 at df2959d)"; test "$n" -ge 508'
DONE_WHEN: The four named cases went red first and are green; the reconstruction is exact including the cut-card double-pop; surrender and insurance are modelled; the marker set equals the human-choice set exactly; forking past a reshuffle refuses by name; the profile is byte-identical after a fork; the header has no SFML; the suite is green at or above 508. Record the proof in RESULT.md -- run no harness command.
COMMIT: feat(B2a): DecisionFork pure module -- exact seed reconstruction, back-drop deck state, cut-card model, byte-identical profile
```

```step0
ORDER: 2
ITEM: B2b
TITLE: AppMode::ReplayFork -- the mode and its state machine
DRIVER: verify  # landed 2026-11-20 (6283bd9, by operator triage), postchecks replayed green 4/4 that day. The driver RUNS the POSTCHECK block below and scores the result; no planner leg, no coder leg, no commit. Do NOT add STATUS: -- STATUS is tested FIRST and scores DONE without measuring.
GOAL: Append AppMode::ReplayFork with its own tick/draw/input path, per the rule that a mode owns its state machine. Forks are keyed in memory by (shoeIndex, roundIndex, handIndex), capped at 8 stored concurrent forks per shoe, and the mode runs on a throwaway headless Game with setPersistsProgress(false).
SCOPE:
  - include/Game.hpp
  - src/Game.cpp
  - include/InputHandler.hpp
  - src/InputHandler.cpp
  - tests/test_replay_fork_mode.cpp
  - CMakeLists.txt
DO_NOT_TOUCH:
  - include/DecisionFork.hpp
  - src/DecisionFork.cpp
  - tests/test_decision_fork.cpp
  - src/Deck.cpp
  - include/Deck.hpp
  - src/GameRenderer.cpp
  - include/Serialization.hpp
  - src/PlayerProfile.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.4/first_handoff.md
  - .summaries/0.4/LEDGER.md
TIMEOUT: 5400  # per-agent leg; large round
READ_BUDGET: include/Game.hpp by range ONLY (12.4k): grep -n 'enum class AppMode' then +/-30 lines (the enum is the append site), and grep -n 'persistsProgress' then +/-20. src/Game.cpp by range ONLY (19.9k): grep -n 'AppMode::' for the dispatch sites, +/-25 each. src/InputHandler.cpp by range ONLY (12.8k): grep -n 'AppMode::' then +/-25. NEVER open any of them whole, never open include/nlohmann/json.hpp (225k). Target: <=15k tokens read.
FIRST_RED_TEST: tests/test_replay_fork_mode.cpp, red first: entering ReplayFork from a Replay decision point lands in the fork state; the mode owns its tick/draw/input path (no other mode's handler runs while it is up); the click that chooses a branch does not also act inside the branch; the fork cap is enforced (a 9th concurrent fork on one shoe is refused by name); and the profile is byte-identical after entering, forking and leaving.
MILESTONES:
  - 1. The mode test is red.
  - 2. AppMode::ReplayFork is APPENDED -- no existing enumerator is renumbered, because numeric order drives the mode dispatch and the label tables.
  - 3. The mode owns its tick/draw/input path; the input event that chooses does not double-fire.
  - 4. Forks are keyed (shoeIndex, roundIndex, handIndex) and live in memory only -- no schema change, no `forks` array on ShoeRecord.
  - 5. The cap is 8 stored concurrent forks per shoe, enforced and named.
  - 6. setPersistsProgress(false) is the gate -- the shared predicate, NOT a fork-specific conditional.
  - 7. The Daily is unreachable from this mode (rule 8: out of the Daily, out of any race).
OPEN_DECISIONS: Record in RESULT.md: the exact refusal behaviour at the cap (refuse the new fork, or evict the oldest -- pick one and name it).
POSTCHECK:
  - bash -c 'grep -q tests/test_replay_fork_mode CMakeLists.txt && echo "the mode test is registered"'
  - bash -c 'grep -q "ReplayFork" include/Game.hpp && echo "the mode is appended to AppMode"'
  - bash -c '! grep -rn "forks" include/Serialization.hpp && echo "no forks array reached the schema (forks are in memory only)"'
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 508 at df2959d)"; test "$n" -ge 508'
DONE_WHEN: The mode test went red first and is green; ReplayFork is appended with no renumbering; the mode owns its tick/draw/input path with no double-fire; the key, the cap of 8 and the in-memory-only rule are asserted; setPersistsProgress(false) is the gate; the profile is byte-identical across a full fork visit; the suite is green at or above 508. Record the proof in RESULT.md -- run no harness command.
COMMIT: feat(B2b): AppMode::ReplayFork -- appended mode, own tick/draw/input, in-memory forks keyed by (shoe, round, hand), cap 8
```

```step0
ORDER: 3
ITEM: B2c
TITLE: The two-line strip, the fork markers, the study label, the docs
GOAL: Draw the fork markers and the two-line comparison strip, label the mode as study unmissably (it reveals the dealer's hole card), state the card-drift caveat on screen, ship the on-screen check that resolves rows BY NAME, and mark IDEAS.md #1 Built in place.
SCOPE:
  - src/GameRenderer.cpp
  - src/ReplayView.cpp
  - include/ReplayLayout.hpp
  - tools/visual_check/check_fork.py
  - tests/test_fork_render.cpp
  - CMakeLists.txt
  - .summaries/0.4/IDEAS.md
  - .summaries/0.5/NEXT_STEPS.md
DO_NOT_TOUCH:
  - include/DecisionFork.hpp
  - src/DecisionFork.cpp
  - include/Game.hpp
  - src/Game.cpp
  - src/InputHandler.cpp
  - src/Deck.cpp
  - include/LayoutDump.hpp
  - tests/test_layout_dump.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.4/first_handoff.md
  - .summaries/0.4/LEDGER.md
TIMEOUT: 4200  # per-agent leg; medium round
READ_BUDGET: src/GameRenderer.cpp by range ONLY (21.2k): grep -n 'ReplayFork|drawReplay|label' then +/-25 lines at each site. src/ReplayView.cpp by range (10.3k): grep -n 'drawTable|drawHistoryList' then +/-30. include/ReplayLayout.hpp whole (7,025) -- it is the world-units layer A3 shipped. tools/visual_check/harness.py by range. tools/visual_check/README.md by range ONLY (4.9k). Strike NEXT_STEPS.md B2 by range 492-553. Mark IDEAS.md #1 by range. NEVER open GameRenderer.cpp whole, IDEAS.md whole (33.7k), NEXT_STEPS.md whole (16.5k), include/nlohmann/json.hpp. Target: <=15k tokens read.
FIRST_RED_TEST: tests/test_fork_render.cpp, red first: the strip's rows come from the fork module's data (one source of truth for draw and test); the fork marker is the ASCII literal ">>" and every new string passes isSfmlSafeAscii; the study label and the card-drift caveat are present in the drawn data, not in a tooltip.
MILESTONES:
  - 1. The render test is red.
  - 2. The marker is ASCII ">>" only -- a multi-byte literal reaching sf::Text is decoded as ANSI and renders as tofu (U13).
  - 3. The two lines and the divergence point render from the module's data.
  - 4. The study label is unmissable and the card-drift caveat is on screen (drift on long forks is realistic, not a bug -- say so, or players read the second line as fate).
  - 5. The on-screen check resolves rows BY NAME from --print-layout=1600x900 (11 rows today) and runs on :97.
  - 6. Verify at a size OTHER than 1600x900 -- A3 landed, so 1600x900-only verification is verifying nothing.
  - 7. Mark IDEAS.md #1 Built in place with the three-part note.
OPEN_DECISIONS: Record in RESULT.md: the strip's layout in world units (never window pixels -- the coordinate-basis rule A3 enforced). THE STUDY LABEL AND THE DRIFT CAVEAT ARE THE OPERATOR'S WORDS, NOT THE MODEL'S: a fork reveals the dealer's hole card, and drift on long forks is realistic not broken, so the app must say what the operator wrote. ANSWERED by the operator (2026-11-20). STUDY_LABEL = "STUDY - reveals the dealer's hole card" -- this is the string B2b ALREADY ships at src/Game.cpp:155 and :1177, exposed by Game::replayForkStudyLabelForTest() and locked ASCII-safe by tests/test_replay_fork_mode.cpp:129; src/Game.cpp is on this item's DO_NOT_TOUCH list, so RENDER that string, do NOT reword it. DRIFT_CAVEAT = "Exact for this hand. After it the shoe drifts, so the second line is a what-if, not a fate." -- this string does NOT exist in the tree yet (every current "drift" hit is an unrelated code comment), so author it in the DRAWN data: GameRenderer.cpp and ReplayView.cpp are in scope, a tooltip is not (FIRST_RED_TEST). Both strings are ASCII-only (U13: a multi-byte literal reaching sf::Text is decoded as ANSI and renders as tofu) and must pass isSfmlSafeAscii. Copy both into TASK.md VERBATIM; the coder renders them verbatim. NOTE ON THE LABEL CASE: the shipped label opens with UPPERCASE "STUDY", so B2c's drawing gate greps CASE-INSENSITIVELY (grep -qi "study") -- a case-sensitive grep would score FAIL on a feature that rendered the label correctly, which is the B1a/B1b NEEDS-REVIEW failure mode. Also name it in a lowercase comment at the draw site (e.g. "// study label -- rule 8: this lens reveals the dealer's hole card"), so the drawing code is self-documenting about WHY the label exists.
POSTCHECK:
  - bash -c 'test -f tools/visual_check/check_fork.py && echo "the on-screen check ships with the feature"'
  - bash -c 'n=$(grep -cP "\"[^\"]*[^\x00-\x7F][^\"]*\"" src/GameRenderer.cpp); echo "non-ASCII inside STRING LITERALS in GameRenderer.cpp: $n (comments may hold em-dashes; a literal reaching sf::Text renders as tofu, U13)"; test "$n" -eq 0'
  - bash -c 'grep -qi "study" src/GameRenderer.cpp src/ReplayView.cpp && echo "the study label is in the drawing code"'
  - bash -c 'n=$(grep -c "window.getSize()" src/Replay.cpp src/ReplayView.cpp | awk -F: "{s+=\$2} END {print s}"); echo "window.getSize() in the Replay pair: $n (A3 landed, must be 0)"; test "$n" -eq 0'
  - bash -c 'grep -n "Built" .summaries/0.4/IDEAS.md | grep -qi "fork" && echo "IDEAS.md marks #1 Built"'
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 508 at df2959d)"; test "$n" -ge 508'
DONE_WHEN: The render test went red first and is green; the marker is ASCII ">>"; the strip renders from the module's data; the study label and the drift caveat are on screen; the on-screen check runs on :97, resolves rows by name, and verifies at a size other than 1600x900; the suite is green at or above 508, clean at -j4/-j8, 10x soak clean, profile md5 unmoved, clean configure into a fresh directory exits 0; IDEAS.md marks #1 Built. Record the proof in RESULT.md -- run no harness command.
COMMIT: feat(B2c): Decision Fork on-screen -- two-line strip, ASCII >> markers, study label, drift caveat, IDEAS.md #1 Built
DRIVER: verify
```

**Deliberately not built in B2:** rest-of-shoe forks (v2, they drift); pinning forks to the
profile (a `forks` array on `ShoeRecord` under the schema policy, later); betting what-ifs
(the postponed #5); `reshuffleWithRemainingWithSeed` (written by the first feature that
genuinely needs exact order past a reshuffle).
