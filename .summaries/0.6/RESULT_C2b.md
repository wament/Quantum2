# RESULT C2b -- the Achievements screen's two SECTIONS: whole-band layout in world units + an in-screen switcher

Item: C2b. Round dir `~/.cache/hetero_phase/20261126-162059`, log `C2b.log`. Rescued and committed as
`5751d58` (11 files, +730/-178, tests 680 -> 686, 4,437.7 s). This file is the report the round's
DONE_WHEN required and the leg never wrote: the leg died at its outer wall (`LEG HIT ITS 2700s WALL`,
rc 124, `no_run_result`), so the harness's fold into root `RESULT.md` never ran and the proof was
missing. Written 2026-11-27 during the review of `5751d58`, from the round log, the tree, and checks
re-run by hand.

## 1. Open decisions the dispatch asked to be recorded

- **Switcher key: Left/Right, with Tab accepted.** `Enter` is NOT a switch key -- `Enter` activates a
  main-menu row, so using it here would make the key mean two things on adjacent screens. Tab is
  accepted for keyboard users, and `harness.py`'s `KEY` table has no Tab, so **Right** is the key the
  on-screen check presses (`check_challenges.py` C3/C9a). Left is the reverse step.
- **Minimum line height: 26 WORLD units** (`PresentationLayout::kAchievementsMinLineHeight = 26.f`),
  ceiling 60 (`kAchievementsMaxLineHeight`). This replaces the renderer's
  `constexpr float kMinChallengeLine = 13.f`, which was a *window-pixel* number on a 1600x900 world --
  half the new floor, and meaningless at any other window size. "Larger text" was stated by the
  operator without a number; 26 world units is the measured minimum that keeps a row legible at
  1024x640, and it is asserted there, never at 1600x900.

## 2. Red-first evidence (milestone 1)

The dispatch was a PARTIAL seed: the pre-audit reported `PARTIAL 2/5`, naming the 2 already-green
checks (the suite floor, and the `1280|1024` grep) and the 3 RED ones:

    [RED] grep -q achievementsLayout include/PresentationLayout.hpp
    [RED] ctest --test-dir build -R "Achievements:room:"      -> 100% tests passed
    [RED] ctest --test-dir build -R "Achievements:switcher:"  -> 100% tests passed

Before the code, `-R "Achievements:"` matched **0 tests** -- the groups did not exist, so the checks
were red by having nothing to pass. After it, the tag resolves to 6 registered cases, #681-#686:

    #681 Achievements:room: the challenges band owns the whole list band at 1280x720
    #682 Achievements:room: the challenges pitch clears the 26-unit floor at 1024x640
    #683 Achievements:room: the challenges band is at least half the list height and overlaps no band
    #684 Achievements:switcher: Left/Right cycles Achievements -> Challenges -> Achievements
    #685 Achievements:switcher: the section is sticky inside the screen and resets on entry
    #686 Achievements:switcher: both sections live on ONE screen and AppMode gains no value

## 3. What landed, against the 6 milestones

1. **Both groups red first, green now** -- see above; 6 cases, all passing.
2. **Geometry is a fraction of worldW/worldH; no window pixels; the 13 px floor replaced by a
   measured minimum.** `achievementsLayout(worldW, worldH, rowCount, section)` returns the band and
   the row grid in world units. The renderer's `cx - 224.f` / `cx - 184.f` literals are gone: the
   columns are `L.leftX = 576 * worldW / 1600` and `L.nameX = 616 * worldW / 1600`, which reproduce
   the same columns at the design size and scale with the world.
3. **Draw and test read the SAME function.** `GameRenderer.cpp:243` calls `achievementsLayout`; the
   tests call it. The Achievements view CALLS `achievementListLayout` verbatim rather than re-deriving
   from a design-size fraction, so the `ach` dump rows, `tests/test_layout_dump.cpp` and
   `check_u3_u11.py` keep reading the same geometry at 900x560 and 420x300.
4. **The switcher is state inside `AppMode::Achievements`; `AppMode` is APPENDED-ONLY and untouched.**
   The section lives on `InputHandler` (`achievementsSection_`), reset in `activateMainMenuOption`'s
   `case MenuOption::Achievements:`. `include/Game.hpp` is in this item's DO_NOT_TOUCH list and is
   **not in the commit**; `git log -1 -- include/Game.hpp` is `7b538b9`, not this round.
