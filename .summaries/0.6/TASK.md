# TASK: C3b — Replay deal-animation age comes from the stepped position (new `ReplayAnim::animAge`), so stepping and mid-shoe/mid-hand jumps never freeze or skip a tween

## Files in scope
- include/Replay.hpp
- src/Replay.cpp
- src/ReplayView.cpp
- tests/test_deal_timing.cpp
- CMakeLists.txt
- `.summaries/0.6/RESULT.md` (the handoff artifact — write your report there; it is exempt from `scope_respected`)

Everything else is off-limits. `include/ReplayLayout.hpp` and `tests/test_replay_layout.cpp` were in the manifest's SCOPE and are **dropped**: this round writes neither, and `scope_complete` fails a declared literal file that is never changed.

## Read first
Read ONLY these ranges, in this order. The tree at `c65338e` contains **no prior C3b code** — the preserved cache `/home/william-ament/.cache/hetero_phase/halted/C3b-20261123-003309/MANIFEST.txt` records `tracked (in work.patch):` **empty** and one untracked file (`.summaries/0.6/NIGHT_REPORT_C3a.md`), and its verdict is `PREFLIGHT` (the driver halted on a dirty tree / healthcheck, twice, before dispatch). **Do not run its RESTORE commands** — there is nothing to restore, and `cp`-ing that report back re-dirties the tree that halted the last two passes. You are writing this from scratch.

- include/Replay.hpp **whole** (339 lines, ~3,576 tok) — the class API; `replayClock()` / `dealerRevealAt()` / `playerRevealAt()` at :226-228; the private replay state + `replayDealClock_` / `dealerRevealAt_` / `playerRevealAt_` / `prevTotalCards_` at :298-340, which is where your two new members go
- src/Replay.cpp lines 9-37 — `dealerRevealAt()` / `playerRevealAt()`: the deal-ordinal arithmetic you **reuse** (player ordinals first, dealer after)
- src/Replay.cpp lines 187-216 — `loadShoe()`: the per-shoe reset points
- src/Replay.cpp lines 495-560 — `buildStateAtStep()`: how the shown dealer/player card counts are derived for the current round (your `cardsShown` source)
- src/Replay.cpp lines 656-730 — `stepForward`, `stepBackward`, `goToRound`, `skipHand`, `skipRound`: every jump path, all of which write `currentStepIndex`
- src/Replay.cpp lines 1052-1089 — `update()`: the wall clock `replayDealClock_ += deltaTime` (:1088) and the count-drop clear (:1079-1087). This is the ONE place to detect a step change
- src/ReplayView.cpp lines 1-25 — includes and `worldDrawSize` (the A3 world-unit basis; do not change it)
- src/ReplayView.cpp lines 195-286 — `drawTable()` whole: the two defect sites, `tween.elapsed = std::max(0.f, replay.replayClock() - revealAt)` at **:217** (dealer) and **:261** (player), with their `revealAt` locals at :212 and :256
- include/Graphics.hpp **whole** (54 lines, ~623 tok) — `CardDealTween{start,end,duration,elapsed}` and `progress()/position()`; `elapsed >= duration` ⇒ `position() == end` exactly
- include/Constants.hpp lines 288-298 — `DEAL_SLIDE_SECONDS = 0.32f`, `DEAL_STAGGER_SECONDS = 0.07f` (pass them as arguments; add no include to Replay.hpp)
- tests/test_deal_timing.cpp lines 1-18 — the TU's includes (add `#include "Replay.hpp"` here)
- tests/test_deal_timing.cpp lines 196-235 — the `CardDealTween` progress/position cases: the settled-lands-exactly-on-slot assertion your new case mirrors
- tests/test_deal_timing.cpp lines 255-310 — the reveal-staggering case and the anonymous-namespace fixture helpers (the shape to copy)
- tests/test_deal_timing.cpp lines 380-409 — the end of the file: your append point
- tests/test_replay_fork_mode.cpp lines 31-110 — `neutral_shoe()` / `make_study_shoe()`: a ShoeRecord built in the test (the recorded shoe you drive headlessly; `Replay` cannot be constructed in a test — it takes `sf::RenderWindow&/Texture&/Font&`, see tests/test_history_browser.cpp:13)
- tests/test_support.hpp lines 60-130 — `make_card`, `seed_deck`, `settleRound`
- CMakeLists.txt lines 225-240 — the test source list; `tests/test_deal_timing.cpp` is **already registered at :229** (no new TU)
- .summaries/0.5/ideas/04-shoe-codes-daily-challenge.md lines 180-232 — the replay surface this defect sits on (the shoe-record replay path, "the replay fills the window today")
- .summaries/0.5/ideas/_rules.md **whole** — the eight rules every change inherits
- **NEVER open**: `include/nlohmann/json.hpp` (~56k tok, larger than the usable window → HTTP 400), `include/Game.hpp` whole, `src/Game.cpp`, `src/GameRenderer.cpp` (27,599 tok), `src/InputHandler.cpp`, `src/Replay.cpp` whole, `src/ReplayView.cpp` whole, `.summaries/0.4/CONTEXT.md`, `.summaries/0.5/NEXT_STEPS.md`, `.summaries/0.4/IDEAS.md`, `.summaries/0.6/LEDGER.md`, `.summaries/0.6/PHASE_LEDGER.md`
- Budget: the ranges above total **~13,900 tokens** (~55,000 chars). The cap is 25,000 tok — a project rule, not a fraction of the window; every byte is re-sent on every iteration.

