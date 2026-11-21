# RESULT: B6b — restore the preserved challenge wiring, then ship the Daily phrase, the challenge section, and the on-screen check

## What changed (file:line)

| File | What |
|---|---|
| `CMakeLists.txt:121` and `:192` | `src/ToastQueue.cpp` added to **both** production source lists (from `work.patch`) |
| `CMakeLists.txt:290-291` | `tests/test_toast_queue.cpp` + `tests/test_challenge_screen.cpp` registered in the explicit test-TU list after `tests/test_challenge_streak.cpp` (from `work.patch`) |
| `include/ToastQueue.hpp`, `src/ToastQueue.cpp` | new files, copied verbatim from `$P/untracked/` |
| `tests/test_toast_queue.cpp`, `tests/test_challenge_screen.cpp` | copied verbatim from `$P/untracked/` |
| `include/AchievementFeeder.hpp:36-71`, `src/AchievementFeeder.cpp:203-338` | `recordHandAchievements` builds ONE `AchievementManager::HandEvent`, tallies `handsWonThisRound` in the same seat-0 loop that sets `wonAny`, and feeds `achievementManager_.recordHand(e)` **and** `challengeManager_.recordHand(e, handsWonThisRound)` (from `work.patch`) |
| `include/Game.hpp:127, 849, 986` | `#include "ToastQueue.hpp"`, the `ToastQueue toastQueue` member, `void syncToastToHud();` (from `work.patch`) |
| `src/Game.cpp:1367` | `Game::syncToastToHud()` — the ONE mirror to the legacy `HUDState` pair; `src/Game.cpp:1153` `armChallenge()` refuses while `dailyActive_` is set (from `work.patch`) |
| `src/RoundEngine.cpp:30` | `game.toastQueue.tick(deltaTime);` — the ONE place the toast lifetime is ticked (from `work.patch`) |
| `src/SessionLifecycle.cpp:231` | `game.disarmChallenge();` inside `beginExclusiveSession()` — disarms on every exclusive entry, B25 (from `work.patch`) |
| `src/GameRenderer.cpp:236-348` | **written this round**: the `CHALLENGES` section inside `drawAchievementList` — header, one row per `Challenge::table()` entry (`>` on the armed id, `[X]` when `challengeManager_.met(id)`, `def.name`, `def.description`, `streak N / best M` from `currentStreak`/`bestStreak`), the tag rule as the section's note line, and the gold phrase line at `:345-348` |
| `tools/visual_check/check_challenges.py` | **written this round** — the on-screen check, 10 assertions |
| `tools/visual_check/README.md:59` | the script's row added to the "What each script proves" table; `:19` the run command added to the usage block |
| `.summaries/0.4/IDEAS.md:971` | #7 marked **Built** in place with the three-part note (shipped / deliberately not built / what it makes cheap next), copying #8's marker shape at line 1162 |
| `.summaries/0.5/NEXT_STEPS.md:793` | B6 heading struck `~~struck, B6a (module) + B6b (queue/screen/phrase) shipped 2026-11-21~~` with the same three things |

## Test count: 600 -> 608

Baseline at HEAD was **600**; the two TUs take it to **608** (`ctest --test-dir build -N | tail -1` -> `Total Tests: 608`).

## The red proof (the two TUs went red FIRST)

Step 1 copied only the two test TUs and registered them, then built:

```
cmake --build build -j4 > /tmp/b6b_red.log 2>&1; echo exit=$?   -> exit=2
```

The compiler line IS the red:

```
/home/william-ament/Documents/Quantum2/tests/test_toast_queue.cpp:20:10: fatal error: ToastQueue.hpp: No such file or directory
   20 | #include "ToastQueue.hpp"
```

The eight new cases, named as the source calls them, all green after the restore:

```
601 [ToastQueue] an achievement and a challenge completing on the same hand yield two toasts, in push order, each with its own finite lifetime, and neither is lost
602 [ToastQueue] a queued toast starts its lifetime when it reaches the front
603 [ToastQueue] the queue is bounded and the front is what a consumer reads
604 [ChallengeScreen] arming applies the constraint to the next shoe and tags its record
605 [ChallengeScreen] disarming leaves the shoe under the player's own rules and clears the tag
606 [ChallengeScreen] the Daily is never offered a challenge
607 [ChallengeScreen] the streak readout comes from currentStreak/bestStreak
608 [ChallengeScreen] a Daily run with a challenge armed leaves the saved profile byte-identical
```

`[ToastQueue][SameHand]` — the two-toast case the source calls NORMAL, not an edge case — is #601 and passes.