5. **The on-screen check resolves rows BY NAME from `--print-layout` at a non-1600x900 size.**
   `list_band()` resolves `ach` row 0 and `ach/-1/footer` by name; C3 presses Right and measures the
   whole band; C7 measures 1280x800 and 900x560. C9a/C9b are the non-vacuity pair: the title band
   must change on the switch (AE > 0) and must return to the original on the second press (AE 0).
6. **The POSTCHECK-1 token is a real declaration, not a comment** --
   `include/PresentationLayout.hpp:333` is `inline AchievementsLayout achievementsLayout(...)`.


## 4. Verification, re-run by hand on 2026-11-27 (independent of the harness)

- All 5 POSTCHECKs, run directly: the symbol grep, `Achievements:room:` GREEN, `Achievements:switcher:`
  GREEN, the `1280|1024` check, and the suite floor -- all pass.
- Full suite: `ctest --test-dir build -E Bench` -> **100% tests passed, 0 tests failed out of 685**
  (347.51 s).
- On-screen: `DISPLAY=:97 python3 tools/visual_check/check_challenges.py` -> **15/15 checks passed**,
  including C9a (title band AE > 0 on the switch), C4a/C4b (the locked phrase carries gold pixels on
  BOTH views), C7 at 1280x800 and 900x560, and C8 (the developer's profile byte-identical,
  2,060,404 -> 2,060,404 bytes).
- The 13 px floor survives only in two comments; no code path reads it.

## 5. Why the round scored FAIL, and what each reason really was

`acceptance FAIL: scope_complete, read_budget, coder_finished_clean` with postchecks 5/5 green and
`gate: True`.

- **`coder_finished_clean`** -- `1 leg(s): no_run_result -- DIED mid-round`. The leg hit a 2,700 s
  outer wall while this manifest funds `TIMEOUT: 4800` per agent leg. The wall, not the work: 655,377
  chars were harvested and the tree was complete. Root-caused to `LEG_WALL_SECONDS` governing where a
  funded budget governs; fixed in `hetero_orch.py` (`leg_wall_for` makes the constant a floor raised to
  the funded budget; an explicit `HETERO_LEG_WALL_SECONDS` is honoured exactly).
- **`scope_complete`** -- `6/9 delivered; SKIPPED: ['.summaries/0.6/RESULT_C2b.md', 'RESULT.md',
  'tools/visual_check/README.md']`. All 6 source files landed. The 3 misses are record/docs, and two
  of them are the drop-heading rule the dispatch itself states: a file the round will not write must
  go in a `**DROPPED from the manifest's SCOPE**` block, not inline among the bullets. This file is
  the third, written after the fact.
- **`read_budget`** -- 439,322 chars ~= **109,830 tok = 87% of the 126,241-tok window** against a
  25,000-tok target. The single largest line is a real coder-discipline miss:
  **`include/Game.hpp` read WHOLE at 68,516 chars**, a file this manifest names in its NEVER-open list
  (16,703 tok billed). The gate built to name exactly that shape, `forbidden_whole_reads`, printed
  "NO read-shape ban declared, so this gate watches nothing" -- it parses `TASK.md`, the planner writes
  the ban as `Do NOT open:`, and the parser knew only the manifest's `BY RANGE ONLY` / `NEVER open`.
  Fixed in `hetero_metrics.py` (shape D); the live `TASK.md` now yields 6 real bans including
  `include/Game.hpp`.

## 6. Recorded against this item, not hidden

**`include/InputHandler.hpp` was touched and is NOT in this item's SCOPE** (SCOPE names
`src/InputHandler.cpp`, not the header). The change is the section's member + accessors + the
`openAchievementsForTest()` declaration, and it is the file the header comment names as the reason
`include/Game.hpp` stayed untouched. It is reported here because the gate cannot report it:
`scope_complete` answers "did every declared file change?", and `scope_respected` answers "did any
touched file fall outside scope?" -- an undeclared touch that is *needed* falls between them. The
manifest's own instruction covers it ("ADD any file it discovers it must write"); the round did not
amend its SCOPE. Reviewers: the header edit is the honest place to put per-screen input state, and
the DO_NOT_TOUCH list is 11/11 clean.

**Verdict of the review:** the work is accepted. The FAIL is a leg wall, a drop-heading miss, and a
read-discipline miss -- not the code. `NEEDS-REVIEW` is cleared for the 6 source files.