## Do exactly
1. **Write the failing tests FIRST and confirm they are red.** Append to `tests/test_deal_timing.cpp` these cases, with these exact prefixes so `ctest -R "Replay:anim:"` matches them:
   - `Replay:anim: card-by-card steps keep every shown card's age in [0, duration]`
   - `Replay:anim: a forward jump to the middle of the shoe freezes nothing and skips nothing`
   - `Replay:anim: a jump into the middle of a hand animates the landing hand's cards exactly once`
   - `Replay:anim: a jump of N hands plays the landing hand's cards, not N hands' worth`
   - `Replay:anim: a backward jump re-ages every shown card into range`
   - `Replay:anim: the age is a pure function of the stepped position, not of a parked clock`
   - `Replay:anim: a settled age lands the tween exactly on its slot`
   Each case drives a recorded shoe **headlessly**: build the `ShoeRecord` in the TU (copy `make_study_shoe`'s shape — rounds with `dealerCards` + `playerHands[].cards`), derive the per-step shown-card count from the record's own cards, and call the pure helper `ReplayAnim::animAge(dealOrdinal, cardsShown, secondsSinceStep, Constants::DEAL_STAGGER_SECONDS, Constants::DEAL_SLIDE_SECONDS)` for every card on the table at that step, asserting `0 <= age <= DEAL_SLIDE_SECONDS`. Sweep `secondsSinceStep` over `{0, 0.05, 5.0}` (the step just landed / mid-sweep / parked a long time) — that third value is the parked-replay case the wall clock fails. On failure, print the offending `(step, card, age)` triples with `INFO`/`CAPTURE` and paste one sample into RESULT.md.
   **Red form: compile red** — `ReplayAnim::animAge` does not exist, so the TU cannot build (`error: 'ReplayAnim' has not been declared`). Record the exact compiler output and the test ids in RESULT.md before writing any production code. Build: `cmake --build build -j8` then `ctest --test-dir build -R "Replay:anim:"`.
2. **Milestone 2 — the age derives from the stepped position, not from a clock that runs while parked.** In `include/Replay.hpp`, above `class Replay`, add a header-only `namespace ReplayAnim` with `inline float animAge(int dealOrdinal, int cardsShown, float secondsSinceStep, float stagger, float duration)`: clamp `secondsSinceStep` and `(cardsShown - 1 - dealOrdinal) * stagger` each to `>= 0`, add them, clamp the sum to `<= duration`, return it. No SFML type, no `Game&`, no `Replay` state in the helper — that is what makes the test TU reach it.
3. **Milestone 3 — one animation per card per step, at any jump distance.** In `include/Replay.hpp` (private, near :336) add `float stepAnimStart_ = 0.f;` and `int prevStepIndex_ = -2;`, and declare `float animAgeForDealer(int dealerIndex) const;`, `float animAgeForPlayer(int handIndex, int cardIndex) const;`, `float secondsSinceStep() const { return replayDealClock_ - stepAnimStart_; }`. In `src/Replay.cpp` define the two age methods reusing the **existing** ordinal arithmetic from :13-37 (player ordinal = sum of earlier hands' card counts + cardIndex; dealer ordinal = total player cards + dealer index), with `cardsShown` = the current round's total shown cards (player cards + dealer cards, read from `currentState`), each calling `ReplayAnim::animAge(ordinal, cardsShown, secondsSinceStep(), Constants::DEAL_STAGGER_SECONDS, Constants::DEAL_SLIDE_SECONDS)`.
4. **Milestone 5 — no new clock.** In `Replay::update()` (src/Replay.cpp:1052-1089) add ONE detection: if `currentStepIndex != prevStepIndex_`, set `stepAnimStart_ = replayDealClock_;` and `prevStepIndex_ = currentStepIndex;`. That single site covers every jump path (stepForward, stepBackward, goToRound, skipHand, skipRound, the slider drag) — do not add a stamp to each navigator. `replayDealClock_ += deltaTime` stays as the only time source; add no accumulating float, no `std::chrono`, no second clock. In `loadShoe()` (src/Replay.cpp:187-216) reset `stepAnimStart_ = 0.f; prevStepIndex_ = -2;` next to the existing `currentStepIndex = -1;` resets.
5. **The two draw sites.** In `src/ReplayView.cpp`, replace `tween.elapsed = std::max(0.f, replay.replayClock() - revealAt);` at :217 with `tween.elapsed = replay.animAgeForDealer(static_cast<int>(i));` and at :261 with `tween.elapsed = replay.animAgeForPlayer(static_cast<int>(h), static_cast<int>(c));`, and delete the now-unused `revealAt` locals at :212 and :256. **POSTCHECK 3 greps this file for the token `animAge` — the token may appear ONLY in those two code lines, never in a comment in this file.** Leave `replayClock()`, `dealerRevealAt()`, `playerRevealAt()`, the two reveal-time maps and the count-drop clear in `update()` in place (deleting them churns surface no gate asks for); record in RESULT.md that the tween sites no longer read them, and confirm with `grep -n "replayClock()" src/ReplayView.cpp` that no consumer remains.
6. **Milestone 4 — card-by-card and mid-hand modes keep working; assert both, remove neither.** Card-by-card = one step at a time (the newest card's age is 0 and grows to `duration` while parked). Mid-hand = a jump whose landing step is inside a hand (a `skipHand()` / `goToRound()` / slider landing between a hand's cards). The chosen rule, to be recorded in RESULT.md: **the cards that arrive at the landing step animate; every card already on the table before the jump is shown settled on its slot.** Assert the count of cards with `age < duration` after a mid-hand jump equals the landing hand's newly-arrived card count, and after an N-hand jump equals the landing hand's card count — not N hands' worth.
7. **`CMakeLists.txt`.** The TU is already registered at :229, so the honest edit is one comment line in the test-source list naming this round (e.g. `# C3b: the Replay:anim: sync cases live in this TU`). Do not add a TU, and do not leave the file untouched — the last round's `scope_complete` FAIL came from a declared file that was never written.
8. **Re-run the full suite** and record the numbers: `cmake --build build -j8 && ctest --test-dir build -j8 --output-on-failure -E "Bench"`, then `ctest --test-dir build -N | grep -c "Test *#"` (baseline **644** discovered, measured this round), then `ctest --test-dir build -R "Replay:anim:" 2>&1 | tail -4` and quote the `100% tests passed` line. Prove the new probes non-vacuous: make `animAge` return `secondsSinceStep` alone (no stepped term, no clamp) → the mid-hand-jump and parked cases go red; restore and rebuild green.
9. Write `.summaries/0.6/RESULT.md`: the red-first compiler output with the test ids, the printed triples, the mid-hand rule chosen, the measured counts before/after, the non-vacuity proof, and the note that the halted cache held no code.

## Acceptance
- The `Replay:anim:` cases went **red first** (compile red, recorded), printed the offending frozen/skipped triples, and are green: `ctest --test-dir build -R "Replay:anim:"` prints `100% tests passed`.
- Every card's animation age is in `[0, DEAL_SLIDE_SECONDS]` after single-card steps, forward jumps, mid-hand jumps and backward jumps; no card frozen (negative age) and none skipped (age past duration) at any jump distance.
- One animation per card per step: a jump of N hands plays the landing hand's cards, not N hands' worth.
- Card-by-card and mid-hand modes both asserted and intact; a settled age lands `tween.position()` exactly on its slot.
- No second clock: the age is derived from `currentStepIndex`'s shown-card count plus the existing `replayDealClock_` phase reset at the step change.
- `grep -q animAge src/ReplayView.cpp` succeeds, and the token is code, not a comment.
- Suite at or above the starting count (644 discovered; floor 608 at `af48711`), full gate exit 0, developer profile untouched, `git status --porcelain` shows only the declared scope plus the exempt `.summaries/0.6` harness artifacts.
- RESULT.md names the mid-hand behaviour chosen.

## Guardrails
- Gates RUN their cases: the feature gate is `ctest -R "Replay:anim:"` printing `100% tests passed`. The 608 floor COUNTS tests, is the harness's, is green at baseline by design, and is never a feature gate (trap 32) — never quote it as the feature.
- Make exactly the 3 RED checks green and nothing else. Do not remove, narrow or weaken a POSTCHECK or a DO_NOT_TOUCH entry; do not "tidy" anything outside the two draw sites, the new helper/methods, the update() detection, the loadShoe reset, the test TU and the one CMakeLists comment.
- One engine, one RNG: tests are headless (`Game(true)` / pure helpers), no window, no audio, no filesystem outside `test_support::IsolatedHome`, and **no per-test `$HOME` guard**.
- World units, never window pixels: `worldDrawSize` / `ReplayLayout::geometryFor` in ReplayView.cpp are untouched by this round. ASCII only into `sf::Text`. Never touch `~/.local/share/blackjack/saves/`.
- Append, never insert: no `AppMode` / `Tab` / `MenuOption` / `ShoeMode` change, no new enum value, no new profile field, no schema change, no new Game method, no new public surface beyond the three Replay methods.
- Do not touch the live game's reveal clock in `src/GameRenderer.cpp` — the defect is the replay's, and the live path is not in scope.
- Do not run the halted cache's restore commands; do not write `.summaries/0.4/*`, `.summaries/0.5/*` (except reading), `.summaries/0.6/LEDGER.md` or `PHASE_LEDGER.md`.
- Do not invent a number: measure `ctest -N`, `git rev-parse --short HEAD` and the profile md5 before and after.

## Do NOT touch
- src/GameRenderer.cpp
- src/InputHandler.cpp
- src/StatsDashboard.cpp
- include/ShoeShare.hpp
- src/ShoeShare.cpp
- include/Game.hpp
- src/PlayerProfile.cpp
- include/Serialization.hpp
- include/nlohmann/json.hpp
- .summaries/0.4/CONTEXT.md
- .summaries/0.5/NEXT_STEPS.md
- .summaries/0.5/LEDGER.md

## Carry over
- The halted cache at `/home/william-ament/.cache/hetero_phase/halted/C3b-20261123-003309` contains **no code** (empty `work.patch`, one untracked report) — the two prior passes died at PREFLIGHT on a dirty tree, not on a defect; leave it alone.
- Baseline measured this round: HEAD `c65338e`, 644 tests discovered, tree dirty only in `.summaries/0.6/LEDGER.md` + `PHASE_LEDGER.md` (harness artifacts, exempt).
- `Replay` cannot be constructed in a test (needs `sf::RenderWindow&`, `sf::Texture&`, `sf::Font&`) — the headless half is the pure `ReplayAnim::animAge` over a test-built `ShoeRecord`; the on-screen half is the operator's, run no harness command.
- After this round `replayClock()`, `dealerRevealAt()`, `playerRevealAt()`, `dealerRevealAt_`, `playerRevealAt_` and the count-drop clear in `Replay::update()` have no consumer in `src/ReplayView.cpp`; deleting them is a separate item, not this one.
- The mid-hand rule chosen (animate the arriving cards, show the rest settled) is the answer to the OPEN_DECISIONS row at `.summaries/0.6/NEXT_STEPS.md:88` — record it in RESULT.md so the ledger can be struck.
- `tests/test_deal_timing.cpp` is registered at `CMakeLists.txt:229`; the required edit there is a comment line, and leaving the file untouched is a `scope_complete` FAIL.
