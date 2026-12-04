# PHASE C3a -- Replay share-code: two copy paths, seed-only text, a paste button (critiques.MD:6)

PHASE: C3a. GOAL: one copy for the full replay, one copy for the shuffle seed only, and a paste button on the Load Shoe Code screen. DEPENDS_ON: B8/B24/B26 (shoe code + share) landed. Exemplar: `.summaries/0.5/PHASE_B4.md`.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. Never count tests as the gate.
- Point-in-time claims are `git cat-file -e <sha>:<path>`, NEVER `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4. Coder window 131,072 tok (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: AppMode's last value keys the dispatch table at src/GameRenderer.cpp:82-145; MenuOption's last value keys :1765-1841. Append after the LAST value.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`. A session that must not touch the profile uses the ONE predicate `persistsProgress()`.
- WORLD UNITS, never window pixels. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No per-test $HOME guard.
- Clipboard text is untrusted input from ANOTHER MACHINE: the paste path parses, never mutates, and a truncated paste must not cost the player their career (ShoeShare.hpp:14-15).
- A POSTCHECK that greps a file for a token: that token must NOT be written in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 608` (measured by the harness at af48711). The floor is the harness's, NOT a number the coder writes -- a coder that picks its own floor has no floor. The floor COUNTS tests; the `-R "<tag>"` check is what RUNS them (trap 32).

```step0
ORDER: 8
ITEM: C3a
TITLE: Replay share-code -- two copy paths, a seed-only copy, and a paste button on Load Shoe Code
GOAL: The review-history screen has one copy for the whole shoe. Split it into two named copy actions: (a) the FULL replay record, (b) the shoe's shuffle seed ONLY. The review screen needs no paste. The Load Shoe Code screen needs a button that pastes the clipboard into the entry field.
SCOPE:
  - include/ShoeShare.hpp
  - src/ShoeShare.cpp
  - include/ShoeCode.hpp
  - src/ShoeCode.cpp
  - include/ShoeImport.hpp
  - include/Replay.hpp  # AMENDED at landing (2026-11-24): the seed-only copy is emitted from the replay screen, so the header that owns that screen's state had to change. The round's TASK.md declared it; the manifest did not. Widening SCOPE is allowed (a manifest may be amended to name a file a round must write); narrowing POSTCHECK/DO_NOT_TOUCH is not.
  - src/GameRenderer.cpp
  - src/InputHandler.cpp
  - tests/test_shoe_share.cpp
  - tests/test_shoe_code.cpp
  - tools/visual_check/check_shoe_share.py
  - CMakeLists.txt
  - .summaries/0.6/RESULT_C3a.md
DO_NOT_TOUCH:
  - include/Deck.hpp
  - src/Deck.cpp
  - src/StatsDashboard.cpp
  - src/Replay.cpp
  - src/ReplayView.cpp
  - include/Game.hpp
  - src/PlayerProfile.cpp
  - include/Serialization.hpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.5/NEXT_STEPS.md
  - .summaries/0.5/LEDGER.md
