# TASK: B6b — restore the preserved challenge wiring, then ship the Daily phrase, the challenge section, and the on-screen check

## Files in scope
- `include/ToastQueue.hpp`
- `src/ToastQueue.cpp`
- `include/AchievementFeeder.hpp`
- `src/AchievementFeeder.cpp`
- `include/Game.hpp`
- `src/Game.cpp`
- `src/RoundEngine.cpp`
- `src/SessionLifecycle.cpp`
- `src/GameRenderer.cpp`
- `tests/test_toast_queue.cpp`
- `tests/test_challenge_screen.cpp`
- `CMakeLists.txt`
- `tools/visual_check/check_challenges.py`
- `tools/visual_check/README.md`
- `.summaries/0.4/IDEAS.md`
- `.summaries/0.5/NEXT_STEPS.md`

Everything else is off-limits. `.summaries/0.5/RESULT.md` is the handoff artifact and is always writable.

## Read first
`$P` = `/home/william-ament/.cache/hetero_phase/halted/B6b-20261121-172720` — the preserved prior attempt. **Read NOTHING outside this list.** Never open `src/Game.cpp`, `src/GameRenderer.cpp`, `src/InputHandler.cpp`, `.summaries/0.4/IDEAS.md`, `.summaries/0.5/NEXT_STEPS.md`, `include/nlohmann/json.hpp` **whole** — that is what blew the last round's read budget (783,996 chars = 155% of your window; biggest: `src/Game.cpp` 107,441, `src/GameRenderer.cpp` 103,930, `src/InputHandler.cpp` 70,769). Budget: ~24k tokens.

The prior attempt's `work.patch` is **verified to apply cleanly at HEAD `34b9c1a`** (`git apply --check` exit 0). Apply it blind — do not read it.

- `$P/untracked/tests/test_toast_queue.cpp` whole (~7k) — the module's contract and the test ids you must name
- `$P/untracked/tests/test_challenge_screen.cpp` whole (~14.5k) — the wiring contract; in scope, editable
- `$P/untracked/include/ToastQueue.hpp` whole (~3.6k) — the queue API the feeder and renderer call
- `include/ChallengeManager.hpp` lines 1-99 — the readouts the screen draws (`active/met/currentStreak/bestStreak`)
- `include/Challenge.hpp` lines 30-100 — `Kind/Scope/Constraint/FieldMask/ChallengeDef`, the fields a row prints
- `include/Challenge.hpp` lines 150-199 — `table()/find()/predicateUnit()`
- `src/GameRenderer.cpp` lines 40-57 — `worldSizeOf`: the world-unit rule
- `src/GameRenderer.cpp` lines 177-256 — `drawAchievementList` (the screen you extend) + the toast banner
- `include/PresentationLayout.hpp` lines 195-245 — `ListLayout`, `kListFooterGap`, `achievementListLayout`
- `include/GameRenderer.hpp` lines 240-260 — `worldSizeOf` / `achievementListLayoutForTest` declarations
- `src/RoundEngine.cpp` lines 1-40 — the ONE place the toast lifetime is ticked
- `src/SessionLifecycle.cpp` lines 210-240 — `beginExclusiveSession()`, the B25 clear site
- `src/AchievementFeeder.cpp` whole (~2.7k) — the one feed, two evaluators
- `include/AchievementFeeder.hpp` whole (~2.2k)
- `include/Constants.hpp` lines 25-35 — `GameTiming::ACHIEVEMENT_TOAST_SECONDS = 4.0f`, the ONE lifetime
- `tests/test_achievements.cpp` lines 460-480 and 540-575 — the compatibility contract that pins the queue's per-batch clear
- `tests/test_state_resets.cpp` lines 503-538 — the toast/timer pair must never persist
- `CMakeLists.txt` lines 265-290 — the explicit test-TU list (not a glob)
- `tools/visual_check/harness.py` lines 31-46 and 119-180 — `seed_profile()`, `layout()`, `row_y()`, `world_to_screen()`
- `tools/visual_check/check_leak_report.py` lines 1-60, 93-145, 147-215, 340-359 — the script template: `check()`, `crop()`, `gold`-style probes, `band_geom()`, `launch()/stop()`, `click_xy()`, the profile guard
- `tools/visual_check/README.md` lines 100-125 — the traps: one script at a time, row SLOT not hover BAND, world-unit crops, baseline-ink guard, `--print-layout` by name
- `.summaries/0.5/ideas/07-achievements-and-challenges.md` lines 113-152 — the implementation sketch + headless test surface
- `.summaries/0.5/ideas/_rules.md` lines 1-60 — the rules every change inherits
- `.summaries/0.4/IDEAS.md` lines 968-1000 — the #7 heading you mark **Built**
- `.summaries/0.4/IDEAS.md` lines 1155-1175 — the #8 Built marker: copy its three-part shape
- `.summaries/0.5/NEXT_STEPS.md` lines 793-872 — the B6 section to strike

