# PHASE D0b -- a named on-screen editable-value control: value, click rect, key, step, range (critiques.md:14,16 + operator answers D5a-2, D6a-3, D2c)

PHASE: D0b. GOAL: build the ONE reusable control for "a number on the HUD you change by clicking it or pressing a key". Three consumers are queued and none may invent their own: the tournament speed (D5b), the drill's deck count (D6e), the Lab's "keep run history" switch (D2c). Build it, publish its surface, prove it in isolation -- wire NO consumer. DEPENDS_ON: D0a (the same layout-and-name discipline). Exemplar: `.summaries/0.6/PHASE_C1a.md` (a published surface, consumed later).

THE GROUND TRUTH: three queued items need the same control and none may invent one. The app click convention is a world-space rect tested with `.contains(world)` -- `src/InputHandler.cpp:976`, `:1541`, `:1551` -- so a click target is a rect the LAYOUT layer owns, never a pixel guess. The name discipline is D0a's: `include/LayoutDump.hpp:53` warns an unnamed row prints "Unknown" and the harness cannot resolve it (`:178` repeats it). `include/ChartPrimitives.hpp` (namespace `chart`, `struct Frame` :28, `struct Range` :37, `frame(drawSize, leftFrac, rightFrac, topFrac, bottomFrac)` :46) is the published-surface shape to copy: a small header, fractions of the draw size, no window pixels. CONSUMERS: D5b (tournament speed, key `T`), D6e (drill deck count -- a literal `6` at `src/InputHandler.cpp:744` and `:784`), D2c (the Lab's "keep run history" switch, a 2-value stepper). D6c reuses this control's FOCUS rule.
HARD_RULES:
- Rule 0: every POSTCHECK names what makes it RED TODAY. No red state -> no check.
- Gates RUN their cases: `ctest --test-dir build -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. never count tests as the gate.
- Point-in-time claims: `git cat-file -e <sha>:<path>`, never `! test -f <path>` (trap 31).
- READ_BUDGET measured as wc -c / 4; coder window 131,072 (~126,241 usable). Never past ~25,000 tok.
- APPEND, never INSERT: this item ADDS a header; it must not reorder `Tab`, `Branch`, `AppMode`, `MenuOption`, `GameSpeed` or any row table. It wires NO consumer -- a wired consumer cannot be tested alone. NO new enum value. The control is pure: no global, no singleton, no static state, no RNG.
- WORLD UNITS, never window pixels: the rect is fractions of the draw size, asserted at 1280x720 and 1024x640. ASCII only into sf::Text. NEVER touch ~/.local/share/blackjack/saves/. No $HOME guard per test.
- A POSTCHECK that greps a file for a token: do NOT write that token in a comment in that file.
- Suite floor: `n=$(ctest --test-dir build -N | grep -c "Test *#")` asserted `-ge 686` (at c815905). The floor is the harness's, not the coder's; it COUNTS tests, the `-R "<tag>"` check RUNS them (trap 32).

```step0
ORDER: 2
ITEM: D0b
TITLE: A shared on-screen editable-value control -- value, click rect, key, step, range, name
GOAL: Build the ONE control three queued items need: a number on screen the operator changes by CLICKING a rect or PRESSING a key, bounded by a range, stepping by a stated amount, with a label and a value string, resolvable BY NAME from `--print-layout`. Publish it as a small header of pure functions. Wire NO consumer -- D5b, D6e and D2c consume it. A control built three times is three controls that drift.
SCOPE:
  - include/ValueControl.hpp
  - src/ValueControl.cpp
  - include/PresentationLayout.hpp
  - include/LayoutDump.hpp
  - tests/test_value_control.cpp
  - CMakeLists.txt
  - .summaries/0.7/RESULT_D0b.md
DO_NOT_TOUCH:
  - src/Game.cpp
  - src/InputHandler.cpp
  - src/GameRenderer.cpp
  - src/StatsDashboard.cpp
  - src/StrategyTrainer.cpp
  - include/nlohmann/json.hpp
  - .summaries/0.4/CONTEXT.md
  - .summaries/0.6/LEDGER.md
  - .summaries/0.6/METRICS.jsonl
