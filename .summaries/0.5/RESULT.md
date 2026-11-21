# RESULT: B5b — Practice Tool Counting branch (mask + DrillScorer + practice bankroll, restored and green)

## §0 — the two open decisions, answered BEFORE the code

**(a) Undefined correlation = `correlation 0.0` with `correlationDefined == false`.** Never NaN
(the number reaches a chart and a string), never 1.0. A 1.0 tells a flat bettor they bet the count
perfectly — the exact lie this drill exists to prevent. `Score` carries the named flag; the value is
only meaningful when the flag is true. Asserted by
`DrillScorer: flat bets make correlation undefined -- 0.0 with correlationDefined false, never 1.0`
`[DrillScorer][B5b]`.

**(b) The mask's group names, verbatim: Money, Count, Cards, Advisor, Analytics, Streak, Overlays.**
The group is the smallest addressable unit — no single-field bit exists, and a mask naming a bit no
group owns addresses nothing. A later round adds a **group**, it does not invent a field.

## §1 — Decisions I had to make without asking (headless run)

* **How the branch obtains a ShoeRecord / how it arms the drill.** The drill is reached through the
  module-scope `drill::liveDrill()` in `include/DrillScorer.hpp`, NOT through a new trainer member:
  `include/StrategyTrainer.hpp` is off-limits this round and `draw(window, texture)`'s signature is
  fixed, so the drill gets no trainer members. `tests/test_practice_chooser.cpp` pins that choosing
  Counting leaves the **trainer's** deck empty, so the drill's shoe must live in the drill module.
  Read-outs are `InputHandler::practiceDrillBankrollForTest/RoundsForTest/CountForTest`. A round
  that wants real per-branch members must widen that header first.
* **Which count scale the drill teaches.** It follows the game's own counting style
  (`game.countingStyleForTest() == REKO ? Reko : HiLo`) rather than always teaching Hi-Lo, so the
  drill teaches the number the player's own screen shows — the idea's gotch is that a drill teaching
  a number that will not match the normal game is a trap, and following the style makes the trap
  explicit instead of silent. The scale is still a parameter of `beginDrill`, so a caller can ask for
  either; the label is the same enum either way.
* **`CountScale` + `countScaleLabel` live in `include/PracticeChooser.hpp`** (the module that owns
  the strings) and are `using`-declared into `drill::` — one enum, never a parallel one, so the
  screen and the drill cannot drift apart.
* **The arm call is wired in both chooser paths** (the click path and the Enter path of
  `processTrainerEvents`) — one branch, one door. It did not break any existing test: the full
  suite is green with it in, so no deferral was needed.

## Red proof (restore first, prove red, then make it green)

Restore: `git apply --include=include/HUDState.hpp --include=src/HUD.cpp --include=include/InputHandler.hpp
--include=src/InputHandler.cpp --include=tests/test_state_resets.cpp
/home/william-ament/.cache/hetero_phase/halted/B5b-20261121-023105/work.patch` (exit 0), plus the four
real files `cp -a`'d out of `.../untracked/` (the scratch probes `r.cpp`, `s.cpp`, `u.cpp`, `v.cpp`,
`tests/test_practice_drill.cpp.bak` were NOT copied — they must never reappear in the tree). The
patch's `CMakeLists.txt`, `.summaries/0.4/IDEAS.md` and `.summaries/0.5/NEXT_STEPS.md` hunks were
NOT applied (the CMake list moved; the doc hunks spliced into the middle of the B5a paragraph) —
those three files were written by hand this round.

Command: `cmake --build build -j8` after registering the new TUs. **Exit code 2.** Compiler lines:

    include/DrillScorer.hpp:62:21: error: 'CountScale' has not been declared in 'practice'
    include/DrillScorer.hpp:63:21: error: 'countScaleLabel' has not been declared in 'practice'
    src/DrillScorer.cpp:41:86: error: 'CountScale' has not been declared

That is the last round's real cause of red: the preserved attempt never put `CountScale`/`countScaleLabel`
in `practice`, so the alias in `DrillScorer.hpp` had nothing to name. `#include <cstdint>` was added to
`include/HUDState.hpp`'s include block in the same pass (the patch omits it and `std::uint32_t` needs it).

Test ids that were red first, green after: `DrillScorer: flat bets make correlation undefined -- 0.0
with correlationDefined false, never 1.0` `[DrillScorer][B5b]` and
`practice drill (Counting branch): a full run leaves the saved profile byte-identical` `[PracticeDrill][rule5]`.

## What changed (file:line)

* `CMakeLists.txt:111` + `:177` — `src/DrillScorer.cpp` in **both** source lists; `CMakeLists.txt:268`/`:269`
  — `tests/test_drill_scorer.cpp`, `tests/test_practice_drill.cpp` in the test list.
* `include/HUDState.hpp:6` — `#include <cstdint>`; `:21-245` — `enum class FieldGroup`,
  `fieldMask`/`allFieldsMask`, `std::uint32_t visibleFields = allFieldsMask()` in the struct,
  `applyFieldMask(HUDState&, std::uint32_t)`. A bitmask over the existing struct — no new render path.
* `src/HUD.cpp:150-285` — the mask's **only** consumer: a gated box keeps its title and gets an empty
  value text, so the layout does not move. `src/GameRenderer.cpp` untouched.
* `include/PracticeChooser.hpp:34-40` — `enum class CountScale { HiLo, Reko }`; `:147-154` —
  `countScaleLabel` ("True Count (Hi-Lo)" / "Betting Count (Reko)").
* `include/DrillScorer.hpp` (new, 168 lines) and `src/DrillScorer.cpp` (new, 203 lines) — the pure
  module: score struct + `correlationDefined`, Pearson, the wager clamp, its own fresh stack, its own
  seeded shoe through `Deck::create` + `Deck::shuffleWithSeed`, `drillBest` per `DrillType`,
  `liveDrill()`. No SFML window type, no `Game&`.
* `include/InputHandler.hpp:49-51` — the three drill read-outs declared; `src/InputHandler.cpp:105-118`
  — defined against `drill::liveDrill()`; `src/InputHandler.cpp:57` — the restored
  `game.setPersistsProgress(true)` in `returnToMainMenu`; `:645` and `:685` — the Counting branch
  arms the drill and sets `game.setPersistsProgress(false)` in both chooser paths.
* `tests/test_drill_scorer.cpp` (new, 14 cases), `tests/test_practice_drill.cpp` (new, 9 cases),
  `tests/test_state_resets.cpp:639` — the A5 named case `State field reset visibleFields`.
* `.summaries/0.4/IDEAS.md:1162` — #8 marked Built (B5a + B5b, with the deliberately-not-built list);
  `.summaries/0.5/NEXT_STEPS.md:713+` — the B5b — SHIPPED paragraph.

## Measurements

* Suite before: **569** registered (HEAD `fd21dd5`, the round's start). After: **592**.
  `ctest --test-dir build -N | tail -1` → `Total Tests: 592`.
* Command: `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure` →
  build exit 0, `ctest` exit 0, verdict line: `100% tests passed, 0 tests failed out of 592`.
* Clean configure: `cmake -B /tmp/bj_clean_b5b -S . > /tmp/b5b_clean.log 2>&1` → exit 0,
  `-- Configuring done (4.8s)` / `-- Generating done`.
* Still green and untouched: no `Drill these` string anywhere in `src`/`include`/`tools`;
  `include/Serialization.hpp` and `src/PlayerProfile.cpp` byte-identical (no profile field, no schema
  change); `AppMode` still 15 enumerators.
* Nothing red. No deferrals.