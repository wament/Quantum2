# TASK: C2b — give the Achievements screen's Challenges section a real band (26-unit floor) plus an in-screen Achievements/Challenges switcher

## Files in scope
- `include/PresentationLayout.hpp`
- `include/InputHandler.hpp`
- `src/InputHandler.cpp`
- `src/GameRenderer.cpp`
- `tests/test_challenge_screen.cpp`
- `tools/visual_check/check_challenges.py`
- `tools/visual_check/README.md`
- `.summaries/0.6/RESULT_C2b.md`  ← write the round's report HERE, not the repo-root `RESULT.md`

**DROPPED from the manifest's SCOPE**
- `include/Challenge.hpp` — the row source is `Challenge::table()` (declared :156); this round reads it, never edits it.
- `include/ChallengeManager.hpp` — no change; the streak readouts (`active()/met()/currentStreak()/bestStreak()`) are already the screen's contract.
- `src/ChallengeManager.cpp` — no change; the switcher is presentation state, not a booking path.
- `CMakeLists.txt` — `tests/test_challenge_screen.cpp` is ALREADY registered at `CMakeLists.txt:306`; every new case rides in that one TU, so the file is never written. (Verified: `grep -n test_challenge_screen CMakeLists.txt` → 306.)

## Read first
Repo root is `/home/william-ament/Documents/Quantum2`. Read NOTHING outside this list. Estimated read ≈ 23,600 tokens (measured `wc -c`/4), under the 25,000 cap.
- `.summaries/0.6/PHASE_C2b.md` lines 1-69 (whole, 7,556 B) — this item's manifest: milestones, gates, DONE_WHEN.
- `/home/william-ament/.cache/hetero_phase/halted/C2b-20261126-130441/MANIFEST.txt` lines 1-15 (1,850 B) — the prior attempt's verdict + restore commands.
- `/home/william-ament/.cache/hetero_phase/halted/C2b-20261126-130441/work.patch` lines 1-456 (whole, 24,302 B) — the PRIOR ATTEMPT, ~90% of the work: `achievementsLayout`, `AchievementsSection`, the section member on `InputHandler`, and both tagged test groups. It applies with `git apply --3way` (PresentationLayout.hpp CONFLICTS) — re-derive from it, do not blind-apply.
- `include/PresentationLayout.hpp` lines 30-60 (1,556 B) — `kDesignWorldHeight = 900.f`, the scale-by-fraction idiom.
- `include/PresentationLayout.hpp` lines 110-125 (776 B) — `isSfmlSafeAscii`, the U13 guard the label test asserts.
- `include/PresentationLayout.hpp` lines 194-250 (2,902 B) — `ListLayout`, `kListFooterGap = 12.f`, `achievementListLayout` (the 12-row `ach` geometry the dump emits; DO NOT change it).
- `include/PresentationLayout.hpp` lines 360-395 (1,776 B) — `rectsOverlap` / `rectInside`, the overlap predicates the tests use.
- `src/GameRenderer.cpp` lines 45-66 (1,379 B) — `worldSizeOf()`, the one coordinate basis; never `window.getSize()`.
- `src/GameRenderer.cpp` lines 219-396 (9,383 B) — `drawAchievementList` end to end: the 12-row loop, the squished challenge band at :296-380, `constexpr float kMinChallengeLine = 13.f` at :313, the locked phrase at :387.
- `include/InputHandler.hpp` lines 1-120 (whole, 7,728 B) — where the section member + accessors + `openAchievementsForTest()` go.
- `src/InputHandler.cpp` lines 28-75 (3,180 B) — `returnToMainMenu` and the `openPracticeToolForTest()` shape to copy for `openAchievementsForTest()`.
- `src/InputHandler.cpp` lines 205-225 (562 B) — `case MenuOption::Achievements:` (:211-216), the entry point that must reset the section.
- `src/InputHandler.cpp` lines 620-650 (1,083 B) — the `AppMode::Achievements` dispatch (:635).
- `src/InputHandler.cpp` lines 1355-1375 (744 B) — `processAchievementEvents` (:1364), today Escape-only.
- `tests/test_challenge_screen.cpp` lines 1-45 (2,261 B) — includes (`Game.hpp` pulls `InputHandler.hpp`; `PresentationLayout.hpp` :20; `Challenge.hpp` :15) and the file's helpers.
- `tests/test_challenge_screen.cpp` lines 265-307 (2,504 B) — the file's tail: where the two tagged groups append, and the last case's exact closing line.
- `include/Challenge.hpp` lines 85-160 (4,232 B) — `ChallengeDef` fields (`id/name/description`) and `static const std::vector<ChallengeDef>& table()` (:156); the table has 4 rows.
- `include/LayoutDump.hpp` lines 145-170 (1,739 B) — the `ach` rows come from `achievementListLayout`; the renderer's Achievements-section geometry must stay identical to it at EVERY size, so this file needs no edit.
- `tests/test_layout_dump.cpp` lines 228-292 (2,899 B) — the invariants that must NOT break (they assert the dump at 900×560 and 420×300, so the Achievements section cannot be re-scaled by a design-size fraction).
- `tools/visual_check/check_challenges.py` lines 1-60 (3,197 B) — the docstring's check list C1-C8 and the traps.
- `tools/visual_check/check_challenges.py` lines 150-160 (443 B) — `section_bounds()`, the band the script derives from the dump.
- `tools/visual_check/check_challenges.py` lines 200-326 (6,182 B) — `measure_open`, C2/C3/C4/C5/C6/C7/C8; C3's band is `last ach row + pitch → footer`, which the new section leaves empty → this file MUST be rewritten.
- `tools/visual_check/harness.py` lines 1-130 (4,920 B) — `KEY` (:20-25) has NO Tab: only Escape/Return/Up/Down/Left/Right/space/h/s/d/r/p/y/g/1/2/3. This is why the switch key is Left/Right.
- `tools/visual_check/README.md` lines 31 and 70 (1,923 B) — the run list and the `check_challenges.py` table row to update with the new check count and measured numbers.
- Do NOT open: `src/GameRenderer.cpp` whole (27,599 tok), `src/InputHandler.cpp` whole (17,697 tok), `include/Game.hpp` (16,703 tok), `include/nlohmann/json.hpp` (~230,000 tok, HTTP 400), `.summaries/0.4/CONTEXT.md`, `.summaries/0.5/context_concise.md` (12,875 tok — TASK.md carries what you need), anything under `build/`.