TIMEOUT: 3600  # foundation round: one new header, one new test group, no consumer
READ_BUDGET: include/ChartPrimitives.hpp whole (3,571 tok) -- D0a's published surface, the shape to copy. include/LayoutDump.hpp whole (4,341 tok) -- the --print-layout name registry (anchors :53 :178). include/PresentationLayout.hpp RANGE (13,936 tok): grep -n 'kDesignWorldHeight|struct .*Layout' +/-35 x2. src/InputHandler.cpp RANGE (20,641 tok): grep -n 'contains(world)' +/-25 x3 ~= 750. NEVER open src/GameRenderer.cpp (28,825), src/Game.cpp (27,522), src/InputHandler.cpp, include/nlohmann/json.hpp (~229,993 tok -- BIGGER THAN THE CODER'S WHOLE WINDOW: opening it dies with HTTP 400), .summaries/0.4/CONTEXT.md, .summaries/0.6/METRICS.jsonl Estimated read 8,917 tok.
FIRST_RED_TEST: tests/test_value_control.cpp, red first, tagged `Stepper:basic:`. Pure, no window: (a) a control built from a spec steps UP and DOWN by its step and CLAMPS at min and max -- never wraps silently, and the clamp is reported; (b) its rect is a function of the draw size only, and at 1280x720 and 1024x640 the rect is non-empty, inside the draw size, and resolves BY NAME from `--print-layout` (an "Unknown" name is a failure, per `include/LayoutDump.hpp:53`); (c) the click test is the app's convention -- a point inside the rect hits, a point outside does not, and the point is in WORLD space, not window pixels; (d) the value string is ASCII and fits the rect's width at both sizes; (e) a 2-value spec (min 0, max 1) behaves as a switch, because D2c needs a switch. Print the measured rect at both sizes into RESULT_D0b.md.
MILESTONES:
  - 1. The test is red: no header exists.
  - 2. RESULT_D0b.md carries a `CONTROL-SURFACE:` block: the spec's fields, the function names, and the name key the harness resolves -- D5b, D6e and D2c quote it verbatim, so it must be complete.
  - 3. The control is PURE: no global, no singleton, no static state, no RNG, no SFML window, and it reads no game state.
  - 4. NO consumer is wired. `src/InputHandler.cpp`, `src/Game.cpp` and `src/StrategyTrainer.cpp` are untouched -- a consumer wired here cannot be tested alone.
  - 5. NO new `GameSpeed`, `AppMode` or `MenuOption` value.
  - 6. POSTCHECK 1 greps for `include/ValueControl.hpp`'s `struct Spec`: do not write that token in a comment.
OPEN_DECISIONS: Record in RESULT_D0b.md (a) WRAP or CLAMP at the ends (asserted here: CLAMP -- a deck count that wraps 8->1 mid-shoe is a defect), and (b) whether a click steps UP only, or up on the left half and down on the right. The operator named no gesture. OPERATOR DECISION (2026-11-28): Answers 2, 3, 9: D0b has FOUR consumers -- D5b tournament speed, D6e drill deck count, D2c the ONE 'keep run history' switch, D6d the drill modifier switch. The range is per-consumer (D6e is 2-8). D5b's control is visible ONLY during a tournament (answer 5), so the control needs a visibility rule, not just a value.
POSTCHECK:
  # RED TODAY: include/ValueControl.hpp does not exist
  - bash -c 'grep -q "struct Spec" include/ValueControl.hpp && echo "the control spec is a named, testable type"'
  # RED TODAY: -R matches nothing that can pass
  - bash -c 'ctest --test-dir build -R "Stepper:basic:" -E "Bench|Slow" 2>&1 | tail -4 | grep -q "100% tests passed" && echo "the control cases are GREEN, not merely registered"'
  # RETIRED (2026-12-03): the "no consumer wired" guard froze a build-order invariant --
  # D0b lands the foundation BEFORE D5b/D6b/D6e/D2c consume it. Those items landed and
  # legitimately wired ValueControl into InputHandler + StrategyTrainer, so the guard is
  # now false BY DESIGN. D0b's contract is the published surface, not the absence of consumers.
  # RED TODAY: RESULT.md carries no CONTROL-SURFACE: block
  - bash -c 'grep -q "^CONTROL-SURFACE:" RESULT.md && echo "the published surface is on the record"'
  # FLOOR, not the gate: it counts tests, green at baseline (trap 32). Floor measured at c815905, never by the coder.
  - bash -c 'n=$(ctest --test-dir build -N | grep -c "Test *#"); echo "suite: $n (floor 686 at c815905)"; test "$n" -ge 686'
DONE_WHEN: The tagged cases went red first and are green; the control steps, clamps, hit-tests in world space and resolves BY NAME at 1280x720 and 1024x640; a 2-value spec works as a switch; the control is pure; no new enum value; suite >= floor. Write the report at `.summaries/0.7/RESULT_D0b.md` -- the harness folds it into root RESULT.md. Do NOT rewrite root RESULT.md.
COMMIT: feat(D0b): shared on-screen editable-value control, published for D5b, D6e and D2c
DRIVER: verify
```