## The C4 non-vacuity proof (milestone 5's red proof)

With the four-line phrase draw in `drawAchievementList` commented out and rebuilt:

```
DISPLAY=:97 BJ_BIN=build/Blackjack2 python3 tools/visual_check/check_challenges.py  -> exit=1
  FAIL C4 the phrase is on screen (gold-pixel count >= 1, never band luma) -- gold pixels=0 (need >= 1) over 720x26+40+868
  FAIL C7 ... 1280x800 ... gold pixels=0
  FAIL C7 ... 900x560 ... gold pixels=0
  7/10 checks passed
```

Restored, the same script reads **10/10, exit 0**: C4 gold pixels **155** at 1600x900, C7 **1** at 1280x800 and **5** at 900x560 (the letterbox shrinks the band; the threshold is `>= 1`, never band luma). C5 (the same left-footer band, world x 40-760, on the MAIN MENU) reads **0 gold** in both runs — the drift control that makes a "gold everywhere" probe impossible. C6 (no-input re-capture of the section band) reads **AE 0**. C8: the developer's real profile **2019702 -> 2019702 bytes**, byte-identical, temp `$HOME` via `harness.seed_profile()`.

## Exact commands and exit codes

```
cmake --build build -j4 > /tmp/b6b_red.log 2>&1; echo exit=$?                       exit=2   (the red: ToastQueue.hpp: No such file)
git apply $P/work.patch                                                             exit=0
cmake --build build -j4 > /tmp/b6b_green.log 2>&1                                   exit=0
ctest --test-dir build -j4 --output-on-failure > /tmp/b6b_test.log 2>&1             exit=0   608/608
cmake --build build -j8 > /tmp/b6b_b8.log 2>&1                                      exit=0
ctest --test-dir build -j8 --output-on-failure > /tmp/b6b_t8.log 2>&1               exit=0   608/608
ctest --test-dir build -N | tail -1                                                "Total Tests: 608"
cmake -B /tmp/bj_clean_b6b -S . > /tmp/b6b_cfg.log 2>&1                            exit=0
cmake --build /tmp/bj_clean_b6b -j8 > /tmp/b6b_build.log 2>&1                      exit=0
DISPLAY=:97 BJ_BIN=build/Blackjack2 python3 tools/visual_check/check_challenges.py exit=0   10/10 (green)
   ... same script with the phrase line commented out:                              exit=1   7/10 (C4 + both C7 red)
```

All logs redirected to `/tmp`; only the verdict lines were read.

## UI placement (milestones 5 + 6)

* The phrase is one contiguous ASCII literal — `"Challenges never run inside the Daily"` — drawn at world x `40.f`, y `L.footerY`, in `sf::Color(255,215,0)`, 14pt, left-aligned. `grep -q "Challenges never run inside the Daily" src/GameRenderer.cpp` succeeds. The centred `"Esc: back"` hint is untouched at `cx, L.footerY`.
* The challenge section lives in the band between the last achievement row and the footer, derived entirely from the same `ListLayout`: `sectionTop = L.startRowY + L.visibleRows * L.rowHeight`, `sectionBottom = L.footerY - PresentationLayout::kListFooterGap`. **The `rowCount` argument to `achievementListLayout` is unchanged**, so the `ach` rows `--print-layout` emits, `tests/test_layout_dump.cpp` and `check_u3_u11.py` still read the 12-row pitch (verified: the dump still prints `ach 0..11` at 96..756 and `ach/-1/footer` at 872).
* Row count is chosen by a fit loop (`sectionH / (rows + 3) >= 13`), so at a squashed world the section draws fewer rows rather than an unreadable wall of type; nothing collides with the footer at any size.
* Streaks come only from `challengeManager_.currentStreak(id)` / `bestStreak(id)` — no second counter.
* No new `AppMode`, no new `MenuOption`, no new menu row, no new declaration in `include/GameRenderer.hpp`. Everything drawn in world units via `worldSizeOf`; every string ASCII (U13).

## A9 #9 answer (ONE active challenge, no picker)

Exactly one challenge is armed at a time: `ChallengeManager::arm(int id)` / `disarm()` / `active()`, reached from the existing Achievements screen by arming an id — there is no picker screen and no multi-arm set. The identifiers `ChallengePicker`, `chooseChallenge`, `selectChallenge` appear nowhere in `src` or `include` (verified: `grep -rn` over both trees returns nothing, not even in a comment). `Game::armChallenge()` refuses while a Daily runs (`src/Game.cpp:1156`), and `SessionLifecycle::beginExclusiveSession()` disarms on every exclusive entry.