TIMEOUT: 4800  # medium-large round
READ_BUDGET: include/ShoeShare.hpp whole (1,664 tok) -- its header comment is the safety contract for a paste. src/ShoeShare.cpp whole (3,974). include/ShoeCode.hpp whole (1,296) -- :11-15 records that the code is NOT a seed dump; the seed-only copy is a SEPARATE string, do not change the code format. src/ShoeCode.cpp whole (2,956). include/ShoeImport.hpp whole (851). tests/test_shoe_share.cpp whole (5,883). tests/test_shoe_code.cpp BY RANGE ONLY (file 3,576 tok): grep -n 'copy|seed' then +/-30, twice ~= 500 tok. src/GameRenderer.cpp BY RANGE ONLY (file 27,599 tok): grep -n 'drawShoeCodeEntry|C copies it to the clipboard' then +/-40 (anchors :1546 :1954 :1965) ~= 700 tok. src/InputHandler.cpp BY RANGE ONLY (file 17,697 tok): grep -n 'ShoeCodeEntry|processShoeCode' then +/-40 (anchors :1573 :240) ~= 600 tok. NEVER open src/GameRenderer.cpp whole, src/InputHandler.cpp whole, include/Game.hpp (16,703), include/nlohmann/json.hpp (230,000 tok -- LARGER THAN THE CODER'S WHOLE 131,072-tok WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md. Estimated read 13,807 tok.
FIRST_RED_TEST: tests/test_shoe_share.cpp, red first, three tagged groups. `ShoeShare:full:` -- the full-replay copy string round-trips through parse() back to the same record. `ShoeShare:seedonly:` -- the seed-only copy string contains the shuffle seed and NOTHING else: assert it carries no hand data, no seat count, no mode, and that it is NOT accepted by the shoe-code decoder as a code (the two formats stay distinct). `ShoeShare:paste:` -- the Load Shoe Code screen exposes a paste action whose label resolves by name; feeding it a truncated clipboard text is refused with a message and leaves the profile BYTE-IDENTICAL.
MILESTONES:
  - 1. The three groups are red and name the missing symbols.
  - 2. Two copy actions, two names, on screen -- not one string with a flag.
  - 3. The existing shoe-code format is untouched: the seed-only string is a new, separate producer.
  - 4. The paste button writes into the entry field only; parsing is the existing untrusted-input path, capped, never truncating into a load.
  - 5. A Daily shoe still refuses to encode (rule 8) -- assert that refusal survives both copy paths.
  - 6. POSTCHECK 1 greps ShoeShare.hpp for `seedOnly`: do not write that token in a comment there.
OPEN_DECISIONS: Record in .summaries/0.6/RESULT_C3a.md the seed-only string's exact format (decimal / hex, prefix) and the key or button that triggers each copy action -- the operator asked for two copies and one paste button, not for the bindings.
POSTCHECK:
  # RED TODAY: ShoeShare.hpp has no seedOnly producer (grep -n seedOnly include/ShoeShare.hpp is empty)
  - bash -c 'grep -q seedOnly include/ShoeShare.hpp && echo "the seed-only copy is a named, pure producer"'
  # RED TODAY: the tagged groups do not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "ShoeShare:full:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "full-replay copy GREEN"'
  # RED TODAY: only one copy action exists, so there is no seed-only string to assert on
  - bash -c 'ctest --test-dir build -R "ShoeShare:seedonly:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "seed-only copy GREEN and format-distinct"'
  # RED TODAY: the Load Shoe Code screen has no paste action, so its cases cannot exist
  - bash -c 'ctest --test-dir build -R "ShoeShare:paste:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "paste-button cases GREEN"'
  # RED TODAY: no paste token exists on the Load Shoe Code screen
  - bash -c 'grep -qi "paste" src/GameRenderer.cpp && echo "the Load Shoe Code screen offers a paste action"'
  # FLOOR, NOT THE FEATURE GATE: this counts tests and is green at baseline by design; the feature gate is the `-R "<tag>"` check above, which RUNS the cases (trap 32). The floor is the harness's, measured at af48711, never written by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 608 at af48711)"; test "$n" -ge 608'
DONE_WHEN: All three tagged groups went red first and are green; the two copy strings are distinct producers with distinct names on screen; the seed-only string carries the seed and nothing else and is not a valid shoe code; the paste button exists on Load Shoe Code and a truncated paste is refused with the profile byte-identical; the Daily refusal survives; suite >= baseline. Proof in .summaries/0.6/RESULT_C3a.md -- run no harness command. Write the report at `.summaries/0.6/RESULT_C3a.md` -- the harness folds that file into the repo-root RESULT.md after the leg and BEFORE the postchecks, so every POSTCHECK grepping root RESULT.md for this item's token sees it. Do NOT rewrite the repo-root RESULT.md: it is one shared file, and a round that rewrites it can erase its predecessors' reports (on this slate C4a's round destroyed C2a's and C3b's).
COMMIT: feat(C3a): replay share -- full-replay copy, seed-only copy, paste button on Load Shoe Code
DRIVER: verify
```