## Do exactly
1. **Write the failing tests FIRST and confirm they are red.** Append six cases to `tests/test_challenge_screen.cpp` (the prior patch already drafts them — reuse, do not re-invent):
   - `Achievements:room: the challenges band owns the whole list band at 1280x720` — tags `[C2b][Achievements][room][layout]`
   - `Achievements:room: the challenges pitch clears the 26-unit floor at 1024x640` — same tags
   - `Achievements:room: the challenges band is at least half the list height and overlaps no band` — same tags
   - `Achievements:switcher: Left/Right cycles Achievements -> Challenges -> Achievements` — tag `[C2b][Achievements][switcher]`
   - `Achievements:switcher: the section is sticky inside the screen and resets on entry` — same tag
   - `Achievements:switcher: both sections live on ONE screen and AppMode gains no value` — same tag
   They reference `PresentationLayout::achievementsLayout`, `PresentationLayout::AchievementsSection`, `InputHandler::achievementsSection()`, `setAchievementsSectionForTest()`, `openAchievementsForTest()` — none of which exist, so the TU will not compile. Confirm red and paste the output into `RESULT_C2b.md`:
   `cmake --build build -j2 2>&1 | grep -m3 achievementsLayout` and `ctest --test-dir build -R "Achievements:room:" 2>&1 | tail -4` (must match nothing) and `ctest --test-dir build -R "Achievements:switcher:" 2>&1 | tail -4` (must match nothing).
2. **`include/PresentationLayout.hpp`** — add, after `achievementListLayout` (ends :248): `enum class AchievementsSection { Achievements = 0, Challenges = 1 };`, `kAchievementsMinLineHeight = 26.f`, `kAchievementsMaxLineHeight = 60.f`, `nextAchievementsSection()`, `prevAchievementsSection()`, `achievementsSectionLabel()` (ASCII: `"Achievements"` / `"Challenges"`), `struct AchievementsLayout { titleY, startRowY, footerY, rowHeight, bandTop, bandBottom, listHeight, leftX, nameX, visibleRows, fits }`, and
   `inline AchievementsLayout achievementsLayout(float worldW, float worldH, int rowCount, AchievementsSection section)`.
   **Hard rule from `tests/test_layout_dump.cpp:228-292`:** for `section == Achievements` the geometry MUST be `achievementListLayout(worldW, worldH, rowCount)` verbatim at EVERY size (titleY 40, startRowY 96, footerY worldH-28, pitch derived, `visibleRows`) — call it, do not re-derive it from a 1600×900 design fraction, or the `ach` dump, `test_layout_dump.cpp` and `check_u3_u11.py` go false at 900×560 / 420×300.
   For `section == Challenges`: the SAME band (`bandTop = startRowY`, `bandBottom = footerY - kListFooterGap`, `listHeight = bandBottom - bandTop`) — the whole list band, not the leftover sliver — with `rowHeight = clamp(listHeight / rowCount, 26, 60)` and `visibleRows = listHeight / rowHeight`. `leftX = 576.f * worldW / 1600.f`, `nameX = 616.f * worldW / 1600.f` (replaces the `cx - 224.f` / `cx - 184.f` window-pixel literals). The token `achievementsLayout` must appear in CODE (the function definition), never only in a comment (milestone 6).