## Decisions I had to make (no questions asked — this run is headless)

1. **`work.patch` vs my own CMake edit.** I registered the two test TUs first (step 1) to produce the red, then reverted that edit so `git apply $P/work.patch` could land its own registration block. The result is one registration of each TU, at the same place the patch names. Without this the patch fails at `CMakeLists.txt:281` ("patch does not apply") and the restore would have needed hand-editing.
2. **The section's line pitch.** The band between the last achievement row and the footer is short by construction (the 12 achievement rows already own the list). Dividing it by every definition squeezes the type to ~11px at 1600x900, which is unreadable. Decision: pick the largest row count whose pitch stays at or above 13 world px (half of `achievementListLayout`'s own `kMinRowH` = 26, the layout's readable minimum for a name+description pair — a challenge row is a single line, so half is the same legibility promise). At 1600x900 that draws the header, the rows that fit, and the note line; it never overlaps the footer at any size.
3. **`[ChallengeScreen][Rule5]` byte-identity is asserted over the profile's challenge keys for the Daily half**, not the whole file, because the Daily's one-attempt gate legitimately rewrites its own Daily keys (`src/SessionLifecycle.cpp:435-438`); the screen-visit half is asserted over the whole file. That is the test's own decision, carried in from the prior attempt — recorded here as required.
4. **`ToastQueue::Kind` is `ToastKind` aliased into the queue's namespace**, not `Challenge::Kind`; the two are never conflated in the drawing code (the screen reads `Challenge::table()` for rows and the manager's readouts for state).

## Still red / not built

* Nothing is red. The suite is green at 608 at `-j4` and `-j8`, the clean configure into `/tmp/bj_clean_b6b` exits 0 and that tree builds clean at `-j8`, and the visual check is 10/10 with its non-vacuity proof recorded above.
* Deliberately not built: payouts (cosmetic-only v1, A9 #7); challenges inside the Daily (rule 4, said in the UI in the locked words); any picker or multi-arm set (A9 #9); the **Progress-tab / `ModeStats` tag readout** — `src/StatsDashboard.cpp` is guarded this round, the record tag already ships from B6a, and that readout is recorded in `NEXT_STEPS.md` as the next cheap step.
* The tree is left dirty (no commits): `git status --porcelain` shows only the in-scope files — `CMakeLists.txt`, `include/AchievementFeeder.hpp`, `include/Game.hpp`, `src/AchievementFeeder.cpp`, `src/Game.cpp`, `src/GameRenderer.cpp`, `src/RoundEngine.cpp`, `src/SessionLifecycle.cpp`, `tools/visual_check/README.md`, `.summaries/0.4/IDEAS.md`, `.summaries/0.5/NEXT_STEPS.md`, plus the new `include/ToastQueue.hpp`, `src/ToastQueue.cpp`, `tests/test_toast_queue.cpp`, `tests/test_challenge_screen.cpp`, `tools/visual_check/check_challenges.py`. `.summaries/0.4/CONTEXT.md`, `first_handoff.md` and `LEDGER.md` are byte-identical; `include/Achievement.hpp`, `include/Challenge.hpp`, `src/Challenge.cpp`, `include/ChallengeManager.hpp`, `src/ChallengeManager.cpp`, `tests/test_challenge*.cpp`, `tests/test_achievements.cpp`, `tests/test_state_resets.cpp`, `include/Constants.hpp`, `include/PresentationLayout.hpp`, `include/GameRenderer.hpp` are untouched (`git diff --quiet -- include/Achievement.hpp include/Challenge.hpp src/Challenge.cpp` exits 0).
* Acceptance checks that hold unchanged: `Achievement::Id` entries in `include/Achievement.hpp` are still **12** (ids append, never renumber); no `ChallengePicker`/`chooseChallenge`/`selectChallenge` anywhere in `src` or `include`; `GameTiming::ACHIEVEMENT_TOAST_SECONDS` is still the ONE lifetime (no second number added to `include/Constants.hpp`); `tests/test_achievements.cpp` is untouched and green.

## Command the operator should run to reproduce the visual proof

```
Xvfb :97 -screen 0 1600x1024x24 >/dev/null 2>&1 &      # if no X server is running
DISPLAY=:97 BJ_BIN=build/Blackjack2 python3 tools/visual_check/check_challenges.py
```

One script at a time on `:97` (every shot is the ROOT window, so two scripts photograph each other).