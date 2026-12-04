# PHASE C2c -- Custom game rules: left-align text, centre the list (critiques.MD:8)

PHASE: C2c. GOAL: the rules list sits centred on screen with its text left-aligned. DEPENDS_ON: none. Exemplar: `.summaries/0.5/PHASE_B4.md`.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. Never count tests as the gate.
- Point-in-time claims are `git cat-file -e <sha>:<path>`, NEVER `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4. Coder window 131,072 tok (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: MenuOption's rules entry keeps its numeric position; append-only.
- ONE ENGINE, ONE RNG: headless `Game(true)`, seed via `Deck::shuffleWithSeed`. A session that must not touch the profile uses the ONE predicate `persistsProgress()`.
- WORLD UNITS, never window pixels: assert legibility at a size OTHER than 1600x900.
- ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No per-test $HOME guard.
- A POSTCHECK that greps a file for a token: that token must NOT be written in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 608` (measured by the harness at af48711). The floor is the harness's, NOT a number the coder writes -- a coder that picks its own floor has no floor. The floor COUNTS tests; the `-R "<tag>"` check is what RUNS them (trap 32).

```step0
ORDER: 7
ITEM: C2c
TITLE: Custom game rules -- keep the text left-aligned, move the list left so it reads centred
GOAL: The rules panel sits off to the right. Change gameRulesLayout so the list block is centred as a block (its left edge derived from the widest row) while every row's text is left-aligned at one x. No row may overlap the instruction line, the footer, or the value column.
SCOPE:
  - include/PresentationLayout.hpp
  - src/GameRenderer.cpp
  - src/GameRules.cpp
  - include/GameRules.hpp
  - tests/test_rules_panel_editing.cpp
  - CMakeLists.txt
  - .summaries/0.6/RESULT_C2c.md
DO_NOT_TOUCH:
  - src/StatsDashboard.cpp
  - include/StatsDashboard.hpp
  - src/SimLabSurface.cpp
  - src/InputHandler.cpp
  - include/Game.hpp
  - src/PlayerProfile.cpp
  - include/Serialization.hpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.5/NEXT_STEPS.md
  - .summaries/0.5/LEDGER.md
TIMEOUT: 3000  # small round
READ_BUDGET: include/PresentationLayout.hpp whole (12,335 tok) -- gameRulesLayout :247 is the function to change; its header comment records the old fractional startY with fixed 46 spacing. src/GameRenderer.cpp BY RANGE ONLY (file 27,599 tok): grep -n 'gameRulesLayout|drawCustomRules' then +/-40, twice ~= 600 tok. include/GameRules.hpp whole (1,361) -- the rule list is the row count. src/GameRules.cpp whole (1,106). tests/test_rules_panel_editing.cpp whole (2,880). NEVER open src/GameRenderer.cpp whole, include/Game.hpp (16,703), src/InputHandler.cpp (17,697), include/nlohmann/json.hpp (230,000 tok -- LARGER THAN THE CODER'S WHOLE 131,072-tok WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md. Estimated read 17,674 tok.
FIRST_RED_TEST: tests/test_rules_panel_editing.cpp, red first, tagged `Rules:centring:`. gameRulesLayout(worldW,worldH,rowCount) returns a block whose left edge is derived from the widest row so the block is optically centred, every row shares ONE left x (left-aligned text, not per-row centred), the block's centre is within a stated tolerance of worldW/2, and no row overlaps the instruction line or footer -- asserted at 1280x720 AND 1024x640 (not 1600x900).
MILESTONES:
  - 1. The test is red and names the changed layout contract.
  - 2. The block's x is computed from worldW and the widest row, never a hard-coded pixel offset.
  - 3. Text stays left-aligned: assert a single shared left x for all rows.
  - 4. Editing behaviour is unchanged -- this item moves geometry only.
  - 5. POSTCHECK 3 greps PresentationLayout.hpp for `leftX`: do not write that token in a comment there except as the field name.
OPEN_DECISIONS: Record in .summaries/0.6/RESULT_C2c.md the centring basis (widest label, widest label+value, or a fixed fraction of worldW) -- the operator asked for "look centred", which is optical, not geometric.
POSTCHECK:
  # RED TODAY: gameRulesLayout has no block-centring contract (its comment at :244-247 describes fractional startY + fixed 46 spacing)
  - bash -c 'grep -A24 "gameRulesLayout" include/PresentationLayout.hpp | grep -q "leftX" && echo "the rules list is laid out from a computed block left edge"'
  # RED TODAY: the tagged group does not exist, so -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Rules:centring:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "centring cases GREEN, not merely registered"'
  # RED TODAY: no test asserts a shared left x for the rules rows
  - bash -c 'grep -q "Rules:centring:" tests/test_rules_panel_editing.cpp && echo "the centring cases are tagged and named"'
  # FLOOR, NOT THE FEATURE GATE: this counts tests and is green at baseline by design; the feature gate is the `-R "<tag>"` check above, which RUNS the cases (trap 32). The floor is the harness's, measured at af48711, never written by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 608 at af48711)"; test "$n" -ge 608'
DONE_WHEN: The tagged cases went red first and are green; the rules block is optically centred with one shared left x at 1280x720 and 1024x640; no row overlaps the instruction line or footer; editing behaviour unchanged; suite >= baseline. Proof in .summaries/0.6/RESULT_C2c.md -- run no harness command. Write the report at `.summaries/0.6/RESULT_C2c.md` -- the harness folds that file into the repo-root RESULT.md after the leg and BEFORE the postchecks, so every POSTCHECK grepping root RESULT.md for this item's token sees it. Do NOT rewrite the repo-root RESULT.md: it is one shared file, and a round that rewrites it can erase its predecessors' reports (on this slate C4a's round destroyed C2a's and C3b's).
COMMIT: fix(C2c): custom rules list -- computed block centring with left-aligned text
DRIVER: verify
```