## Do exactly
1. **Write the failing test FIRST and confirm it is red.** Copy in ONLY the two test TUs and register them — nothing else:
   `cp -a $P/untracked/tests/test_toast_queue.cpp tests/ && cp -a $P/untracked/tests/test_challenge_screen.cpp tests/`, then add both to the test list at `CMakeLists.txt:283` (after `tests/test_challenge_streak.cpp`).
   `cmake --build build -j4 > /tmp/b6b_red.log 2>&1; echo exit=$?` → **exit 2**, `fatal error: ToastQueue.hpp: No such file or directory`. Name the red cases: **`[ToastQueue] an achievement and a challenge completing on the same hand yield two toasts, in push order, each with its own finite lifetime, and neither is lost`** `[ToastQueue][SameHand]` (the case the source calls NORMAL, not an edge case), plus `[ToastQueue][Lifetime]`, `[ToastQueue][Bound]`, and the four `[ChallengeScreen]` cases (`Arm`, `Disarm`, `Daily`, `Streak`, `Rule5`). Quote the compiler lines in RESULT.md — that compile failure IS the red.
2. **Restore the prior attempt — do not rewrite it.** `cd /home/william-ament/Documents/Quantum2 && git apply $P/work.patch` (verified to apply), then `cp -a $P/untracked/include/ToastQueue.hpp include/ && cp -a $P/untracked/src/ToastQueue.cpp src/`. This delivers milestones 2, 3 and 4 in the shape the source demands: `AchievementFeeder::recordHandAchievements` builds ONE `HandEvent` and feeds `achievementManager_.recordHand(e)` **and** `challengeManager_.recordHand(e, handsWonThisRound)`, the win count being tallied in the same seat-0 loop that sets `wonAny` (no new round-path plumbing); `ToastQueue` is queue + timer + order + per-entry lifetime in one change; `Game::syncToastToHud()` is the ONE mirror to the legacy `HUDState` pair, so `tests/test_achievements.cpp` stays green **untouched**; `SessionLifecycle::beginExclusiveSession()` disarms on every exclusive entry (B25). The prior round's repair is already inside this patch (the `handsWonThisRound` declaration, the `syncToastToHud()` declaration, `src/ToastQueue.cpp` in **both** source lists, `surfaceShoeVerdict` defined, `home.path()`, the `armChallengeForTest` routing) — verify each is present, fix only what is missing.
3. `cmake --build build -j4 && ctest --test-dir build --output-on-failure` → green. Baseline is **600** at HEAD; the two TUs take it to **608**. Record the count.
4. **Milestone 5 — the exact phrase, in `src/GameRenderer.cpp`.** In `drawAchievementList`, after the achievement loop, draw one gold (`sf::Color(255,215,0)`) ASCII line at **world** x `40.f`, y `L.footerY`, whose literal contains the exact substring **`Challenges never run inside the Daily`** — one contiguous string literal, not concatenation, so the postcheck grep finds it. Leave the centred `"Esc: back"` line where it is.
5. **Milestone 6 — the active constraint and the streak on screen, in the same function.** Between the last achievement row and the footer, draw a `CHALLENGES` header plus one row per `Challenge::table()` entry: armed marker (`>` on the armed id, `[X]` when `challengeManager_.met(id)`), `def.name`, `def.description`, and `streak N / best M` read from `challengeManager_.currentStreak(id)` / `bestStreak(id)` — the manager's own readouts, never a second counter. Derive every y from `L` (`L.startRowY + L.visibleRows * L.rowHeight`, `L.footerY`, `PresentationLayout::kListFooterGap`) and clip to what fits; **do not change the `rowCount` argument to `achievementListLayout`** — the dump's `ach` rows, `tests/test_layout_dump.cpp` and `check_u3_u11.py` all read the 12-row pitch. Print the tag rule as the section's note line (a constrained shoe is tagged in its career history). No new `AppMode`, no new `MenuOption`, no new menu row, no new declaration in `include/GameRenderer.hpp`.
6. **Milestone 7 — the on-screen check, written and run RED before the phrase exists.** Author `tools/visual_check/check_challenges.py` on the `check_leak_report.py` template: no row pixel, every y from `V.layout("1600x900")` / `V.row_y()`, every crop in world units through `V.world_to_screen()`, temp `$HOME` via `V.seed_profile()`, prints `PASS`/`FAIL` and a count. Checks: **C1** the dump resolves the main-menu `Achievements` row by name; **C2** clicking it opens the screen (ink in the `ach/-1/title` band, baseline-ink guard first); **C3** the Challenges section has ink (band from the last `ach` row to `ach/-1/footer`); **C4** the phrase — **gold-pixel count ≥ 1** in the left half (world x 40-760) of the `ach/-1/footer` band, gold = r>0.9, g>0.8, b<0.35, never band luma; **C5** drift control — the same left-footer band on the main menu reads 0 gold; **C6** a no-input re-capture of the section band diffs AE 0; **C7** C3+C4 survive **1280×800 and 900×560**; **C8** the developer's real profile byte-identical. Run it on `:97`, **one script at a time**: with the phrase line commented out, C4 must read **0 gold** (that is the non-vacuity proof and the red proof for this half) — record it, restore, re-run green. Add the script's row to the README's "What each script proves" table.
7. **Milestone 8 — the docs, in this round.** Mark `.summaries/0.4/IDEAS.md` **#7 Built in place** (heading at line 968, marker shape at line 1162) with the three-part note: what shipped, what was deliberately **not** built (payouts; challenges inside the Daily; any picker; the Progress-tab tag), what it makes cheap next. Strike B6b in `.summaries/0.5/NEXT_STEPS.md` (lines 793-872) with the same three things.
8. **Re-run the full suite**: `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure`, then `-j4`, then `ctest --test-dir build -N | tail -1`, then a clean configure into a fresh dir (`cmake -B /tmp/bj_clean_b6b -S . > /tmp/b6b_cfg.log 2>&1 && cmake --build /tmp/bj_clean_b6b -j8 > /tmp/b6b_build.log 2>&1; echo $?`). Redirect every run; read only the verdict lines — never open a full build/test log.