3. **`include/InputHandler.hpp`** — include `"PresentationLayout.hpp"`; add the private member `AchievementsSection achievementsSection_ = AchievementsSection::Achievements;`, public `achievementsSection()`, `achievementsSectionForTest()`, `setAchievementsSectionForTest()`, and the declaration `void openAchievementsForTest();`. The state lives HERE (not on `Game` — `include/Game.hpp` is off-limits; not on `HUDState` — a per-frame sticky field needs an A5 reset case).
4. **`src/InputHandler.cpp`** — (a) define `openAchievementsForTest()` exactly like `openPracticeToolForTest()` (:34-38): `activateMainMenuOption(game, MenuOption::Achievements);` — the prior patch declared it and never defined it, which is why that attempt could not link; (b) in `case MenuOption::Achievements:` (:211-216) reset `achievementsSection_ = AchievementsSection::Achievements;` so a visit never inherits the last one; (c) in `processAchievementEvents` (:1364-1373) keep Escape, and add `Left`/`Right` → `prevAchievementsSection`/`nextAchievementsSection` (accept `Tab` too for keyboard users). No other key moves it.
5. **`src/GameRenderer.cpp`** — in `drawAchievementList` (:222-396) read `const AchievementsSection section = game.inputHandler.achievementsSection();` (GameRenderer is a `friend of Game`; `game.inputHandler` is Game-private) and draw from `achievementsLayout(world.x, world.y, rowCount, section)` — the SAME function the tests read (milestone 3). Achievements section: the existing 12-row loop, positions from `L.leftX`/`L.nameX`, values unchanged. Challenges section: the header + rows + streak + note line drawn into the WHOLE band at `L.rowHeight` (≥ 26), clipped to `L.visibleRows`; delete `constexpr float kMinChallengeLine = 13.f;` (:313) and the `sectionTop/sectionBottom/sectionH` sliver math (:296-323). Title text = the section label; footer keeps the centred `"Esc: back"` hint, adds an ASCII switch hint naming Left/Right, and keeps the exact literal `"Challenges never run inside the Daily"` in BOTH sections (a B6b postcheck greps it).
6. **`tools/visual_check/check_challenges.py`** — C3's band (`last ach row + pitch → footer`) is empty once the challenges own the whole band, so rewrite it: resolve rows BY NAME from `--print-layout`, press `V.key(w, "Right")` to reach the Challenges section, measure ink over the WHOLE list band (`ach` row0 y → `ach/-1/footer`), assert the section title band changes (AE > 0 on the switch, AE 0 after two presses = the non-vacuity control), and keep C4/C5/C6/C7/C8 — C7 must keep measuring **1280x800 and 900x560** (POSTCHECK 4 greps `1280|1024` there; do not remove it). Update `tools/visual_check/README.md` line 31 and the line-70 table row with the new check count and the numbers you measured.
7. **Re-run the full suite** and record the count: `cmake --build build -j2 && ctest --test-dir build --output-on-failure`, then `ctest --test-dir build -N | grep -c "Test *#"` (baseline 680; floor 608). Then the two feature gates: `ctest --test-dir build -R "Achievements:room:" 2>&1 | tail -4` and `-R "Achievements:switcher:" 2>&1 | tail -4`, both must read `100% tests passed`. Prove non-vacuity: comment out the Left/Right branch, rebuild, watch the switcher cases go red, restore.
8. **Write `.summaries/0.6/RESULT_C2b.md`** (new file; never touch the repo-root `RESULT.md`) with: the red-first output from step 1, the two gate outputs, the suite count, the non-vacuity proof, and these two decision lines VERBATIM so the postcheck can find them —
   `SWITCHER-KEY: Left/Right (Tab also accepted) — harness.py:20-25 KEY table has no Tab, so Left/Right is the only key the on-screen harness can press`
   `MIN-LINE-HEIGHT: 26 world units (kAchievementsMinLineHeight), replacing the 13 window-pixel kMinChallengeLine`
   and record the manifest amendment: SCOPE widened with `include/InputHandler.hpp` + `tools/visual_check/README.md`, 4 files dropped, TIMEOUT raised 4800→5400, and that this round completed the halted attempt at `.cache/hetero_phase/halted/C2b-20261126-130441` (it declared `openAchievementsForTest()` and never defined it).
9. **Optional, last, only after the suite is green:** `timeout 900 env DISPLAY=:97 python3 tools/visual_check/check_challenges.py` (ONE script at a time). If no X display is available, write `ON-SCREEN: NOT RUN (no X display)` in `RESULT_C2b.md` and stop — no gate depends on it. Do not let this stall the round; the prior leg died at 3,116 s.

## Acceptance
- Both tagged groups went **red first** (named in step 1, output pasted) and are green: `ctest --test-dir build -R "Achievements:room:"` and `-R "Achievements:switcher:"` each print `100% tests passed`.
- `grep -q achievementsLayout include/PresentationLayout.hpp` succeeds (the symbol is a real function, not a comment).
- The challenges band has a measured pitch ≥ 26 world units with NO overlap against the achievements band, the challenges band or the footer, asserted at **1280x720 AND 1024x640** (never 1600x900), and the challenges band is ≥ half the list height.
- The switcher cycles inside ONE screen, is sticky inside it, resets on menu entry, and `AppMode` gains no value (`AppMode::Simulation == AppMode::ReplayFork + 1`).
- `grep -qE "1280|1024" tools/visual_check/check_challenges.py` stays green; the check resolves rows BY NAME at a non-1600x900 size.
- Suite ≥ 680 (floor 608), clean configure into a fresh dir exits 0, developer profile md5 unchanged, `RESULT_C2b.md` contains `SWITCHER-KEY` and `MIN-LINE-HEIGHT`.

## Guardrails
- Gates RUN their cases: `ctest -R "<tag>" 2>&1 | tail -4 | grep -q "100% tests passed"`. Counting tests is NOT the gate (trap 32); the 608 floor is the harness's, never a number you write.
- APPEND, never INSERT: no new `AppMode`, `MenuOption` or `Tab` value. The switcher is STATE inside `AppMode::Achievements`.
- WORLD UNITS only: every position from `worldSizeOf()` / fractions of `worldW`/`worldH`; no window pixels, no `cx - 224.f` literals.
- ASCII only into `sf::Text`. Headless `Game(true)` + `test_support::IsolatedHome`; no new RNG; no per-test `$HOME` guard; never touch `~/.local/share/blackjack/saves/`.
- Do not paper over presentation with a headless test: the pure helper is asserted AND the drawn result measured by the harness — both halves.
- Do not rebuild, rewrite or tidy what the two ALREADY-GREEN checks satisfy (the `1280|1024` grep in `check_challenges.py`, the 608 suite floor). Make the 3 RED checks green and nothing else.
- Do not run any harness/orchestrator command; do not commit; leave the tree with only the declared files changed.

## Do NOT touch
- `include/Achievement.hpp`
- `src/Achievement.cpp`
- `include/AchievementFeeder.hpp`
- `src/AchievementFeeder.cpp`
- `src/StatsDashboard.cpp`
- `include/Game.hpp`
- `src/PlayerProfile.cpp`
- `include/Serialization.hpp`
- `include/nlohmann/json.hpp`
- `.summaries/0.4/CONTEXT.md`
- `.summaries/0.5/NEXT_STEPS.md`
- `.summaries/0.5/LEDGER.md`
- also off-limits this round: `include/LayoutDump.hpp`, `tests/test_layout_dump.cpp`, `tools/visual_check/harness.py`, `src/Challenge.cpp`, `include/Challenge.hpp`, `include/ChallengeManager.hpp`, `src/ChallengeManager.cpp`, `CMakeLists.txt`, repo-root `RESULT.md`, `achievementListLayout` itself (its 12-row `ach` pitch is what the dump, `test_layout_dump.cpp` and `check_u3_u11.py` read).

## Carry over
- The halted attempt is at `/home/william-ament/.cache/hetero_phase/halted/C2b-20261126-130441/work.patch`; it needs `git apply --3way` (PresentationLayout.hpp conflicts) and is INCOMPLETE — `openAchievementsForTest()` is declared, never defined (link error).
- The Achievements section must stay byte-for-byte equal to `achievementListLayout` at every size, or `tests/test_layout_dump.cpp:228-292` and `check_u3_u11.py` start lying at 900×560 / 420×300.
- `check_challenges.py` C3's old band (`last ach row + pitch → footer`) is empty by design after this change — the script, not the renderer, is what was wrong.
- Switch key = Left/Right (Tab accepted); floor = 26 world units; both recorded in `.summaries/0.6/RESULT_C2b.md` for the operator.
- TIMEOUT raised to 5400; the prior leg livelocked at 3,116 s with 7.16 GB swap in use — build with `-j2`, and run the visual script last, wrapped in `timeout 900`.
- Next round: `tools/visual_check/README.md` line 70's recorded ink/gold numbers are stale until the on-screen run happens; C2c owns rules centring and must not be pulled in.