## Acceptance
- Both test TUs went **red first** (the `ToastQueue.hpp: No such file` compiler lines) and are green, **including the same-hand two-toast case** `[ToastQueue][SameHand]`.
- `grep -q tests/test_toast_queue CMakeLists.txt` succeeds — the toast-queue test is registered (and `src/ToastQueue.cpp` is in **both** production source lists).
- `grep -q "Challenges never run inside the Daily" src/GameRenderer.cpp` succeeds — the exact phrase, in the UI.
- `test -f tools/visual_check/check_challenges.py` — the on-screen check ships, runs on `:97`, resolves rows **by name** from `--print-layout`, measures at a size other than 1600x900, and is proven non-vacuous (deleting the phrase line turns C4 red).
- `AchievementFeeder` feeds **both** evaluators from the one `HandEvent` stream, with no new plumbing into the round path.
- `Achievement::Id` entries in `include/Achievement.hpp` = **12**, and `git diff --quiet -- include/Achievement.hpp include/Challenge.hpp src/Challenge.cpp` is clean — the achievement definitions and the challenge module are byte-identical, and the achievement tests are green untouched.
- No `ChallengePicker` / `chooseChallenge` / `selectChallenge` anywhere in `src` or `include` (A9 #9: ONE active challenge, no picker screen).
- The Daily is excluded in the UI and `armChallenge()` refuses while a Daily runs; the streak readout comes from `currentStreak`/`bestStreak` only.
- Suite green at **≥ 508** (baseline 600, expected 608), clean at `-j4` **and** `-j8`; clean configure into a fresh directory exits 0; the developer's real profile md5 unmoved.
- `.summaries/0.4/IDEAS.md` marks **#7 Built** in place; `NEXT_STEPS.md` strikes B6b; `RESULT.md` records the UI placement, the A9 #9 answer, the red proofs, the C4 non-vacuity proof, and the test count.
- Every declared in-scope file above is **actually changed** (`scope_complete` fails a declared literal file that is never touched) and nothing outside scope is touched.

## Guardrails
- **Restore, do not rebuild.** 4 of 7 post-round checks are already green (12 ids; byte-identical achievement/challenge module; no picker; suite 600 ≥ 508). Do not rewrite, tidy or "improve" anything that satisfies them — especially `include/Challenge.hpp`, `src/Challenge.cpp`, `include/ChallengeManager.hpp`, `src/ChallengeManager.cpp`, `tests/test_challenge*.cpp`.
- **Ids append, never renumber.** The twelve `Achievement::Id` values stay 12; a renumber silently rewrites every player's unlocks.
- **The constraint is a `GameRules` value.** `include/GameRules.hpp` is not widened; the overlay is applied to a copy and the player's own set is restored on disarm.
- **ONE active challenge.** No picker screen, no multi-arm set, and the identifiers `ChallengePicker`/`chooseChallenge`/`selectChallenge` must not appear in `src`/`include` — not even in a comment.
- **A challenge never runs inside the Daily** — a rule, not a v1 shortcut, and it is said in the UI in the exact locked words.
- **A toast's lifetime starts when it reaches the front**; a queued toast does not expire while queued. `GameTiming::ACHIEVEMENT_TOAST_SECONDS` is the ONE lifetime — do not add a second number to `include/Constants.hpp`.
- **Do not "fix" `surfaceNewlyUnlocked`'s per-batch `clear()`** — `tests/test_achievements.cpp:472` and `:559/:560` pin it untouched. The defect the queue kills is a second toast *inside one batch* overwriting the first; within one batch nothing is overwritten.
- **Headless-first**: `ToastQueue` has no SFML type, no `Game&`, no filesystem.
- **World units only** for the new drawing (`worldSizeOf`), never window pixels; ASCII-only for every string reaching `sf::Text` (U13).
- **Register every new test TU** in `CMakeLists.txt` — the suite is an explicit source list, not a glob.
- **Read budget ≤ 25k tokens.** Open only the files in "Read first", with the ranges given. Redirect all builds/tests/scripts to `/tmp` and read only verdict lines.
- **Never touch the developer's real profile**: temp `$HOME` for the visual run; check the run log for `Corrupt profile … relocated` before trusting a blank screenshot. Run visual scripts **one at a time** on `:97`; never press Escape at the main menu.
- **No harness commands** — no `hetero_phase.py`, no `hetero_orch.py`, no nested round. No commits; leave the tree dirty with only the in-scope files. `.summaries/0.4/CONTEXT.md`, `first_handoff.md`, `LEDGER.md` stay byte-identical.
- **One item only**: no A-series item, no other B item, no `BetPolicy` work, no payouts, no Progress-tab rewrite.

## Do NOT touch
- `include/Challenge.hpp`
- `src/Challenge.cpp`
- `include/ChallengeManager.hpp`
- `src/ChallengeManager.cpp`
- `tests/test_challenge.cpp`
- `tests/test_challenge_streak.cpp`
- `include/Achievement.hpp`
- `include/GameRules.hpp`
- `src/DailyChallenge.cpp`
- `include/DailyChallenge.hpp`
- `include/nlohmann/json.hpp`
- `.summaries/0.4/CONTEXT.md`
- `.summaries/0.4/first_handoff.md`
- `.summaries/0.4/LEDGER.md`
- `src/Achievement.cpp`
- `tests/test_achievements.cpp`
- `tests/test_state_resets.cpp`
- `tests/test_rendering.cpp`
- `tests/test_layout_dump.cpp`
- `include/LayoutDump.hpp`
- `include/GameRenderer.hpp`
- `include/HUDState.hpp`
- `include/Constants.hpp`
- `include/PresentationLayout.hpp`
- `include/PlayerProfile.hpp`
- `include/Serialization.hpp`
- `include/GameRecord.hpp`
- `src/InputHandler.cpp`
- `src/StatsDashboard.cpp`
- `include/StatsDashboard.hpp`
- `tools/visual_check/harness.py`

## Carry over
- **Manifest amendment (recorded):** SCOPE widened by `src/RoundEngine.cpp` and `src/SessionLifecycle.cpp` (the queue's tick site and the B25 clear site — the prior round proved the item cannot land without them); SCOPE narrowed by dropping `src/StatsDashboard.cpp` (its tag readout is not this round's). **No POSTCHECK and no DO_NOT_TOUCH entry removed or narrowed.** TIMEOUT raised 4200 → **5400** per agent leg (the halted round's two legs ran 5473 s).
- **Proposed POSTCHECK addition:** `bash -c 'grep -q "src/ToastQueue.cpp" CMakeLists.txt && grep -c "src/ToastQueue.cpp" CMakeLists.txt'` — an unregistered TU is not built; it must appear in **both** production source lists.
- **Do not change the `rowCount` passed to `achievementListLayout`** in `drawAchievementList`: the `ach` rows `--print-layout` emits, `tests/test_layout_dump.cpp` and `check_u3_u11.py` all read the 12-row pitch. The Challenges section lives in the band between the last achievement row and the footer, derived from the same `ListLayout`.
- **The Progress-tab / `ModeStats` tag readout (milestone 6's "wherever aggregates are shown") is NOT built here** — `src/StatsDashboard.cpp` is guarded. Record it in `NEXT_STEPS.md` as the next cheap step; the record tag (`underConstraint`/`constraintId`) already ships from B6a.
- The `[ChallengeScreen][Rule5]` byte-identity is asserted over the profile's **challenge keys** for the Daily half, because the Daily's one-attempt gate legitimately rewrites its own Daily keys (`src/SessionLifecycle.cpp:435-438`); the screen-visit half is asserted over the whole file. Record that decision in `RESULT.md`.
- The visual check's C4 probe is a **gold-pixel count**, not band luma — the achievement title is gold at world y 40, the phrase sits at the footer line (world y 872), and the main menu is the drift control. Prove it red by deleting the phrase line, then restore.
- `include/ToastQueue.hpp`'s `Kind` is `ToastKind` aliased as `ToastQueue::Kind` — it is **not** `Challenge::Kind`; do not conflate them.
- The suite floor is 508 and the baseline this round starts at **600**; never finish below the count you started.
